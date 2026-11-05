// SPDX-License-Identifier: GPL-3.0-or-later

#include <defs.hpp>

#include <SysTableBuilder.hpp>
#include <FileSystem.hpp>
#include <PELoader.hpp>

#include <io.hpp>
#include <crt.hpp>
#include <stdio.hpp>
#include <string.hpp>

#include <Protocol/GraphicsOutput.h>


EFI_SYSTEM_TABLE* BootMgr::gSystem = nullptr;

extern "C" EFI_STATUS EFIAPI efi_main(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE* System)
{
	BootMgr::gSystem = System;

	clrscr();

	EnableSSE();

	__cxa_init_global_ctors();

	BootMgr::SysTable::SysTable sysTableBuilder;

	BootMgr::FS::FS fs;

	EFI_HANDLE VolumeHandle = fs.GetVolumeHandle(ImageHandle);
	if(!VolumeHandle) {
		printf("[BOOTMGR] [ERROR]: Failed to open the ESP Handle: 0x%llX\r\n", fs.GetLastStatus());
		HaltSystem();
	}

	EFI_FILE_PROTOCOL* ESP = fs.OpenVolume(VolumeHandle);
	if(!ESP) {
		System->ConOut->OutputString(System->ConOut, (CHAR16*)L"Failed to open the ESP\r\n");
		HaltSystem();
	}

	EFI_FILE_PROTOCOL* SysKrnl64 = fs.OpenFile(ESP, L"\\EFI\\OxizeOS\\syskrnl64.exe");
	if(!SysKrnl64) {
		System->ConOut->OutputString(System->ConOut, (CHAR16*)L"Failed to find \\EFI\\OxizeOS\\syskrnl64.exe\r\n");
		HaltSystem();
	}

	BootMgr::PELoader::PE_Loader peLoader;
	BootMgr::PELoader::PE_ImageHandle kernelHandle;
	if(!peLoader.OpenImage(SysKrnl64, &fs, &kernelHandle))
	{
		printf("[BOOTMGR] [ERROR]: Failed to open kernel PE Image\r\n");
		HaltSystem();
	}

	SystemTable* sysTable = sysTableBuilder.BuildSystemTable((peLoader.GetImageLoadSize(&kernelHandle) + 0xFFF) / 0x1000);
	if(!sysTable) {
		printf("[BOOTMGR] [ERROR]: Failed to build a System Table for the kernel, error code: 0x%llX\r\n", sysTableBuilder.GetLastStatus());
		HaltSystem();
	}
	printf("SysKrnl64 phys addr: 0x%llX, SysKrnl64 virt addr: 0x%llX\r\n", sysTable->memLayout.SysKrnl64PhysAddr, sysTable->memLayout.SysKrnl64PhysAddr - sysTableBuilder.getRegionStartAddr() + BootMgr::MapAddr);
	peLoader.SetImageLoadAddr(&kernelHandle, sysTable->memLayout.SysKrnl64PhysAddr, sysTable->memLayout.SysKrnl64PhysAddr - sysTableBuilder.getRegionStartAddr() + BootMgr::MapAddr);
	sysTable->ResourceSectionVirtAddr = peLoader.GetImageResSectionOffset(&kernelHandle);
	sysTable->ResourceSectionRootDirectoryAddress = peLoader.GetImageResSectionRootDirOffset(&kernelHandle);

	if(!peLoader.LoadImageIntoMemory(&kernelHandle))
	{
		printf("[BOOTMGR] [ERROR]: Failed to load SysKrnl64 into memory\r\n");
		HaltSystem();
	}

	// Set the preferred GOP Framebuffer mode

	EFI_GRAPHICS_OUTPUT_PROTOCOL* gop = reinterpret_cast<EFI_GRAPHICS_OUTPUT_PROTOCOL*>(sysTableBuilder.getEfiGOP());
	gop->SetMode(gop, sysTable->fb.currentResolution.gopIndex);
	gop = nullptr;
	if(EFI_ERROR(System->BootServices->LocateProtocol(&gEfiGraphicsOutputProtocolGuid, nullptr, (void**)&gop))) {
		printf("[BOOTMGR] [ERROR]: Failed to query new GOP Interface\r\n");
		HaltSystem();
	}
	sysTable->fb.fbBase = gop->Mode->FrameBufferBase;

	// Call UEFI ExitBootServices
	// For that we need the most recent UEFI Memory map key

	UINTN memmapSize = 0, mapKey = 0, descriptorSize = 0, prevAllocSize = 0;
	UINT32 descriptorVersion = 0;
	EFI_MEMORY_DESCRIPTOR* memmap = nullptr;
	EFI_STATUS status = System->BootServices->GetMemoryMap(&memmapSize, memmap, &mapKey, &descriptorSize, &descriptorVersion);
	if(status != EFI_BUFFER_TOO_SMALL)
	{
		printf("[BOOTMGR] [ERROR]: Failed to get the most recent UEFI memory map key, error code: 0x%llX\r\n", status);
		HaltSystem();
	}

	memmapSize += 2 * descriptorSize;
	EFI_PHYSICAL_ADDRESS efiMemmapAddr = 0;
	status = System->BootServices->AllocatePages(AllocateAnyPages, EfiLoaderData, (memmapSize + 0xFFF) / 0x1000, &efiMemmapAddr);
	prevAllocSize = memmapSize;
	if(EFI_ERROR(status))
	{
		printf("[BOOTMGR] [ERROR]: Failed to allocate memory for the most recent UEFI memory map, error code: 0x%llX\r\n", status);
		HaltSystem();
	}

	memmap = reinterpret_cast<EFI_MEMORY_DESCRIPTOR*>(efiMemmapAddr);

	while(true) {
		status = System->BootServices->GetMemoryMap(&memmapSize, memmap, &mapKey, &descriptorSize, &descriptorVersion);
		if(status == EFI_SUCCESS) break;
		if(status == EFI_BUFFER_TOO_SMALL) {
			System->BootServices->FreePages((EFI_PHYSICAL_ADDRESS)memmap, prevAllocSize / 0x1000);
			memmapSize += 2 * descriptorSize;
			prevAllocSize = memmapSize;
			status = System->BootServices->AllocatePages(AllocateAnyPages, EfiLoaderData, (prevAllocSize + 0xFFF) / 0x1000, (EFI_PHYSICAL_ADDRESS*)memmap);
			if(EFI_ERROR(status))
			{
				printf("[BOOTMGR] [ERROR]: Failed to allocate memory for the most recent UEFI memory map, error code: 0x%llX\r\n", status);
				HaltSystem();
			}
		}
	}

	status = System->BootServices->ExitBootServices(ImageHandle, mapKey);
	if(EFI_ERROR(status))
	{
		printf("[BOOTMGR] [ERROR]: Failed to exit UEFI Boot services, error code: 0x%llX, mapKey: 0x%llX\r\n", status, mapKey);
		HaltSystem();
	}

	// Copy ExecuteKernel function to the start of the kernel bootstrap stack
	// mapped by both UEFI & our own page tables and execute it

	uintptr_t krnlExecLoadAddr = sysTable->memLayout.StackAddr - BootMgr::MapAddr + sysTableBuilder.getRegionStartAddr();
	size_t krnlExecLoadSize = (uintptr_t)ExecuteKernelEnd - (uintptr_t)ExecuteKernel;
	memcpy((void*)krnlExecLoadAddr, (void*)ExecuteKernel, krnlExecLoadSize);

	typedef void (*KrnlExec)(uintptr_t Entry, SystemTable* systemTable, uint64_t CR3, uintptr_t StackAddr);
	KrnlExec krnl = (KrnlExec)krnlExecLoadAddr;
	uintptr_t SysKrnl64Virt = peLoader.GetImageAbsoluteEntryPoint(&kernelHandle);

	krnl(SysKrnl64Virt, reinterpret_cast<SystemTable*>(reinterpret_cast<uintptr_t>(sysTable) - sysTableBuilder.getRegionStartAddr() + BootMgr::MapAddr), BootMgr::MAKE_CR3(sysTableBuilder.getPageTablesPhysAddr(), 0), sysTable->memLayout.StackAddr + sysTable->memLayout.StackPageCount * 0x1000);
	
	return EFI_DEVICE_ERROR;
}
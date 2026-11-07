// SPDX-License-Identifier: GPL-3.0-or-later

#include <main/defs.hpp>
#include <main/io.hpp>

#include <stdio.hpp>
#include <string.hpp>

#include <drivers/FileSystem.hpp>
#include <drivers/PELoader.hpp>
#include <drivers/SystemTable.hpp>

EFI_SYSTEM_TABLE* gSystem = nullptr;

CCALL EFI_STATUS EFIAPI efi_main(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE* System)
{
	gSystem = System;

	EnableSSE(); // Initialize SSE2 + x87 FPU
	clrscr(); // Clear the screen

	// Open the EFI System Partition

	BootMgr::FS fileSystem;

	EFI_HANDLE volumeHandle = fileSystem.GetVolumeHandle(ImageHandle);
	if(!volumeHandle)
	{
		printf("[BOOTMGR] [ERROR]: Failed to get the image volume handle, status: 0x%llX\r\n", fileSystem.GetLastStatus());
		HaltSystem();
	}

	EFI_FILE_PROTOCOL* ESP = fileSystem.OpenVolume(volumeHandle);
	if(!ESP)
	{
		printf("[BOOTMGR] [ERROR]: Failed to open the ESP, status: 0x%llX\r\n", fileSystem.GetLastStatus());
		HaltSystem();
	}

	// Open the kernel

	EFI_FILE_PROTOCOL* SysKrnl64 = fileSystem.OpenFile(ESP, u"\\EFI\\OxizeOS\\syskrnl64.exe");
	if(!SysKrnl64)
	{
		printf("[BOOTMGR] [ERROR]: Failed to open /EFI/OxizeOS/syskrnl64.exe, status: 0x%llX\r\n", fileSystem.GetLastStatus());
		HaltSystem();
	}

	// Open the kernel image

	BootMgr::PE_Loader peLoader;
	BootMgr::PE_ImageHandle SysKrnl64ImageHandle;
	if(!peLoader.OpenImage(SysKrnl64, &fileSystem, &SysKrnl64ImageHandle))
	{
		printf("[BOOTMGR] [ERROR]: Failed to open SysKrnl64.exe PE Image\r\n");
		HaltSystem();
	}

	// Build the System Table

	BootMgr::SysTable sysTable;
	SystemTable* systemTable = sysTable.BuildSystemTable((peLoader.GetImageLoadSize(&SysKrnl64ImageHandle) + PAGE_SIZE - 1) / PAGE_SIZE);
	if(!systemTable)
	{
		printf("[BOOTMGR] [ERROR]: Failed to build the system table, status: 0x%llX\r\n", sysTable.GetLastStatus());
		HaltSystem();
	}

	// Log the SysKrnl64 physical and virtual load addresses
	printf("[BOOTMGR] [INFO]: SysKrnl64.exe load addr phys: 0x%llX, virt: 0x%llX\r\n", systemTable->krnlStructures.SysKrnl64PhysAddr, systemTable->krnlStructures.SysKrnl64PhysAddr - sysTable.getRegionStartAddr() + MapAddr);

	// Set the kernel image load address
	peLoader.SetImageLoadAddr(&SysKrnl64ImageHandle, systemTable->krnlStructures.SysKrnl64PhysAddr, systemTable->krnlStructures.SysKrnl64PhysAddr - sysTable.getRegionStartAddr() + MapAddr);

	// Set the resource section offsets inside the system table
	systemTable->rsrcSectionDesc.resourceSectionVirtAddr = peLoader.GetImageResSectionOffset(&SysKrnl64ImageHandle);
	systemTable->rsrcSectionDesc.resourceSectionRootDirectoryAddress = peLoader.GetImageResSectionRootDirOffset(&SysKrnl64ImageHandle);

	// Load the kernel image into memory

	if(!peLoader.LoadImageIntoMemory(&SysKrnl64ImageHandle))
	{
		printf("[BOOTMGR] [ERROR]: Failed to load SysKrnl64 PE Image to memory\r\n");
		HaltSystem();
	}

	// Set the preferred UEFI GOP Mode

	EFI_GRAPHICS_OUTPUT_PROTOCOL* gop = reinterpret_cast<EFI_GRAPHICS_OUTPUT_PROTOCOL*>(sysTable.getEfiGOP());
	gop->SetMode(gop, systemTable->fb.currentResolution.gopIndex);
	gop = nullptr;
	if(EFI_ERROR(System->BootServices->LocateProtocol(&gEfiGraphicsOutputProtocolGuid, nullptr, (VOID**)&gop)))
	{
		printf("[BOOTMGR] [ERROR]: Failed to get the new GOP protocol\r\n");
		HaltSystem();
	}
	systemTable->fb.fbBase = gop->Mode->FrameBufferBase;

	// Get the most recent UEFI Memory map key

	UINTN memmapSize = 0, mapKey = 0, descriptorSize = 0, prevAllocSize = 0;
	UINT32 descriptorVersion = 0;
	EFI_MEMORY_DESCRIPTOR* memmap = nullptr;
	EFI_STATUS status = System->BootServices->GetMemoryMap(&memmapSize, memmap, &mapKey, &descriptorSize, &descriptorVersion);
	if(status != EFI_BUFFER_TOO_SMALL)
	{
		printf("[BOOTMGR] [ERROR]: Failed to get the most recent UEFI memory map key, status: 0x%llX\r\n", status);
		HaltSystem();
	}

	memmapSize += 2 * descriptorSize;
	EFI_PHYSICAL_ADDRESS efiMemmapAddr = 0;
	status = System->BootServices->AllocatePages(AllocateAnyPages, EfiLoaderData, (memmapSize + PAGE_SIZE - 1) / PAGE_SIZE, &efiMemmapAddr);
	prevAllocSize = memmapSize;
	if(EFI_ERROR(status))
	{
		printf("[BOOTMGR] [ERROR]: Failed to allocate memory for the most recent UEFI memory map, status: 0x%llX\r\n", status);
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
				printf("[BOOTMGR] [ERROR]: Failed to allocate memory for the most recent UEFI memory map, status: 0x%llX\r\n", status);
				HaltSystem();
			}
		}
	}

	// Exit the UEFI Boot Services

	status = System->BootServices->ExitBootServices(ImageHandle, mapKey);
	if(EFI_ERROR(status))
	{
		printf("[BOOTMGR] [ERROR]: Failed to exit UEFI Boot services, status: 0x%llX, mapKey: 0x%llX\r\n", status, mapKey);
		HaltSystem();
	}

	// Copy ExecuteKernel function to the start of the kernel bootstrap stack
	// mapped by both UEFI & our own page tables and execute it

	EFI_PHYSICAL_ADDRESS krnlExecLoadAddr = systemTable->krnlStructures.stackAddr - MapAddr + sysTable.getRegionStartAddr();
	size_t krnlExecLoadSize = (EFI_PHYSICAL_ADDRESS)ExecuteKernelEnd - (EFI_PHYSICAL_ADDRESS)ExecuteKernel;
	memcpy((void*)krnlExecLoadAddr, (void*)ExecuteKernel, krnlExecLoadSize);

	typedef void (*KrnlExec)(EFI_PHYSICAL_ADDRESS Entry, SystemTable* systemTable, UINT64 CR3, EFI_PHYSICAL_ADDRESS StackAddr);
	KrnlExec krnl = (KrnlExec)krnlExecLoadAddr;
	EFI_PHYSICAL_ADDRESS SysKrnl64Virt = peLoader.GetImageAbsoluteEntryPoint(&SysKrnl64ImageHandle);

	krnl(SysKrnl64Virt, reinterpret_cast<SystemTable*>(reinterpret_cast<EFI_PHYSICAL_ADDRESS>(systemTable) - sysTable.getRegionStartAddr() + MapAddr), MAKE_CR3(sysTable.getPageTablesPhysAddr(), 0), systemTable->krnlStructures.stackAddr + systemTable->krnlStructures.stackPageCount * PAGE_SIZE);

	return EFI_DEVICE_ERROR; // Failed to execute the kernel / the kernel returned
}

EFI_GUID gEfiSimpleFileSystemProtocolGuid = EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_GUID;
EFI_GUID gEfiLoadedImageProtocolGuid = EFI_LOADED_IMAGE_PROTOCOL_GUID;
EFI_GUID gEfiGraphicsOutputProtocolGuid = EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID;
EFI_GUID gEfiAcpi20TableGuid = EFI_ACPI_20_TABLE_GUID;
EFI_GUID gEfiSmbiosTableGuid = SMBIOS_TABLE_GUID;
EFI_GUID gEfiSmbios3TableGuid = SMBIOS3_TABLE_GUID;

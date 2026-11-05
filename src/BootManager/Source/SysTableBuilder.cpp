// SPDX-License-Identifier: GPL-3.0-or-later

#include <SysTableBuilder.hpp>

#include <io.hpp>
#include <stdio.hpp>
#include <string.hpp>

#include <Protocol/GraphicsOutput.h>
#include <Protocol/Smbios.h>
#include <Guid/Acpi.h>
#include <Guid/SmBios.h>

using namespace BootMgr::SysTable;

SystemTable* SysTable::BuildSystemTable(size_t SysKrnl64PageCount, EFI_SYSTEM_TABLE* gSystem)
{
	
	// Get UEFI Memory map
	efiMemmap = nullptr;
	uint64_t memmapSize = 0, mapKey;
	size_t prevAllocSize = 0;
	UINT32 descVersion;
	
	lastStatus = gSystem->BootServices->GetMemoryMap(&memmapSize, efiMemmap, &mapKey, &entrySize, &descVersion);
	if(lastStatus != EFI_BUFFER_TOO_SMALL) return nullptr;

	memmapSize += 2 * entrySize;
	EFI_PHYSICAL_ADDRESS efiMemmapAddr = 0;
	lastStatus = gSystem->BootServices->AllocatePages(AllocateAnyPages, EfiLoaderData, (memmapSize + 0xFFF) / 0x1000, &efiMemmapAddr);
	prevAllocSize = memmapSize;
	if(EFI_ERROR(lastStatus)) return nullptr;
	efiMemmap = reinterpret_cast<EFI_MEMORY_DESCRIPTOR*>(efiMemmapAddr);

	while(true) {
		lastStatus = gSystem->BootServices->GetMemoryMap(&memmapSize, efiMemmap, &mapKey, &entrySize, &descVersion);
		if(lastStatus == EFI_SUCCESS) {
			allocSize = prevAllocSize;
			break;
		}

		if(lastStatus == EFI_BUFFER_TOO_SMALL) {
			gSystem->BootServices->FreePages((EFI_PHYSICAL_ADDRESS)efiMemmap, prevAllocSize / 0x1000);
			memmapSize += 2 * entrySize;
			prevAllocSize = memmapSize;
			lastStatus = gSystem->BootServices->AllocatePages(AllocateAnyPages, EfiLoaderData, (prevAllocSize + 0xFFF) / 0x1000, (EFI_PHYSICAL_ADDRESS*)efiMemmap);
			if(EFI_ERROR(lastStatus)) return nullptr;
		}
	}

	efiMemmapEntryCount = memmapSize / entrySize;

	
	// Calculate total physical memory installed
	size_t usableMemoryPages = 0;
	for(size_t i = 0; i < efiMemmapEntryCount; i++)
	{
		EFI_MEMORY_DESCRIPTOR* desc = reinterpret_cast<EFI_MEMORY_DESCRIPTOR*>((uint8_t*)efiMemmap + i * entrySize);

		switch(desc->Type)
		{
			case EfiLoaderCode:
			case EfiLoaderData:
			case EfiBootServicesCode:
			case EfiBootServicesData:
			case EfiRuntimeServicesCode:
			case EfiRuntimeServicesData:
			case EfiConventionalMemory:
			case EfiACPIReclaimMemory: usableMemoryPages += desc->NumberOfPages; break;
			default: break;
		}
	}

	// Allocate a page for SMP Thread bring up code
	// The page must be below the 1MiB, as SMP Thread bring up starts in the 16-bit real mode without the BIOS,
	// And the page will contain code to bring the SMP thread into 64-bit long mode, enable paging, setup GDT, TR, IDT and the stack

	EFI_PHYSICAL_ADDRESS bringupPageLimit = 0xFF000;
	lastStatus = gSystem->BootServices->AllocatePages(AllocateMaxAddress, EfiLoaderData, 1, &bringupPageLimit);
	if(EFI_ERROR(lastStatus))
	{
		printf("[BOOTMGR] [SysTableBuilder] [ERROR]: Failed to allocate a page for SMP Thread bring up\r\n");
		return nullptr;
	}
	

	// Get page count needed for the physical bitmap allocator
	size_t BytesNeededForPhysAlloc = (usableMemoryPages + 7) / 8; // 1 bit / page
	size_t PagesNeededForPhysAlloc = (BytesNeededForPhysAlloc + 0xFFF) / 0x1000;

	const size_t SysTablePages = PAGE_ALIGN_UP(sizeof(SystemTable)) / 0x1000;
	const size_t bufSize = efiMemmapEntryCount * sizeof(MemoryRegion);
	const size_t bufPages = (bufSize + 0xFFF) / 0x1000;

	// Count the total pages needed for the 2 PT blocks
	const size_t pageTableReservePages = (2 * sizeof(PageTableBlock) + 0xFFF) / 0x1000;

	// Total buffer size:
	// Pages needed for 2 PT blocks + Guard page
	// Pages needed for the physical bitmap allocator + Guard page
	// 32KiB kernel bootstrap stack + Guard page
	// Pages needed to store system table + guard page
	// Pages needed to store custom memory map + guard page
	// Pages needed for the SysKrnl64
	const size_t totalBufferSize = pageTableReservePages + 1 + PagesNeededForPhysAlloc + 1 + 8 + 1 + SysTablePages + 1 + bufPages + 1 + SysKrnl64PageCount;

	// Allocate another buffer with space enough for all of our regions for our own memory table

	size_t regionOffset = 0;

	for(size_t i = 0; i < efiMemmapEntryCount; i++)
	{
		EFI_MEMORY_DESCRIPTOR* desc = reinterpret_cast<EFI_MEMORY_DESCRIPTOR*>((uint8_t*)efiMemmap + i * entrySize);

		if(desc->Type == EfiConventionalMemory && desc->NumberOfPages >= totalBufferSize) {
			regionStart = desc->PhysicalStart;
			lastStatus = gSystem->BootServices->AllocatePages(AllocateAddress, EfiLoaderData, totalBufferSize, &regionStart);
			if(EFI_ERROR(lastStatus)) return nullptr;
			break;
		}
	}

	
	memset((void*)regionStart, 0, totalBufferSize * 0x1000);
	

	static uintptr_t GuardPages[5];

	uint64_t* PageTablesAddr = reinterpret_cast<uint64_t*>(regionStart);
	regionOffset += pageTableReservePages;
	GuardPages[0] = regionOffset++;
	uintptr_t PhysAllocAddr = regionStart + regionOffset * 0x1000;
	regionOffset += PagesNeededForPhysAlloc;
	GuardPages[1] = regionOffset++;
	uintptr_t StackAddr = regionStart + regionOffset * 0x1000;
	regionOffset += 8;
	GuardPages[2] = regionOffset++;
	SystemTable* System = reinterpret_cast<SystemTable*>(regionStart + regionOffset * 0x1000);
	regionOffset += SysTablePages;
	GuardPages[3] = regionOffset++;
	MemoryRegion* regions = reinterpret_cast<MemoryRegion*>(regionStart + regionOffset * 0x1000);
	regionOffset += bufPages;
	GuardPages[4] = regionOffset++;
	uintptr_t SysKrnl64LoadAddr = regionStart + regionOffset * 0x1000;
	regionOffset += SysKrnl64PageCount;

	// Requery the UEFI Memory map to reflect the latest AllocatePages modification

	if(EFI_ERROR((lastStatus = gSystem->BootServices->FreePages(reinterpret_cast<uintptr_t>(efiMemmap), (prevAllocSize + 0xFFF) / 0x1000)))) {
		printf("[BOOTMGR] [SysTableBuilder] [ERROR]: Failed to free old Memmap buffer: 0x%llX\r\n", lastStatus);
		return nullptr;
	}
	

	efiMemmap = nullptr;
	memmapSize = 0, mapKey = 0;
	prevAllocSize = 0;
	descVersion = 0;
	
	lastStatus = gSystem->BootServices->GetMemoryMap(&memmapSize, efiMemmap, &mapKey, &entrySize, &descVersion);
	if(lastStatus != EFI_BUFFER_TOO_SMALL) return nullptr;

	memmapSize += 2 * entrySize;
	efiMemmapAddr = 0;
	lastStatus = gSystem->BootServices->AllocatePages(AllocateAnyPages, EfiLoaderData, (memmapSize + 0xFFF) / 0x1000, &efiMemmapAddr);
	prevAllocSize = memmapSize;
	if(EFI_ERROR(lastStatus)) return nullptr;
	efiMemmap = reinterpret_cast<EFI_MEMORY_DESCRIPTOR*>(efiMemmapAddr);

	while(true) {
		lastStatus = gSystem->BootServices->GetMemoryMap(&memmapSize, efiMemmap, &mapKey, &entrySize, &descVersion);
		if(lastStatus == EFI_SUCCESS) {
			allocSize = prevAllocSize;
			break;
		}

		if(lastStatus == EFI_BUFFER_TOO_SMALL) {
			gSystem->BootServices->FreePages((EFI_PHYSICAL_ADDRESS)efiMemmap, prevAllocSize / 0x1000);
			memmapSize += 2 * entrySize;
			prevAllocSize = memmapSize;
			lastStatus = gSystem->BootServices->AllocatePages(AllocateAnyPages, EfiLoaderData, (prevAllocSize + 0xFFF) / 0x1000, (EFI_PHYSICAL_ADDRESS*)efiMemmap);
			if(EFI_ERROR(lastStatus)) return nullptr;
		}
	}

	efiMemmapEntryCount = memmapSize / entrySize;
	

	// Now that we have the buffer, we fill it out.

	MemoryRegion* lastRegion = nullptr;
	size_t regionCount = 0;
	for(size_t i = 0; i < efiMemmapEntryCount; i++)
	{
		EFI_MEMORY_DESCRIPTOR* desc = reinterpret_cast<EFI_MEMORY_DESCRIPTOR*>((uint8_t*)efiMemmap + i * entrySize);

		MemoryRegionType convType = {};
		switch(desc->Type) {
			case EfiReservedMemoryType:
			case EfiMemoryMappedIO:
			case EfiMemoryMappedIOPortSpace:
			case EfiPalCode: convType = MEMTYPE_HARDWARE_RESERVED; break;
			case EfiLoaderCode:
			case EfiLoaderData:
			case EfiBootServicesCode:
			case EfiBootServicesData:
			case EfiRuntimeServicesCode:
			case EfiRuntimeServicesData:
			case EfiConventionalMemory: convType = MEMTYPE_USABLE; break;
			case EfiUnusableMemory:
			case EfiPersistentMemory: convType = MEMTYPE_BAD_MEMORY; break;
			case EfiACPIReclaimMemory: convType = MEMTYPE_ACPIRECLAIM; break;
			case EfiACPIMemoryNVS: convType = MEMTYPE_ACPINVS; break;
			default: convType = MEMTYPE_BAD_MEMORY; break;
		}

		// Check if region overlaps the software reserved region
		bool remapped = false;
		uintptr_t descStart = desc->PhysicalStart;
		uintptr_t descEnd = descStart + desc->NumberOfPages * 0x1000;
		uintptr_t allocEnd = regionStart + totalBufferSize * 0x1000;
		if(!remapped && desc->Type == EfiLoaderData && descStart < allocEnd && regionStart < descEnd) {
			if(regionStart <= descStart && allocEnd >= descEnd) {
				convType = MEMTYPE_SOFTWARE_RESERVED;
				remapped = true;
			}
			else if(regionStart <= descStart) {
				descStart = allocEnd;
				MemoryRegion* newRegion = &regions[regionCount++];
				newRegion->phys = regionStart;
				newRegion->length = totalBufferSize * 0x1000;
				newRegion->type = MEMTYPE_SOFTWARE_RESERVED;
				newRegion = &regions[regionCount++];
				newRegion->phys = descStart;
				newRegion->length = descEnd - descStart;
				newRegion->type = convType;

				remapped = true;
				lastRegion = newRegion;

				continue;
			} else if(allocEnd >= descEnd) {
				descEnd = regionStart;
				MemoryRegion* newRegion = &regions[regionCount++];
				newRegion->phys = descStart;
				newRegion->length = descEnd - descStart;
				newRegion->type = convType;
				newRegion = &regions[regionCount++];
				newRegion->phys = regionStart;
				newRegion->length = totalBufferSize * 0x1000;
				newRegion->type = MEMTYPE_SOFTWARE_RESERVED;

				remapped = true;
				lastRegion = nullptr;
				continue;
			} else {
				MemoryRegion* newRegion = &regions[regionCount++];

				newRegion->phys = descStart;
				newRegion->length = regionStart - descStart;
				newRegion->type = convType;

				newRegion = &regions[regionCount++];

				newRegion->phys = regionStart;
				newRegion->length = totalBufferSize * 0x1000;
				newRegion->type = MEMTYPE_SOFTWARE_RESERVED;

				newRegion = &regions[regionCount++];
				newRegion->phys = allocEnd;
				newRegion->length = descEnd - allocEnd;
				newRegion->type = convType;

				remapped = true;
				lastRegion = newRegion;
				continue;
			}
		}

		// Check if the region overlaps the SMP Thread bring up code page
		bool remapped2 = false;
		if(!remapped2 && desc->Type == EfiLoaderData && bringupPageLimit >= descStart && bringupPageLimit < descEnd)
		{
			if(bringupPageLimit == descStart && bringupPageLimit + 0x1000 == descEnd)
			{
				remapped2 = true;
				convType = MEMTYPE_SOFTWARE_RESERVED;
			}
			else if(bringupPageLimit > descStart && bringupPageLimit + 0x1000 == descEnd)
			{
				MemoryRegion* regionBefore = &regions[regionCount++];
				regionBefore->phys = descStart;
				regionBefore->length = (desc->NumberOfPages - 1) * 0x1000;
				regionBefore->type = MEMTYPE_USABLE;
				
				MemoryRegion* bringupRegion = &regions[regionCount++];
				bringupRegion->phys = bringupPageLimit;
				bringupRegion->length = 0x1000;
				bringupRegion->type = MEMTYPE_SOFTWARE_RESERVED;

				remapped2 = true;
				lastRegion = bringupRegion;

				continue;
			}
			else if(bringupPageLimit == descStart && bringupPageLimit + 0x1000 <= descEnd)
			{				
				MemoryRegion* bringupRegion = &regions[regionCount++];
				bringupRegion->phys = bringupPageLimit;
				bringupRegion->length = 0x1000;
				bringupRegion->type = MEMTYPE_SOFTWARE_RESERVED;

				MemoryRegion* regionAfter = &regions[regionCount++];
				regionAfter->phys = bringupPageLimit + 0x1000;
				regionAfter->length = (desc->NumberOfPages - 1) * 0x1000;
				regionAfter->type = MEMTYPE_USABLE;

				remapped2 = true;
				lastRegion = regionAfter;

				continue;
			}
			else
			{
				MemoryRegion* regionBefore = &regions[regionCount++];
				regionBefore->phys = descStart;
				regionBefore->length = bringupPageLimit - descStart;
				regionBefore->type = MEMTYPE_USABLE;
				
				MemoryRegion* bringupRegion = &regions[regionCount++];
				bringupRegion->phys = bringupPageLimit;
				bringupRegion->length = 0x1000;
				bringupRegion->type = MEMTYPE_SOFTWARE_RESERVED;

				MemoryRegion* regionAfter = &regions[regionCount++];
				regionAfter->phys = bringupPageLimit + 0x1000;
				regionAfter->length = descEnd - (bringupPageLimit + 0x1000);
				regionAfter->type = MEMTYPE_USABLE;

				remapped2 = true;
				lastRegion = regionAfter;

				continue;
			}
		}

		if(lastRegion && lastRegion->type == convType && lastRegion->phys + lastRegion->length == desc->PhysicalStart) {
			lastRegion->length += desc->NumberOfPages * PAGE_SIZE; // Merge same converted type entries that are side-by-side
			continue;
		} else {
			// Create new entry
			MemoryRegion* newRegion = &regions[regionCount++];
			newRegion->length = desc->NumberOfPages * PAGE_SIZE;
			newRegion->phys = desc->PhysicalStart;
			newRegion->type = convType;
			lastRegion = newRegion;
		}
	}
	

	// Query the GOP Framebuffer
	gop = nullptr;
	lastStatus = gSystem->BootServices->LocateProtocol(&gEfiGraphicsOutputProtocolGuid, nullptr, (void**)&gop);
	if(EFI_ERROR(lastStatus)) return nullptr;
	if(!gop) {
		lastStatus = EFI_DEVICE_ERROR;
		return nullptr;
	}

	// Fill out the system table

	System->memTable.regions = reinterpret_cast<MemoryRegion*>(reinterpret_cast<uintptr_t>(regions) - regionStart + MapAddr);
	System->memTable.regionCount = regionCount;
	System->fb.fbBase = reinterpret_cast<uintptr_t>(gop) - regionStart + MapAddr;

	
	// Select the highest preferred supported resolution

	VideoResolution preferredResolutions[] = {
		{1920, 1080, PIXEL_FORMAT_R8G8B8A8, 0, 0},
		{1920, 1080, PIXEL_FORMAT_B8G8R8A8, 0, 0},
		{1600, 900, PIXEL_FORMAT_R8G8B8A8, 0, 0},
		{1600, 900, PIXEL_FORMAT_B8G8R8A8, 0, 0},
		{1280, 720, PIXEL_FORMAT_R8G8B8A8, 0, 0},
		{1280, 720, PIXEL_FORMAT_B8G8R8A8, 0, 0},
	};
	size_t pResCount = sizeof(preferredResolutions) / sizeof(preferredResolutions[0]);
	
	EFI_GRAPHICS_OUTPUT_PROTOCOL* Gop = reinterpret_cast<EFI_GRAPHICS_OUTPUT_PROTOCOL*>(gop);

	for(size_t i = 0; i < Gop->Mode->MaxMode; i++)
	{
		EFI_GRAPHICS_OUTPUT_MODE_INFORMATION* info;
		size_t infoSize;

		lastStatus = Gop->QueryMode(Gop, i, &infoSize, &info);
		if(EFI_ERROR(lastStatus)) continue;

		for(size_t j = 0; j < pResCount; j++)
		{
			const VideoResolution pRes = preferredResolutions[j];
			if(pRes.resWidth == info->HorizontalResolution && pRes.resHeight == info->VerticalResolution && info->PixelFormat == PixelBlueGreenRedReserved8BitPerColor) {
				System->fb.currentResolution = pRes;
				System->fb.currentResolution.gopIndex = i;
				System->fb.currentResolution.resPitch = info->PixelsPerScanLine * 4; // Convert to pixels/scanline to bytes/scanline(32bpp)
			}
		}
	}

	
	// Query the ACPI RSDP

	EFI_CONFIGURATION_TABLE* cfgTable = gSystem->ConfigurationTable;
	
	for(size_t i = 0; i < gSystem->NumberOfTableEntries; i++)
	{
		EFI_GUID guid = cfgTable[i].VendorGuid;
		if(CompareGUID(guid, gEfiAcpi20TableGuid)) {
			System->ACPI_RSDP = (uintptr_t)cfgTable[i].VendorTable;
			break;
		}
	}
	

	// Query the SMBIOS 3.x, if not found -> SMBIOS 2.x

	for(size_t i = 0; i < gSystem->NumberOfTableEntries; i++)
	{
		EFI_GUID guid = cfgTable[i].VendorGuid;
		if(CompareGUID(guid, gEfiSmbios3TableGuid)) {
			System->SMBIOS_PTR = (uintptr_t)cfgTable[i].VendorTable;
			System->SMBIOS_VersionMajor = 3;
			SMBIOS_TABLE_3_0_ENTRY_POINT* ep = (SMBIOS_TABLE_3_0_ENTRY_POINT*)cfgTable[i].VendorTable;
			System->SMBIOS_VersionMinor = ep->MinorVersion;
			break;
		}
	}

	for(size_t i = 0; i < gSystem->NumberOfTableEntries; i++)
	{
		EFI_GUID guid = cfgTable[i].VendorGuid;
		if(CompareGUID(guid, gEfiSmbiosTableGuid)) {
			System->SMBIOS_PTR = (uintptr_t)cfgTable[i].VendorTable;
			System->SMBIOS_VersionMajor = 2;
			SMBIOS_TABLE_ENTRY_POINT* ep = (SMBIOS_TABLE_ENTRY_POINT*)cfgTable[i].VendorTable;
			System->SMBIOS_VersionMinor = ep->MinorVersion;
			break;
		}
	}
	

	uint64_t* PageTables = reinterpret_cast<uint64_t*>(PageTablesAddr);
	
	// // Setup page tables to map out the entire Software Reserved(kernel) region

	// // Setup the free list for O(1) access of the page tables

	// struct PageTableNode {
	// 	PageTableNode* next;
	// };

	// PageTableNode* freeListHead = reinterpret_cast<PageTableNode*>(PageTables + 512);
	// PageTableNode* node = freeListHead;

	// for(size_t i = 1; i < PageTableReservePages; i++) {
	// 	node->next = reinterpret_cast<PageTableNode*>(PageTables + i * 512);
	// 	node = node->next;
	// }

	// node->next = nullptr;

	// auto allocate_page_table = [&]() -> uint64_t* {
	// 	PageTableNode* page = freeListHead;
	// 	freeListHead = freeListHead->next;
	// 	memset(page, 0, 0x1000);
	// 	return reinterpret_cast<uint64_t*>(page);
	// };
	
	// // Setup a lambda for cleaner code

	// auto map_page = [&](uint64_t* PML4, uintptr_t phys, uintptr_t virt) {
	// 	const uint16_t pml4_idx = (virt >> 39) & 0x1FF;
	// 	const uint16_t pdpt_idx = (virt >> 30) & 0x1FF;
	// 	const uint16_t pd_idx = (virt >> 21) & 0x1FF;
	// 	const uint16_t pt_idx = (virt >> 12) & 0x1FF;

	// 	uint64_t* pdpt_entry = &PML4[pml4_idx];
	// 	if(!(*pdpt_entry & PTE_PRESENT)) {
	// 		uint64_t* new_pdpt = allocate_page_table();
	// 		*pdpt_entry = MAKE_PTE(reinterpret_cast<uintptr_t>(new_pdpt), PTE_PRESENT | PTE_RW);
	// 	}
	// 	uint64_t* pdpt = reinterpret_cast<uint64_t*>(*pdpt_entry & PTE_PHYS_MASK);

	// 	uint64_t* pd_entry = &pdpt[pdpt_idx];
	// 	if(!(*pd_entry & PTE_PRESENT)) {
	// 		uint64_t* new_pd = allocate_page_table();
	// 		*pd_entry = MAKE_PTE(reinterpret_cast<uintptr_t>(new_pd), PTE_PRESENT | PTE_RW);
	// 	}

	// 	uint64_t* pd = reinterpret_cast<uint64_t*>(*pd_entry & PTE_PHYS_MASK);

	// 	uint64_t* pt_entry = &pd[pd_idx];
	// 	if(!(*pt_entry & PTE_PRESENT)) {
	// 		uint64_t* new_pt = allocate_page_table();
	// 		*pt_entry = MAKE_PTE(reinterpret_cast<uintptr_t>(new_pt), PTE_PRESENT | PTE_RW);
	// 	}

	// 	uint64_t* pt = reinterpret_cast<uint64_t*>(*pt_entry & PTE_PHYS_MASK);

	// 	pt[pt_idx] = MAKE_PTE(phys, PTE_PRESENT | PTE_RW);
	// };

	// // Map entire kernel memory region starting from 0xFFFF800000000000

	// for(size_t i = 0; i < totalBufferSize; i++) {
	// 	for(size_t j = 0; j < sizeof(GuardPages) / sizeof(GuardPages[0]); j++) if((MapAddr + i * 0x1000) - MapAddr == GuardPages[j] * 0x1000) continue;
	// 	map_page(PageTables, regionStart + i * 0x1000, MapAddr + i * 0x1000);
	// }

	// // Map an extra page for the CR3 switch

	// map_page(PageTables, StackAddr, StackAddr);

	// // Identity map the SMP Bringup bootstrap code page

	// map_page(PageTables, bringupPageLimit, bringupPageLimit);


	// Setup page tables to map out the entire Software Reserved(kernel) region
	// Also setup the Physical Address tables to be able to translate physical to virtual, needed for page table traversal

	// Variables

	const size_t virtualMemoryPagesNeeded = totalBufferSize + 1; // Total pages + SMP Bringup page

	const size_t ptTablesNeeded = (virtualMemoryPagesNeeded + PAGE_TABLE_ENTRIES_IN_TABLE - 1) / PAGE_TABLE_ENTRIES_IN_TABLE;
	const size_t pdTablesNeeded = (ptTablesNeeded + PAGE_TABLE_ENTRIES_IN_TABLE - 1) / PAGE_TABLE_ENTRIES_IN_TABLE;
	const size_t pdptTablesNeeded = (pdTablesNeeded + PAGE_TABLE_ENTRIES_IN_TABLE - 1) / PAGE_TABLE_ENTRIES_IN_TABLE;
	const size_t pageTablesNeeded = ptTablesNeeded + pdTablesNeeded + pdptTablesNeeded + 1;

	if(pageTablesNeeded > PAGE_TABLES_IN_BLOCK)
	{
		printf("[BOOTMGR] [SysTableBuilder] [ERROR]: Not enough size to fit all of the new page tables inside the page block, required: %llu tables, available: %llu tables\r\n", pageTablesNeeded, PAGE_TABLES_IN_BLOCK);
		return nullptr;
	}

	// Setup the root PT table

	PageTableBlock* rootPTBlock = reinterpret_cast<PageTableBlock*>(PageTables);
	System->rootPTBlock = reinterpret_cast<PageTableBlock*>(reinterpret_cast<uintptr_t>(rootPTBlock) - regionStart + MapAddr);

	rootPTBlock = reinterpret_cast<PageTableBlock*>(PageTables);
	rootPTBlock->metadata.nextBlock = System->rootPTBlock + 1;
	rootPTBlock->metadata.previousBlock = nullptr;
	rootPTBlock->metadata.blockIndex = 0;

	rootPTBlock->metadata.PT_nextFreeSearchHint = 1;
	rootPTBlock->metadata.PT_totalUsedTables = 1;

	rootPTBlock->metadata.PA_nextFreeSearchHint = 1;
	rootPTBlock->metadata.PA_totalUsedTables = 1;

	rootPTBlock->metadata.usedPTTables[0] = true;
	rootPTBlock->metadata.usedPATables[0] = true;

	// Setup the secondary PT table for extra allocation space for the kernel

	PageTableBlock* secondaryBlock = rootPTBlock + 1;
	secondaryBlock->metadata.nextBlock = nullptr;
	secondaryBlock->metadata.previousBlock = System->rootPTBlock;
	secondaryBlock->metadata.blockIndex = 1;

	secondaryBlock->metadata.PT_nextFreeSearchHint = 0;
	secondaryBlock->metadata.PT_totalUsedTables = 0;

	secondaryBlock->metadata.PA_nextFreeSearchHint = 0;
	secondaryBlock->metadata.PA_totalUsedTables = 0;

	
	auto InsertPATable = [&](uint64_t flags) -> uint64_t
	{
		// Search for a free table entry inside the root PT Block

		for(size_t i = rootPTBlock->metadata.PA_nextFreeSearchHint; i < PAGE_TABLES_IN_BLOCK - 1; i++)
		{
			if(!rootPTBlock->metadata.usedPATables[i])
			{
				uintptr_t tableAddr = reinterpret_cast<uintptr_t>(&rootPTBlock->paTables[i]) - regionStart + MapAddr;
				rootPTBlock->metadata.usedPATables[i] = true;
				rootPTBlock->metadata.PA_totalUsedTables++;
				return MAKE_PA_ENTRY(tableAddr, flags);
			}
		}

		return 0;
	};

	auto InsertPageTable = [&](uint64_t flags) -> uint64_t
	{
		// Search for a free table entry inside the root PT Block

		for(size_t i = rootPTBlock->metadata.PT_nextFreeSearchHint; i < PAGE_TABLES_IN_BLOCK - 1; i++)
		{
			if(!rootPTBlock->metadata.usedPTTables[i])
			{
				uintptr_t tableAddr = reinterpret_cast<uintptr_t>(&rootPTBlock->tables[i]);
				rootPTBlock->metadata.usedPTTables[i] = true;
				rootPTBlock->metadata.PT_totalUsedTables++;
				return MAKE_PTE(tableAddr, flags);
			}
		}

		return 0;
	};

	PageTable* PML4 = &rootPTBlock->tables[0];
	PhysAddrTable* PML4_Phys = &rootPTBlock->paTables[0];

	auto AddPhysAddrTranslation = [&](uintptr_t phys, uintptr_t virt) {
		const uint16_t pml4_idx = (phys >> 39) & 0x1FF;
		const uint16_t pdpt_idx = (phys >> 30) & 0x1FF;
		const uint16_t pd_idx = (phys >> 21) & 0x1FF;
		const uint16_t pt_idx = (phys >> 12) & 0x1FF;

		uint64_t* pdpt_entry = &PML4_Phys->entries[pml4_idx];
		if(!(*pdpt_entry & PA_FLAG_PRESENT)) *pdpt_entry = InsertPATable(PA_FLAG_PRESENT);
		uint64_t* pdpt = reinterpret_cast<uint64_t*>((*pdpt_entry & PA_VIRT_MASK) - MapAddr + regionStart);

		uint64_t* pd_entry = &pdpt[pdpt_idx];
		if(!(*pd_entry & PA_FLAG_PRESENT)) *pd_entry = InsertPATable(PA_FLAG_PRESENT);
		uint64_t* pd = reinterpret_cast<uint64_t*>((*pd_entry & PA_VIRT_MASK) - MapAddr + regionStart);

		uint64_t* pt_entry = &pd[pd_idx];
		if(!(*pt_entry & PA_FLAG_PRESENT)) *pt_entry = InsertPATable(PA_FLAG_PRESENT);
		uint64_t* pt = reinterpret_cast<uint64_t*>((*pt_entry & PA_VIRT_MASK) - MapAddr + regionStart);

		pt[pt_idx] = MAKE_PA_ENTRY(virt, PA_FLAG_PRESENT);
	};

	auto MapPage = [&](uintptr_t phys, uintptr_t virt) {
		const uint16_t pml4_idx = (virt >> 39) & 0x1FF;
		const uint16_t pdpt_idx = (virt >> 30) & 0x1FF;
		const uint16_t pd_idx = (virt >> 21) & 0x1FF;
		const uint16_t pt_idx = (virt >> 12) & 0x1FF;
		volatile uint64_t* pdpt_entry = &PML4->entries[pml4_idx];
		if(!(*pdpt_entry & PTE_PRESENT))
		{
			*pdpt_entry = InsertPageTable(PTE_PRESENT | PTE_RW);
			uintptr_t tablePhysAddr = *pdpt_entry & PTE_PHYS_MASK;
			AddPhysAddrTranslation(tablePhysAddr, tablePhysAddr - regionStart + MapAddr);
		}
		volatile uint64_t* pdpt = reinterpret_cast<volatile uint64_t*>(*pdpt_entry & PTE_PHYS_MASK);

		volatile uint64_t* pd_entry = &pdpt[pdpt_idx];
		if(!(*pd_entry & PTE_PRESENT))
		{
			*pd_entry = InsertPageTable(PTE_PRESENT | PTE_RW);
			uintptr_t tablePhysAddr = *pd_entry & PTE_PHYS_MASK;
			AddPhysAddrTranslation(tablePhysAddr, tablePhysAddr - regionStart + MapAddr);
		}
		volatile uint64_t* pd = reinterpret_cast<volatile uint64_t*>(*pd_entry & PTE_PHYS_MASK);

		volatile uint64_t* pt_entry = &pd[pd_idx];
		if(!(*pt_entry & PTE_PRESENT))
		{
			*pt_entry = InsertPageTable(PTE_PRESENT | PTE_RW);
			uintptr_t tablePhysAddr = *pt_entry & PTE_PHYS_MASK;
			AddPhysAddrTranslation(tablePhysAddr, tablePhysAddr - regionStart + MapAddr);
		}
		volatile uint64_t* pt = reinterpret_cast<volatile uint64_t*>(*pt_entry & PTE_PHYS_MASK);

		pt[pt_idx] = MAKE_PTE(phys, PTE_PRESENT | PTE_RW);
		AddPhysAddrTranslation(phys, virt);
	};

	// Map entire kernel memory region starting from 0xFFFF800000000000
	
	for(size_t i = 0; i < totalBufferSize; i++) {
		for(size_t j = 0; j < sizeof(GuardPages) / sizeof(GuardPages[0]); j++) if((MapAddr + i * 0x1000) - MapAddr == GuardPages[j] * 0x1000) continue;
		MapPage(regionStart + i * 0x1000, MapAddr + i * 0x1000);
	}

	// Map an extra page for the CR3 switch

	MapPage(StackAddr, StackAddr);

	// Identity map the SMP Bringup bootstrap code page

	MapPage(bringupPageLimit, bringupPageLimit);

	PageTablesPhys = reinterpret_cast<uintptr_t>(&System->rootPTBlock->tables[0]) - MapAddr + regionStart;

	// Store memory layouts

	System->memLayout.PhysAllocBitmapAddr = PhysAllocAddr - regionStart + MapAddr;
	System->memLayout.PhysAllocBitmapPages = PagesNeededForPhysAlloc;
	System->memLayout.StackAddr = StackAddr - regionStart + MapAddr;
	System->memLayout.StackPageCount = 8;
	System->memLayout.SysKrnl64PhysAddr = SysKrnl64LoadAddr;
	System->memLayout.SysKrnl64LoadSize = SysKrnl64PageCount * 0x1000;
	System->memLayout.KrnlMemRegionSize = regionOffset * 0x1000;
	System->memLayout.regionStartPhys = regionStart;
	System->memLayout.SMPThreadBringupPageAddr = bringupPageLimit;
	System->usableRAMPages = usableMemoryPages;

	// Store kernel structure memory regions

	// Page Tables
	System->kernelStructureRegions[0].phys = reinterpret_cast<uintptr_t>(PageTables);
	System->kernelStructureRegions[0].virt = reinterpret_cast<uintptr_t>(System->rootPTBlock);
	System->kernelStructureRegions[0].totalPages = pageTableReservePages;
	System->kernelStructureRegions[0].guardPage = true;
	System->kernelStructureRegions[0].writeProtected = false;
	System->kernelStructureRegions[0].execProtected = true;

	// Physical Allocator Bitmap
	System->kernelStructureRegions[1].phys = PhysAllocAddr;
	System->kernelStructureRegions[1].virt = System->memLayout.PhysAllocBitmapAddr;
	System->kernelStructureRegions[1].totalPages = System->memLayout.PhysAllocBitmapPages;
	System->kernelStructureRegions[1].guardPage = true;
	System->kernelStructureRegions[1].writeProtected = false;
	System->kernelStructureRegions[1].execProtected = true;

	// 32KiB Bootstrap stack
	System->kernelStructureRegions[2].phys = StackAddr;
	System->kernelStructureRegions[2].virt = System->memLayout.StackAddr;
	System->kernelStructureRegions[2].totalPages = System->memLayout.StackPageCount;
	System->kernelStructureRegions[2].guardPage = true;
	System->kernelStructureRegions[2].writeProtected = false;
	System->kernelStructureRegions[2].execProtected = false;

	// System table
	System->kernelStructureRegions[3].phys = reinterpret_cast<uintptr_t>(System);
	System->kernelStructureRegions[3].virt = reinterpret_cast<uintptr_t>(System) - regionStart + MapAddr;
	System->kernelStructureRegions[3].totalPages = SysTablePages;
	System->kernelStructureRegions[3].guardPage = true;
	System->kernelStructureRegions[3].writeProtected = true;
	System->kernelStructureRegions[3].execProtected = true;

	// Custom memory map
	System->kernelStructureRegions[4].phys = reinterpret_cast<uintptr_t>(regions);
	System->kernelStructureRegions[4].virt = reinterpret_cast<uintptr_t>(System->memTable.regions);
	System->kernelStructureRegions[4].totalPages = bufPages;
	System->kernelStructureRegions[4].guardPage = true;
	System->kernelStructureRegions[4].writeProtected = true;
	System->kernelStructureRegions[4].execProtected = true;

	// SysKrnl64 PT_LOAD segments
	System->kernelStructureRegions[5].phys = reinterpret_cast<uintptr_t>(SysKrnl64LoadAddr);
	System->kernelStructureRegions[5].virt = reinterpret_cast<uintptr_t>(SysKrnl64LoadAddr) - regionStart + MapAddr;
	System->kernelStructureRegions[5].totalPages = SysKrnl64PageCount;
	System->kernelStructureRegions[5].guardPage = false;
	System->kernelStructureRegions[5].writeProtected = false;
	System->kernelStructureRegions[5].execProtected = false;

	// SMP Bringup bootstrap code page
	System->kernelStructureRegions[6].phys = reinterpret_cast<uintptr_t>(bringupPageLimit);
	System->kernelStructureRegions[6].virt = reinterpret_cast<uintptr_t>(bringupPageLimit);
	System->kernelStructureRegions[6].totalPages = 1;
	System->kernelStructureRegions[6].guardPage = false;
	System->kernelStructureRegions[6].writeProtected = false;
	System->kernelStructureRegions[6].execProtected = false;
	

	// Get Boot Time and convert it to our own format and retrieve TSC value

	EFI_TIME bootTime;
	EFI_TIME_CAPABILITIES timeCaps;
	lastStatus = gSystem->RuntimeServices->GetTime(&bootTime, &timeCaps);

	if(EFI_ERROR(lastStatus)) 
	{
		printf("[BOOTMGR] [SysTableBuilder] [ERROR]: Failed to get current system time\r\n");
		return nullptr;
	}
	System->bootTime.tscCounter = RDTSC();

	constexpr uint8_t DaysPerMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

	auto isLeapYear = [](uint32_t year) -> bool
	{
		return (year % 4 == 0) && ((year % 100) != 0 || (year % 400) == 0);
	};

	if(bootTime.Year < 2000)
	{
		System->bootTime.systemTime.SecondsSinceEpoch = 0;
		System->bootTime.systemTime.Nanoseconds = 0;
	}
	else
	{
		int64_t days = 0;

		for(uint16_t year = 2000; year < bootTime.Year; year++) days += isLeapYear(year) ? 366 : 365;

		for(uint8_t month = 1; month < bootTime.Month; month++)
		{
			days += DaysPerMonth[month - 1];
			if(month == 2 && isLeapYear(bootTime.Year)) days++;
		}

		days += bootTime.Day - 1;
		int64_t seconds = days * 86400 + static_cast<int64_t>(bootTime.Hour) * 3600 + static_cast<int64_t>(bootTime.Minute) * 60 + bootTime.Second;

		if(bootTime.TimeZone != EFI_UNSPECIFIED_TIMEZONE) seconds -= static_cast<int64_t>(bootTime.TimeZone) * 60;

		if(seconds < 0)
		{
			System->bootTime.systemTime.SecondsSinceEpoch = 0;
			System->bootTime.systemTime.Nanoseconds = 0;
		}
		else
		{
			System->bootTime.systemTime.SecondsSinceEpoch = static_cast<uint64_t>(seconds);
			System->bootTime.systemTime.Nanoseconds = bootTime.Nanosecond;
		}
	}
	
	lastStatus = EFI_SUCCESS;
	
	return System;
}
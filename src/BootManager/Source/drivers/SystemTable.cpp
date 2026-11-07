// SPDX-License-Identifier: GPL-3.0-or-later

#include <drivers/SystemTable.hpp>

#include <main/io.hpp>
#include <stdio.hpp>
#include <string.hpp>

using namespace BootMgr;

SystemTable* SysTable::BuildSystemTable(UINT64 SysKrnl64PageCount)
{
	// Get UEFI Memory map
	efiMemmap = nullptr;
	UINT64 memmapSize = 0, mapKey;
	UINT64 prevAllocSize = 0;
	UINT32 descVersion;
	
	lastStatus = gSystem->BootServices->GetMemoryMap(&memmapSize, efiMemmap, &mapKey, &entrySize, &descVersion);
	if(lastStatus != EFI_BUFFER_TOO_SMALL) return nullptr;

	memmapSize += 2 * entrySize;
	EFI_PHYSICAL_ADDRESS efiMemmapAddr = 0;
	lastStatus = gSystem->BootServices->AllocatePages(AllocateAnyPages, EfiLoaderData, (memmapSize + PAGE_SIZE - 1) / PAGE_SIZE, &efiMemmapAddr);
	prevAllocSize = memmapSize;
	if(EFI_ERROR(lastStatus)) return nullptr;
	efiMemmap = reinterpret_cast<EFI_MEMORY_DESCRIPTOR*>(efiMemmapAddr);

	while(TRUE) {
		lastStatus = gSystem->BootServices->GetMemoryMap(&memmapSize, efiMemmap, &mapKey, &entrySize, &descVersion);
		if(lastStatus == EFI_SUCCESS) {
			allocSize = prevAllocSize;
			break;
		}

		if(lastStatus == EFI_BUFFER_TOO_SMALL) {
			gSystem->BootServices->FreePages((EFI_PHYSICAL_ADDRESS)efiMemmap, prevAllocSize / PAGE_SIZE);
			memmapSize += 2 * entrySize;
			prevAllocSize = memmapSize;
			lastStatus = gSystem->BootServices->AllocatePages(AllocateAnyPages, EfiLoaderData, (prevAllocSize + PAGE_SIZE - 1) / PAGE_SIZE, (EFI_PHYSICAL_ADDRESS*)efiMemmap);
			if(EFI_ERROR(lastStatus)) return nullptr;
		}
	}

	efiMemmapEntryCount = memmapSize / entrySize;

	// Calculate total physical memory installed
	UINT64 usableMemoryPages = 0;
	for(UINT64 i = 0; i < efiMemmapEntryCount; i++)
	{
		EFI_MEMORY_DESCRIPTOR* desc = reinterpret_cast<EFI_MEMORY_DESCRIPTOR*>((UINT8*)efiMemmap + i * entrySize);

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
	UINT64 BytesNeededForPhysAlloc = (usableMemoryPages + 7) / 8; // 1 bit / page
	UINT64 PagesNeededForPhysAlloc = (BytesNeededForPhysAlloc + PAGE_SIZE - 1) / PAGE_SIZE;

	UINT64 SystemTableBytes = sizeof(SystemTable) + sizeof(KernelStructureRegion) * KRNL_STRUCT_TABLE_ENTRIES;
	CONST UINT64 SysTablePages = PAGE_ALIGN_UP(SystemTableBytes) / PAGE_SIZE;
	CONST UINT64 bufSize = efiMemmapEntryCount * sizeof(MemoryRegion);
	CONST UINT64 bufPages = (bufSize + PAGE_SIZE - 1) / PAGE_SIZE;

	// Count the total pages needed for the 2 PT blocks
	CONST UINT64 pageTableReservePages = (2 * sizeof(PageTableBlock) + PAGE_SIZE - 1) / PAGE_SIZE;

	// Total buffer size:
	// Pages needed for 2 PT blocks + Guard page
	// Pages needed for the physical bitmap allocator + Guard page
	// 32KiB kernel bootstrap stack + Guard page
	// Pages needed to store system table + guard page
	// Pages needed to store custom memory map + guard page
	// Pages needed for the SysKrnl64
	CONST UINT64 totalBufferSize = pageTableReservePages + 1 + PagesNeededForPhysAlloc + 1 + 8 + 1 + SysTablePages + 1 + bufPages + 1 + SysKrnl64PageCount;

	// Allocate another buffer with space enough for all of our regions for our own memory table

	UINT64 regionOffset = 0;

	for(UINT64 i = 0; i < efiMemmapEntryCount; i++)
	{
		EFI_MEMORY_DESCRIPTOR* desc = reinterpret_cast<EFI_MEMORY_DESCRIPTOR*>((UINT8*)efiMemmap + i * entrySize);

		if(desc->Type == EfiConventionalMemory && desc->NumberOfPages >= totalBufferSize) {
			regionStart = desc->PhysicalStart;
			lastStatus = gSystem->BootServices->AllocatePages(AllocateAddress, EfiLoaderData, totalBufferSize, &regionStart);
			if(EFI_ERROR(lastStatus)) return nullptr;
			break;
		}
	}

	memset((VOID*)regionStart, 0, totalBufferSize * PAGE_SIZE);

	STATIC EFI_PHYSICAL_ADDRESS GuardPages[5];

	UINT64* PageTablesAddr = reinterpret_cast<UINT64*>(regionStart);
	regionOffset += pageTableReservePages;
	GuardPages[0] = regionOffset++;
	EFI_PHYSICAL_ADDRESS PhysAllocAddr = regionStart + regionOffset * PAGE_SIZE;
	regionOffset += PagesNeededForPhysAlloc;
	GuardPages[1] = regionOffset++;
	EFI_PHYSICAL_ADDRESS StackAddr = regionStart + regionOffset * PAGE_SIZE;
	regionOffset += 8;
	GuardPages[2] = regionOffset++;
	SystemTable* System = reinterpret_cast<SystemTable*>(regionStart + regionOffset * PAGE_SIZE);
	regionOffset += SysTablePages;
	GuardPages[3] = regionOffset++;
	MemoryRegion* regions = reinterpret_cast<MemoryRegion*>(regionStart + regionOffset * PAGE_SIZE);
	regionOffset += bufPages;
	GuardPages[4] = regionOffset++;
	EFI_PHYSICAL_ADDRESS SysKrnl64LoadAddr = regionStart + regionOffset * PAGE_SIZE;
	regionOffset += SysKrnl64PageCount;

	// Requery the UEFI Memory map to reflect the latest AllocatePages modification

	if(EFI_ERROR((lastStatus = gSystem->BootServices->FreePages(reinterpret_cast<EFI_PHYSICAL_ADDRESS>(efiMemmap), (prevAllocSize + PAGE_SIZE - 1) / PAGE_SIZE)))) {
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
	lastStatus = gSystem->BootServices->AllocatePages(AllocateAnyPages, EfiLoaderData, (memmapSize + PAGE_SIZE - 1) / PAGE_SIZE, &efiMemmapAddr);
	prevAllocSize = memmapSize;
	if(EFI_ERROR(lastStatus)) return nullptr;
	efiMemmap = reinterpret_cast<EFI_MEMORY_DESCRIPTOR*>(efiMemmapAddr);

	while(TRUE) {
		lastStatus = gSystem->BootServices->GetMemoryMap(&memmapSize, efiMemmap, &mapKey, &entrySize, &descVersion);
		if(lastStatus == EFI_SUCCESS) {
			allocSize = prevAllocSize;
			break;
		}

		if(lastStatus == EFI_BUFFER_TOO_SMALL) {
			gSystem->BootServices->FreePages((EFI_PHYSICAL_ADDRESS)efiMemmap, prevAllocSize / PAGE_SIZE);
			memmapSize += 2 * entrySize;
			prevAllocSize = memmapSize;
			lastStatus = gSystem->BootServices->AllocatePages(AllocateAnyPages, EfiLoaderData, (prevAllocSize + PAGE_SIZE - 1) / PAGE_SIZE, (EFI_PHYSICAL_ADDRESS*)efiMemmap);
			if(EFI_ERROR(lastStatus)) return nullptr;
		}
	}

	efiMemmapEntryCount = memmapSize / entrySize;
	
	// Now that we have the buffer, we fill it out.

	MemoryRegion* lastRegion = nullptr;
	UINT64 regionCount = 0;
	for(UINT64 i = 0; i < efiMemmapEntryCount; i++)
	{
		EFI_MEMORY_DESCRIPTOR* desc = reinterpret_cast<EFI_MEMORY_DESCRIPTOR*>((UINT8*)efiMemmap + i * entrySize);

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
		BOOLEAN remapped = FALSE;
		EFI_PHYSICAL_ADDRESS descStart = desc->PhysicalStart;
		EFI_PHYSICAL_ADDRESS descEnd = descStart + desc->NumberOfPages * PAGE_SIZE;
		EFI_PHYSICAL_ADDRESS allocEnd = regionStart + totalBufferSize * PAGE_SIZE;
		if(!remapped && desc->Type == EfiLoaderData && descStart < allocEnd && regionStart < descEnd) {
			if(regionStart <= descStart && allocEnd >= descEnd) {
				convType = MEMTYPE_SOFTWARE_RESERVED;
				remapped = TRUE;
			}
			else if(regionStart <= descStart) {
				descStart = allocEnd;
				MemoryRegion* newRegion = &regions[regionCount++];
				newRegion->phys = regionStart;
				newRegion->length = totalBufferSize * PAGE_SIZE;
				newRegion->type = MEMTYPE_SOFTWARE_RESERVED;
				newRegion = &regions[regionCount++];
				newRegion->phys = descStart;
				newRegion->length = descEnd - descStart;
				newRegion->type = convType;

				remapped = TRUE;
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
				newRegion->length = totalBufferSize * PAGE_SIZE;
				newRegion->type = MEMTYPE_SOFTWARE_RESERVED;

				remapped = TRUE;
				lastRegion = nullptr;
				continue;
			} else {
				MemoryRegion* newRegion = &regions[regionCount++];

				newRegion->phys = descStart;
				newRegion->length = regionStart - descStart;
				newRegion->type = convType;

				newRegion = &regions[regionCount++];

				newRegion->phys = regionStart;
				newRegion->length = totalBufferSize * PAGE_SIZE;
				newRegion->type = MEMTYPE_SOFTWARE_RESERVED;

				newRegion = &regions[regionCount++];
				newRegion->phys = allocEnd;
				newRegion->length = descEnd - allocEnd;
				newRegion->type = convType;

				remapped = TRUE;
				lastRegion = newRegion;
				continue;
			}
		}

		// Check if the region overlaps the SMP Thread bring up code page
		BOOLEAN remapped2 = FALSE;
		if(!remapped2 && desc->Type == EfiLoaderData && bringupPageLimit >= descStart && bringupPageLimit < descEnd)
		{
			if(bringupPageLimit == descStart && bringupPageLimit + PAGE_SIZE == descEnd)
			{
				remapped2 = TRUE;
				convType = MEMTYPE_SOFTWARE_RESERVED;
			}
			else if(bringupPageLimit > descStart && bringupPageLimit + PAGE_SIZE == descEnd)
			{
				MemoryRegion* regionBefore = &regions[regionCount++];
				regionBefore->phys = descStart;
				regionBefore->length = (desc->NumberOfPages - 1) * PAGE_SIZE;
				regionBefore->type = MEMTYPE_USABLE;
				
				MemoryRegion* bringupRegion = &regions[regionCount++];
				bringupRegion->phys = bringupPageLimit;
				bringupRegion->length = PAGE_SIZE;
				bringupRegion->type = MEMTYPE_SOFTWARE_RESERVED;

				remapped2 = TRUE;
				lastRegion = bringupRegion;

				continue;
			}
			else if(bringupPageLimit == descStart && bringupPageLimit + PAGE_SIZE <= descEnd)
			{				
				MemoryRegion* bringupRegion = &regions[regionCount++];
				bringupRegion->phys = bringupPageLimit;
				bringupRegion->length = PAGE_SIZE;
				bringupRegion->type = MEMTYPE_SOFTWARE_RESERVED;

				MemoryRegion* regionAfter = &regions[regionCount++];
				regionAfter->phys = bringupPageLimit + PAGE_SIZE;
				regionAfter->length = (desc->NumberOfPages - 1) * PAGE_SIZE;
				regionAfter->type = MEMTYPE_USABLE;

				remapped2 = TRUE;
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
				bringupRegion->length = PAGE_SIZE;
				bringupRegion->type = MEMTYPE_SOFTWARE_RESERVED;

				MemoryRegion* regionAfter = &regions[regionCount++];
				regionAfter->phys = bringupPageLimit + PAGE_SIZE;
				regionAfter->length = descEnd - (bringupPageLimit + PAGE_SIZE);
				regionAfter->type = MEMTYPE_USABLE;

				remapped2 = TRUE;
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
	lastStatus = gSystem->BootServices->LocateProtocol(&gEfiGraphicsOutputProtocolGuid, nullptr, (VOID**)&gop);
	if(EFI_ERROR(lastStatus)) return nullptr;
	if(!gop) {
		lastStatus = EFI_DEVICE_ERROR;
		return nullptr;
	}

	// Fill out the system table

	System->memTable.regions = reinterpret_cast<MemoryRegion*>(reinterpret_cast<EFI_PHYSICAL_ADDRESS>(regions) - regionStart + MapAddr);
	System->memTable.regionCount = regionCount;
	System->fb.fbBase = reinterpret_cast<EFI_PHYSICAL_ADDRESS>(gop) - regionStart + MapAddr;
	
	// Select the highest preferred supported resolution

	VideoResolution preferredResolutions[] = {
		{1920, 1080, PIXEL_FORMAT_R8G8B8A8, 0, 0},
		{1920, 1080, PIXEL_FORMAT_B8G8R8A8, 0, 0},
		{1600, 900, PIXEL_FORMAT_R8G8B8A8, 0, 0},
		{1600, 900, PIXEL_FORMAT_B8G8R8A8, 0, 0},
		{1280, 720, PIXEL_FORMAT_R8G8B8A8, 0, 0},
		{1280, 720, PIXEL_FORMAT_B8G8R8A8, 0, 0},
	};
	UINT64 pResCount = sizeof(preferredResolutions) / sizeof(preferredResolutions[0]);
	
	EFI_GRAPHICS_OUTPUT_PROTOCOL* Gop = reinterpret_cast<EFI_GRAPHICS_OUTPUT_PROTOCOL*>(gop);

	for(UINT64 i = 0; i < Gop->Mode->MaxMode; i++)
	{
		EFI_GRAPHICS_OUTPUT_MODE_INFORMATION* info;
		UINT64 infoSize;

		lastStatus = Gop->QueryMode(Gop, i, &infoSize, &info);
		if(EFI_ERROR(lastStatus)) continue;

		for(UINT64 j = 0; j < pResCount; j++)
		{
			CONST VideoResolution pRes = preferredResolutions[j];
			if(pRes.resWidth == info->HorizontalResolution && pRes.resHeight == info->VerticalResolution && info->PixelFormat == PixelBlueGreenRedReserved8BitPerColor) {
				System->fb.currentResolution = pRes;
				System->fb.currentResolution.gopIndex = i;
				System->fb.currentResolution.resPitch = info->PixelsPerScanLine * 4; // Convert to pixels/scanline to bytes/scanline(32bpp)
			}
		}
	}
	
	// Query the ACPI RSDP

	EFI_CONFIGURATION_TABLE* cfgTable = gSystem->ConfigurationTable;
	
	for(UINT64 i = 0; i < gSystem->NumberOfTableEntries; i++)
	{
		EFI_GUID guid = cfgTable[i].VendorGuid;
		if(CompareGUID(guid, gEfiAcpi20TableGuid)) {
			System->ACPI_RSDP = (EFI_PHYSICAL_ADDRESS)cfgTable[i].VendorTable;
			break;
		}
	}

	// Query the SMBIOS 3.x, if not found -> SMBIOS 2.x

	for(UINT64 i = 0; i < gSystem->NumberOfTableEntries; i++)
	{
		EFI_GUID guid = cfgTable[i].VendorGuid;
		if(CompareGUID(guid, gEfiSmbios3TableGuid)) {
			System->smbiosDesc.SMBiosPtr = (uintptr_t)cfgTable[i].VendorTable;
			System->smbiosDesc.SMBiosMajorVersion = 3;
			SMBIOS_TABLE_3_0_ENTRY_POINT* ep = (SMBIOS_TABLE_3_0_ENTRY_POINT*)cfgTable[i].VendorTable;
			System->smbiosDesc.SMBiosMinorVersion = ep->MinorVersion;
			break;
		}
	}

	for(UINT64 i = 0; i < gSystem->NumberOfTableEntries; i++)
	{
		EFI_GUID guid = cfgTable[i].VendorGuid;
		if(CompareGUID(guid, gEfiSmbiosTableGuid)) {
			System->smbiosDesc.SMBiosPtr = (EFI_PHYSICAL_ADDRESS)cfgTable[i].VendorTable;
			System->smbiosDesc.SMBiosMajorVersion = 2;
			SMBIOS_TABLE_ENTRY_POINT* ep = (SMBIOS_TABLE_ENTRY_POINT*)cfgTable[i].VendorTable;
			System->smbiosDesc.SMBiosMinorVersion = ep->MinorVersion;
			break;
		}
	}

	UINT64* PageTables = reinterpret_cast<UINT64*>(PageTablesAddr);

	// Setup page tables to map out the entire Software Reserved(kernel) region
	// Also setup the Physical Address tables to be able to translate physical to virtual, needed for page table traversal

	// Variables

	CONST UINT64 virtualMemoryPagesNeeded = totalBufferSize + 1; // Total pages + SMP Bringup page

	CONST UINT64 ptTablesNeeded = (virtualMemoryPagesNeeded + PAGE_TABLE_ENTRIES_IN_TABLE - 1) / PAGE_TABLE_ENTRIES_IN_TABLE;
	CONST UINT64 pdTablesNeeded = (ptTablesNeeded + PAGE_TABLE_ENTRIES_IN_TABLE - 1) / PAGE_TABLE_ENTRIES_IN_TABLE;
	CONST UINT64 pdptTablesNeeded = (pdTablesNeeded + PAGE_TABLE_ENTRIES_IN_TABLE - 1) / PAGE_TABLE_ENTRIES_IN_TABLE;
	CONST UINT64 pageTablesNeeded = ptTablesNeeded + pdTablesNeeded + pdptTablesNeeded + 1;

	if(pageTablesNeeded > PAGE_TABLES_IN_BLOCK)
	{
		printf("[BOOTMGR] [SysTableBuilder] [ERROR]: Not enough size to fit all of the new page tables inside the page block, required: %llu tables, available: %llu tables\r\n", pageTablesNeeded, PAGE_TABLES_IN_BLOCK);
		return nullptr;
	}

	// Setup the root PT table

	PageTableBlock* rootPTBlock = reinterpret_cast<PageTableBlock*>(PageTables);
	System->rootPTBlock = reinterpret_cast<PageTableBlock*>(reinterpret_cast<EFI_PHYSICAL_ADDRESS>(rootPTBlock) - regionStart + MapAddr);

	rootPTBlock = reinterpret_cast<PageTableBlock*>(PageTables);
	rootPTBlock->metadata.nextBlock = System->rootPTBlock + 1;
	rootPTBlock->metadata.previousBlock = nullptr;
	rootPTBlock->metadata.blockIndex = 0;

	rootPTBlock->metadata.PT_nextFreeSearchHint = 1;
	rootPTBlock->metadata.PT_totalUsedTables = 1;

	rootPTBlock->metadata.PA_nextFreeSearchHint = 1;
	rootPTBlock->metadata.PA_totalUsedTables = 1;

	rootPTBlock->metadata.usedPTTables[0] = TRUE;
	rootPTBlock->metadata.usedPATables[0] = TRUE;

	// Setup the secondary PT table for extra allocation space for the kernel

	PageTableBlock* secondaryBlock = rootPTBlock + 1;
	secondaryBlock->metadata.nextBlock = nullptr;
	secondaryBlock->metadata.previousBlock = System->rootPTBlock;
	secondaryBlock->metadata.blockIndex = 1;

	secondaryBlock->metadata.PT_nextFreeSearchHint = 0;
	secondaryBlock->metadata.PT_totalUsedTables = 0;

	secondaryBlock->metadata.PA_nextFreeSearchHint = 0;
	secondaryBlock->metadata.PA_totalUsedTables = 0;

	
	auto InsertPATable = [&](UINT64 flags) -> UINT64
	{
		// Search for a free table entry inside the root PT Block

		for(UINT64 i = rootPTBlock->metadata.PA_nextFreeSearchHint; i < PAGE_TABLES_IN_BLOCK - 1; i++)
		{
			if(!rootPTBlock->metadata.usedPATables[i])
			{
				EFI_PHYSICAL_ADDRESS tableAddr = reinterpret_cast<EFI_PHYSICAL_ADDRESS>(&rootPTBlock->paTables[i]) - regionStart + MapAddr;
				rootPTBlock->metadata.usedPATables[i] = TRUE;
				rootPTBlock->metadata.PA_totalUsedTables++;
				return MAKE_PA_ENTRY(tableAddr, flags);
			}
		}

		return 0;
	};

	auto InsertPageTable = [&](UINT64 flags) -> UINT64
	{
		// Search for a free table entry inside the root PT Block

		for(UINT64 i = rootPTBlock->metadata.PT_nextFreeSearchHint; i < PAGE_TABLES_IN_BLOCK - 1; i++)
		{
			if(!rootPTBlock->metadata.usedPTTables[i])
			{
				EFI_PHYSICAL_ADDRESS tableAddr = reinterpret_cast<EFI_PHYSICAL_ADDRESS>(&rootPTBlock->tables[i]);
				rootPTBlock->metadata.usedPTTables[i] = TRUE;
				rootPTBlock->metadata.PT_totalUsedTables++;
				return MAKE_PTE(tableAddr, flags);
			}
		}

		return 0;
	};

	PageTable* PML4 = &rootPTBlock->tables[0];
	PhysAddrTable* PML4_Phys = &rootPTBlock->paTables[0];

	auto AddPhysAddrTranslation = [&](EFI_PHYSICAL_ADDRESS phys, EFI_PHYSICAL_ADDRESS virt) {
		CONST UINT16 pml4_idx = (phys >> 39) & 0x1FF;
		CONST UINT16 pdpt_idx = (phys >> 30) & 0x1FF;
		CONST UINT16 pd_idx = (phys >> 21) & 0x1FF;
		CONST UINT16 pt_idx = (phys >> 12) & 0x1FF;

		UINT64* pdpt_entry = &PML4_Phys->entries[pml4_idx];
		if(!(*pdpt_entry & PA_FLAG_PRESENT)) *pdpt_entry = InsertPATable(PA_FLAG_PRESENT);
		UINT64* pdpt = reinterpret_cast<UINT64*>((*pdpt_entry & PA_VIRT_MASK) - MapAddr + regionStart);

		UINT64* pd_entry = &pdpt[pdpt_idx];
		if(!(*pd_entry & PA_FLAG_PRESENT)) *pd_entry = InsertPATable(PA_FLAG_PRESENT);
		UINT64* pd = reinterpret_cast<UINT64*>((*pd_entry & PA_VIRT_MASK) - MapAddr + regionStart);

		UINT64* pt_entry = &pd[pd_idx];
		if(!(*pt_entry & PA_FLAG_PRESENT)) *pt_entry = InsertPATable(PA_FLAG_PRESENT);
		UINT64* pt = reinterpret_cast<UINT64*>((*pt_entry & PA_VIRT_MASK) - MapAddr + regionStart);

		pt[pt_idx] = MAKE_PA_ENTRY(virt, PA_FLAG_PRESENT);
	};

	auto MapPage = [&](EFI_PHYSICAL_ADDRESS phys, EFI_PHYSICAL_ADDRESS virt) {
		CONST UINT16 pml4_idx = (virt >> 39) & 0x1FF;
		CONST UINT16 pdpt_idx = (virt >> 30) & 0x1FF;
		CONST UINT16 pd_idx = (virt >> 21) & 0x1FF;
		CONST UINT16 pt_idx = (virt >> 12) & 0x1FF;
		volatile UINT64* pdpt_entry = &PML4->entries[pml4_idx];
		if(!(*pdpt_entry & PTE_PRESENT))
		{
			*pdpt_entry = InsertPageTable(PTE_PRESENT | PTE_RW);
			EFI_PHYSICAL_ADDRESS tablePhysAddr = *pdpt_entry & PTE_PHYS_MASK;
			AddPhysAddrTranslation(tablePhysAddr, tablePhysAddr - regionStart + MapAddr);
		}
		volatile UINT64* pdpt = reinterpret_cast<volatile UINT64*>(*pdpt_entry & PTE_PHYS_MASK);

		volatile UINT64* pd_entry = &pdpt[pdpt_idx];
		if(!(*pd_entry & PTE_PRESENT))
		{
			*pd_entry = InsertPageTable(PTE_PRESENT | PTE_RW);
			EFI_PHYSICAL_ADDRESS tablePhysAddr = *pd_entry & PTE_PHYS_MASK;
			AddPhysAddrTranslation(tablePhysAddr, tablePhysAddr - regionStart + MapAddr);
		}
		volatile UINT64* pd = reinterpret_cast<volatile UINT64*>(*pd_entry & PTE_PHYS_MASK);

		volatile UINT64* pt_entry = &pd[pd_idx];
		if(!(*pt_entry & PTE_PRESENT))
		{
			*pt_entry = InsertPageTable(PTE_PRESENT | PTE_RW);
			EFI_PHYSICAL_ADDRESS tablePhysAddr = *pt_entry & PTE_PHYS_MASK;
			AddPhysAddrTranslation(tablePhysAddr, tablePhysAddr - regionStart + MapAddr);
		}
		volatile UINT64* pt = reinterpret_cast<volatile UINT64*>(*pt_entry & PTE_PHYS_MASK);

		pt[pt_idx] = MAKE_PTE(phys, PTE_PRESENT | PTE_RW);
		AddPhysAddrTranslation(phys, virt);
	};

	// Map entire kernel memory region starting from 0xFFFF800000000000
	
	for(UINT64 i = 0; i < totalBufferSize; i++) {
		for(UINT64 j = 0; j < sizeof(GuardPages) / sizeof(GuardPages[0]); j++) if((MapAddr + i * PAGE_SIZE) - MapAddr == GuardPages[j] * PAGE_SIZE) continue;
		MapPage(regionStart + i * PAGE_SIZE, MapAddr + i * PAGE_SIZE);
	}

	// Map an extra page for the CR3 switch

	MapPage(StackAddr, StackAddr);

	// Identity map the SMP Bringup bootstrap code page

	MapPage(bringupPageLimit, bringupPageLimit);

	PageTablesPhys = reinterpret_cast<EFI_PHYSICAL_ADDRESS>(&System->rootPTBlock->tables[0]) - MapAddr + regionStart;

	// Store memory layouts

	System->krnlStructures.physAllocBitmapAddr = PhysAllocAddr - regionStart + MapAddr;
	System->krnlStructures.physAllocBitmapPages = PagesNeededForPhysAlloc;
	System->krnlStructures.stackAddr = StackAddr - regionStart + MapAddr;
	System->krnlStructures.stackPageCount = 8;
	System->krnlStructures.SysKrnl64PhysAddr = SysKrnl64LoadAddr;
	System->krnlStructures.SysKrnl64LoadSize = SysKrnl64PageCount * PAGE_SIZE;
	System->krnlStructures.krnlStructRegionSize = regionOffset * PAGE_SIZE;
	System->krnlStructures.krnlStructRegionStartPhys = regionStart;
	System->krnlStructures.SMPThreadBringupPageAddr = bringupPageLimit;
	System->krnlStructures.usableRAMPages = usableMemoryPages;

	// Store kernel structure memory regions

	System->krnlStructureRegionDescCount = KRNL_STRUCT_TABLE_ENTRIES;

	// Page Tables
	System->krnlStructureRegionDescs[0].phys = reinterpret_cast<EFI_PHYSICAL_ADDRESS>(PageTables);
	System->krnlStructureRegionDescs[0].virt = reinterpret_cast<EFI_PHYSICAL_ADDRESS>(System->rootPTBlock);
	System->krnlStructureRegionDescs[0].totalPages = pageTableReservePages;
	System->krnlStructureRegionDescs[0].guardPage = TRUE;
	System->krnlStructureRegionDescs[0].writeProtected = FALSE;
	System->krnlStructureRegionDescs[0].execProtected = TRUE;

	// Physical Allocator Bitmap
	System->krnlStructureRegionDescs[1].phys = PhysAllocAddr;
	System->krnlStructureRegionDescs[1].virt = System->krnlStructures.physAllocBitmapAddr;
	System->krnlStructureRegionDescs[1].totalPages = System->krnlStructures.physAllocBitmapPages;
	System->krnlStructureRegionDescs[1].guardPage = TRUE;
	System->krnlStructureRegionDescs[1].writeProtected = FALSE;
	System->krnlStructureRegionDescs[1].execProtected = TRUE;

	// 32KiB Bootstrap stack
	System->krnlStructureRegionDescs[2].phys = StackAddr;
	System->krnlStructureRegionDescs[2].virt = System->krnlStructures.stackAddr;
	System->krnlStructureRegionDescs[2].totalPages = System->krnlStructures.stackPageCount;
	System->krnlStructureRegionDescs[2].guardPage = TRUE;
	System->krnlStructureRegionDescs[2].writeProtected = FALSE;
	System->krnlStructureRegionDescs[2].execProtected = FALSE;

	// System table
	System->krnlStructureRegionDescs[3].phys = reinterpret_cast<EFI_PHYSICAL_ADDRESS>(System);
	System->krnlStructureRegionDescs[3].virt = reinterpret_cast<EFI_PHYSICAL_ADDRESS>(System) - regionStart + MapAddr;
	System->krnlStructureRegionDescs[3].totalPages = SysTablePages;
	System->krnlStructureRegionDescs[3].guardPage = TRUE;
	System->krnlStructureRegionDescs[3].writeProtected = TRUE;
	System->krnlStructureRegionDescs[3].execProtected = TRUE;

	// Custom memory map
	System->krnlStructureRegionDescs[4].phys = reinterpret_cast<EFI_PHYSICAL_ADDRESS>(regions);
	System->krnlStructureRegionDescs[4].virt = reinterpret_cast<EFI_PHYSICAL_ADDRESS>(System->memTable.regions);
	System->krnlStructureRegionDescs[4].totalPages = bufPages;
	System->krnlStructureRegionDescs[4].guardPage = TRUE;
	System->krnlStructureRegionDescs[4].writeProtected = TRUE;
	System->krnlStructureRegionDescs[4].execProtected = TRUE;

	// SysKrnl64 PT_LOAD segments
	System->krnlStructureRegionDescs[5].phys = reinterpret_cast<EFI_PHYSICAL_ADDRESS>(SysKrnl64LoadAddr);
	System->krnlStructureRegionDescs[5].virt = reinterpret_cast<EFI_PHYSICAL_ADDRESS>(SysKrnl64LoadAddr) - regionStart + MapAddr;
	System->krnlStructureRegionDescs[5].totalPages = SysKrnl64PageCount;
	System->krnlStructureRegionDescs[5].guardPage = FALSE;
	System->krnlStructureRegionDescs[5].writeProtected = FALSE;
	System->krnlStructureRegionDescs[5].execProtected = FALSE;

	// SMP Bringup bootstrap code page
	System->krnlStructureRegionDescs[6].phys = reinterpret_cast<EFI_PHYSICAL_ADDRESS>(bringupPageLimit);
	System->krnlStructureRegionDescs[6].virt = reinterpret_cast<EFI_PHYSICAL_ADDRESS>(bringupPageLimit);
	System->krnlStructureRegionDescs[6].totalPages = 1;
	System->krnlStructureRegionDescs[6].guardPage = FALSE;
	System->krnlStructureRegionDescs[6].writeProtected = FALSE;
	System->krnlStructureRegionDescs[6].execProtected = FALSE;
	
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

	constexpr UINT8 DaysPerMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

	auto isLeapYear = [](UINT32 year) -> BOOLEAN
	{
		return (year % 4 == 0) && ((year % 100) != 0 || (year % 400) == 0);
	};

	if(bootTime.Year < 2000)
	{
		System->bootTime.systemTime.secondsSinceEpoch = 0;
		System->bootTime.systemTime.nanoseconds = 0;
	}
	else
	{
		int64_t days = 0;

		for(UINT16 year = 2000; year < bootTime.Year; year++) days += isLeapYear(year) ? 366 : 365;

		for(UINT8 month = 1; month < bootTime.Month; month++)
		{
			days += DaysPerMonth[month - 1];
			if(month == 2 && isLeapYear(bootTime.Year)) days++;
		}

		days += bootTime.Day - 1;
		int64_t seconds = days * 86400 + static_cast<int64_t>(bootTime.Hour) * 3600 + static_cast<int64_t>(bootTime.Minute) * 60 + bootTime.Second;

		if(bootTime.TimeZone != EFI_UNSPECIFIED_TIMEZONE) seconds -= static_cast<int64_t>(bootTime.TimeZone) * 60;

		if(seconds < 0)
		{
			System->bootTime.systemTime.secondsSinceEpoch = 0;
			System->bootTime.systemTime.nanoseconds = 0;
		}
		else
		{
			System->bootTime.systemTime.secondsSinceEpoch = static_cast<UINT64>(seconds);
			System->bootTime.systemTime.nanoseconds = bootTime.Nanosecond;
		}
	}
	
	lastStatus = EFI_SUCCESS;
	
	return System;
}
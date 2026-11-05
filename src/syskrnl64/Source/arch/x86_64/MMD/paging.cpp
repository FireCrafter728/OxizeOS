// SPDX-License-Identifier: GPL-3.0-or-later

#include <stdio.hpp>

#include <arch/x86_64/Utility/io.hpp>
#include <arch/x86_64/MMD/paging.hpp>
#include <arch/x86_64/MMD/virt.hpp>

#include <arch/x86_64/MP/lpdata.hpp>

using namespace krnl;

KRNL_STATUS Paging::Initialize(SystemTable* System)
{
	if(!System)
	{
		printf("[SYSKRNL64] [PAGING] [ERROR]: Invalid Initialize() Input parameter\r\n");
		return KRNL_INVALID_PARAMETER;
	}

	this->System = System;

	return KRNL_SUCCESS;
}

KRNL_STATUS Paging::SetMemoryAllocators(PhysAlloc* physAlloc, VirtAlloc* virtAlloc)
{
	if(!physAlloc || !virtAlloc)
	{
		printf("[SYSKRNL64] [PAGING] [ERROR]: Invalid SetMemoryAllocators() Input parameter(s)\r\n");
		return KRNL_INVALID_PARAMETER;
	}

	this->physAlloc = physAlloc;
	this->virtAlloc = virtAlloc;

	invalidatePageBuffer = reinterpret_cast<uint64_t*>(kmalloc((MAX_INVALIDATE_ADDR_ENTRIES_PER_BLOCK + 1) * sizeof(uint64_t)));
	if(!invalidatePageBuffer)
	{
		printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to allocate an invalidate page buffer for page invalidation\r\n");
		return KRNL_MEMORY_ALLOC_FAILED;
	}

	return KRNL_SUCCESS;
}

KRNL_STATUS Paging::SetLCPU_LPData(LCPU* lcpu, LPData* lpData)
{
	if(!lcpu || !lpData)
	{
		printf("[SYSKRNL64] [PAGING] [ERROR]: Invalid SetLCPU() Input parameter(s)\r\n");
		return KRNL_INVALID_PARAMETER;
	}

	this->lcpu = lcpu;
	this->lpData = lpData;

	return KRNL_SUCCESS;
}

KRNL_STATUS Paging::MapArea(uintptr_t physAddr, uintptr_t virtAddr, size_t pageCount, uint64_t flags, PT_PageSize pageSize)
{
	std::lock_guard<std::mutex> lock(pagingMutex);
	virtAddr = PAGE_ALIGN_DOWN(virtAddr);
	physAddr = PAGE_ALIGN_DOWN(physAddr);

	uintptr_t currVirtAddr = virtAddr;
	uintptr_t currPhysAddr = physAddr;

	KRNL_STATUS status;

	for(size_t i = 0; i < pageCount; i++)
	{
		const uint16_t pml4_idx = (currVirtAddr >> 39) & 0x1FF;
		const uint16_t pdpt_idx = (currVirtAddr >> 30) & 0x1FF;
		const uint16_t pd_idx = (currVirtAddr >> 21) & 0x1FF;
		const uint16_t pt_idx = (currVirtAddr >> 12) & 0x1FF;

		volatile PageTable* PML4 = &System->rootPTBlock->tables[0];

		// Get the PDPT Table, insert new one if not present
		volatile uint64_t* pdpt_entry = &PML4->entries[pml4_idx];
		if(!(*pdpt_entry & PTE_PRESENT))
		{
			auto insertRes = InsertPageTable(PTE_PRESENT | PTE_RW);
			if(!insertRes)
			{
				printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to allocate a PDPT table, status: 0x%lX\r\n", insertRes.error());
				return insertRes.error();
			}
			*pdpt_entry = insertRes.value();
		}
		volatile uint64_t* pdpt = reinterpret_cast<volatile uint64_t*>(GetVirtAddr(*pdpt_entry & PTE_PHYS_MASK));
		if(!pdpt)
		{
			printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to get the PDPT table virtual address\r\n");
			return KRNL_PAGING_NO_PA_ENTRY_FOUND;
		}

		volatile uint64_t* pd_entry = &pdpt[pdpt_idx];

		if(pageSize == PAGE_SIZE_1G)
		{
			// Map 1 GiB page directly
			*pd_entry = MAKE_PTE(currPhysAddr, flags | PTE_PS);

			status = AddPhysAddrTranslation(currPhysAddr, currVirtAddr, pageSize);
			if(KRNL_ERROR(status))
			{
				printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to add a physical address translation entry for the 1 GiB page at virtual address 0x%llX, physical address 0x%llX, with status 0x%lX\r\n", currVirtAddr, currPhysAddr, status);
				return status;
			}

			currVirtAddr += GIBIBYTE;
			currPhysAddr += GIBIBYTE;
			continue;
		}

		// Get the PD Table, insert new one if not present
		if(!(*pd_entry & PTE_PRESENT))
		{
			auto insertRes = InsertPageTable(PTE_PRESENT | PTE_RW);
			if(!insertRes)
			{
				printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to allocate a PD table, status: 0x%lX\r\n", insertRes.error());
				return insertRes.error();
			}
			*pd_entry = insertRes.value();
		}
		volatile uint64_t* pd = reinterpret_cast<volatile uint64_t*>(GetVirtAddr(*pd_entry & PTE_PHYS_MASK));
		if(!pd)
		{
			printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to get the PD table virtual address\r\n");
			return KRNL_PAGING_NO_PA_ENTRY_FOUND;
		}

		volatile uint64_t* pt_entry = &pd[pd_idx];

		if(pageSize == PAGE_SIZE_2M)
		{
			// Map 2 MiB page directly
			*pt_entry = MAKE_PTE(currPhysAddr, flags | PTE_PS);
			
			status = AddPhysAddrTranslation(currPhysAddr, currVirtAddr, pageSize);
			if(KRNL_ERROR(status))
			{
				printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to add a physical address translation entry for the 2 MiB page at virtual address 0x%llX, physical address 0x%llX, with status 0x%lX\r\n", currVirtAddr, currPhysAddr, status);
				return status;
			}

			currVirtAddr += 2 * MEBIBYTE;
			currPhysAddr += 2 * MEBIBYTE;
			continue;
		}

		// Get the PT Table, insert new one if not present
		if(!(*pt_entry & PTE_PRESENT))
		{
			auto insertRes = InsertPageTable(PTE_PRESENT | PTE_RW);
			if(!insertRes)
			{
				printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to allocate a PT table, status: 0x%lX\r\n", insertRes.error());
				return insertRes.error();
			}
			*pt_entry = insertRes.value();
		}
		volatile uint64_t* pt = reinterpret_cast<volatile uint64_t*>(GetVirtAddr(*pt_entry & PTE_PHYS_MASK));
		if(!pt)
		{
			printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to get the PT table virtual address\r\n");
			return KRNL_PAGING_NO_PA_ENTRY_FOUND;
		}

		pt[pt_idx] = MAKE_PTE(currPhysAddr, PTE_PRESENT | PTE_RW);
		status = AddPhysAddrTranslation(currPhysAddr, currVirtAddr, PAGE_SIZE_4K);
		if(KRNL_ERROR(status))
		{
			printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to add a physical address translation entry for the page at virtual address 0x%llX, physical address 0x%llX, with status 0x%lX\r\n", currVirtAddr, currPhysAddr, status);
			return status;
		}

		currVirtAddr += PAGE_SIZE;
		currPhysAddr += PAGE_SIZE;
	}

	InvalidateRegion(virtAddr, pageCount, pageSize);

	return KRNL_SUCCESS;
}

KRNL_STATUS Paging::UnmapArea(uintptr_t virtAddr, size_t pageCount, PT_PageSize pageSize)
{
	std::lock_guard<std::mutex> lock(pagingMutex);
	virtAddr = PAGE_ALIGN_DOWN(virtAddr);

	uintptr_t currVirtAddr = virtAddr;
	for(size_t i = 0; i < pageCount; i++)
	{
		const uint16_t pml4_idx = (currVirtAddr >> 39) & 0x1FF;
		const uint16_t pdpt_idx = (currVirtAddr >> 30) & 0x1FF;
		const uint16_t pd_idx = (currVirtAddr >> 21) & 0x1FF;
		const uint16_t pt_idx = (currVirtAddr >> 12) & 0x1FF;

		volatile PageTable* PML4 = &System->rootPTBlock->tables[0];

		// Get the PDPT Table
		volatile uint64_t* pdpt_entry = &PML4->entries[pml4_idx];
		
		if(!(*pdpt_entry & PTE_PRESENT))
		{
			printf("[SYSKRNL64] [PAGING] [ERROR]: Can't unmap a non-present PDPT table or it's sub-tables\r\n");
			return KRNL_PAGING_INVALID_VIRTUAL_ADDRESS;
		}
		volatile uint64_t* pdpt = reinterpret_cast<volatile uint64_t*>(GetVirtAddr(*pdpt_entry & PTE_PHYS_MASK));
		if(!pdpt)
		{
			printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to get the PDPT table virtual address\r\n");
			return KRNL_PAGING_NO_PA_ENTRY_FOUND;
		}

		volatile uint64_t* pd_entry = &pdpt[pdpt_idx];
		if(*pd_entry & PTE_PS)
		{
			if(pageSize != PAGE_SIZE_1G)
			{
				printf("[SYSKRNL64] [PAGING] [ERROR]: UnmapArea pageSize doesn't match the page size of the PD entry with the PTE_PS flag\r\n");
				return KRNL_PAGING_INVALID_PAGE_SIZE;
			}

			*pd_entry = 0;
			currVirtAddr += GIBIBYTE;
			continue;
		}
		volatile uint64_t* pd = reinterpret_cast<volatile uint64_t*>(GetVirtAddr(*pd_entry & PTE_PHYS_MASK));
		if(!pd)
		{
			printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to get the PD table virtual address\r\n");
			return KRNL_PAGING_NO_PA_ENTRY_FOUND;
		}

		volatile uint64_t* pt_entry = &pd[pd_idx];
		if(*pt_entry & PTE_PS)
		{
			if(pageSize != PAGE_SIZE_2M)
			{
				printf("[SYSKRNL64] [PAGING] [ERROR]: UnmapArea pageSize doesn't match the page size of the PT entry with the PTE_PS flag\r\n");
				return KRNL_PAGING_INVALID_PAGE_SIZE;
			}

			*pt_entry = 0;
			currVirtAddr += 2 * MEBIBYTE;
			continue;
		}
		volatile uint64_t* pt = reinterpret_cast<volatile uint64_t*>(GetVirtAddr(*pt_entry & PTE_PHYS_MASK));
		if(!pt)
		{
			printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to get the PT table virtual address\r\n");
			return KRNL_PAGING_NO_PA_ENTRY_FOUND;
		}

		pt[pt_idx] = 0;
		currVirtAddr += PAGE_SIZE;
	}

	InvalidateRegion(virtAddr, pageCount, pageSize);

	return KRNL_SUCCESS;
}

uintptr_t Paging::GetPhysAddr(uintptr_t virtAddr)
{
	const uint64_t pml4_idx = (virtAddr >> 39) & 0x1FF;
	const uint64_t pdpt_idx = (virtAddr >> 30) & 0x1FF;
	const uint64_t pd_idx = (virtAddr >> 21) & 0x1FF;
	const uint64_t pt_idx = (virtAddr >> 12) & 0x1FF;
	const uint64_t offset = virtAddr & 0xFFF;

	volatile PageTable* PML4 = &System->rootPTBlock->tables[0];

	volatile uint64_t* pdpt_entry = &PML4->entries[pml4_idx];	
	if(!(*pdpt_entry & PTE_PRESENT)) return 0;
	volatile uint64_t* pdpt = reinterpret_cast<volatile uint64_t*>(GetVirtAddr(*pdpt_entry & PTE_PHYS_MASK));
	if(!pdpt) return 0;

	volatile uint64_t* pd_entry = &pdpt[pdpt_idx];
	if(!(*pd_entry & PTE_PRESENT)) return 0;
	if(*pd_entry & PTE_PS)
	{
		uint64_t fullOffset = (pd_idx << 30) | (pt_idx << 21) | offset;
		return (*pd_entry & PTE_PHYS_MASK) | fullOffset;
	}
	volatile uint64_t* pd = reinterpret_cast<volatile uint64_t*>(GetVirtAddr(*pd_entry & PTE_PHYS_MASK));
	if(!pd) return 0;

	volatile uint64_t* pt_entry = &pd[pd_idx];
	if(!(*pt_entry & PTE_PRESENT)) return 0;
	if(*pt_entry & PTE_PS)
	{
		uint64_t fullOffset = (pt_idx << 21) | offset;
		return (*pt_entry & PTE_PHYS_MASK) | fullOffset;
	}
	volatile uint64_t* pt = reinterpret_cast<volatile uint64_t*>(GetVirtAddr(*pt_entry & PTE_PHYS_MASK));
	if(!pt) return 0;

	return (pt[pt_idx] & PTE_PHYS_MASK) | offset;
}

uintptr_t Paging::GetVirtAddr(uintptr_t physAddr)
{
	const uint64_t pml4_idx = (physAddr >> 39) & 0x1FF;
	const uint64_t pdpt_idx = (physAddr >> 30) & 0x1FF;
	const uint64_t pd_idx = (physAddr >> 21) & 0x1FF;
	const uint64_t pt_idx = (physAddr >> 12) & 0x1FF;
	const uint64_t offset = physAddr & 0xFFF;

	volatile PhysAddrTable* PML4_Phys = &System->rootPTBlock->paTables[0];

	volatile uint64_t* pdpt_entry = &PML4_Phys->entries[pml4_idx];
	if(!(*pdpt_entry & PA_FLAG_PRESENT)) return 0;
	volatile uint64_t* pdpt = reinterpret_cast<volatile uint64_t*>(*pdpt_entry & PA_VIRT_MASK);

	volatile uint64_t* pd_entry = &pdpt[pdpt_idx];
	if(!(*pd_entry & PA_FLAG_PRESENT)) return 0;
	if(*pd_entry & PA_FLAG_LARGE_PAGE)
	{
		uint64_t fullOffset = (pd_idx << 30) | (pt_idx << 21) | offset;
		return (*pd_entry & PA_VIRT_MASK) | fullOffset;
	}
	volatile uint64_t* pd = reinterpret_cast<volatile uint64_t*>(*pd_entry & PA_VIRT_MASK);

	volatile uint64_t* pt_entry = &pd[pd_idx];
	if(!(*pt_entry & PA_FLAG_PRESENT)) return 0;
	if(*pt_entry & PA_FLAG_LARGE_PAGE)
	{
		uint64_t fullOffset = (pt_idx << 21) | offset;
		return (*pt_entry & PA_VIRT_MASK) | fullOffset;
	}
	volatile uint64_t* pt = reinterpret_cast<volatile uint64_t*>(*pt_entry & PA_VIRT_MASK);

	return (pt[pt_idx] & PA_VIRT_MASK) | offset;
}

std::expected<PageTableBlock*, KRNL_STATUS> Paging::AllocatePTBlock()
{
	if(!physAlloc || !virtAlloc)
	{
		printf("[SYSKRNL64] [PAGING] [ERROR]: Cannot allocate Page Table Blocks without the virtual/physical memory allocator(s)\r\n");
		return std::unexpected<KRNL_STATUS>(KRNL_NOT_INITIALIZED);
	}

	// Allocate a virtual memory region for the new page table block, but do not make it back it by physical memory itself

	auto virtAllocRes = virtAlloc->AllocateBlocks(BLOCK_COUNT(sizeof(PageTableBlock)), VA_NODE_FLAG_USED | VA_NODE_FLAG_PHYSICALLY_NOT_BACKED, true);
	if(!virtAllocRes)
	{
		printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to allocate a virtual memory range for the page table block, status: 0x%lX\r\n", virtAllocRes.error());
		return std::unexpected<KRNL_STATUS>(virtAllocRes.error());
	}

	PageTableBlock* newBlock = reinterpret_cast<PageTableBlock*>(virtAllocRes.value()); // Virtual memory is assigned, but it's not backed by physical memory yet

	// Allocate a contiguous physical memory region for the page table block, cannot allocate a sparse one as that depends on the paging driver, which can call this function again, and create an infinite loop, and it might not support large pages

	auto physAllocRes = physAlloc->AllocContiguousBlocks(BLOCK_COUNT(sizeof(PageTableBlock)), true);
	if(!physAllocRes)
	{
		printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to allocate a physical memory range for the page table block, status: 0x%lX\r\n", physAllocRes.error());
		return std::unexpected<KRNL_STATUS>(physAllocRes.error());
	}

	uintptr_t physAddr = physAllocRes.value();

	// Now map the physical address to the virtual address using 2 MiB blocks
	// Do not use MapAddr, as that might try to allocate more page tables, when there might not be enough space for, and this function could be called again, creating an infinite loop

	size_t pageCount = PAGE_COUNT(sizeof(PageTableBlock), PAGE_SIZE_2M);

	uintptr_t currVirtAddr = reinterpret_cast<uintptr_t>(newBlock);
	uintptr_t currPhysAddr = physAddr;

	for(size_t i = 0; i < pageCount; i++)
	{
		const uint16_t pml4_idx = (currVirtAddr >> 39) & 0x1FF;
		const uint16_t pdpt_idx = (currVirtAddr >> 30) & 0x1FF;
		const uint16_t pd_idx = (currVirtAddr >> 21) & 0x1FF;

		volatile PageTable* PML4 = &System->rootPTBlock->tables[0];

		volatile uint64_t* pdpt_entry = &PML4->entries[pml4_idx];
		if(!(*pdpt_entry & PTE_PRESENT))
		{
			// PDPT Table isn't present, allocate one
			auto insertRes = InsertPageTable(PTE_PRESENT | PTE_RW, true);
			if(!insertRes)
			{
				printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to insert a PDPT page table, status: 0x%lX\r\n", insertRes.error());
				return std::unexpected<KRNL_STATUS>(insertRes.error());
			}

			*pdpt_entry = insertRes.value();
		}
		volatile uint64_t* pdpt = reinterpret_cast<volatile uint64_t*>(GetVirtAddr(*pdpt_entry & PTE_PHYS_MASK));

		volatile uint64_t* pd_entry = &pdpt[pdpt_idx];
		if(!(*pd_entry & PTE_PRESENT))
		{
			// PD Table isn't present, allocate one
			auto insertRes = InsertPageTable(PTE_PRESENT | PTE_RW, true);
			if(!insertRes)
			{
				printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to insert a PD page table, status: 0x%lX\r\n", insertRes.error());
				return std::unexpected<KRNL_STATUS>(insertRes.error());
			}

			*pd_entry = insertRes.value();
		}
		volatile uint64_t* pd = reinterpret_cast<volatile uint64_t*>(GetVirtAddr(*pd_entry & PTE_PHYS_MASK));

		pd[pd_idx] = MAKE_PTE(currPhysAddr, PTE_PRESENT | PTE_RW | PTE_PS);
		AddPhysAddrTranslation(currPhysAddr, currVirtAddr, PAGE_SIZE_2M);

		currVirtAddr += LARGE_PAGE_SIZE_2M;
		currPhysAddr += LARGE_PAGE_SIZE_2M;
	}

	InvalidateRegion(reinterpret_cast<uintptr_t>(newBlock), pageCount, PAGE_SIZE_2M);

	// Now the physical memory of the page table block is mapped to virtual, and the physical address translations have already been added, return the new table
	return newBlock;
}

std::expected<uint64_t, KRNL_STATUS> Paging::InsertPageTable(uint64_t flags, bool forced)
{
	// Check if there is enough space for extra page tables
	if(!forced)
	{
		size_t totalFreeEntries = GetFreeTableCount();
		if(totalFreeEntries < TABLES_NEEDED_FOR_PAGE_TABLE_BLOCK)
		{
			// Not enough space for allocating and mapping extra page table block
			// This should not happen if the paging driver strictly maintains the total free entry count to not be below the minimum needed for an extra page table block, so log an error
			printf("[SYSKRNL64] [PAGING] [ERROR]: Not enough free tables in page table blocks to allocate an extra page table block\r\n");
			return std::unexpected<KRNL_STATUS>(KRNL_PAGING_OUT_OF_PAGE_TABLES);
		}
		else if(totalFreeEntries == TABLES_NEEDED_FOR_PAGE_TABLE_BLOCK)
		{
			// Limit for the total free entry count has been reached, allocate an extra page table block to expand the total free table count
			auto allocRes = AllocatePTBlock();
			if(!allocRes)
			{
				printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to allocate a Page Table block, status: 0x%lX\r\n", allocRes.error());
				return std::unexpected<KRNL_STATUS>(allocRes.error());
			}

			PageTableBlock* lastBlock = GetLastPageTableBlock();

			// Setup the new page table block
			lastBlock->metadata.nextBlock = allocRes.value();
			PageTableBlock* newBlock = lastBlock->metadata.nextBlock;

			newBlock->metadata.previousBlock = lastBlock;
			newBlock->metadata.blockIndex = lastBlock->metadata.blockIndex + 1;
		}
	}

	// Made sure that there is enough space for an extra page table, allocate that table

	// Find a free table inside of the page table blocks
	PageTableBlock* current = System->rootPTBlock;

	while(current)
	{
		if(current->metadata.PT_totalUsedTables < PAGE_TABLES_IN_BLOCK - 1)
		{
			// There should be free entries in the current block, search for them.
			// If none were found, set the total used tables to PAGE_TABLES_IN_BLOCK - 1 and go to the next table

			for(size_t i = current->metadata.PT_nextFreeSearchHint; i < PAGE_TABLES_IN_BLOCK; i++)
			{
				if(!current->metadata.usedPTTables[i])
				{
					// Found free table, mark it as used, incerease PT_totalUsedTables and return the constructed PTE entry value
					current->metadata.usedPTTables[i] = true;
					current->metadata.PT_totalUsedTables++;
					return MAKE_PTE(GetPhysAddr(reinterpret_cast<uintptr_t>(&current->tables[i])), flags);
				}
			}

			// No free entries were found, update the total used tables value
			current->metadata.PT_totalUsedTables = PAGE_TABLES_IN_BLOCK - 1;
		}

		current = current->metadata.nextBlock;
	}

	printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to find a free page table\r\n");
	return std::unexpected<KRNL_STATUS>(KRNL_PAGING_OUT_OF_PAGE_TABLES);
}

std::expected<uint64_t, KRNL_STATUS> Paging::InsertPhysAddrTable(uint64_t flags, bool forced)
{
	if(!forced)
	{
		// Check if there is enough space for extra physical address tables
		size_t totalFreeEntries = GetFreePATableCount();
		if(totalFreeEntries < TABLES_NEEDED_FOR_PAGE_TABLE_BLOCK)
		{
			// Not enough space for adding physical translation entries for the extra page table block
			// This should not happen if the paging driver strictly maintains the total free entry count to not be below the minimum needed for an extra page table block, so log an error
			printf("[SYSKRNL64] [PAGING] [ERROR]: Not enough physical address translation tables in page table blocks to allocate an extra page table block\r\n");
			return std::unexpected<KRNL_STATUS>(KRNL_PAGING_OUT_OF_PHYSICAL_ADDRESS_TABLES);
		}
		else if(totalFreeEntries == TABLES_NEEDED_FOR_PAGE_TABLE_BLOCK)
		{
			// Limit for the total free entry count has been reached, allocate an extra page table block to expand the total free physical address table count
			auto allocRes = AllocatePTBlock();
			if(!allocRes)
			{
				printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to allocate a Page Table block, status: 0x%lX\r\n", allocRes.error());
				return std::unexpected<KRNL_STATUS>(allocRes.error());
			}

			PageTableBlock* lastBlock = GetLastPageTableBlock();

			// Setup the new page table block
			lastBlock->metadata.nextBlock = allocRes.value();
			PageTableBlock* newBlock = lastBlock->metadata.nextBlock;

			newBlock->metadata.previousBlock = lastBlock;
			newBlock->metadata.blockIndex = lastBlock->metadata.blockIndex + 1;
		}
	}

	// Made sure that there is enough space for an extra physical address table, allocate that table

	// Find a free table inside of the page table blocks
	PageTableBlock* current = System->rootPTBlock;

	while(current)
	{
		if(current->metadata.PA_totalUsedTables < PAGE_TABLES_IN_BLOCK - 1)
		{
			// There should be free entries in the current block, search for them.
			// If none were found, set the total used tables to PAGE_TABLES_IN_BLOCK - 1 and go to the next table

			for(size_t i = current->metadata.PA_nextFreeSearchHint; i < PAGE_TABLES_IN_BLOCK; i++)
			{
				if(!current->metadata.usedPATables[i])
				{
					// Found free table, mark it as used, incerease PA_totalUsedTables and return the constructed PA entry value
					current->metadata.usedPATables[i] = true;
					current->metadata.PA_totalUsedTables++;
					return MAKE_PA_ENTRY(reinterpret_cast<uintptr_t>(&current->paTables[i]), flags);
				}
			}

			// No free entries were found, update the total used tables value
			current->metadata.PA_totalUsedTables = PAGE_TABLES_IN_BLOCK - 1;
		}

		current = current->metadata.nextBlock;
	}

	printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to find a free physical address table\r\n");
	return std::unexpected<KRNL_STATUS>(KRNL_PAGING_OUT_OF_PHYSICAL_ADDRESS_TABLES);
}

KRNL_STATUS Paging::AddPhysAddrTranslation(uint64_t physAddr, uint64_t virtAddr, PT_PageSize pageSize, bool forced)
{
	physAddr = PAGE_ALIGN_DOWN(physAddr);
	virtAddr = PAGE_ALIGN_DOWN(virtAddr);

	const uint16_t pml4_idx = (physAddr >> 39) & 0x1FF;
	const uint16_t pdpt_idx = (physAddr >> 30) & 0x1FF;
	const uint16_t pd_idx = (physAddr >> 21) & 0x1FF;
	const uint16_t pt_idx = (physAddr >> 12) & 0x1FF;

	PhysAddrTable* PML4_Phys = &System->rootPTBlock->paTables[0];

	uint64_t* pdpt_entry = &PML4_Phys->entries[pml4_idx];
	if(!(*pdpt_entry & PA_FLAG_PRESENT))
	{
		// PDPT Entry isn't present, add one
		auto insertRes = InsertPhysAddrTable(PA_FLAG_PRESENT, forced);
		if(!insertRes)
		{
			printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to allocate a PDPT physical address table, status: 0x%lX\r\n", insertRes.error());
			return insertRes.error();
		}

		*pdpt_entry = insertRes.value();
	}
	PhysAddrTable* pdpt = reinterpret_cast<PhysAddrTable*>(*pdpt_entry & PA_VIRT_MASK);

	uint64_t* pd_entry = &pdpt->entries[pdpt_idx];
	if(pageSize == PAGE_SIZE_1G)
	{
		*pd_entry = MAKE_PA_ENTRY(virtAddr, PA_FLAG_PRESENT | PA_FLAG_LARGE_PAGE);
		return KRNL_SUCCESS;	
	}
	if(!(*pd_entry & PA_FLAG_PRESENT))
	{
		// PD Entry isn't present, add one
		auto insertRes = InsertPhysAddrTable(PA_FLAG_PRESENT, forced);
		if(!insertRes)
		{
			printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to allocate a PD physical address table, status: 0x%lX\r\n", insertRes.error());
			return insertRes.error();
		}

		*pd_entry = insertRes.value();
	}
	PhysAddrTable* pd = reinterpret_cast<PhysAddrTable*>(*pd_entry & PA_VIRT_MASK);

	uint64_t* pt_entry = &pd->entries[pd_idx];
	if(pageSize == PAGE_SIZE_2M)
	{
		*pt_entry = MAKE_PA_ENTRY(virtAddr, PA_FLAG_PRESENT | PA_FLAG_LARGE_PAGE);
		return KRNL_SUCCESS;
	}
	if(!(*pt_entry & PA_FLAG_PRESENT))
	{
		// PT Entry isn't present, add one
		auto insertRes = InsertPhysAddrTable(PA_FLAG_PRESENT, forced);
		if(!insertRes)
		{
			printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to allocate a PT physical address table, status: 0x%lX\r\n", insertRes.error());
			return insertRes.error();
		}

		*pt_entry = insertRes.value();
	}
	PhysAddrTable* pt = reinterpret_cast<PhysAddrTable*>(*pt_entry & PA_VIRT_MASK);
	
	pt->entries[pt_idx] = MAKE_PA_ENTRY(virtAddr, PA_FLAG_PRESENT);
	return KRNL_SUCCESS;
}

bool Paging::InvalidateRegion(uint64_t virtAddr, size_t pageCount, PT_PageSize pageSize)
{
	// If LCPU & LPData weren't specified, only invalidate the pages for the current LP
	if(!lcpu || !lpData)
	{
		uintptr_t currVirtAddr = virtAddr;
		for(size_t i = 0; i < pageCount; i++)
		{
			InvalidatePage(currVirtAddr);
			currVirtAddr += pageSize == PAGE_SIZE_4K ? PAGE_SIZE : (pageSize == PAGE_SIZE_2M ? LARGE_PAGE_SIZE_2M : LARGE_PAGE_SIZE_1G);
		}

		return true;
	}

	if(!invalidatePageBuffer)
	{
		printf("[SYSKRNL64] [PAGING] [ERROR]: Cannot invalidate pages across multiple LPs without an allocated invalidate buffer\r\n");
		return false;
	}

	// Send INVALIDATE_PAGE events to all LPs except for the current one

	size_t lpCount = lpData->GetLPCount();
	LPID currLPId = lpData->GetLPDataForCurrentLP()->identity.lpid;

	for(LPID lpId = 0; lpId < lpCount; lpId++)
	{
		if(lpId == currLPId) continue;

		// Split the invalidation into blocks so they would fit into the allocated buffer

		size_t entriesLeft = pageCount;

		while(entriesLeft > 0)
		{
			size_t entriesThisBlock = std::min(MAX_INVALIDATE_ADDR_ENTRIES_PER_BLOCK, entriesLeft);

			// Fill out the event data
			LPEventData eventData = {};
			eventData.eventType  = LP_EVENT_TYPE_INVALIDATE_PAGE;
			eventData.targetLPId = lpId;
			if(entriesThisBlock > 1) eventData.eventFlags = LP_EVENT_FLAG_MULTIENTRY;

			// Fill the buffer with the entries
			eventData.eventDataLength = sizeof(uint64_t) * (entriesThisBlock + 1);
			eventData.eventData = invalidatePageBuffer;

			invalidatePageBuffer[0] = entriesThisBlock;
			for(size_t i = 0; i < entriesThisBlock; i++) invalidatePageBuffer[1 + i] = virtAddr + i * (pageSize == PAGE_SIZE_4K ? PAGE_SIZE : (pageSize == PAGE_SIZE_2M ? LARGE_PAGE_SIZE_2M : LARGE_PAGE_SIZE_1G));

			// Create the event
			auto createRes = lcpu->CreateEvent(&eventData);
			if(!createRes)
			{
				printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to create the invalidate page event for LP %lu, status: 0x%lX\r\n", lpId, createRes.error());
				return false;
			}

			// Execute the event
			KRNL_STATUS status = lcpu->ExecuteEvent(createRes.value(), true);
			if(KRNL_ERROR(status))
			{
				printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to execute the invalidate page event for LP %lu, status: 0x%lX\r\n", lpId, status);
				return false;
			}

			// Destroy the event
			status = lcpu->DestroyEvent(createRes.value());
			if(KRNL_ERROR(status))
			{
				printf("[SYSKRNL64] [PAGING] [ERROR]: Failed to destroy the invalidate page event for LP %lu, status: 0x%lX\r\n", lpId, status);
				return false;
			}

			entriesLeft -= entriesThisBlock;
		}
	}

	// Invalidate the pages for the current LP

	uintptr_t currVirtAddr = virtAddr;
	for(size_t i = 0; i < pageCount; i++)
	{
		InvalidatePage(currVirtAddr);
		currVirtAddr += pageSize == PAGE_SIZE_4K ? PAGE_SIZE : (pageSize == PAGE_SIZE_2M ? LARGE_PAGE_SIZE_2M : LARGE_PAGE_SIZE_1G);
	}

	return true;
}

size_t Paging::GetFreeTableCount()
{
	size_t freeTables = 0;
	PageTableBlock* current = System->rootPTBlock;
	while(current)
	{
		freeTables += (PAGE_TABLES_IN_BLOCK - 1) - current->metadata.PT_totalUsedTables;
		current = current->metadata.nextBlock;
	}

	return freeTables;
}

size_t Paging::GetFreePATableCount()
{
	size_t freeTables = 0;
	PageTableBlock* current = System->rootPTBlock;
	while(current)
	{
		freeTables += (PAGE_TABLES_IN_BLOCK - 1) - current->metadata.PA_totalUsedTables;
		current = current->metadata.nextBlock;
	}

	return freeTables;
}

PageTableBlock* Paging::GetLastPageTableBlock()
{
	PageTableBlock* current = System->rootPTBlock;
	while(current)
	{
		if(current->metadata.nextBlock == nullptr) return current;
		current = current->metadata.nextBlock;
	}

	return nullptr;
}
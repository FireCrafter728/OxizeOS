// SPDX-License-Identifier: GPL-3.0-or-later

#include <arch/x86_64/MMD/heap.hpp>

#include <stdio.hpp>

#include <main/utils.hpp>

using namespace krnl;

KRNL_STATUS HeapAlloc::Initialize(Heap_HeapAllocDesc* desc)
{
	if(!desc || !desc->virtAlloc || !desc->physAlloc) return KRNL_INVALID_PARAMETER;

	static_assert(sizeof(Heap_AllocationHeader) % HEAP_ALIGNMENT == 0, "Drivers/MMD/heap.hpp: AllocationHeader must be 16-byte aligned");
	static_assert(INITIAL_HEAP_SIZE % BLOCK_SIZE == 0, "Drivers/MMD/heap.hpp: INITIAL_HEAP_SIZE must be block-aligned(4096)");

	this->desc = *desc;

	// Reserve a 1TiB virtual memory region for the heap

	auto virtReserveRes = desc->virtAlloc->AllocateBlocks(HEAP_RESERVE_BLOCKS, VA_NODE_FLAG_PHYSICALLY_NOT_BACKED | VA_NODE_FLAG_USED);
	if(!virtReserveRes)
	{
		printf("[SYSKRNL64] [HEAP ALLOC] [ERROR]: Failed to reserve initial kernel heap address space, error code: %lu\r\n", virtReserveRes.error());
		return virtReserveRes.error();
	}
	heapVirtBase = reinterpret_cast<uintptr_t>(virtReserveRes.value());

	// Allocate an initial 64KiB of memory for the heap

	heapBlocks = BLOCK_COUNT(INITIAL_HEAP_SIZE);

	KRNL_STATUS physAllocRes = desc->physAlloc->AllocSparseBlocksToContiguousVirtualRange(heapBlocks, heapVirtBase, PAGE_SIZE_4K, PTE_PRESENT | PTE_RW);

	if(KRNL_ERROR(physAllocRes))
	{
		printf("[SYSKRNL64] [HEAP ALLOC] [ERROR]: Failed to allocate 64KiB for initial kernel heap\r\n");
		return physAllocRes;
	}

	// Add a header to the heap to describe the free space

	Heap_AllocationHeader* allocHdr = reinterpret_cast<Heap_AllocationHeader*>(heapVirtBase);
	allocHdr->flags = 0;
	allocHdr->allocSize = INITIAL_HEAP_SIZE - sizeof(Heap_AllocationHeader);
	allocHdr->prev = nullptr;
	allocHdr->next = nullptr;

	lastHeader = allocHdr;

	return KRNL_SUCCESS;
}

std::expected<void*, KRNL_STATUS> HeapAlloc::AllocateBytes(size_t size)
{
	std::lock_guard lock(heapMutex);
	return AllocateBytesImpl(size);
}

std::expected<void*, KRNL_STATUS> HeapAlloc::AllocateBytesImpl(size_t size)
{
	if(size == 0) return nullptr;

	size = ALIGN_UP(size, HEAP_ALIGNMENT);

	Heap_AllocationHeader* hdr = reinterpret_cast<Heap_AllocationHeader*>(heapVirtBase);
	const size_t heapBytes = heapBlocks * BLOCK_SIZE;

	while(hdr)
	{
		if(reinterpret_cast<uintptr_t>(hdr) + hdr->allocSize >= heapVirtBase + heapBytes) 
		{
			printf("[SYSKRNL64] [HEAP ALLOC] [ERROR]: Corrupted heap descriptor(s) data\r\n");    
			return std::unexpected<KRNL_STATUS>(KRNL_CORRUPTED_DATA);
		}
		if(!(hdr->flags & HEAP_FLAG_USED))
		{
			// Make sure that the size is exact to the requested size or the left free space would be enough to fit a header and extra 16 free bytes
			if(hdr->allocSize == size || hdr->allocSize >= size + MINIMAL_FREE_HEAP_SIZE) break;
		}
		hdr = hdr->next;
	}

	if(!hdr)
	{
		// Expand the heap, then try again
		KRNL_STATUS expandRes = ExpandHeap();
		if(KRNL_ERROR(expandRes)) {
			printf("[SYSKRNL64] [HEAP ALLOC] [ERROR]: Failed to expand the heap\r\n");
			return std::unexpected<KRNL_STATUS>(expandRes);
		}
		return AllocateBytesImpl(size);
	}

	Heap_AllocationHeader origHdr = *hdr;
	hdr->flags |= HEAP_FLAG_USED;
	hdr->allocSize = size;

	// No need to insert an extra header for free space if all free space was used up
	if(origHdr.allocSize - size == 0) return reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(hdr) + sizeof(Heap_AllocationHeader));

	// Free space left afterwards
	Heap_AllocationHeader* nextFreeHdr = reinterpret_cast<Heap_AllocationHeader*>(reinterpret_cast<uintptr_t>(hdr) + sizeof(Heap_AllocationHeader) + hdr->allocSize);
	nextFreeHdr->flags = 0;
	nextFreeHdr->allocSize = origHdr.allocSize - hdr->allocSize - sizeof(Heap_AllocationHeader);
	nextFreeHdr->prev = hdr;
	nextFreeHdr->next = hdr->next;
	hdr->next = nextFreeHdr;
	if(nextFreeHdr->next) nextFreeHdr->next->prev = nextFreeHdr;

	if(hdr == lastHeader && hdr->next) lastHeader = nextFreeHdr;

	return reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(hdr) + sizeof(Heap_AllocationHeader));
}

KRNL_STATUS HeapAlloc::FreeBytes(void* ptr)
{
	std::lock_guard lock(heapMutex);
	if(!ptr) return KRNL_INVALID_PARAMETER;

	uintptr_t addr = reinterpret_cast<uintptr_t>(ptr);
	Heap_AllocationHeader* header = reinterpret_cast<Heap_AllocationHeader*>(addr - sizeof(Heap_AllocationHeader));
	
	if(addr < heapVirtBase + sizeof(Heap_AllocationHeader) || addr > heapVirtBase + heapBlocks * BLOCK_SIZE) return KRNL_INVALID_PARAMETER;
	if(!(header->flags & HEAP_FLAG_USED)) return KRNL_INVALID_PARAMETER;

	Heap_AllocationHeader* prev = header->prev;
	Heap_AllocationHeader* next = header->next;

	header->flags &= ~(HEAP_FLAG_USED);

	// Check if next allocation header marks free space

	if(next && !(next->flags & HEAP_FLAG_USED))
	{
		// Combine current and next allocation headers
		header->allocSize += next->allocSize + sizeof(Heap_AllocationHeader);
		header->next = next->next;
		if(next->next) next->next->prev = header;
		if(header->next == nullptr) lastHeader = header;
		return KRNL_SUCCESS;
	}

	// Check if previous allocation header marks free space

	if(prev && !(prev->flags & HEAP_FLAG_USED))
	{
		// Combine the current and previous allocation headers
		prev->allocSize += header->allocSize + sizeof(Heap_AllocationHeader);
		prev->next = header->next;
		if(header->next) header->next->prev = prev;
		if(prev->next == nullptr) lastHeader = prev;
		return KRNL_SUCCESS;
	}

	// Nothing can be combined

	return KRNL_SUCCESS;
}

KRNL_STATUS HeapAlloc::ExpandHeap()
{
	// Expand the heap
	size_t newHeapSizeBlocks = heapBlocks * 2;

	if(newHeapSizeBlocks > HEAP_RESERVE_BLOCKS) return KRNL_OUT_OF_MEMORY;

	KRNL_STATUS physAllocRes = desc.physAlloc->AllocSparseBlocksToContiguousVirtualRange(heapBlocks, heapVirtBase + heapBlocks * BLOCK_SIZE, PAGE_SIZE_4K, PTE_PRESENT | PTE_RW);
	if(physAllocRes != KRNL_SUCCESS)
	{
		printf("[SYSKRNL64] [HEAP ALLOC] [ERROR]: Failed to allocate extra blocks for the heap\r\n");
		return physAllocRes;
	}

	// Add an extra header, or modify the last header if it marks free space, to mark the new free space	

	if(!(lastHeader->flags & HEAP_FLAG_USED))
	{
		// Modify the last header
		lastHeader->allocSize += heapBlocks * BLOCK_SIZE;
		heapBlocks = newHeapSizeBlocks;
		return KRNL_SUCCESS;
	}

	Heap_AllocationHeader* hdr = reinterpret_cast<Heap_AllocationHeader*>(heapVirtBase + heapBlocks * BLOCK_SIZE);
	hdr->flags = 0;
	hdr->allocSize = heapBlocks * BLOCK_SIZE - sizeof(Heap_AllocationHeader);
	hdr->next = nullptr;
	hdr->prev = lastHeader;
	lastHeader->next = hdr;
	lastHeader = hdr;
	heapBlocks = newHeapSizeBlocks;
	return KRNL_SUCCESS;
}

// Expose functions to stdio.hpp kmalloc, kcalloc & kfree

void* KernelAlloc(size_t size)
{
	auto res = heapAlloc->AllocateBytes(size);
	if(!res) return nullptr;
	return res.value();
}

void KernelFree(void* ptr)
{
	if(!ptr) return;
	heapAlloc->FreeBytes(ptr);
}
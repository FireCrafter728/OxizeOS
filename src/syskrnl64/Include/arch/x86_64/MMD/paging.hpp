// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <SysTable.hpp>
#include <main/defs.hpp>

#include <arch/x86_64/MMD/phys.hpp>
#include <arch/x86_64/MP/lcpu.hpp>
#include <arch/x86_64/MP/lpdata.hpp>

#include <expected>
#include <mutex>

namespace krnl
{
	enum PT_ENTRY : uint64_t
	{
		PTE_PRESENT = (1ULL << 0),
		PTE_RW = (1ULL << 1),
		PTE_US = (1ULL << 2),
		PTE_PWT = (1ULL << 3),
		PTE_PCD = (1ULL << 4),
		PTE_ACCESSED = (1ULL << 5),
		PTE_DIRTY = (1ULL << 6),
		PTE_PS = (1ULL << 7),
		PTE_GLOBAL = (1ULL << 8),
		PTE_NX = (1ULL << 63),

		PTE_PHYS_MASK = 0x000FFFFFFFFFF000,
	};

	constexpr size_t MAX_INVALIDATE_ADDR_ENTRIES_PER_BLOCK = 512ULL;

	class VirtAlloc;

	class Paging
	{
	public:
		// Main functions
		KRNL_STATUS Initialize(SystemTable* System);
		KRNL_STATUS SetMemoryAllocators(PhysAlloc* physAlloc, VirtAlloc* virtAlloc);
		KRNL_STATUS SetLCPU_LPData(LCPU* lcpu, LPData* lpData);
		KRNL_STATUS MapArea(uintptr_t physAddr, uintptr_t virtAddr, size_t pageCount, uint64_t flags = PTE_PRESENT | PTE_RW, PT_PageSize pageSize = PAGE_SIZE_4K);
		KRNL_STATUS UnmapArea(uintptr_t virtAddr, size_t pageCount, PT_PageSize pageSize = PAGE_SIZE_4K);

		// Helpers
		uintptr_t GetPhysAddr(uintptr_t virtAddr);
		uintptr_t GetVirtAddr(uintptr_t physAddr);
	private:
		std::expected<PageTableBlock*, KRNL_STATUS> AllocatePTBlock();

		std::expected<uint64_t, KRNL_STATUS> InsertPageTable(uint64_t flags, bool forced = false);
		std::expected<uint64_t, KRNL_STATUS> InsertPhysAddrTable(uint64_t flags, bool forced = false);

		KRNL_STATUS AddPhysAddrTranslation(uint64_t physAddr, uint64_t virtAddr, PT_PageSize pageSize, bool forced = false);

		bool InvalidateRegion(uint64_t virtAddr, size_t pageCount, PT_PageSize pageSize);

		size_t GetFreeTableCount();
		size_t GetFreePATableCount();
		PageTableBlock* GetLastPageTableBlock();

		inline uint64_t MAKE_PTE(uintptr_t Addr, uint64_t flags) { return (Addr & PTE_PHYS_MASK) | flags; }

		SystemTable* System = nullptr;

		PhysAlloc* physAlloc;
		VirtAlloc* virtAlloc;

		LCPU* lcpu;
		LPData* lpData;

		uint64_t* invalidatePageBuffer = nullptr;

		std::mutex pagingMutex;
	};
}
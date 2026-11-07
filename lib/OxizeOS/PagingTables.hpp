// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stdint.h>
#include <stddef.h>

#ifndef PACK
#define PACK __attribute__((packed))
#endif

constexpr size_t PAGE_SIZE = 0x1000ULL;
constexpr size_t LARGE_PAGE_SIZE_2M = 2ULL * 1024ULL * 1024ULL;
constexpr size_t LARGE_PAGE_SIZE_1G = 1024ULL * 1024ULL * 1024ULL;

#define PAGE_ALIGN_UP(addr) (((addr) + 0xFFFULL) & ~(0xFFFULL))
#define PAGE_ALIGN_DOWN(addr) ((addr) & ~(0xFFFULL))

constexpr size_t SMALL_PAGE_COUNT_IN_2M_PAGE = LARGE_PAGE_SIZE_2M / PAGE_SIZE;
constexpr size_t SMALL_PAGE_COUNT_IN_1G_PAGE = LARGE_PAGE_SIZE_1G / PAGE_SIZE;

constexpr size_t PAGE_TABLES_IN_BLOCK = 256;
constexpr size_t PAGE_TABLE_ENTRIES_IN_TABLE = 512;

struct PACK PageTable
{
	uint64_t entries[PAGE_TABLE_ENTRIES_IN_TABLE];
};

// Physical -> Virtual translation tables
// Works like the regular Page Tables, however the table indices are decoded from the physical address and the entries store the virtual address that's mapped to that physical address
// Required for converting Physical to Virtual and also traversing page tables
// PA Table Entry format:
// Bits 0-7: Flags
// Bits 8-63: Virtual Address
// Flags:
// Bit 0: Present(1)
// Bit 1: Large Page(1)

enum PA_Entry : uint64_t
{
	PA_FLAG_PRESENT = (1ULL << 0),
	PA_FLAG_LARGE_PAGE = (1ULL << 1),

	PA_VIRT_MASK = 0xFFFFFFFFFFFFFF00,
};

struct PACK PhysAddrTable
{
	uint64_t entries[PAGE_TABLE_ENTRIES_IN_TABLE];
};

inline uint64_t MAKE_PA_ENTRY(uintptr_t virt, uint64_t flags) {
	return (virt & PA_VIRT_MASK) | flags;
}

enum PTE : uint64_t
{
	PTE_PRESENT = (1ULL << 0),
	PTE_RW = (1ULL << 1ULL),
	PTE_USER = (1ULL << 2),
	PTE_WC = (1ULL << 3),
	PTE_CD = (1ULL << 4),
	PTE_ACCESSED = (1ULL << 5),
	PTE_NX = (1ULL << 63),

	PTE_PHYS_MASK = 0x000FFFFFFFFFF000,
};

inline uint64_t MAKE_PTE(uintptr_t Addr, uint64_t flags) {
	return (Addr & PTE_PHYS_MASK) | flags;
}

enum CR3 : uint64_t
{
	CR3_WC = (1ULL << 3),
	CR3_CD = (1ULL << 4),
	CR3_LAM57 = (1ULL << 61),
	CR3_LAM48 = (1ULL << 62),

	CR3_PHYS_MASK = 0x000FFFFFFFFFF000,
};

inline uint64_t MAKE_CR3(uintptr_t Addr, uint64_t flags) {
	return (Addr & CR3_PHYS_MASK) | flags;
}

enum PT_PageSize
{
	PAGE_SIZE_4K = 0,
	PAGE_SIZE_2M = 1,
	PAGE_SIZE_1G = 2,
};

struct PageTableBlock;

struct PACK PageBlockMetadata
{
	PageTableBlock* nextBlock;
	PageTableBlock* previousBlock;
	size_t blockIndex;

	size_t PT_nextFreeSearchHint;
	size_t PT_totalUsedTables;

	size_t PA_nextFreeSearchHint;
	size_t PA_totalUsedTables;

	uint8_t usedPTTables[PAGE_TABLES_IN_BLOCK - 1];
	uint8_t usedPATables[PAGE_TABLES_IN_BLOCK - 1];

	uint8_t _Padding[4096 - 56 - 2 * (PAGE_TABLES_IN_BLOCK - 1)];
};

struct PACK PageTableBlock
{
	PageBlockMetadata metadata;
	PageTable tables[PAGE_TABLES_IN_BLOCK - 1];
	PhysAddrTable paTables[PAGE_TABLES_IN_BLOCK - 1];
};

constexpr size_t PAGE_COUNT(size_t bytes, PT_PageSize pageSize)
{
	switch(pageSize)
	{
		case PAGE_SIZE_4K: return (((bytes) + PAGE_SIZE - 1) / PAGE_SIZE);
		case PAGE_SIZE_2M: return (((bytes) + LARGE_PAGE_SIZE_2M - 1) / LARGE_PAGE_SIZE_2M);
		case PAGE_SIZE_1G: return (((bytes) + LARGE_PAGE_SIZE_1G - 1) / LARGE_PAGE_SIZE_1G);
	}

	return 0;
}

constexpr size_t TABLES_NEEDED_FOR_PAGE_TABLE_BLOCK = 2; // UPDATE THIS VALUE IF THE SIZE OF PAGE TABLE BLOCK EXCEEDS 2 MiB TO MAKE SURE THERE WOULD BE ENOUGH TABLES IN CASE THE 2 MiB PAGES SPLIT ACROSS 2 PD TABLES

static_assert(sizeof(PageTable) == 0x1000, "sizeof(PageTable) must be 4096 bytes(lib/OxizeOS/PagingTables.hpp)");
static_assert(sizeof(PhysAddrTable) == 0x1000, "sizeof(PhysAddrTable) must be 4096 bytes(lib/OxizeOS/PagingTables.hpp)");
static_assert(sizeof(PageBlockMetadata) == 0x1000, "sizeof(PageBlockMetadata) must be 4096 bytes(lib/OxizeOS/PagingTables.hpp)");
static_assert(sizeof(PageTableBlock) == sizeof(PageTable) * PAGE_TABLES_IN_BLOCK + sizeof(PhysAddrTable) * (PAGE_TABLES_IN_BLOCK - 1), "sizeof(PageTableBlock) must be sizeof(PageTable) * PAGE_TABLES_IN_BLOCK + sizeof(PhysAddrTable) * (PAGE_TABLES_IN_BLOCK - 1) bytes(lib/OxizeOS/PagingTables.hpp)");
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <main/defs.hpp>
#include <SysTable.hpp>

#include <expected>

#include <arch/x86_64/MMD/phys.hpp>
#include <arch/x86_64/MMD/paging.hpp>

namespace krnl
{
	constexpr uint64_t VA_NODES_IN_TABLE = 4096;
	constexpr uint64_t VA_TOTAL_TABLES = 512;
	constexpr uint64_t VA_NODE_COUNT_TRESHOLD = 16; // Amount of nodes total left needed to be under to add an extra table

	enum VA_NodeFlags : uint64_t
	{
		// Bit 0: Used or Free node? 0: free, 1: used
		VA_NODE_FLAG_USED = (1ULL << 0),

		// Bit 1: Generic Memory or MMIO? 0: generic, 1: MMIO
		VA_NODE_FLAG_MMIO = (1ULL << 1),

		// Bit 2: If generic memory, is it backed by physical memory or not? 0: backed, 1: not backed
		VA_NODE_FLAG_PHYSICALLY_NOT_BACKED = (1ULL << 2),

		// Bit 3: If generic memory, is it ring 3 or ring 0? 0: kernel, 1: user
		VA_NODE_FLAG_USER_ALLOC = (1ULL << 3),

		// Bit 4: Read allowed? 0: allowed, 1: not allowed
		VA_NODE_FLAG_NO_READ_ACCESS = (1ULL << 4),

		// Bit 5: Write allowed? 0: allowed, 1: not allowed
		VA_NODE_FLAG_NO_WRITE_ACCESS = (1ULL << 5),

		// Bit 6: Execute allowed? 0: allowed, 1: not allowed
		VA_NODE_FLAG_NO_EXECUTE_ACCESS = (1ULL << 6),

		// Bit 7: Large Page block? 0: no(4K Block), 1: yes(2MiB or 1GiB block, look at bit 8)
		VA_NODE_FLAG_LARGE_PAGE_BLOCK = (1ULL << 7),

		// Bit 8: Is the large page size 1GiB or 2MiB? 0: 2MiB, 1: 1GiB
		VA_NODE_FLAG_LARGE_PAGE_SIZE_1G = (1ULL << 8),
		
		// Bit 9: Is it an expansion table region desc? 0: no, 1: yes
		VA_NODE_FLAG_EXPANSION_TABLE = (1ULL << 9),

		// Bit 10: Is it a fence region(special region that forces #PF to protect from memory corruption)? 0: no, 1: yes
		VA_NODE_FLAG_FENCE = (1ULL << 10),

		// Bit 11(allocator-managed, not specified by higher levels): RB Color? 0: black, 1: red
		VA_NODE_FLAG_RB_COLOR_RED = (1ULL << 11),
	};
	
	struct PACK VA_Node
	{
		uintptr_t base;
		size_t totalBlocks;
		uint64_t flags;

		VA_Node* left;
		VA_Node* right;
		VA_Node* parent;

		uint16_t tableDescIndex;
	};

	struct PACK VA_FreeNode
	{
		VA_FreeNode* nextNode;
	};

	struct PACK VA_Table
	{
		VA_Node nodes[VA_NODES_IN_TABLE];
	};

	struct PACK VA_TableEntry
	{
		VA_Table* tablePtr;
		VA_FreeNode* nextFreeNodePtr;
		uint64_t freeNodeCount;
	};

	struct VA_VirtAllocDesc
	{
		PhysAlloc* physAlloc;
		SystemTable* System;
	};

	class VirtAlloc
	{
	public:
		VirtAlloc() = default;
		KRNL_STATUS Initialize(VA_VirtAllocDesc* desc);
		std::expected<void*, KRNL_STATUS> AllocateBlocks(size_t blockCount, uint64_t flags, bool unlockMutex = false);
		KRNL_STATUS FreeBlocks(void* base);
	private:
		KRNL_STATUS InsertNode(uintptr_t base, size_t totalBlocks, uint64_t flags, bool skipTresholdCheck = false);
		std::expected<uintptr_t, KRNL_STATUS> FindFreeVirtualMemory(size_t blockCount, PT_PageSize pageSize, bool user = false);
		void SetupInitialFreeList(VA_TableEntry* tableEntry);
		inline bool IsRed(VA_Node* node) { return node && (node->flags & VA_NODE_FLAG_RB_COLOR_RED);}
		inline bool IsBlack(VA_Node* node) { return !node || !(node->flags & VA_NODE_FLAG_RB_COLOR_RED);}
		inline void SetRed(VA_Node* node) { node->flags |= VA_NODE_FLAG_RB_COLOR_RED;}
		inline void SetBlack(VA_Node* node) { node->flags &= ~VA_NODE_FLAG_RB_COLOR_RED;}
		VA_Node* Min(VA_Node* node);
		VA_Node* Successor(VA_Node* node);
		void Transplant(VA_Node* u, VA_Node* v);
		void FixDelete(VA_Node* x);
		void LeftRotate(VA_Node* x);
		void RightRotate(VA_Node* y);

		inline PT_PageSize GetPageSizeFromFlags(uint64_t flags) { return (flags & VA_NODE_FLAG_LARGE_PAGE_BLOCK) ? ((flags & VA_NODE_FLAG_LARGE_PAGE_SIZE_1G) ? PAGE_SIZE_1G : PAGE_SIZE_2M) : PAGE_SIZE_4K; }

		VA_VirtAllocDesc desc;
		VA_TableEntry* tableArray;
		VA_Node* rootNode = nullptr;

		std::mutex vallocMutex;
	};
}
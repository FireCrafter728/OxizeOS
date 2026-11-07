#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include <main/defs.hpp>
#include <SysTable.hpp>
#include <PagingTables.hpp>

namespace BootMgr
{
	constexpr UINT64 KRNL_STRUCT_TABLE_ENTRIES = 7;

	class SysTable
	{
	public:
		SystemTable* BuildSystemTable(size_t SysKrnl64PageCount);
		constexpr EFI_STATUS GetLastStatus() { return lastStatus; }
		constexpr void* getEfiGOP() { return gop; }
		constexpr uintptr_t getPageTablesPhysAddr() { return PageTablesPhys; }
		constexpr uintptr_t getRegionStartAddr() { return regionStart; }
	private:
		EFI_STATUS lastStatus;
		EFI_MEMORY_DESCRIPTOR* efiMemmap;
		uint64_t efiMemmapEntryCount;
		uint64_t entrySize;
		size_t allocSize;
		void* gop;
		uintptr_t PageTablesPhys;
		uintptr_t regionStart;
	};
}
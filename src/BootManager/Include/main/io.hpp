#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include <main/defs.hpp>
#include <SysTable.hpp>

void HaltSystem();

ASMCALL void EnableSSE();
ASMCALL void HaltSystemImpl();
ASMCALL void outb(UINT16 port, UINT8 value);
ASMCALL UINT64 RDTSC();
ASMCALL void ExecuteKernel(EFI_PHYSICAL_ADDRESS EntryAddr, SystemTable* systemTable, UINT64 CR3, EFI_PHYSICAL_ADDRESS StackAddr);
ASMCALL void* ExecuteKernelEnd();
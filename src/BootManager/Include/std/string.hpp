#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include <main/defs.hpp>

CCALL VOID* memset(VOID* ptr, INT32 val, UINT64 num);
CCALL INT32 memcmp(CONST VOID* ptr1, CONST VOID* ptr2, UINT64 num);
CCALL VOID* memcpy(VOID* dst, CONST VOID* src, UINT64 num);
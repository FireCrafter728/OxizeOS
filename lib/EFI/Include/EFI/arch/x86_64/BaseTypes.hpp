#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later
// Custom EFI Include reimplementation

// Basic types for the x86_64 EFI platform

#include <EFI/arch/x86_64/PlatformDefines.hpp>

// ----------------------------------------------------------- //
// Declare the 64-bit and 32-bit signed/unsigned integer types //
// ----------------------------------------------------------- //

#if defined(_EXT_EFI_PTR_MODEL_LLP64)
// LLP64 pointer model

typedef unsigned long long UINT64;
typedef signed long long INT64;

typedef unsigned long UINT32;
typedef signed long INT32;

#elif defined(_EXT_EFI_PTR_MODEL_LP64)

typedef unsigned long UINT64;
typedef signed long INT64;

typedef unsigned int UINT32;
typedef signed int INT32;

#endif

// Define the 16 and 8-bit integer types

typedef unsigned short UINT16;
typedef signed short INT16;

typedef unsigned char UINT8;
typedef signed char INT8;

// Define extra types

typedef UINT64 UINTN;
typedef INT64 INTN;

typedef char16_t CHAR16;
typedef unsigned char BOOLEAN;
typedef char CHAR8;

typedef void VOID;

#define CONST const 
#define STATIC static 

// ------------------------------- //
// Verify the integer type lengths //
// ------------------------------- //

static_assert(sizeof(UINT64) == 8, "lib/EFI/Include/EFI/arch/x86_64/BaseTypes.hpp: sizeof(UINT64) != 8");
static_assert(sizeof(INT64) == 8, "lib/EFI/Include/EFI/arch/x86_64/BaseTypes.hpp: sizeof(INT64) != 8");

static_assert(sizeof(UINT32) == 4, "lib/EFI/Include/EFI/arch/x86_64/BaseTypes.hpp: sizeof(UINT32) != 4");
static_assert(sizeof(INT32) == 4, "lib/EFI/Include/EFI/arch/x86_64/BaseTypes.hpp: sizeof(INT32) != 4");

static_assert(sizeof(UINT16) == 2, "lib/EFI/Include/EFI/arch/x86_64/BaseTypes.hpp: sizeof(UINT16) != 2");
static_assert(sizeof(INT16) == 2, "lib/EFI/Include/EFI/arch/x86_64/BaseTypes.hpp: sizeof(INT16) != 2");

static_assert(sizeof(UINT8) == 1, "lib/EFI/Include/EFI/arch/x86_64/BaseTypes.hpp: sizeof(UINT8) != 1");
static_assert(sizeof(INT8) == 1, "lib/EFI/Include/EFI/arch/x86_64/BaseTypes.hpp: sizeof(INT8) != 1");

static_assert(sizeof(CHAR16) == 2, "lib/EFI/Include/EFI/arch/x86_64/BaseTypes.hpp: sizeof(CHAR16) != 2");
static_assert(sizeof(BOOLEAN) == 1, "lib/EFI/Include/EFI/arch/x86_64/BaseTypes.hpp: sizeof(BOOLEAN) != 1");
static_assert(sizeof(CHAR8) == 1, "lib/EFI/Include/EFI/arch/x86_64/BaseTypes.hpp: sizeof(CHAR8) != 1");

static_assert(sizeof(VOID*) == 8, "lib/EFI/Include/EFI/arch/x86_64/BaseTypes.hpp: sizeof(VOID*) != 8");

// Define some extra defines

#define MAX_BIT 0x8000000000000000ULL
#define MAX_2_BITS 0xC000000000000000ULL

#define MAX_ADDRESS 0xFFFFFFFFFFFFFFFFULL

#define MAX_UINTN ((UINTN)0xFFFFFFFFFFFFFFFFULL)

#define MAX_INTN ((INTN)0x7FFFFFFFFFFFFFFFULL)
#define MIN_INTN (((INTN)-9223372036854775807LL) - 1)

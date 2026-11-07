#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later
// Custom EFI Include reimplementation

// Define defines about the platform

// _EXT_<>: Special extension, that's not present in the EFI specification

#define _EXT_EFI_ARCH_X86_64

// Define the current platform

#if defined(_WIN32)
#define _EXT_EFI_PLATFORM_WINDOWS
#elif defined(__linux__)
#define _EXT_EFI_PLATFORM_LINUX
#else
#error lib/EFI/Include/EFI/arch/x86_64/PlatformDefines.hpp: Unsupported platform
#endif

// Define the current pointer model

#if defined(_WIN64)
#define _EXT_EFI_PTR_MODEL_LLP64
#elif defined(__LP64__) || defined(_LP64)
#define _EXT_EFI_PTR_MODEL_LP64
#else
#error "lib/EFI/Include/EFI/arch/x86_64/PlatformDefines.hpp: Couldn't detect the platform pointer model"
#endif

// Define the EFIAPI
// For Win32 we don't need any extra attribs, as it uses the Microsoft x64 ABI
// For linux, we need to specify to the compiler to use the Microsoft x64 ABI, as by default it uses the System V ABI

#if defined(_WIN32)
#define EFIAPI
#elif defined(__linux__)
#define EFIAPI __attribute__((ms_abi))
else
#define EFIAPI
#endif

// Extra x86_64 defs

#define CPU_STACK_ALIGNMENT 16
#define DEFAULT_PAGE_ALLOCATION_GRANULARITY (0x1000)
#define RUNTIME_PAGE_ALLOCATION_GRANULARITY (0x1000)
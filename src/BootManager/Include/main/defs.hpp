#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include <EFI/efi.hpp>
#include <EFI/Protocol/SimpleFileSystem.hpp>
#include <EFI/Protocol/LoadedImage.hpp>
#include <EFI/Protocol/GraphicsOutput.hpp>
#include <EFI/IndustryStandard/SmBios.hpp>
#include <EFI/Guid/Acpi.hpp>
#include <EFI/Guid/SmBios.hpp>

#define PACK __attribute__((packed))
#define FPACK __attribute__((packed, aligned(1)))

#define CCALL extern "C"
#define ASMCALL extern "C"

#define IS_POWER_OF_2(number) ((number) != 0 && ((number) & ((number) - 1)) == 0)

extern EFI_SYSTEM_TABLE* gSystem;

constexpr EFI_PHYSICAL_ADDRESS MapAddr = 0xFFFF800000000000;

bool CompareGUID(EFI_GUID guid1, EFI_GUID guid2);
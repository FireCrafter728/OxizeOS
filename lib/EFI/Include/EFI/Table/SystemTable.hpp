#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later
// Custom EFI Include reimplementation

// EFI_SYSTEM_TABLE struct and types

#include <EFI/base.hpp>
#include <EFI/Table/Global.hpp>

#include <EFI/Table/BootServices.hpp>
#include <EFI/Table/RuntimeServices.hpp>

#include <EFI/Table/SimpleTextOut.hpp>
#include <EFI/Table/SimpleTextIn.hpp>

struct EFI_CONFIGURATION_TABLE
{
	EFI_GUID VendorGuid;
	VOID* VendorTable;
};

struct EFI_SYSTEM_TABLE
{
	EFI_TABLE_HEADER Hdr;

	CHAR16* FirmwareVendor;
	UINT32 FirmwareRevision;

	EFI_HANDLE ConsoleInHandle;
	EFI_SIMPLE_TEXT_INPUT_PROTOCOL* ConIn;

	EFI_HANDLE ConsoleOutHandle;
	EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL* ConOut;

	EFI_HANDLE StandardErrorHandle;
	EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL* StdErr;

	EFI_RUNTIME_SERVICES* RuntimeServices;
	EFI_BOOT_SERVICES* BootServices;

	UINTN NumberOfTableEntries;
	EFI_CONFIGURATION_TABLE* ConfigurationTable;
};
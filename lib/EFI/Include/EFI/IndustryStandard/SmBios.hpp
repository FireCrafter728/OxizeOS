#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later
// Custom EFI Include reimplementation

// System Management BIOS EFI structs and types

#include <EFI/base.hpp>

struct SMBIOS_TABLE_ENTRY_POINT
{
	CHAR8 AnchorString[4];
	UINT8 EntryPointStructureChecksum;
	UINT8 EntryPointLength;
	UINT8 MajorVersion;
	UINT8 MinorVersion;
	UINT16 MaxStructureSize;
	UINT8 EntryPointRevision;
	UINT8 FormattedArea[5];
	UINT8 IntermediateAnchorString[5];
	UINT8 IntermediateChecksum;
	UINT16 TableLength;
	UINT32 TableAddress;
	UINT16 NumberOfSmbiosStructures;
	UINT8 SmbiosBcdRevision;
};

struct SMBIOS_TABLE_3_0_ENTRY_POINT
{
	CHAR8 AnchorString[5];
	UINT8 EntryPointStructureChecksum;
	UINT8 EntryPointLength;
	UINT8 MajorVersion;
	UINT8 MinorVersion;
	UINT8 DocRev;
	UINT8 EntryPointRevision;
	UINT8 Reserved;
	UINT32 TableMaximumSize;
	UINT64 TableAddress;
};
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stdint.h>
#include <stddef.h>

#include <PagingTables.hpp>

enum MemoryRegionType : uint8_t
{
	MEMTYPE_USABLE = 0x01,
	MEMTYPE_HARDWARE_RESERVED,
	MEMTYPE_SOFTWARE_RESERVED,
	MEMTYPE_ACPIRECLAIM,
	MEMTYPE_ACPINVS,
	MEMTYPE_BAD_MEMORY,
};

struct MemoryRegion
{
	MemoryRegionType type;
	uintptr_t phys;
	size_t length;
};

struct MemoryTable
{
	size_t regionCount;
	MemoryRegion* regions;
};

enum PixelFormats : uint32_t
{
	PIXEL_FORMAT_R8G8B8A8,
	PIXEL_FORMAT_R8G8B8,
	PIXEL_FORMAT_B8G8R8A8,
	PIXEL_FORMAT_B8G8R8,
};

struct VideoResolution
{
	size_t resWidth, resHeight;
	PixelFormats PixelFormat;
	size_t resPitch;
	uint32_t gopIndex;
};

struct GOPFramebuffer
{
	uintptr_t fbBase;
	VideoResolution currentResolution;
};

struct KernelStructureRegion
{
	uintptr_t phys, virt;
	size_t totalPages;
	bool guardPage;
	bool writeProtected, execProtected;
};

// Uses a custom epoch, which is January 1st, 2000th year, UTC 00:00:00
struct SystemTime
{
	uint64_t secondsSinceEpoch;
	uint32_t nanoseconds;
};

struct BootTimestamp
{
	SystemTime systemTime;
	uint64_t tscCounter;
};

struct SMBiosDesc
{
	uintptr_t SMBiosPtr;
	uint8_t SMBiosMajorVersion;
	uint8_t SMBiosMinorVersion;
};

struct RSRCSectionDesc
{
	uintptr_t resourceSectionVirtAddr;
 	uintptr_t resourceSectionRootDirectoryAddress;
};

struct KrnlStructures
{
	uintptr_t stackAddr;
	size_t stackPageCount;

	uintptr_t SysKrnl64PhysAddr;
	uintptr_t SysKrnl64LoadSize;

	uintptr_t krnlStructRegionStartPhys;
	size_t krnlStructRegionSize;

	uintptr_t physAllocBitmapAddr;
	size_t physAllocBitmapPages;
	uint64_t usableRAMPages;

	uintptr_t SMPThreadBringupPageAddr;
};

struct SystemTable
{
	uintptr_t ACPI_RSDP;
	SMBiosDesc smbiosDesc;
	RSRCSectionDesc rsrcSectionDesc;

	MemoryTable memTable;
	GOPFramebuffer fb;
	PageTableBlock* rootPTBlock;

	KrnlStructures krnlStructures;

	BootTimestamp bootTime;

	size_t krnlStructureRegionDescCount;
	KernelStructureRegion krnlStructureRegionDescs[];
};
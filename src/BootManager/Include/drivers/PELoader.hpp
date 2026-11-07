// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <main/defs.hpp>
#include <drivers/FileSystem.hpp>

namespace BootMgr
{
	// PE Header structures

	// legacy 16-bit DOS "MZ" Header, some PE executables might have it before the PE header, some might not
	struct PACK PE_MZHeader
	{
		UINT16 magic; // ASCII "MZ"
		UINT16 bytesOnLastPage;
		UINT16 pages;
		UINT16 relocs;
		UINT16 headerSzInParagraphs;
		UINT16 minExtraParagraphsNeeded;
		UINT16 maxExtraParagraphsNeeded;
		UINT16 initialSS;
		UINT16 initialSP;
		UINT16 checksum;
		UINT16 initialIP;
		UINT16 initialCS;
		UINT16 relocTableOffsetInFile;
		UINT16 overlayNumber;
		UINT16 _Reserved[4];
		UINT16 oemIdentifier;
		UINT16 oemInfo;
		UINT16 _Reserved1[10];
		UINT32 newHeaderOffsetInFile; // Some implementations might use int32_t here, but because the offset should be positive, using UINT32 is fine
	};

	// PE/COFF Header, alone it's not enough, we need the optional header too
	struct PACK PE_PEHeader
	{
		CHAR8 signature[4]; // ASCII "PE\0\0"
		UINT16 machine;
		UINT16 sectionCount;
		UINT32 timeDateStamp;
		UINT32 symbolTablePtr;
		UINT32 symbolCount;
		UINT16 optionalHeaderSize;
		UINT16 characteristics;
	};

	// PE Optional Header, contains very important details about executing the executable
	// Some details might be Windows specific
	struct PACK PE_OptionalHeader
	{
		// Important fields
		UINT16 magic; // 0x020B -> PE32+
		UINT8 majorLinkerVersion;
		UINT8 minorLinkerVersion;
		UINT32 codeSize;
		UINT32 initializedDataSize;
		UINT32 uninitializedDataSize;
		UINT32 entryPointAddr;
		UINT32 baseOfCode;
		UINT64 imageBase;
		UINT32 sectionAlignment;
		UINT32 fileAlignment;

		// Windows / OS specific fields, some values are our own
		// OS and Image versions are combined just for the kernel to form the full 4-number OS version
		UINT16 majorOSVersion; // contains OxizeOS Edition
		UINT16 minorOSVersion; // contains OxizeOS Major version
		UINT16 majorImageVersion; // contains OxizeOS Minor version
		UINT16 minorImageVersion; // contains OxizeOS Build number
		UINT16 majorSubsystemVersion; // Do not care about this for now
		UINT16 minorSubsystemVersion; // Same as above
		UINT32 win32Version; // Do not care about this at all
		UINT32 imageSize;
		UINT32 headersSize;
		UINT32 checksum;
		UINT16 subsystem; // Replaced with our own subsystems, 0x140 for the kernel / external drivers
		UINT16 dllCharacteristics;
		UINT64 stackReserveSize; // Ignored for the kernel, as it allocates it's own stack
		UINT64 stackCommitSize; // Same as above
		UINT64 heapReserveSize; // Bootloader doesn't provide any heap, the kernel creates it's own
		UINT64 heapCommitSize; // Same as above
		UINT32 loaderFlags;
		UINT32 RvaAndSizesCount;
	};

	struct PACK PE_DataDirectoryEntry
	{
		UINT32 virtualAddress;
		UINT32 size;
	};

	// Enums for different fields in the PE Headers

	enum class PE_Subsystem : UINT16
	{
		Unknown = 0x0000, // Unknown subsystem

		// Windows subsystems

		Win32_Native = 0x0001, // Drivers and native Win32 processes(commonly referred to as NATIVE)
		Win32_WinGUI = 0x0002, // Windows GUI Subsystem(commonly referred to as WINDOWS)
		Win32_WinCUI = 0x0003, // Windows Character Subsystem(commonly referred to as CONSOLE)
		Win32_OS2CUI = 0x0005, // OS/2 Character subsystem
		Win32_POSIXCUI = 0x0007, // POSIX Character subsystem
		Win32_NativeWin = 0x0008, // Native 9x driver
		Win32_WinCEGUI = 0x0009, // Windows CE
		Win32_EFIApplication = 0x000A, // EFI Application
		Win32_EFIBootServiceDriver = 0x000B, // Windows EFI Driver with boot services
		Win32_EFIRuntimeServiceDriver = 0x000C, // Windows EFI Driver with runtime services
		Win32_EFIROMImage = 0x000D, // EFI ROM Image
		Win32_XBOXApplication = 0x000E, // XBOX Application / game
		Win32_WinBootApplication = 0x0010, // Windows boot application

		// OxizeOS Subsystems

		OxizeOS_KernelModeApplication = 0x0140, // Kernel itself or an external driver
		// More subsystems will be added later
	};

	enum class PE_Machines : UINT16
	{
		IA_32 = 0x014c, // x86 32-bit application
		IA_64 = 0x0200, // Itanium architecture application
		EFIByteCode = 0x0EBC, // For EFI
		AMD64 = 0x8664, // x86-64, AMD64 application
		ARMThumbMixed = 0x01c2, // 32-bit ARM applications mixed with Thumb / Thumb-2 instructions
		ARM64 = 0xAA64, // AArch64 64-bit ARM application
		RISCV32 = 0x5032, // RISC-V 32-bit application
		RISCV64 = 0x5064, // RISC-V 64-bit application
		RISCV128 = 0x5128, // RISC-V 128-bit extension
		LOONGARCH32 = 0x6232, // LoongArch 32-bit application
		LOONGARCH64 = 0x6264, // LoongArch 64-bit application
	};

	enum PE_Characteristics : UINT16
	{
		PE_CHARACTERISTIC_RELOCS_STRIPPED = (1 << 0), // Relocation entries are stripped
		PE_CHARACTERISTIC_EXECUTABLE_IMAGE = (1 << 1), // File is an executable image(not an object image)
		PE_CHARACTERISTIC_LINE_NUMBERS_STRIPPED = (1 << 2), // Line numbers are stripped
		PE_CHARACTERISTIC_LOCAL_SYMBOLS_STRIPPED = (1 << 3), // Local symbols are stripped
		PE_CHARACTERISTIC_LARGE_ADDRESS_AWARE = (1 << 5), // Supports virtual addresses above 2GiB
		PE_CHARACTERISTIC_BYTES_REVERSED_LO = (1 << 7), // Bytes of machine word are reversed
		PE_CHARACTERISTIC_32BIT_MACHINE = (1 << 8), // 32-bit word machine
		PE_CHARACTERISTIC_DEBUG_STRIPPED = (1 << 9), // Debugging info stripped
		PE_CHARACTERISTIC_SYSTEM = (1 << 12), // System file
		PE_CHARACTERISTIC_DLL = (1 << 13), // Image is a Dynamic Load Library
		PE_CHARACTERISTIC_BYTES_REVERSED_HI = (1 << 15), // Bytes of machine word are reversed
	};
		
	enum class PE_DirectoryEntryTypes : UINT16
	{
		Export = 0,
		Import = 1,
		Resource = 2,
		Exception = 3,
		Security = 4,
		BaseReloc = 5,
		Debug = 6,
		Architecture = 7,
		GlobalPtr = 8,
		TLS = 9,
		LoadConfig = 10,
		BoundImport = 11,
		IAT = 12,
		DelayImport = 13,
		CLR = 14,
		Reserved = 15,
	};

	enum PE_DLLCharacteristics : UINT16
	{
		PE_DLL_CHARACTERISTICS_HIGH_ENTROPY_VA = (1 << 5),
		PE_DLL_CHARACTERISTICS_DYNAMIC_BASE = (1 << 6),
		PE_DLL_CHARACTERISTICS_FORCE_INTEGRITY = (1 << 7),
		PE_DLL_CHARACTERISTICS_NX_COMPAT = (1 << 8),
		PE_DLL_CHARACTERISTICS_NO_ISOLATION = (1 << 9),
		PE_DLL_CHARACTERISTICS_NO_SEH = (1 << 10),
		PE_DLL_CHARACTERISTICS_NO_BIND = (1 << 11),
		PE_DLL_CHARACTERISTICS_APP_CONTAINER = (1 << 12),
		PE_DLL_CHARACTERISTICS_WDM_DRIVER = (1 << 13),
		PE_DLL_CHARACTERISTICS_GUARD_CF = (1 << 14),
		PE_DLL_CHARACTERISTICS_TERMINAL_SERVER_AWARE = (1 << 15),
	};

	// Section headers

	struct PE_SectionHeader
	{
		CHAR8 name[8];
		UINT32 virtualSize, virtualAddress;
		UINT32 sizeOfRawData, rawDataPtr;
		UINT32 relocPtr, lineNumberPtr;
		UINT16 relocCount;
		UINT16 lineNumberCount;
		UINT32 characteristics;
	};

	enum PE_SectionCharacteristics
	{
		PE_SECTION_TYPE_NO_PAD = 0x08,

		PE_SECTION_CNT_CODE = 0x20,
		PE_SECTION_CNT_INITIALIZED_DATA = 0x40,
		PE_SECTION_CNT_UNINITIALIZED_DATA = 0x80,

		PE_SECTION_LINK_OTHER = 0x0100,
		PE_SECTION_LINK_INFO = 0x0200,
		PE_SECTION_LINK_REMOVE = 0x0800,
		PE_SECTION_LINK_COMDAT = 0x1000,

		PE_SECTION_GPREL = 0x8000,

		PE_SECTION_MEM_PURGEABLE = 0x00020000,
		PE_SECTION_MEM_16BIT = 0x00020000,
		PE_SECTION_MEM_LOCKED = 0x00040000,
		PE_SECTION_MEM_PRELOAD = 0x00080000,

		PE_SECTION_ALIGN_1BYTES = 0x00100000,
		PE_SECTION_ALIGN_2BYTES = 0x00200000,
		PE_SECTION_ALIGN_4BYTES = 0x00300000,
		PE_SECTION_ALIGN_8BYTES = 0x00400000,
		PE_SECTION_ALIGN_16BYTES = 0x00500000,
		PE_SECTION_ALIGN_32BYTES = 0x00600000,
		PE_SECTION_ALIGN_64BYTES = 0x00700000,
		PE_SECTION_ALIGN_128BYTES = 0x00800000,
		PE_SECTION_ALIGN_256BYTES = 0x00900000,
		PE_SECTION_ALIGN_512BYTES = 0x00A00000,
		PE_SECTION_ALIGN_1024BYTES = 0x00B00000,
		PE_SECTION_ALIGN_2048BYTES = 0x00C00000,
		PE_SECTION_ALIGN_4096BYTES = 0x00D00000,
		PE_SECTION_ALIGN_8192BYTES = 0x00E00000,

		PE_SECTION_LINK_NRELOC_OVFL = 0x01000000,
		PE_SECTION_MEM_DISCARDABLE = 0x02000000,
		PE_SECTION_MEM_NOT_CACHED = 0x04000000,
		PE_SECTION_MEM_NOT_PAGED = 0x08000000,
		PE_SECTION_MEM_SHARED = 0x10000000,
		PE_SECTION_MEM_EXECUTE = 0x20000000,
		PE_SECTION_MEM_READ = 0x40000000,
		PE_SECTION_MEM_WRITE = 0x80000000,
	};

	struct PACK PE_BaseRelocHeader
	{
		UINT32 virtualAddress;
		UINT32 sizeOfBlock;
	};

	struct PACK PE_BaseRelocEntry
	{
		UINT16 value; // bits 0-3: relocation type, 4-15: relocation offset
	};

	enum class PE_RelocTypes : UINT16
	{
		Absolute = 0,
		Dir64 = 10,
	};

	// Make sure headers are the correct size

	static_assert(sizeof(PE_MZHeader) == 64);
	static_assert(sizeof(PE_PEHeader) == 24);
	static_assert(sizeof(PE_OptionalHeader) == 112);
	static_assert(sizeof(PE_DataDirectoryEntry) == 8);
	static_assert(sizeof(PE_SectionHeader) == 40);
	static_assert(sizeof(PE_BaseRelocHeader) == 8);
	static_assert(sizeof(PE_BaseRelocEntry) == 2);

	constexpr CHAR8 DOSSignature[2] = {'M', 'Z'};
	constexpr CHAR8 PESignature[4] = {'P', 'E', '\0', '\0'};
	constexpr UINT16 OptionalHeaderMagicNumber = 0x020B;

	// Our own structs

	struct PE_ImageHandle
	{
		// Headers
		PE_MZHeader optDOSHeader;
		PE_PEHeader peHeader;
		PE_OptionalHeader optionalHeader; // Even if it says optional, for our loader it's mandatory
		PE_DataDirectoryEntry dataDirEntries[16];

		// Extra information
		EFI_PHYSICAL_ADDRESS sectionHeaderOffset;
		
		// Load information
		EFI_PHYSICAL_ADDRESS loadAddrPhys, loadAddrVirt;

		// Resource section information
		EFI_PHYSICAL_ADDRESS resourceSectionOffset;

		// Filesystem ptrs
		EFI_FILE_PROTOCOL* imageFile;
		FS* FileSystem;
	};

	class PE_Loader
	{
	public:
		BOOLEAN OpenImage(EFI_FILE_PROTOCOL* imageFile, FS* FileSystem, PE_ImageHandle* handleOut);
		BOOLEAN LoadImageIntoMemory(PE_ImageHandle* imageHandle);

		UINT64 GetImageLoadSize(PE_ImageHandle* imageHandle);
		UINT64 GetImageResSectionOffset(PE_ImageHandle* imageHandle);
		UINT64 GetImageResSectionRootDirOffset(PE_ImageHandle* imageHandle);
		EFI_PHYSICAL_ADDRESS GetImageAbsoluteEntryPoint(PE_ImageHandle* imageHandle);

		BOOLEAN SetImageLoadAddr(PE_ImageHandle* imageHandle, EFI_PHYSICAL_ADDRESS phys, EFI_PHYSICAL_ADDRESS virt);
	private:
		BOOLEAN HandleRelocations(PE_ImageHandle* imageHandle);
		CONST CHAR8* getMachineStr(UINT16 machine);
	};
}
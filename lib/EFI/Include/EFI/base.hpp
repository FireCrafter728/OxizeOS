#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later
// Custom EFI Include reimplementation

// Base types and structs for EFI

// Include the architecture-specific EFI header

#if defined(__x86_64__) || defined(__amd64__)
#include <EFI/arch/x86_64/efi.hpp>
#else
#error lib/EFI/Include/EFI/efi.hpp: Unsupported architecture
#endif

// Define the various types used by UEFI

// GUID structure

struct GUID
{
	UINT32 Data1;
	UINT16 Data2;
	UINT16 Data3;
	UINT8 Data4[8];
};

typedef UINT64 PHYSICAL_ADDRESS;

// Defines

#define IN // Input argument
#define OUT // Output argument
#define OPTIONAL // Optional argument, NULL is passed if not supplied

#define TRUE true // True type
#define FALSE false // False type

#define NULL nullptr // NULL type
#define CHAR_NULL 0x0000

// Maximum integer values

#define MAX_INT8 ((INT8)0x7F)
#define MAX_UINT8 ((UINT8)0xFF)
#define MAX_INT16 ((INT16)0x7FFF)
#define MAX_UINT16 ((UINT16)0xFFFF)
#define MAX_INT32 ((INT32)0x7FFFFFFF)
#define MAX_UINT32 ((UINT32)0xFFFFFFFF)
#define MAX_INT64 ((INT64)0x7FFFFFFFFFFFFFFFULL)
#define MAX_UINT64 ((UINT64)0xFFFFFFFFFFFFFFFFULL)

// Minimal signed integer values

#define MIN_INT8   (((INT8)  -127) - 1)
#define MIN_INT16  (((INT16) -32767) - 1)
#define MIN_INT32  (((INT32) -2147483647) - 1)
#define MIN_INT64  (((INT64) -9223372036854775807LL) - 1)

// Bit offsets

#define BIT0 0x00000001
#define BIT1 0x00000002
#define BIT2 0x00000004
#define BIT3 0x00000008
#define BIT4 0x00000010
#define BIT5 0x00000020
#define BIT6 0x00000040
#define BIT7 0x00000080
#define BIT8 0x00000100
#define BIT9 0x00000200
#define BIT10 0x00000400
#define BIT11 0x00000800
#define BIT12 0x00001000
#define BIT13 0x00002000
#define BIT14 0x00004000
#define BIT15 0x00008000
#define BIT16 0x00010000
#define BIT17 0x00020000
#define BIT18 0x00040000
#define BIT19 0x00080000
#define BIT20 0x00100000
#define BIT21 0x00200000
#define BIT22 0x00400000
#define BIT23 0x00800000
#define BIT24 0x01000000
#define BIT25 0x02000000
#define BIT26 0x04000000
#define BIT27 0x08000000
#define BIT28 0x10000000
#define BIT29 0x20000000
#define BIT30 0x40000000
#define BIT31 0x80000000
#define BIT32 0x0000000100000000ULL
#define BIT33 0x0000000200000000ULL
#define BIT34 0x0000000400000000ULL
#define BIT35 0x0000000800000000ULL
#define BIT36 0x0000001000000000ULL
#define BIT37 0x0000002000000000ULL
#define BIT38 0x0000004000000000ULL
#define BIT39 0x0000008000000000ULL
#define BIT40 0x0000010000000000ULL
#define BIT41 0x0000020000000000ULL
#define BIT42 0x0000040000000000ULL
#define BIT43 0x0000080000000000ULL
#define BIT44 0x0000100000000000ULL
#define BIT45 0x0000200000000000ULL
#define BIT46 0x0000400000000000ULL
#define BIT47 0x0000800000000000ULL
#define BIT48 0x0001000000000000ULL
#define BIT49 0x0002000000000000ULL
#define BIT50 0x0004000000000000ULL
#define BIT51 0x0008000000000000ULL
#define BIT52 0x0010000000000000ULL
#define BIT53 0x0020000000000000ULL
#define BIT54 0x0040000000000000ULL
#define BIT55 0x0080000000000000ULL
#define BIT56 0x0100000000000000ULL
#define BIT57 0x0200000000000000ULL
#define BIT58 0x0400000000000000ULL
#define BIT59 0x0800000000000000ULL
#define BIT60 0x1000000000000000ULL
#define BIT61 0x2000000000000000ULL
#define BIT62 0x4000000000000000ULL
#define BIT63 0x8000000000000000ULL

// Various sizes in hex

#define SIZE_1KB    0x00000400
#define SIZE_2KB    0x00000800
#define SIZE_4KB    0x00001000
#define SIZE_8KB    0x00002000
#define SIZE_16KB   0x00004000
#define SIZE_32KB   0x00008000
#define SIZE_64KB   0x00010000
#define SIZE_128KB  0x00020000
#define SIZE_256KB  0x00040000
#define SIZE_512KB  0x00080000
#define SIZE_1MB    0x00100000
#define SIZE_2MB    0x00200000
#define SIZE_4MB    0x00400000
#define SIZE_8MB    0x00800000
#define SIZE_16MB   0x01000000
#define SIZE_32MB   0x02000000
#define SIZE_64MB   0x04000000
#define SIZE_128MB  0x08000000
#define SIZE_256MB  0x10000000
#define SIZE_512MB  0x20000000
#define SIZE_1GB    0x40000000
#define SIZE_2GB    0x80000000
#define SIZE_4GB    0x0000000100000000ULL
#define SIZE_8GB    0x0000000200000000ULL
#define SIZE_16GB   0x0000000400000000ULL
#define SIZE_32GB   0x0000000800000000ULL
#define SIZE_64GB   0x0000001000000000ULL
#define SIZE_128GB  0x0000002000000000ULL
#define SIZE_256GB  0x0000004000000000ULL
#define SIZE_512GB  0x0000008000000000ULL
#define SIZE_1TB    0x0000010000000000ULL
#define SIZE_2TB    0x0000020000000000ULL
#define SIZE_4TB    0x0000040000000000ULL
#define SIZE_8TB    0x0000080000000000ULL
#define SIZE_16TB   0x0000100000000000ULL
#define SIZE_32TB   0x0000200000000000ULL
#define SIZE_64TB   0x0000400000000000ULL
#define SIZE_128TB  0x0000800000000000ULL
#define SIZE_256TB  0x0001000000000000ULL
#define SIZE_512TB  0x0002000000000000ULL
#define SIZE_1PB    0x0004000000000000ULL
#define SIZE_2PB    0x0008000000000000ULL
#define SIZE_4PB    0x0010000000000000ULL
#define SIZE_8PB    0x0020000000000000ULL
#define SIZE_16PB   0x0040000000000000ULL
#define SIZE_32PB   0x0080000000000000ULL
#define SIZE_64PB   0x0100000000000000ULL
#define SIZE_128PB  0x0200000000000000ULL
#define SIZE_256PB  0x0400000000000000ULL
#define SIZE_512PB  0x0800000000000000ULL
#define SIZE_1EB    0x1000000000000000ULL
#define SIZE_2EB    0x2000000000000000ULL
#define SIZE_4EB    0x4000000000000000ULL
#define SIZE_8EB    0x8000000000000000ULL

// Macros from the EDK II library, MdePkg/Base.h

/**
  Rounds a value up to the next boundary using a specified alignment.

  This function rounds Value up to the next boundary using the specified Alignment.
  This aligned value is returned.

  @param   Value      The value to round up.
  @param   Alignment  The alignment boundary used to return the aligned value.

  @return  A value up to the next boundary.

**/
#define ALIGN_VALUE(Value, Alignment) ((Value) + (((Alignment) - (Value)) & ((Alignment) - 1)))

/**
  Adjust a pointer by adding the minimum offset required for it to be aligned on
  a specified alignment boundary.

  This function rounds the pointer specified by Pointer to the next alignment boundary
  specified by Alignment. The pointer to the aligned address is returned.

  @param   Pointer    The pointer to round up.
  @param   Alignment  The alignment boundary to use to return an aligned pointer.

  @return  Pointer to the aligned address.

**/
#define ALIGN_POINTER(Pointer, Alignment) ((VOID *) (ALIGN_VALUE ((UINTN)(Pointer), (Alignment))))

/**
  Rounds a value up to the next natural boundary for the current CPU.
  This is 4-bytes for 32-bit CPUs and 8-bytes for 64-bit CPUs.

  This function rounds the value specified by Value up to the next natural boundary for the
  current CPU. This rounded value is returned.

  @param   Value      The value to round up.

  @return  Rounded value specified by Value.

**/
#define ALIGN_VARIABLE(Value)  ALIGN_VALUE ((Value), sizeof (UINTN))

/**
  Return the maximum of two operands.

  This macro returns the maximum of two operand specified by a and b.
  Both a and b must be the same numerical types, signed or unsigned.

  @param   a        The first operand with any numerical type.
  @param   b        The second operand. Can be any numerical type as long as is
                    the same type as a.

  @return  Maximum of two operands.

**/
#define MAX(a, b)                       \
  (((a) > (b)) ? (a) : (b))

/**
  Return the minimum of two operands.

  This macro returns the minimal of two operand specified by a and b.
  Both a and b must be the same numerical types, signed or unsigned.

  @param   a        The first operand with any numerical type.
  @param   b        The second operand. It should be the same any numerical type with a.

  @return  Minimum of two operands.

**/
#define MIN(a, b)                       \
  (((a) < (b)) ? (a) : (b))

/**
  Return the absolute value of a signed operand.

  This macro returns the absolute value of the signed operand specified by a.

  @param   a        The signed operand.

  @return  The absolute value of the signed operand.

**/
#define ABS(a)                          \
  (((a) < 0) ? (-(a)) : (a))


typedef UINTN RETURN_STATUS; // Return status type

/**
  Produces a RETURN_STATUS code with the highest bit set.

  @param  StatusCode    The status code value to convert into a warning code.
                        StatusCode must be in the range 0x00000000..0x7FFFFFFF.

  @return The value specified by StatusCode with the highest bit set.

**/
#define ENCODE_ERROR(StatusCode)     ((RETURN_STATUS)(MAX_BIT | (StatusCode)))

/**
  Produces a RETURN_STATUS code with the highest bit clear.

  @param  StatusCode    The status code value to convert into a warning code.
                        StatusCode must be in the range 0x00000000..0x7FFFFFFF.

  @return The value specified by StatusCode with the highest bit clear.

**/
#define ENCODE_WARNING(StatusCode)   ((RETURN_STATUS)(StatusCode))

/**
  Returns TRUE if a specified RETURN_STATUS code is an error code.

  This function returns TRUE if StatusCode has the high bit set.  Otherwise, FALSE is returned.

  @param  StatusCode    The status code value to evaluate.

  @retval TRUE          The high bit of StatusCode is set.
  @retval FALSE         The high bit of StatusCode is clear.

**/
#define RETURN_ERROR(StatusCode)     (((INTN)(RETURN_STATUS)(StatusCode)) < 0)

// Error types

#define RETURN_SUCCESS 0
#define RETURN_LOAD_ERROR ENCODE_ERROR(1)
#define RETURN_INVALID_PARAMETER ENCODE_ERROR(2)
#define RETURN_UNSUPPORTED ENCODE_ERROR(3)
#define RETURN_BAD_BUFFER_SIZE ENCODE_ERROR(4)
#define RETURN_BUFFER_TOO_SMALL ENCODE_ERROR(5)
#define RETURN_NOT_READY ENCODE_ERROR(6)
#define RETURN_DEVICE_ERROR ENCODE_ERROR(7)
#define RETURN_WRITE_PROTECTED ENCODE_ERROR(8)
#define RETURN_OUT_OF_RESOURCES ENCODE_ERROR(9)
#define RETURN_VOLUME_CORRUPTED ENCODE_ERROR(10)
#define RETURN_VOLUME_FULL ENCODE_ERROR(11)
#define RETURN_NO_MEDIA ENCODE_ERROR(12)
#define RETURN_MEDIA_CHANGED ENCODE_ERROR(13)
#define RETURN_NOT_FOUND ENCODE_ERROR(14)
#define RETURN_ACCESS_DENIED ENCODE_ERROR(15)
#define RETURN_NO_RESPONSE ENCODE_ERROR(16)
#define RETURN_NO_MAPPING ENCODE_ERROR(17)
#define RETURN_TIMEOUT ENCODE_ERROR(18)
#define RETURN_NOT_STARTED ENCODE_ERROR(19)
#define RETURN_ALREADY_STARTED ENCODE_ERROR(20)
#define RETURN_ABORTED ENCODE_ERROR(21)
#define RETURN_ICMP_ERROR ENCODE_ERROR(22)
#define RETURN_TFTP_ERROR ENCODE_ERROR(23)
#define RETURN_PROTOCOL_ERROR ENCODE_ERROR(24)
#define RETURN_INCOMPATIBLE_VERSION ENCODE_ERROR(25)
#define RETURN_SECURITY_VIOLATION ENCODE_ERROR(26)
#define RETURN_CRC_ERROR ENCODE_ERROR(27)
#define RETURN_END_OF_MEDIA ENCODE_ERROR(28)
#define RETURN_END_OF_FILE ENCODE_ERROR(31)
#define RETURN_INVALID_LANGUAGE ENCODE_ERROR(32)
#define RETURN_COMPROMISED_DATA ENCODE_ERROR(33)
#define RETURN_HTTP_ERROR ENCODE_ERROR(35)

// Warning types

#define RETURN_WARN_UNKNOWN_GLYPH ENCODE_WARNING(1)
#define RETURN_WARN_DELETE_FAILURE ENCODE_WARNING(2)
#define RETURN_WARN_WRITE_FAILURE ENCODE_WARNING(3)
#define RETURN_WARN_BUFFER_TOO_SMALL ENCODE_WARNING(4)
#define RETURN_WARN_STALE_DATA ENCODE_WARNING(5)
#define RETURN_WARN_FILE_SYSTEM ENCODE_WARNING(6)

/**
  Returns a 16-bit signature built from 2 ASCII characters.

  This macro returns a 16-bit value built from the two ASCII characters specified
  by A and B.

  @param  A    The first ASCII character.
  @param  B    The second ASCII character.

  @return A 16-bit value built from the two ASCII characters specified by A and B.

**/
#define SIGNATURE_16(A, B)        ((A) | (B << 8))

/**
  Returns a 32-bit signature built from 4 ASCII characters.

  This macro returns a 32-bit value built from the four ASCII characters specified
  by A, B, C, and D.

  @param  A    The first ASCII character.
  @param  B    The second ASCII character.
  @param  C    The third ASCII character.
  @param  D    The fourth ASCII character.

  @return A 32-bit value built from the two ASCII characters specified by A, B,
          C and D.

**/
#define SIGNATURE_32(A, B, C, D)  (SIGNATURE_16 (A, B) | (SIGNATURE_16 (C, D) << 16))

/**
  Returns a 64-bit signature built from 8 ASCII characters.

  This macro returns a 64-bit value built from the eight ASCII characters specified
  by A, B, C, D, E, F, G,and H.

  @param  A    The first ASCII character.
  @param  B    The second ASCII character.
  @param  C    The third ASCII character.
  @param  D    The fourth ASCII character.
  @param  E    The fifth ASCII character.
  @param  F    The sixth ASCII character.
  @param  G    The seventh ASCII character.
  @param  H    The eighth ASCII character.

  @return A 64-bit value built from the two ASCII characters specified by A, B,
          C, D, E, F, G and H.

**/
#define SIGNATURE_64(A, B, C, D, E, F, G, H) \
    (SIGNATURE_32 (A, B, C, D) | ((UINT64) (SIGNATURE_32 (E, F, G, H)) << 32))

#if defined(_MSC_EXTENSIONS) && !defined (__INTEL_COMPILER) && !defined (MDE_CPU_EBC)
  void * _ReturnAddress(void);
  #pragma intrinsic(_ReturnAddress)
  /**
    Get the return address of the calling function.

    Based on intrinsic function _ReturnAddress that provides the address of
    the instruction in the calling function that will be executed after
    control returns to the caller.

    @param L    Return Level.

    @return The return address of the calling function or 0 if L != 0.

  **/
  #define RETURN_ADDRESS(L)     ((L == 0) ? _ReturnAddress() : (VOID *) 0)
#elif defined(__GNUC__)
  void * __builtin_return_address (unsigned int level);
  /**
    Get the return address of the calling function.

    Based on built-in Function __builtin_return_address that returns
    the return address of the current function, or of one of its callers.

    @param L    Return Level.

    @return The return address of the calling function.

  **/
  #define RETURN_ADDRESS(L)     __builtin_return_address (L)
#else
  /**
    Get the return address of the calling function.

    @param L    Return Level.

    @return 0 as compilers don't support this feature.

  **/
  #define RETURN_ADDRESS(L)     ((VOID *) 0)
#endif

/**
  Return the number of elements in an array.

  @param  Array  An object of array type. Array is only used as an argument to
                 the sizeof operator, therefore Array is never evaluated. The
                 caller is responsible for ensuring that Array's type is not
                 incomplete; that is, Array must have known constant size.

  @return The number of elements in Array. The result has type UINTN.

**/
#define ARRAY_SIZE(Array) (sizeof (Array) / sizeof ((Array)[0]))

// ---------------- //
// Extra data types //
// ---------------- //

// Those are regularly defined in Uefi/UefiBaseType.h

// 128-bit buffer containing an unique identifier value
typedef GUID EFI_GUID;

// Function return status for EFIAPI
typedef RETURN_STATUS EFI_STATUS;

// A collection of related interfaces
typedef VOID* EFI_HANDLE;

// Handle to an event structure
typedef VOID* EFI_EVENT;

// Task priority level
typedef UINTN EFI_TPL;

// Logical block address
typedef UINT64 EFI_LBA;

// 64-bit physical memory address
typedef UINT64 EFI_PHYSICAL_ADDRESS;

// 64-bit virtual memory address
typedef UINT64 EFI_VIRTUAL_ADDRESS;

// EFI Time abstraction:
//  Year:       1900 - 9999
//  Month:      1 - 12
//  Day:        1 - 31
//  Hour:       0 - 23
//  Minute:     0 - 59
//  Second:     0 - 59
//  Nanosecond: 0 - 999,999,999
//  TimeZone:   -1440 to 1440 or 2047

struct EFI_TIME {
  UINT16  Year;
  UINT8   Month;
  UINT8   Day;
  UINT8   Hour;
  UINT8   Minute;
  UINT8   Second;
  UINT8   Pad1;
  UINT32  Nanosecond;
  INT16   TimeZone;
  UINT8   Daylight;
  UINT8   Pad2;
};

// Enumeration of EFI_STATUS

#define EFI_SUCCESS					RETURN_SUCCESS
#define EFI_LOAD_ERROR				RETURN_LOAD_ERROR
#define EFI_INVALID_PARAMETER		RETURN_INVALID_PARAMETER
#define EFI_UNSUPPORTED				RETURN_UNSUPPORTED
#define EFI_BAD_BUFFER_SIZE			RETURN_BAD_BUFFER_SIZE
#define EFI_BUFFER_TOO_SMALL		RETURN_BUFFER_TOO_SMALL
#define EFI_NOT_READY				RETURN_NOT_READY
#define EFI_DEVICE_ERROR			RETURN_DEVICE_ERROR
#define EFI_WRITE_PROTECTED			RETURN_WRITE_PROTECTED
#define EFI_OUT_OF_RESOURCES		RETURN_OUT_OF_RESOURCES
#define EFI_VOLUME_CORRUPTED		RETURN_VOLUME_CORRUPTED
#define EFI_VOLUME_FULL				RETURN_VOLUME_FULL
#define EFI_NO_MEDIA				RETURN_NO_MEDIA
#define EFI_MEDIA_CHANGED			RETURN_MEDIA_CHANGED
#define EFI_NOT_FOUND				RETURN_NOT_FOUND
#define EFI_ACCESS_DENIED			RETURN_ACCESS_DENIED
#define EFI_NO_RESPONSE				RETURN_NO_RESPONSE
#define EFI_NO_MAPPING				RETURN_NO_MAPPING
#define EFI_TIMEOUT					RETURN_TIMEOUT
#define EFI_NOT_STARTED				RETURN_NOT_STARTED
#define EFI_ALREADY_STARTED			RETURN_ALREADY_STARTED
#define EFI_ABORTED					RETURN_ABORTED
#define EFI_ICMP_ERROR				RETURN_ICMP_ERROR
#define EFI_TFTP_ERROR				RETURN_TFTP_ERROR
#define EFI_PROTOCOL_ERROR			RETURN_PROTOCOL_ERROR
#define EFI_INCOMPATIBLE_VERSION	RETURN_INCOMPATIBLE_VERSION
#define EFI_SECURITY_VIOLATION		RETURN_SECURITY_VIOLATION
#define EFI_CRC_ERROR				RETURN_CRC_ERROR
#define EFI_END_OF_MEDIA			RETURN_END_OF_MEDIA
#define EFI_END_OF_FILE				RETURN_END_OF_FILE
#define EFI_INVALID_LANGUAGE		RETURN_INVALID_LANGUAGE
#define EFI_COMPROMISED_DATA		RETURN_COMPROMISED_DATA
#define EFI_HTTP_ERROR				RETURN_HTTP_ERROR

#define EFI_WARN_UNKNOWN_GLYPH		RETURN_WARN_UNKNOWN_GLYPH
#define EFI_WARN_DELETE_FAILURE		RETURN_WARN_DELETE_FAILURE
#define EFI_WARN_WRITE_FAILURE		RETURN_WARN_WRITE_FAILURE
#define EFI_WARN_BUFFER_TOO_SMALL	RETURN_WARN_BUFFER_TOO_SMALL
#define EFI_WARN_STALE_DATA			RETURN_WARN_STALE_DATA
#define EFI_WARN_FILE_SYSTEM		RETURN_WARN_FILE_SYSTEM

///
/// Define macro to encode the status code.
///
#define EFIERR(_a)                ENCODE_ERROR(_a)

#define EFI_ERROR(A)              RETURN_ERROR(A)

///
/// ICMP error definitions
///@{
#define EFI_NETWORK_UNREACHABLE   EFIERR(100)
#define EFI_HOST_UNREACHABLE      EFIERR(101)
#define EFI_PROTOCOL_UNREACHABLE  EFIERR(102)
#define EFI_PORT_UNREACHABLE      EFIERR(103)
///@}

///
/// Tcp connection status definitions
///@{
#define EFI_CONNECTION_FIN        EFIERR(104)
#define EFI_CONNECTION_RESET      EFIERR(105)
#define EFI_CONNECTION_REFUSED    EFIERR(106)
///@}

//
// The EFI memory allocation functions work in units of EFI_PAGEs that are
// 4KB. This should in no way be confused with the page size of the processor.
// An EFI_PAGE is just the quanta of memory in EFI.
//
#define EFI_PAGE_SIZE             SIZE_4KB
#define EFI_PAGE_MASK             0xFFF
#define EFI_PAGE_SHIFT            12

/**
  Macro that converts a size, in bytes, to a number of EFI_PAGESs.

  @param  Size      A size in bytes.  This parameter is assumed to be type UINTN.
                    Passing in a parameter that is larger than UINTN may produce
                    unexpected results.

  @return  The number of EFI_PAGESs associated with the number of bytes specified
           by Size.

**/
#define EFI_SIZE_TO_PAGES(Size)  (((Size) >> EFI_PAGE_SHIFT) + (((Size) & EFI_PAGE_MASK) ? 1 : 0))

/**
  Macro that converts a number of EFI_PAGEs to a size in bytes.

  @param  Pages     The number of EFI_PAGES.  This parameter is assumed to be
                    type UINTN.  Passing in a parameter that is larger than
                    UINTN may produce unexpected results.

  @return  The number of bytes associated with the number of EFI_PAGEs specified
           by Pages.

**/
#define EFI_PAGES_TO_SIZE(Pages)  ((Pages) << EFI_PAGE_SHIFT)

///
/// PE32+ Machine type for IA32 UEFI images.
///
#define EFI_IMAGE_MACHINE_IA32            0x014C

///
/// PE32+ Machine type for IA64 UEFI images.
///
#define EFI_IMAGE_MACHINE_IA64            0x0200

///
/// PE32+ Machine type for EBC UEFI images.
///
#define EFI_IMAGE_MACHINE_EBC             0x0EBC

///
/// PE32+ Machine type for X64 UEFI images.
///
#define EFI_IMAGE_MACHINE_X64             0x8664

///
/// PE32+ Machine type for ARM mixed ARM and Thumb/Thumb2 images.
///
#define EFI_IMAGE_MACHINE_ARMTHUMB_MIXED  0x01C2

///
/// PE32+ Machine type for AARCH64 A64 images.
///
#define EFI_IMAGE_MACHINE_AARCH64  0xAA64

// ---------- //
// Extensions //
// ---------- //

// Those are non-standard in UEFI, but helpful for our header implementation

// Helper
#define _EXT_EFI_CONVERT_MACRO_ARG_TO_STRING_IMPL(_Value) #_Value
#define _EXT_EFI_CONVERT_MACRO_ARG_TO_STRING(_Value) _EXT_EFI_CONVERT_MACRO_ARG_TO_STRING_IMPL(_Value)

#if defined(__GNUC__)
#define _EXT_EFI_UNIMPLEMENTED(_Component) __attribute__((warning("Unimplemented component " _EXT_EFI_CONVERT_MACRO_ARG_TO_STRING(_Component))))
#elif defined(_MSC_VER)
#define _EXT_EFI_UNIMPLEMENTED(_Component) __declspec(deprecated("Unimplemented component " _EXT_EFI_CONVERT_MACRO_ARG_TO_STRING(_Component)))
#else
#define _EXT_EFI_UNIMPLEMENTED(_Component)
#endif
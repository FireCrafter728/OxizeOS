// SPDX-License-Identifier: GPL-3.0-or-later

#include <string.hpp>

CCALL INT32 memcmp(CONST VOID* ptr1, CONST VOID* ptr2, UINT64 num)
{
	CONST UINT8* u8Ptr1 = reinterpret_cast<CONST UINT8*>(ptr1);
	CONST UINT8* u8Ptr2 = reinterpret_cast<CONST UINT8*>(ptr2);

	for(UINT64 i = 0; i < num; i++)	if(u8Ptr1[i] != u8Ptr2[i]) return (INT32)u8Ptr1[i] - (INT32)u8Ptr2[i];
	
	return 0;
}

CCALL VOID* memset(VOID* ptr, INT32 val, UINT64 num)
{
	UINT8* u8PtrT = reinterpret_cast<UINT8*>(ptr);
	while((EFI_PHYSICAL_ADDRESS)u8PtrT % 8 && num) {
		*u8PtrT++ = val;
		num--;
	}
	UINT64* u64Ptr = reinterpret_cast<UINT64*>(u8PtrT);
	UINT64 quot = num / sizeof(UINT64);
	UINT64 u64Val = (UINT64)val * 0x0101010101010101ULL;
	for(UINT64 i = 0; i < quot; i++) u64Ptr[i] = u64Val;
	UINT8 rem = num % sizeof(UINT64);
	UINT8* u8Ptr = reinterpret_cast<UINT8*>(u64Ptr + quot);
	for(UINT8 i = 0; i < rem; i++) u8Ptr[i] = val;
	return ptr;
}

CCALL VOID* memcpy(VOID* dst, CONST VOID* src, UINT64 num)
{
	UINT8* u8DstT = reinterpret_cast<UINT8*>(dst);
	CONST UINT8* u8SrcT = reinterpret_cast<CONST UINT8*>(src);

	while((EFI_PHYSICAL_ADDRESS)u8DstT % 8 && num) {
		*u8DstT++ = *u8SrcT++;
		num--;
	}
	
	UINT64* u64Dst = reinterpret_cast<UINT64*>(u8DstT);
	CONST UINT64* u64Src = reinterpret_cast<CONST UINT64*>(u8SrcT);

	UINT64 quot = num / sizeof(UINT64);
	for(UINT64 i = 0; i < quot; i++) u64Dst[i] = u64Src[i];
	UINT8 rem = num % sizeof(UINT64);
	UINT8* u8Dst = reinterpret_cast<UINT8*>(u64Dst + quot);
	CONST UINT8* u8Src = reinterpret_cast<CONST UINT8*>(u64Src + quot);
	for(UINT8 i = 0; i < rem; i++) u8Dst[i] = u8Src[i];
	return dst;
}
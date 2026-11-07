// SPDX-License-Identifier: GPL-3.0-or-later

#include <main/defs.hpp>
#include <string.hpp>

bool CompareGUID(EFI_GUID guid1, EFI_GUID guid2)
{
	if(memcmp((VOID*)&guid1, (VOID*)&guid2, sizeof(EFI_GUID)) == 0) return TRUE;

	return FALSE;
}
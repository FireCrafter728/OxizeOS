// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <main/defs.hpp>

namespace BootMgr
{
	class FS
	{
	public:
		EFI_HANDLE GetVolumeHandle(EFI_HANDLE ImageHandle);
		EFI_FILE_PROTOCOL* OpenVolume(EFI_HANDLE VolumeHandle);
		EFI_FILE_PROTOCOL* OpenFile(EFI_FILE_PROTOCOL* volume, CONST CHAR16* path, UINT64 openMode = EFI_FILE_MODE_READ, UINT64 attribs = 0);
		UINT64 ReadFile(EFI_FILE_PROTOCOL* file, VOID* buffer, UINT64 length);
		EFI_STATUS Seek(EFI_FILE_PROTOCOL* file, UINT64 offset);
		UINT64 GetFileSize(EFI_FILE_PROTOCOL* file);
		UINT64 GetFilePosition(EFI_FILE_PROTOCOL* file);
		EFI_STATUS GetLastStatus() { return lastStatus; }
	private:
		EFI_STATUS lastStatus;
	};
}
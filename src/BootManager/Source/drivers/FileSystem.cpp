// SPDX-License-Identifier: GPL-3.0-or-later

#include <drivers/FileSystem.hpp>

#include <main/defs.hpp>
#include <stdio.hpp>

using namespace BootMgr;

EFI_HANDLE FS::GetVolumeHandle(EFI_HANDLE ImageHandle)
{
	if(!ImageHandle) {
		lastStatus = EFI_INVALID_PARAMETER;
		return nullptr;
	}
	
	EFI_LOADED_IMAGE_PROTOCOL* loadedImage = nullptr;

	lastStatus = gSystem->BootServices->OpenProtocol(ImageHandle, &gEfiLoadedImageProtocolGuid, (VOID**)&loadedImage, ImageHandle, nullptr, EFI_OPEN_PROTOCOL_BY_HANDLE_PROTOCOL);

	if(EFI_ERROR(lastStatus)) {
		printf("[BOOTMGR] [FileSystem] [ERROR]: HandleProtocol returned 0x%llX\r\n", lastStatus);
		return nullptr;
	}
	if(!loadedImage) {
		lastStatus = EFI_UNSUPPORTED;
		return nullptr;
	}

	if(!loadedImage->DeviceHandle) {
		lastStatus = EFI_DEVICE_ERROR;
		return nullptr;
	}

	return loadedImage->DeviceHandle;
}

EFI_FILE_PROTOCOL* FS::OpenVolume(EFI_HANDLE VolumeHandle)
{
	if(!VolumeHandle) {
		lastStatus = EFI_INVALID_PARAMETER;
		return nullptr;
	}

	EFI_SIMPLE_FILE_SYSTEM_PROTOCOL* fs = nullptr;
	lastStatus = gSystem->BootServices->HandleProtocol(VolumeHandle, &gEfiSimpleFileSystemProtocolGuid, (VOID**)&fs);

	if(EFI_ERROR(lastStatus)) return nullptr;
	if(!fs) {
		lastStatus = EFI_DEVICE_ERROR;
		return nullptr;
	}

	EFI_FILE_PROTOCOL* root = nullptr;
	lastStatus = fs->OpenVolume(fs, &root);
	return root;
}

EFI_FILE_PROTOCOL* FS::OpenFile(EFI_FILE_PROTOCOL* volume, CONST CHAR16* path, UINT64 openMode, UINT64 attribs)
{
	if(!volume || !path) {
		lastStatus = EFI_INVALID_PARAMETER;
		return nullptr;
	}

	EFI_FILE_PROTOCOL* out = nullptr;
	lastStatus = volume->Open(volume, &out, (CHAR16*)path, openMode, attribs);
	return out;
}

UINT64 FS::ReadFile(EFI_FILE_PROTOCOL* file, VOID* buffer, UINT64 length)
{
	if(!file || !buffer) {
		lastStatus = EFI_INVALID_PARAMETER;
		return 0;
	}

	UINT64 size = length;
	lastStatus = file->Read(file, &size, buffer);
	return size;
}

EFI_STATUS FS::Seek(EFI_FILE_PROTOCOL* file, UINT64 offset)
{
	if(!file) return EFI_INVALID_PARAMETER;

	return file->SetPosition(file, offset);
}

UINT64 FS::GetFileSize(EFI_FILE_PROTOCOL* file)
{
	if(!file) {
		return 0;
		lastStatus = EFI_INVALID_PARAMETER;
	}

	// Save the current position
	UINT64 savedPos = GetFilePosition(file);
	if(EFI_ERROR(lastStatus)) return 0;
	
	// We could use file->GetInfo, but that would be a lot of code and unnecesarry memory allocation, so instead seek to the end of the file and get the file position
	lastStatus = file->SetPosition(file, 0xFFFFFFFFFFFFFFFFULL);
	if(EFI_ERROR(lastStatus)) return 0;

	UINT64 position;
	lastStatus = file->GetPosition(file, &position);

	// Reset the position
	Seek(file, savedPos);

	return position;
}

UINT64 FS::GetFilePosition(EFI_FILE_PROTOCOL* file)
{
	if(!file) {
		return 0;
		lastStatus = EFI_INVALID_PARAMETER;
	}

	UINT64 position;
	lastStatus = file->GetPosition(file, &position);
	return position;
}
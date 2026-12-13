/*
 * ORIGIN OS
 * x86-64 Operating System
 *
 * Copyright (c) 2026 ORIGIN OS Contributors
 *
 * Author:     Parav Sharma (PSOrigins)
 * Contact:    psorigins10@gmail.com
 *
 * Licensed under the Apache License, Version 2.0.
 * See the LICENSE file in the project root for details.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <boot/kernel_loader.h>

#include <elf/elf_loader.h>
#include <uefi/efi_file.h>
#include <uefi/protocols/efi_loaded_image.h>
#include <uefi/protocols/efi_simple_file_system.h>

/*
 * EFI_LOADED_IMAGE_PROTOCOL GUID.
 *
 * This protocol identifies the device from which the current
 * UEFI image was loaded.
 */
static EFI_GUID LoadedImageProtocolGuid = {
    0x5B1B31A1, 0x9562, 0x11D2,
    {0x8E, 0x3F, 0x00, 0xA0, 0xC9, 0x69, 0x72, 0x3B}
};

/*
 * EFI_SIMPLE_FILE_SYSTEM_PROTOCOL GUID.
 *
 * This protocol provides access to the filesystem associated
 * with the loaded image's device.
 */
static EFI_GUID SimpleFileSystemProtocolGuid = {
    0x964E5B22, 0x6459, 0x11D2,
    {0x8E, 0x39, 0x00, 0xA0, 0xC9, 0x69, 0x72, 0x3B}
};

/*
 * Load the kernel ELF image from the filesystem associated with
 * the current UEFI boot device.
 *
 * The function locates the loaded-image and simple-filesystem
 * protocols, opens the kernel file, reads its complete contents
 * into a pool allocation, and passes the image buffer to LoadKernel.
 *
 * The kernel entry point is written only after the ELF loader
 * reports its result.
 */
EFI_STATUS KernelLoadFromBootDevice(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable,
    UINT64 *KernelEntryPoint,
    UINT64 *KernelPhysBase,
    UINT64 *KernelPhysSize
)
{
    if (SystemTable == NULL || SystemTable->BootServices == NULL ||
        KernelEntryPoint == NULL) {
        return EFI_INVALID_PARAMETER;
    }

    *KernelEntryPoint = 0;

    if (KernelPhysBase != NULL) {
        *KernelPhysBase = 0;
    }

    if (KernelPhysSize != NULL) {
        *KernelPhysSize = 0;
    }

    EFI_STATUS Status;
    EFI_LOADED_IMAGE_PROTOCOL *LoadedImage = NULL;
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *FileSystem = NULL;
    EFI_FILE_PROTOCOL *Root = NULL;
    EFI_FILE_PROTOCOL *KernelFile = NULL;
    VOID *KernelBuffer = NULL;
    UINT64 KernelFileSize = 0;

    /*
     * Identify the device associated with the currently executing
     * UEFI image.
     */
    Status = SystemTable->BootServices->HandleProtocol(
        ImageHandle,
        &LoadedImageProtocolGuid,
        (VOID **)&LoadedImage
    );

    if (Status != EFI_SUCCESS) {
        return Status;
    }

    if (LoadedImage == NULL || LoadedImage->DeviceHandle == NULL) {
        return EFI_LOAD_ERROR;
    }

    /*
     * Obtain filesystem access through the device handle reported
     * by EFI_LOADED_IMAGE_PROTOCOL.
     */
    Status = SystemTable->BootServices->HandleProtocol(
        LoadedImage->DeviceHandle,
        &SimpleFileSystemProtocolGuid,
        (VOID **)&FileSystem
    );

    if (Status != EFI_SUCCESS) {
        return Status;
    }

    if (FileSystem == NULL || FileSystem->OpenVolume == NULL) {
        return EFI_UNSUPPORTED;
    }

    /*
     * Open the root directory of the boot device before locating
     * the kernel image.
     */
    Status = FileSystem->OpenVolume(FileSystem, &Root);

    if (Status != EFI_SUCCESS) {
        return Status;
    }

    if (Root == NULL || Root->Open == NULL) {
        if (Root != NULL && Root->Close != NULL) {
            Root->Close(Root);
        }

        return EFI_UNSUPPORTED;
    }

    /*
     * Open the kernel ELF image using its path relative to the
     * filesystem root.
     */
    Status = Root->Open(
        Root,
        &KernelFile,
        L"\\boot\\kernel.elf",
        EFI_FILE_MODE_READ,
        0
    );

    if (Status != EFI_SUCCESS) {
        Root->Close(Root);
        return Status;
    }

    /*
     * Verify the file operations required to determine the file
     * size and retrieve its contents.
     */
    if (KernelFile == NULL || KernelFile->SetPosition == NULL ||
        KernelFile->GetPosition == NULL || KernelFile->Read == NULL) {
        Status = EFI_UNSUPPORTED;
        goto Cleanup;
    }

    /*
     * Seek to the end of the file to determine its size, then
     * restore the file position to the beginning.
     */
    Status = KernelFile->SetPosition(
        KernelFile,
        0xFFFFFFFFFFFFFFFFULL
    );

    if (Status != EFI_SUCCESS) {
        goto Cleanup;
    }

    Status = KernelFile->GetPosition(
        KernelFile,
        &KernelFileSize
    );

    if (Status != EFI_SUCCESS) {
        goto Cleanup;
    }

    Status = KernelFile->SetPosition(KernelFile, 0);

    if (Status != EFI_SUCCESS) {
        goto Cleanup;
    }

    /*
     * Reject empty files and sizes that cannot be represented
     * by the platform's native allocation-size type.
     */
    if (KernelFileSize == 0 || KernelFileSize > (UINT64)(UINTN)-1) {
        Status = EFI_LOAD_ERROR;
        goto Cleanup;
    }

    /*
     * Allocate a buffer large enough to hold the complete kernel
     * file before beginning the read operation.
     */
    Status = SystemTable->BootServices->AllocatePool(
        EfiLoaderData,
        (UINTN)KernelFileSize,
        &KernelBuffer
    );

    if (Status != EFI_SUCCESS) {
        goto Cleanup;
    }

    /*
     * Read until the complete file has been transferred.
     *
     * Read may return fewer bytes than requested, so the operation
     * continues until the accumulated byte count reaches the file size.
     * A successful zero-byte read indicates that no further progress
     * can be made.
     */
    UINTN TotalRead = 0;

    while (TotalRead < (UINTN)KernelFileSize) {
        UINTN BytesToRead = (UINTN)KernelFileSize - TotalRead;

        Status = KernelFile->Read(
            KernelFile,
            &BytesToRead,
            (UINT8 *)KernelBuffer + TotalRead
        );

        if (Status != EFI_SUCCESS) {
            goto Cleanup;
        }

        if (BytesToRead == 0) {
            Status = EFI_LOAD_ERROR;
            goto Cleanup;
        }

        TotalRead += BytesToRead;
    }

    /*
     * Pass the in-memory ELF image to the kernel loader.
     * The loader validates and loads its ELF segments and returns
     * the kernel entry point on success.
     */
    Status = LoadKernelImage(
        SystemTable,
        KernelBuffer,
        TotalRead,
        KernelEntryPoint,
        KernelPhysBase,
        KernelPhysSize
    );

    /*
     * KernelBuffer is intentionally retained. Its allocation remains
     * available through the boot handoff rather than being released
     * before the kernel takes control.
     */

Cleanup:
    /*
     * Close both file handles when their close operations are available.
     * The kernel image buffer is not released here.
     */
    if (KernelFile != NULL && KernelFile->Close != NULL) {
        KernelFile->Close(KernelFile);
    }

    if (Root != NULL && Root->Close != NULL) {
        Root->Close(Root);
    }

    return Status;
}
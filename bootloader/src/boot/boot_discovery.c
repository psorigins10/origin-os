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

#include <boot/boot_discovery.h>
#include <boot/boot_option.h>
#include <uefi/protocols/efi_simple_file_system.h>
#include <uefi/efi_file.h>

/*
 * Maximum buffer size used when reading directory entries.
 */
#define EFI_DIRECTORY_BUFFER_SIZE 1024

/*
 * GUID identifying the EFI Simple File System Protocol.
 *
 * This protocol provides access to filesystem volumes exposed
 * through UEFI device handles.
 */
static EFI_GUID SimpleFileSystemGuid = {
    0x964E5B22,
    0x6459,
    0x11D2,
    {0x8E, 0x39, 0x00, 0xA0, 0xC9, 0x69, 0x72, 0x3B}
};

/**
 * Check whether a filename has an .efi extension.
 *
 * The comparison is case-insensitive and examines only the
 * final four characters of the supplied filename.
 *
 * @param Name Null-terminated filename to inspect.
 *
 * @return TRUE if the filename ends in .efi, otherwise FALSE.
 */
static BOOLEAN HasEfiExtension(
    const CHAR16 *Name
)
{
    UINTN Length = 0;

    while (Name[Length] != 0) {
        Length++;
    }

    if (Length < 4) {
        return FALSE;
    }

    return (
        Name[Length - 4] == L'.' &&
        (Name[Length - 3] == L'e' || Name[Length - 3] == L'E') &&
        (Name[Length - 2] == L'f' || Name[Length - 2] == L'F') &&
        (Name[Length - 1] == L'i' || Name[Length - 1] == L'I')
    );
}

/**
 * Copy a null-terminated UTF-16 string into a bounded destination.
 *
 * The copy stops when the destination capacity is reached,
 * reserving one character for the terminating null code unit.
 *
 * @param Destination Destination character buffer.
 * @param Source      Null-terminated source string.
 * @param Capacity    Destination capacity in CHAR16 elements.
 */
static VOID CopyName(
    CHAR16 *Destination,
    const CHAR16 *Source,
    UINTN Capacity
)
{
    UINTN i = 0;

    while (i + 1 < Capacity && Source[i] != 0) {
        Destination[i] = Source[i];
        i++;
    }

    Destination[i] = 0;
}

/**
 * Scan the EFI/BOOT directory on a filesystem volume.
 *
 * Files with an .efi extension are added to the boot menu until
 * BOOT_MENU_MAX_ENTRIES is reached. Directory entries are read
 * through EFI_FILE_PROTOCOL, and each discovered entry retains
 * the device handle required to locate its filesystem later.
 *
 * @param Root         Open root directory of the filesystem.
 * @param DeviceHandle Handle associated with the filesystem volume.
 * @param Menu         Boot menu receiving discovered applications.
 */
static VOID ScanBootDirectory(
    EFI_FILE_PROTOCOL *Root,
    EFI_HANDLE DeviceHandle,
    BOOT_MENU *Menu
)
{
    if (Menu->Count >= BOOT_MENU_MAX_ENTRIES) {
        return;
    }

    /*
     * Standard directory scanned for fallback EFI applications.
     */
    CHAR16 DirectoryPath[] = {
        '\\', 'E', 'F', 'I', '\\',
        'B', 'O', 'O', 'T', '\\', 0
    };

    EFI_FILE_PROTOCOL *Directory = NULL;

    EFI_STATUS Status = Root->Open(
        Root,
        &Directory,
        DirectoryPath,
        EFI_FILE_MODE_READ,
        0
    );

    if (Status != EFI_SUCCESS || Directory == NULL) {
        return;
    }

    /*
     * Directory->Read() fills this buffer with filesystem metadata.
     * The returned size determines whether an entry was read.
     */
    UINT8 Buffer[EFI_DIRECTORY_BUFFER_SIZE];

    for (;;) {
        UINTN BufferSize = sizeof(Buffer);

        Status = Directory->Read(
            Directory,
            &BufferSize,
            Buffer
        );

        if (Status != EFI_SUCCESS || BufferSize == 0) {
            break;
        }

        EFI_FILE_INFO *FileInfo = (EFI_FILE_INFO *)Buffer;

        /*
         * Ignore directories because this scan records EFI
         * application files rather than traversing subdirectories.
         */
        if (FileInfo->Attribute & EFI_FILE_DIRECTORY) {
            continue;
        }

        /*
         * Only files with the .efi extension are considered
         * bootable application candidates.
         */
        if (!HasEfiExtension(FileInfo->FileName)) {
            continue;
        }

        if (Menu->Count >= BOOT_MENU_MAX_ENTRIES) {
            break;
        }

        BOOT_MENU_ENTRY *Entry = &Menu->Entries[Menu->Count];

        /*
         * Store the filename and directory path in the menu entry.
         * CopyName() ensures both destinations remain terminated.
         */
        CopyName(
            Entry->Name,
            FileInfo->FileName,
            sizeof(Entry->Name) / sizeof(CHAR16)
        );

        CopyName(
            Entry->Path,
            DirectoryPath,
            sizeof(Entry->Path) / sizeof(CHAR16)
        );

        /*
         * Append the filename to the directory path, respecting
         * the fixed capacity of the boot entry's path buffer.
         */
        UINTN PathLength = 0;

        while (Entry->Path[PathLength] != 0) {
            PathLength++;
        }

        UINTN NameLength = 0;

        while (FileInfo->FileName[NameLength] != 0 &&
               PathLength + NameLength + 1 <
               sizeof(Entry->Path) / sizeof(CHAR16)) {

            Entry->Path[PathLength + NameLength] =
                FileInfo->FileName[NameLength];

            NameLength++;
        }

        Entry->Path[PathLength + NameLength] = 0;

        /*
         * Preserve the originating device handle so the boot
         * action can reopen the application from the same volume.
         */
        Entry->DeviceHandle = DeviceHandle;
        Entry->Type = BOOT_ENTRY_EFI_APPLICATION;

        Menu->Count++;
    }

    /*
     * Release the directory handle after enumeration completes.
     */
    Directory->Close(Directory);
}

/**
 * Discover bootable applications from firmware entries and filesystems.
 *
 * Firmware-managed boot options are enumerated first. The function
 * then locates handles exposing the Simple File System Protocol and
 * scans the EFI/BOOT directory on each accessible volume.
 *
 * Filesystem discovery is additive and does not modify firmware
 * boot variables.
 *
 * @param SystemTable Pointer to the UEFI system table.
 * @param Menu        Boot menu receiving discovered entries.
 *
 * @return EFI_SUCCESS when filesystem enumeration completes, or
 *         an EFI error status if filesystem handle enumeration fails.
 */
EFI_STATUS BootDiscoveryScan(
    EFI_SYSTEM_TABLE *SystemTable,
    BOOT_MENU *Menu
)
{
    if (SystemTable == NULL ||
        SystemTable->BootServices == NULL ||
        Menu == NULL) {

        return EFI_INVALID_PARAMETER;
    }

    EFI_STATUS Status;

    /*
     * Firmware-managed entries are discovered first so their
     * existing BootOrder ordering is preserved.
     *
     * Discovery is read-only: this operation does not modify
     * BootOrder or individual Boot#### variables.
     */
    EFI_STATUS FirmwareStatus = BootOptionDiscover(
        SystemTable,
        Menu
    );

    if (FirmwareStatus != EFI_SUCCESS &&
        FirmwareStatus != EFI_NOT_FOUND) {

        /*
         * Continue with filesystem discovery even if firmware
         * boot-option enumeration reports an error.
         */
    }

    EFI_HANDLE *Handles = NULL;
    UINTN HandleCount = 0;

    EFI_BOOT_SERVICES *BootServices =
        SystemTable->BootServices;

    /*
     * Locate all handles that expose the Simple File System Protocol.
     */
    Status = BootServices->LocateHandleBuffer(
        ByProtocol,
        &SimpleFileSystemGuid,
        NULL,
        &HandleCount,
        &Handles
    );

    if (Status != EFI_SUCCESS) {
        return Status;
    }

    /*
     * Inspect each filesystem handle independently.
     *
     * A volume that cannot be opened is skipped so that one
     * inaccessible device does not prevent scanning other volumes.
     */
    for (UINTN i = 0; i < HandleCount; i++) {
        EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *FileSystem = NULL;

        Status = BootServices->HandleProtocol(
            Handles[i],
            &SimpleFileSystemGuid,
            (VOID **)&FileSystem
        );

        if (Status != EFI_SUCCESS || FileSystem == NULL) {
            continue;
        }

        EFI_FILE_PROTOCOL *Root = NULL;

        /*
         * Open the root directory of the current filesystem volume.
         */
        Status = FileSystem->OpenVolume(
            FileSystem,
            &Root
        );

        if (Status != EFI_SUCCESS || Root == NULL) {
            continue;
        }

        /*
         * Search this volume for EFI applications in EFI/BOOT.
         */
        ScanBootDirectory(
            Root,
            Handles[i],
            Menu
        );

        Root->Close(Root);
    }

    /*
     * LocateHandleBuffer() allocates the handle array through
     * UEFI pool services. Release it after all volumes are scanned.
     */
    BootServices->FreePool(Handles);

    return EFI_SUCCESS;
}
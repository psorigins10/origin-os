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

#include <boot/boot_action.h>
#include <uefi/protocols/efi_simple_file_system.h>
#include <uefi/efi_file.h>

/*
 * GUID identifying the EFI Simple File System Protocol.
 *
 * This protocol provides access to filesystem volumes exposed
 * by UEFI firmware.
 */
static EFI_GUID SimpleFileSystemGuid = {
    0x964E5B22,
    0x6459,
    0x11D2,
    {0x8E, 0x39, 0x00, 0xA0, 0xC9, 0x69, 0x72, 0x3B}
};

/*
 * GUID identifying the EFI_FILE_INFO structure.
 *
 * EFI_FILE_PROTOCOL uses this identifier when retrieving
 * metadata about an open file.
 */
static EFI_GUID FileInfoGuid = EFI_FILE_INFO_ID;

/**
 * Request a cold system reset through UEFI Runtime Services.
 *
 * ResetSystem() normally does not return. The fallback return
 * value is retained in case the firmware unexpectedly returns.
 *
 * @param SystemTable Pointer to the UEFI system table.
 *
 * @return EFI_INVALID_PARAMETER if the required interfaces are
 *         unavailable, or EFI_UNSUPPORTED if ResetSystem returns.
 */
EFI_STATUS BootActionReboot(
    EFI_SYSTEM_TABLE *SystemTable
)
{
    if (SystemTable == NULL ||
        SystemTable->RuntimeServices == NULL ||
        SystemTable->RuntimeServices->ResetSystem == NULL) {

        return EFI_INVALID_PARAMETER;
    }

    SystemTable->RuntimeServices->ResetSystem(
        EfiResetCold,
        EFI_SUCCESS,
        0,
        NULL
    );

    return EFI_UNSUPPORTED;
}

/**
 * Request system shutdown through UEFI Runtime Services.
 *
 * ResetSystem() normally does not return. The fallback return
 * value is retained in case the firmware unexpectedly returns.
 *
 * @param SystemTable Pointer to the UEFI system table.
 *
 * @return EFI_INVALID_PARAMETER if the required interfaces are
 *         unavailable, or EFI_UNSUPPORTED if ResetSystem returns.
 */
EFI_STATUS BootActionShutdown(
    EFI_SYSTEM_TABLE *SystemTable
)
{
    if (SystemTable == NULL ||
        SystemTable->RuntimeServices == NULL ||
        SystemTable->RuntimeServices->ResetSystem == NULL) {

        return EFI_INVALID_PARAMETER;
    }

    SystemTable->RuntimeServices->ResetSystem(
        EfiResetShutdown,
        EFI_SUCCESS,
        0,
        NULL
    );

    return EFI_UNSUPPORTED;
}

/**
 * Load and launch an EFI application from a filesystem.
 *
 * The selected file is read into a memory buffer and supplied to
 * LoadImage() through its SourceBuffer argument. This avoids the
 * need to construct a device path for the application manually.
 *
 * The application is started after loading. If it returns control,
 * its image is unloaded and the resources owned by this function
 * are released.
 *
 * @param ParentImageHandle Handle of the calling EFI image.
 * @param DeviceHandle      Handle exposing the target filesystem.
 * @param FilePath          Filesystem path of the EFI application.
 * @param SystemTable       Pointer to the UEFI system table.
 *
 * @return EFI status describing the operation.
 */
EFI_STATUS BootActionLaunch(
    EFI_HANDLE ParentImageHandle,
    EFI_HANDLE DeviceHandle,
    const CHAR16 *FilePath,
    EFI_SYSTEM_TABLE *SystemTable
)
{
    if (ParentImageHandle == NULL ||
        DeviceHandle == NULL ||
        FilePath == NULL ||
        SystemTable == NULL ||
        SystemTable->BootServices == NULL) {

        return EFI_INVALID_PARAMETER;
    }

    EFI_BOOT_SERVICES *BootServices =
        SystemTable->BootServices;

    /*
     * Verify that every Boot Services function used by this
     * operation is available before starting filesystem access.
     */
    if (BootServices->HandleProtocol == NULL ||
        BootServices->AllocatePool == NULL ||
        BootServices->FreePool == NULL ||
        BootServices->LoadImage == NULL ||
        BootServices->StartImage == NULL ||
        BootServices->UnloadImage == NULL) {

        return EFI_UNSUPPORTED;
    }

    EFI_STATUS Status;

    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *FileSystem = NULL;

    EFI_FILE_PROTOCOL *Root = NULL;
    EFI_FILE_PROTOCOL *File = NULL;

    EFI_FILE_INFO *FileInfo = NULL;

    VOID *InfoBuffer = NULL;
    VOID *FileBuffer = NULL;

    EFI_HANDLE ChildImageHandle = NULL;

    UINTN InfoSize = 0;
    UINTN FileSize = 0;

    /*
     * Obtain the Simple File System Protocol associated with
     * the supplied device handle.
     */
    Status = BootServices->HandleProtocol(
        DeviceHandle,
        &SimpleFileSystemGuid,
        (VOID **)&FileSystem
    );

    if (Status != EFI_SUCCESS || FileSystem == NULL) {
        return Status;
    }

    /*
     * Open the root directory of the selected filesystem.
     */
    Status = FileSystem->OpenVolume(
        FileSystem,
        &Root
    );

    if (Status != EFI_SUCCESS || Root == NULL) {
        return Status;
    }

    /*
     * Open the requested EFI application for read access.
     */
    Status = Root->Open(
        Root,
        &File,
        (CHAR16 *)FilePath,
        EFI_FILE_MODE_READ,
        0
    );

    if (Status != EFI_SUCCESS || File == NULL) {
        goto Cleanup;
    }

    /*
     * Query the required EFI_FILE_INFO buffer size.
     *
     * UEFI reports EFI_BUFFER_TOO_SMALL when the supplied buffer
     * is insufficient, allowing the caller to allocate the
     * required amount of memory.
     */
    Status = File->GetInfo(
        File,
        &FileInfoGuid,
        &InfoSize,
        NULL
    );

    if (Status != EFI_BUFFER_TOO_SMALL) {
        goto Cleanup;
    }

    /*
     * Allocate storage for the file metadata returned by GetInfo().
     */
    Status = BootServices->AllocatePool(
        EfiLoaderData,
        InfoSize,
        &InfoBuffer
    );

    if (Status != EFI_SUCCESS) {
        goto Cleanup;
    }

    FileInfo = (EFI_FILE_INFO *)InfoBuffer;

    /*
     * Retrieve the file metadata using the allocated buffer.
     */
    Status = File->GetInfo(
        File,
        &FileInfoGuid,
        &InfoSize,
        FileInfo
    );

    if (Status != EFI_SUCCESS) {
        goto Cleanup;
    }

    /*
     * Reject empty files and file sizes that cannot be represented
     * by the native UINTN type used by the allocation and read APIs.
     */
    if (FileInfo->FileSize == 0 ||
        FileInfo->FileSize > (UINT64)(UINTN)-1) {

        Status = EFI_INVALID_PARAMETER;
        goto Cleanup;
    }

    FileSize = (UINTN)FileInfo->FileSize;

    /*
     * Allocate a buffer large enough to hold the complete
     * EFI application before reading it from the filesystem.
     */
    Status = BootServices->AllocatePool(
        EfiLoaderData,
        FileSize,
        &FileBuffer
    );

    if (Status != EFI_SUCCESS) {
        goto Cleanup;
    }

    /*
     * Read the application into memory.
     *
     * The read operation may return fewer bytes than requested,
     * so continue until the complete file has been read.
     */
    UINTN TotalRead = 0;

    while (TotalRead < FileSize) {
        UINTN Remaining = FileSize - TotalRead;

        Status = File->Read(
            File,
            &Remaining,
            (UINT8 *)FileBuffer + TotalRead
        );

        if (Status != EFI_SUCCESS) {
            goto Cleanup;
        }

        /*
         * A successful read that makes no progress before the
         * expected file size is reached is treated as a load error.
         */
        if (Remaining == 0) {
            Status = EFI_LOAD_ERROR;
            goto Cleanup;
        }

        TotalRead += Remaining;
    }

    /*
     * Load the application from the in-memory source buffer.
     *
     * DevicePath is NULL because the application contents are
     * supplied directly through SourceBuffer and SourceSize.
     */
    Status = BootServices->LoadImage(
        FALSE,
        ParentImageHandle,
        NULL,
        FileBuffer,
        FileSize,
        &ChildImageHandle
    );

    if (Status != EFI_SUCCESS) {
        goto Cleanup;
    }

    /*
     * LoadImage() has consumed the source image data.
     * The temporary file buffer is no longer needed.
     */
    BootServices->FreePool(FileBuffer);
    FileBuffer = NULL;

    /*
     * Transfer control to the loaded EFI application.
     *
     * If the application returns, StartImage() provides its
     * completion status through the returned EFI_STATUS value.
     */
    UINTN ExitDataSize = 0;

    Status = BootServices->StartImage(
        ChildImageHandle,
        &ExitDataSize,
        NULL
    );

    /*
     * The child image has returned, so release its loaded image
     * resources through UnloadImage().
     */
    BootServices->UnloadImage(ChildImageHandle);

    ChildImageHandle = NULL;

Cleanup:

    /*
     * Close open filesystem handles and release any buffers
     * that remain owned by this function.
     */
    if (File != NULL) {
        File->Close(File);
    }

    if (Root != NULL) {
        Root->Close(Root);
    }

    if (InfoBuffer != NULL) {
        BootServices->FreePool(InfoBuffer);
    }

    if (FileBuffer != NULL) {
        BootServices->FreePool(FileBuffer);
    }

    return Status;
}

/**
 * Launch an EFI application using an existing device path.
 *
 * Unlike BootActionLaunch(), this function does not open a file
 * or construct an in-memory source buffer. It passes the supplied
 * device path directly to LoadImage().
 *
 * The caller retains ownership of DevicePath and must keep it
 * valid for the duration of the LoadImage() operation.
 *
 * @param ParentImageHandle Handle of the calling EFI image.
 * @param DevicePath        Device path identifying the EFI image.
 * @param SystemTable       Pointer to the UEFI system table.
 *
 * @return EFI status returned by LoadImage() or StartImage().
 */
EFI_STATUS BootActionLaunchDevicePath(
    EFI_HANDLE ParentImageHandle,
    EFI_DEVICE_PATH_PROTOCOL *DevicePath,
    EFI_SYSTEM_TABLE *SystemTable
)
{
    if (ParentImageHandle == NULL ||
        DevicePath == NULL ||
        SystemTable == NULL ||
        SystemTable->BootServices == NULL) {

        return EFI_INVALID_PARAMETER;
    }

    EFI_BOOT_SERVICES *BootServices =
        SystemTable->BootServices;

    /*
     * Verify that the image lifecycle operations required by
     * this function are available.
     */
    if (BootServices->LoadImage == NULL ||
        BootServices->StartImage == NULL ||
        BootServices->UnloadImage == NULL) {

        return EFI_UNSUPPORTED;
    }

    EFI_HANDLE ChildImageHandle = NULL;

    EFI_STATUS Status = BootServices->LoadImage(
        TRUE,
        ParentImageHandle,
        DevicePath,
        NULL,
        0,
        &ChildImageHandle
    );

    if (Status != EFI_SUCCESS) {
        return Status;
    }

    /*
     * Start the image identified by the supplied device path.
     * Exit data is captured so it can be released if returned.
     */
    UINTN ExitDataSize = 0;
    CHAR16 *ExitData = NULL;

    Status = BootServices->StartImage(
        ChildImageHandle,
        &ExitDataSize,
        &ExitData
    );

    /*
     * StartImage() may return an allocated exit-data buffer.
     * Release it through the UEFI pool allocator when present.
     */
    if (ExitData != NULL && BootServices->FreePool != NULL) {
        BootServices->FreePool(ExitData);
    }

    /*
     * Unload the child image after it returns control.
     */
    (void)BootServices->UnloadImage(ChildImageHandle);

    return Status;
}

/**
 * Request entry into the firmware setup interface on the next boot.
 *
 * This operation uses the UEFI OsIndications global variable.
 * It first checks whether the firmware advertises support for
 * EFI_OS_INDICATIONS_BOOT_TO_FW_UI, then sets that indication
 * and requests a cold reset.
 *
 * This is a firmware-supported request, not a direct invocation
 * of a universal setup-screen function. BootOrder and Boot####
 * variables are not modified by this function.
 *
 * @param SystemTable Pointer to the UEFI system table.
 *
 * @return EFI status from the variable operations, or
 *         EFI_UNSUPPORTED if the required operation is unavailable
 *         or ResetSystem() unexpectedly returns.
 */
EFI_STATUS BootActionFirmwareSettings(
    EFI_SYSTEM_TABLE *SystemTable
)
{
    /*
     * GUID for UEFI global variables, including OsIndications.
     */
    static EFI_GUID GlobalVariableGuid = {
        0x8BE4DF61,
        0x93CA,
        0x11D2,
        {0xAA, 0x0D, 0x00, 0xE0, 0x98, 0x03, 0x2B, 0x8C}
    };

    CHAR16 SupportedName[] = L"OsIndicationsSupported";
    CHAR16 IndicationsName[] = L"OsIndications";

    UINT64 Supported = 0;
    UINT64 Indications = 0;

    UINTN Size = sizeof(UINT64);
    UINT32 Attributes = 0;

    /*
     * Both variable access services are required to determine
     * firmware support and request the setup interface.
     */
    if (SystemTable == NULL ||
        SystemTable->RuntimeServices == NULL ||
        SystemTable->RuntimeServices->GetVariable == NULL ||
        SystemTable->RuntimeServices->SetVariable == NULL) {

        return EFI_UNSUPPORTED;
    }

    /*
     * Read the firmware-advertised OsIndications capabilities.
     */
    EFI_STATUS Status = SystemTable->RuntimeServices->GetVariable(
        SupportedName,
        &GlobalVariableGuid,
        NULL,
        &Size,
        &Supported
    );

    if (Status != EFI_SUCCESS) {
        return Status;
    }

    /*
     * EFI_OS_INDICATIONS_BOOT_TO_FW_UI is bit zero.
     * Do not request the operation unless firmware advertises support.
     */
    if ((Supported & 1ULL) == 0) {
        return EFI_UNSUPPORTED;
    }

    /*
     * Retrieve the current OsIndications value so existing
     * indication bits can be preserved.
     */
    Size = sizeof(UINT64);

    Status = SystemTable->RuntimeServices->GetVariable(
        IndicationsName,
        &GlobalVariableGuid,
        &Attributes,
        &Size,
        &Indications
    );

    if (Status != EFI_SUCCESS && Status != EFI_NOT_FOUND) {
        return Status;
    }

    /*
     * Set the request bit without clearing other indication bits.
     */
    Indications |= 1ULL;

    /*
     * Store the variable with non-volatile, boot-service, and
     * runtime access attributes.
     */
    Attributes = 7;

    Status = SystemTable->RuntimeServices->SetVariable(
        IndicationsName,
        &GlobalVariableGuid,
        Attributes,
        sizeof(Indications),
        &Indications
    );

    if (Status != EFI_SUCCESS) {
        return Status;
    }

    /*
     * Apply the firmware request by performing a cold reset.
     * If ResetSystem() returns unexpectedly, report unsupported.
     */
    if (SystemTable->RuntimeServices->ResetSystem != NULL) {
        SystemTable->RuntimeServices->ResetSystem(
            EfiResetCold,
            EFI_SUCCESS,
            0,
            NULL
        );
    }

    return EFI_UNSUPPORTED;
}
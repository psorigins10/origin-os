#include <boot/boot_action.h>
#include <uefi/protocols/efi_simple_file_system.h>
#include <uefi/efi_file.h>

/*
 * GUID identifying the EFI Simple File System Protocol.
 */
static EFI_GUID SimpleFileSystemGuid = {
    0x964E5B22,
    0x6459,
    0x11D2,
    {0x8E, 0x39, 0x00, 0xA0, 0xC9, 0x69, 0x72, 0x3B}
};


/*
 * GUID identifying EFI_FILE_INFO.
 */
static EFI_GUID FileInfoGuid = EFI_FILE_INFO_ID;


/*
 * Reboots the system using the UEFI Runtime Services.
 */
EFI_STATUS BootActionReboot(EFI_SYSTEM_TABLE *SystemTable)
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


/*
 * Shuts down the system using the UEFI Runtime Services.
 */
EFI_STATUS BootActionShutdown(EFI_SYSTEM_TABLE *SystemTable)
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


/*
 * Loads and launches an EFI application from a filesystem.
 *
 * The application is read into memory and passed to LoadImage()
 * through its SourceBuffer parameter.
 *
 * This avoids manually constructing an EFI device path.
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
     * Retrieve the Simple File System Protocol.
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
     * Open the filesystem root.
     */
    Status = FileSystem->OpenVolume(
        FileSystem,
        &Root
    );

    if (Status != EFI_SUCCESS || Root == NULL) {
        return Status;
    }

    /*
     * Open the selected EFI application.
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
     * First GetInfo call determines the required buffer size.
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
     * Allocate memory for EFI_FILE_INFO.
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
     * Retrieve the actual file information.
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

    if (FileInfo->FileSize == 0 ||
        FileInfo->FileSize > (UINT64)(UINTN)-1) {
        Status = EFI_INVALID_PARAMETER;
        goto Cleanup;
    }

    FileSize = (UINTN)FileInfo->FileSize;

    /*
     * Allocate memory for the EFI application.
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
     * Read the complete EFI application into memory.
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

        if (Remaining == 0) {
            Status = EFI_LOAD_ERROR;
            goto Cleanup;
        }

        TotalRead += Remaining;
    }

    /*
     * Load the application into memory.
     *
     * DevicePath is NULL because SourceBuffer is provided.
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
     * The image has been loaded. Its source buffer is no longer needed.
     */
    BootServices->FreePool(FileBuffer);
    FileBuffer = NULL;

    /*
     * Start the loaded EFI application.
     */
    UINTN ExitDataSize = 0;

    Status = BootServices->StartImage(
        ChildImageHandle,
        &ExitDataSize,
        NULL
    );

    /*
     * If the application returns, unload its image.
     */
    BootServices->UnloadImage(ChildImageHandle);

    ChildImageHandle = NULL;

Cleanup:

    /*
     * Release any resources that remain allocated.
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


/*
 * Launch a registered UEFI boot option using its original device path.
 * The caller owns DevicePath and keeps it alive through LoadImage().
 */
EFI_STATUS BootActionLaunchDevicePath(
    EFI_HANDLE ParentImageHandle,
    EFI_DEVICE_PATH_PROTOCOL *DevicePath,
    EFI_SYSTEM_TABLE *SystemTable
)
{
    if (ParentImageHandle == NULL || DevicePath == NULL ||
        SystemTable == NULL || SystemTable->BootServices == NULL) {
        return EFI_INVALID_PARAMETER;
    }

    EFI_BOOT_SERVICES *BootServices = SystemTable->BootServices;
    if (BootServices->LoadImage == NULL ||
        BootServices->StartImage == NULL ||
        BootServices->UnloadImage == NULL) {
        return EFI_UNSUPPORTED;
    }

    EFI_HANDLE ChildImageHandle = NULL;
    EFI_STATUS Status = BootServices->LoadImage(
        TRUE, ParentImageHandle, DevicePath, NULL, 0, &ChildImageHandle
    );
    if (Status != EFI_SUCCESS) return Status;

    UINTN ExitDataSize = 0;
    CHAR16 *ExitData = NULL;
    Status = BootServices->StartImage(
        ChildImageHandle, &ExitDataSize, &ExitData
    );

    if (ExitData != NULL && BootServices->FreePool != NULL) {
        BootServices->FreePool(ExitData);
    }

    (void)BootServices->UnloadImage(ChildImageHandle);
    return Status;
}


#include <boot/boot_discovery.h>
#include <boot/boot_option.h>
#include <uefi/protocols/efi_simple_file_system.h>
#include <uefi/efi_file.h>

#define EFI_DIRECTORY_BUFFER_SIZE 1024

static EFI_GUID SimpleFileSystemGuid = {
    0x964E5B22,
    0x6459,
    0x11D2,
    {0x8E, 0x39, 0x00, 0xA0, 0xC9, 0x69, 0x72, 0x3B}
};

static BOOLEAN HasEfiExtension(const CHAR16 *Name)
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

static VOID CopyName(CHAR16 *Destination, const CHAR16 *Source, UINTN Capacity)
{
    UINTN i = 0;

    while (i + 1 < Capacity && Source[i] != 0) {
        Destination[i] = Source[i];
        i++;
    }

    Destination[i] = 0;
}

static VOID ScanBootDirectory(
    EFI_FILE_PROTOCOL *Root,
    EFI_HANDLE DeviceHandle,
    BOOT_MENU *Menu
)
{
    if (Menu->Count >= BOOT_MENU_MAX_ENTRIES) {
        return;
    }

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

        if (FileInfo->Attribute & EFI_FILE_DIRECTORY) {
            continue;
        }

        if (!HasEfiExtension(FileInfo->FileName)) {
            continue;
        }

        if (Menu->Count >= BOOT_MENU_MAX_ENTRIES) {
            break;
        }

        BOOT_MENU_ENTRY *Entry = &Menu->Entries[Menu->Count];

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
        Entry->DeviceHandle = DeviceHandle;
        Entry->Type = BOOT_ENTRY_EFI_APPLICATION;

        Menu->Count++;
    }

    Directory->Close(Directory);
}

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
     * Firmware-managed entries are authoritative and are read first in
     * BootOrder. Enumeration is read-only: no Boot####/BootOrder writes.
     */
    EFI_STATUS FirmwareStatus = BootOptionDiscover(SystemTable, Menu);
    if (FirmwareStatus != EFI_SUCCESS &&
        FirmwareStatus != EFI_NOT_FOUND) {
        /* Keep filesystem discovery available if NVRAM is malformed. */
    }

    EFI_HANDLE *Handles = NULL;
    UINTN HandleCount = 0;

    EFI_BOOT_SERVICES *BootServices =
        SystemTable->BootServices;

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

        Status = FileSystem->OpenVolume(
            FileSystem,
            &Root
        );

        if (Status != EFI_SUCCESS || Root == NULL) {
            continue;
        }

        ScanBootDirectory(Root, Handles[i], Menu);

        Root->Close(Root);
    }

    BootServices->FreePool(Handles);

    return EFI_SUCCESS;
}

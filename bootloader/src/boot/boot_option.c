#include <boot/boot_option.h>

/*
 * UEFI global-variable namespace:
 * 8BE4DF61-93CA-11D2-AA0D-00E098032B8C
 */
static EFI_GUID GlobalVariableGuid = {
    0x8BE4DF61, 0x93CA, 0x11D2,
    {0xAA, 0x0D, 0x00, 0xE0, 0x98, 0x03, 0x2B, 0x8C}
};

#define BOOT_OPTION_MAX_BYTES (1024u * 1024u)

static UINT16 ReadU16(const UINT8 *Bytes)
{
    return (UINT16)(Bytes[0] | ((UINT16)Bytes[1] << 8));
}

static UINT32 ReadU32(const UINT8 *Bytes)
{
    return (UINT32)Bytes[0] |
           ((UINT32)Bytes[1] << 8) |
           ((UINT32)Bytes[2] << 16) |
           ((UINT32)Bytes[3] << 24);
}

static VOID CopyDescription(
    CHAR16 *Destination,
    UINTN Capacity,
    const UINT8 *Source,
    UINTN SourceBytes
)
{
    UINTN Count = SourceBytes / sizeof(CHAR16);
    UINTN i = 0;

    while (i + 1 < Capacity && i < Count) {
        CHAR16 Ch = (CHAR16)ReadU16(Source + i * 2);
        if (Ch == 0) break;
        Destination[i] = Ch;
        i++;
    }
    Destination[i] = 0;
}

static BOOLEAN IsValidDevicePath(const UINT8 *Path, UINTN Size)
{
    UINTN Offset = 0;

    while (Offset + 4 <= Size) {
        UINT8 Type = Path[Offset];
        UINT8 SubType = Path[Offset + 1];
        UINTN NodeLength = ReadU16(Path + Offset + 2);

        if (NodeLength < 4 || NodeLength > Size - Offset) {
            return FALSE;
        }

        if (Type == 0x7F && SubType == 0xFF) {
            return NodeLength == 4 && Offset + NodeLength == Size;
        }

        Offset += NodeLength;
    }

    return FALSE;
}

static EFI_STATUS ReadVariable(
    EFI_SYSTEM_TABLE *SystemTable,
    CHAR16 *Name,
    VOID **Data,
    UINTN *DataSize
)
{
    EFI_STATUS Status;
    UINTN Size = 0;
    VOID *Buffer = NULL;

    *Data = NULL;
    *DataSize = 0;

    Status = SystemTable->RuntimeServices->GetVariable(
        Name, &GlobalVariableGuid, NULL, &Size, NULL
    );

    if (Status != EFI_BUFFER_TOO_SMALL || Size == 0 ||
        Size > BOOT_OPTION_MAX_BYTES) {
        return Status == EFI_SUCCESS ? EFI_NOT_FOUND : Status;
    }

    Status = SystemTable->BootServices->AllocatePool(
        EfiLoaderData, Size, &Buffer
    );
    if (Status != EFI_SUCCESS) return Status;

    Status = SystemTable->RuntimeServices->GetVariable(
        Name, &GlobalVariableGuid, NULL, &Size, Buffer
    );
    if (Status != EFI_SUCCESS) {
        SystemTable->BootServices->FreePool(Buffer);
        return Status;
    }

    *Data = Buffer;
    *DataSize = Size;
    return EFI_SUCCESS;
}

static VOID MakeBootVariableName(UINT16 Number, CHAR16 Name[9])
{
    static const CHAR16 Hex[] = L"0123456789ABCDEF";

    Name[0] = L'B'; Name[1] = L'o'; Name[2] = L'o'; Name[3] = L't';
    Name[4] = Hex[(Number >> 12) & 0xF];
    Name[5] = Hex[(Number >> 8) & 0xF];
    Name[6] = Hex[(Number >> 4) & 0xF];
    Name[7] = Hex[Number & 0xF];
    Name[8] = 0;
}

static EFI_STATUS AppendBootOption(
    EFI_SYSTEM_TABLE *SystemTable,
    UINT16 Number,
    BOOT_MENU *Menu
)
{
    CHAR16 VariableName[9];
    VOID *Data = NULL;
    UINTN Size = 0;
    EFI_STATUS Status;

    if (Menu->Count >= BOOT_MENU_MAX_ENTRIES) return EFI_SUCCESS;

    MakeBootVariableName(Number, VariableName);
    Status = ReadVariable(SystemTable, VariableName, &Data, &Size);
    if (Status != EFI_SUCCESS) return Status;

    /*
     * EFI_LOAD_OPTION fixed prefix is Attributes (4) + FilePathListLength (2),
     * followed by a NUL-terminated CHAR16 description, device path bytes,
     * then optional data. Parse bytewise to avoid alignment assumptions.
     */
    if (Size < 8) {
        Status = EFI_LOAD_ERROR;
        goto Done;
    }

    UINTN DescriptionOffset = 6;
    UINTN DescriptionEnd = DescriptionOffset;

    while (DescriptionEnd + 1 < Size) {
        if (ReadU16((UINT8 *)Data + DescriptionEnd) == 0) break;
        DescriptionEnd += 2;
    }

    if (DescriptionEnd + 1 >= Size) {
        Status = EFI_LOAD_ERROR;
        goto Done;
    }

    UINTN PathLengthOffset = DescriptionEnd + 2;
    if (PathLengthOffset + 2 > Size) {
        Status = EFI_LOAD_ERROR;
        goto Done;
    }

    UINTN PathLength = ReadU16((UINT8 *)Data + PathLengthOffset);
    UINTN PathOffset = PathLengthOffset + 2;

    if (PathLength == 0 || PathLength > Size - PathOffset ||
        !IsValidDevicePath((UINT8 *)Data + PathOffset, PathLength)) {
        Status = EFI_LOAD_ERROR;
        goto Done;
    }

    BOOT_MENU_ENTRY *Entry = &Menu->Entries[Menu->Count];
    UINTN NameBytes = DescriptionEnd - DescriptionOffset;
    CopyDescription(Entry->Name, 64,
        (UINT8 *)Data + DescriptionOffset, NameBytes);

    if (Entry->Name[0] == 0) {
        Status = EFI_LOAD_ERROR;
        goto Done;
    }

    Status = SystemTable->BootServices->AllocatePool(
        EfiLoaderData, PathLength, (VOID **)&Entry->DevicePath
    );
    if (Status != EFI_SUCCESS) goto Done;

    SystemTable->BootServices->CopyMem(
        Entry->DevicePath,
        (UINT8 *)Data + PathOffset,
        PathLength
    );

    Entry->DevicePathSize = PathLength;
    Entry->DeviceHandle = NULL;
    Entry->Path[0] = 0;
    Entry->Type = BOOT_ENTRY_FIRMWARE;
    Entry->BootNumber = Number;
    Menu->Count++;
    Status = EFI_SUCCESS;

Done:
    SystemTable->BootServices->FreePool(Data);
    return Status;
}

EFI_STATUS BootOptionDiscover(
    EFI_SYSTEM_TABLE *SystemTable,
    BOOT_MENU *Menu
)
{
    if (SystemTable == NULL || Menu == NULL ||
        SystemTable->BootServices == NULL ||
        SystemTable->RuntimeServices == NULL ||
        SystemTable->RuntimeServices->GetVariable == NULL ||
        SystemTable->BootServices->AllocatePool == NULL ||
        SystemTable->BootServices->FreePool == NULL ||
        SystemTable->BootServices->CopyMem == NULL) {
        return EFI_INVALID_PARAMETER;
    }

    CHAR16 BootOrderName[] = L"BootOrder";
    VOID *OrderData = NULL;
    UINTN OrderSize = 0;
    EFI_STATUS Status = ReadVariable(
        SystemTable, BootOrderName, &OrderData, &OrderSize
    );

    if (Status != EFI_SUCCESS) return Status;
    if ((OrderSize % sizeof(UINT16)) != 0) {
        SystemTable->BootServices->FreePool(OrderData);
        return EFI_LOAD_ERROR;
    }

    UINTN Count = OrderSize / sizeof(UINT16);
    for (UINTN i = 0; i < Count && Menu->Count < BOOT_MENU_MAX_ENTRIES; i++) {
        UINT16 Number = ReadU16((UINT8 *)OrderData + i * 2);
        EFI_STATUS EntryStatus = AppendBootOption(
            SystemTable, Number, Menu
        );

        /* A stale/unavailable Boot#### entry must not hide later entries. */
        (void)EntryStatus;
    }

    SystemTable->BootServices->FreePool(OrderData);
    return EFI_SUCCESS;
}

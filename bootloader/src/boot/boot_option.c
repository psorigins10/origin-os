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

#include <boot/boot_option.h>

/*
 * UEFI global-variable namespace GUID.
 *
 * BootOrder and Boot#### variables are stored in this namespace.
 */
static EFI_GUID GlobalVariableGuid = {
    0x8BE4DF61, 0x93CA, 0x11D2,
    {0xAA, 0x0D, 0x00, 0xE0, 0x98, 0x03, 0x2B, 0x8C}
};

#define BOOT_OPTION_MAX_BYTES (1024u * 1024u)

/*
 * Decode a little-endian 16-bit integer from a byte buffer.
 *
 * Bytewise access avoids alignment assumptions when parsing
 * firmware variable data.
 */
static UINT16 ReadU16(const UINT8 *Bytes)
{
    return (UINT16)(Bytes[0] | ((UINT16)Bytes[1] << 8));
}

/*
 * Decode a little-endian 32-bit integer from a byte buffer.
 */
static UINT32 ReadU32(const UINT8 *Bytes)
{
    return (UINT32)Bytes[0] |
           ((UINT32)Bytes[1] << 8) |
           ((UINT32)Bytes[2] << 16) |
           ((UINT32)Bytes[3] << 24);
}

/*
 * Copy a UTF-16 description from a byte buffer into a CHAR16 buffer.
 *
 * SourceBytes bounds the input independently of the destination
 * capacity. The destination is always terminated when Capacity
 * is nonzero.
 */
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

        if (Ch == 0) {
            break;
        }

        Destination[i] = Ch;
        i++;
    }

    Destination[i] = 0;
}

/*
 * Validate a serialized UEFI device path.
 *
 * Each device-path node begins with a four-byte header containing
 * its type, subtype, and length. The path must terminate with an
 * end-entire node occupying the final four bytes.
 */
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

/*
 * Read a UEFI runtime variable into a pool-allocated buffer.
 *
 * The initial GetVariable call obtains the required buffer size.
 * A second call retrieves the variable contents after allocation.
 *
 * The maximum-size limit prevents unexpectedly large firmware
 * variables from causing unbounded pool allocations.
 */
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

    if (Status != EFI_SUCCESS) {
        return Status;
    }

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

/*
 * Construct the firmware variable name for a Boot#### entry.
 *
 * The boot number is represented by four uppercase hexadecimal
 * digits following the "Boot" prefix.
 */
static VOID MakeBootVariableName(UINT16 Number, CHAR16 Name[9])
{
    static const CHAR16 Hex[] = L"0123456789ABCDEF";

    Name[0] = L'B';
    Name[1] = L'o';
    Name[2] = L'o';
    Name[3] = L't';
    Name[4] = Hex[(Number >> 12) & 0xF];
    Name[5] = Hex[(Number >> 8) & 0xF];
    Name[6] = Hex[(Number >> 4) & 0xF];
    Name[7] = Hex[Number & 0xF];
    Name[8] = 0;
}

/*
 * Parse and append one firmware boot option to the boot menu.
 *
 * A valid entry must contain an enabled EFI_LOAD_OPTION header,
 * a terminated UTF-16 description, and a structurally valid
 * device-path list.
 *
 * Optional load-option data is not interpreted by this function.
 */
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

    if (Menu->Count >= BOOT_MENU_MAX_ENTRIES) {
        return EFI_SUCCESS;
    }

    MakeBootVariableName(Number, VariableName);

    Status = ReadVariable(SystemTable, VariableName, &Data, &Size);

    if (Status != EFI_SUCCESS) {
        return Status;
    }

    /*
     * EFI_LOAD_OPTION fixed prefix:
     *   Attributes          UINT32
     *   FilePathListLength  UINT16
     *
     * The prefix is followed by a NUL-terminated CHAR16 description,
     * the device-path list, and optional load-option data.
     *
     * Parse fields bytewise to avoid alignment assumptions.
     */
    if (Size < 8) {
        Status = EFI_LOAD_ERROR;
        goto Done;
    }

    UINTN DescriptionOffset = 6;
    UINTN DescriptionEnd = DescriptionOffset;

    while (DescriptionEnd + 1 < Size) {
        if (ReadU16((UINT8 *)Data + DescriptionEnd) == 0) {
            break;
        }

        DescriptionEnd += 2;
    }

    if (DescriptionEnd + 1 >= Size) {
        Status = EFI_LOAD_ERROR;
        goto Done;
    }

    /* FilePathListLength is stored in the fixed six-byte header. */
    UINTN PathLength = ReadU16((UINT8 *)Data + 4);
    UINTN PathOffset = DescriptionEnd + 2;

    if ((ReadU32((UINT8 *)Data) & 1u) == 0 ||
        PathLength == 0 ||
        PathLength > Size - PathOffset ||
        !IsValidDevicePath((UINT8 *)Data + PathOffset, PathLength)) {
        Status = EFI_LOAD_ERROR;
        goto Done;
    }

    BOOT_MENU_ENTRY *Entry = &Menu->Entries[Menu->Count];

    UINTN NameBytes = DescriptionEnd - DescriptionOffset;

    CopyDescription(
        Entry->Name,
        64,
        (UINT8 *)Data + DescriptionOffset,
        NameBytes
    );

    if (Entry->Name[0] == 0) {
        Status = EFI_LOAD_ERROR;
        goto Done;
    }

    Status = SystemTable->BootServices->AllocatePool(
        EfiLoaderData,
        PathLength,
        (VOID **)&Entry->DevicePath
    );

    if (Status != EFI_SUCCESS) {
        goto Done;
    }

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

/*
 * Discover firmware boot entries using the BootOrder variable.
 *
 * BootOrder defines the sequence of Boot#### variables to inspect.
 * Entries that cannot be read or parsed are skipped so that one
 * stale firmware entry does not prevent discovery of later entries.
 */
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
        SystemTable,
        BootOrderName,
        &OrderData,
        &OrderSize
    );

    if (Status != EFI_SUCCESS) {
        return Status;
    }

    if ((OrderSize % sizeof(UINT16)) != 0) {
        SystemTable->BootServices->FreePool(OrderData);
        return EFI_LOAD_ERROR;
    }

    UINTN Count = OrderSize / sizeof(UINT16);

    for (UINTN i = 0;
         i < Count && Menu->Count < BOOT_MENU_MAX_ENTRIES;
         i++) {
        UINT16 Number = ReadU16((UINT8 *)OrderData + i * 2);

        EFI_STATUS EntryStatus = AppendBootOption(
            SystemTable,
            Number,
            Menu
        );

        /*
         * A missing, stale, or malformed Boot#### entry does not
         * prevent subsequent entries in BootOrder from being checked.
         */
        (void)EntryStatus;
    }

    SystemTable->BootServices->FreePool(OrderData);

    return EFI_SUCCESS;
}
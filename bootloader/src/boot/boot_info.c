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

#include <boot/boot_info.h>

/*
 * GUIDs of the firmware tables and protocols read below.
 */
static const EFI_GUID Acpi20Guid = {
    0x8868E871, 0xE4F1, 0x11D3,
    {0xBC, 0x22, 0x00, 0x80, 0xC7, 0x3C, 0x88, 0x81}
};

static const EFI_GUID Acpi10Guid = {
    0xEB9D2D30, 0x2D88, 0x11D3,
    {0x9A, 0x16, 0x00, 0x90, 0x27, 0x3F, 0xC1, 0x4D}
};

static const EFI_GUID Smbios3Guid = {
    0xF2FD1544, 0x9794, 0x4A2C,
    {0x99, 0x2E, 0xE5, 0xBB, 0xCF, 0x20, 0xE3, 0x94}
};

static const EFI_GUID SmbiosGuid = {
    0xEB9D2D31, 0x2D88, 0x11D3,
    {0x9A, 0x16, 0x00, 0x90, 0x27, 0x3F, 0xC1, 0x4D}
};

static EFI_GUID GlobalVariableGuid = {
    0x8BE4DF61, 0x93CA, 0x11D2,
    {0xAA, 0x0D, 0x00, 0xE0, 0x98, 0x03, 0x2B, 0x8C}
};

static EFI_GUID RngProtocolGuid = {
    0x3152BCA5, 0xEADE, 0x433D,
    {0x86, 0x2E, 0xC0, 0x1C, 0xDC, 0x29, 0x1F, 0x44}
};

/*
 * Minimal view of EFI_RNG_PROTOCOL. Only GetRNG is used; GetInfo is
 * kept so the member order matches the protocol.
 */
typedef struct _ORIGIN_EFI_RNG ORIGIN_EFI_RNG;

struct _ORIGIN_EFI_RNG {
    VOID *GetInfo;
    EFI_STATUS (EFIAPI *GetRNG)(
        ORIGIN_EFI_RNG *This,
        EFI_GUID *Algorithm,
        UINTN ValueLength,
        UINT8 *Value
    );
};

static BOOLEAN GuidEqual(const EFI_GUID *A, const EFI_GUID *B)
{
    if (A->Data1 != B->Data1 || A->Data2 != B->Data2 ||
        A->Data3 != B->Data3) {
        return FALSE;
    }

    for (UINTN i = 0; i < 8; i++) {
        if (A->Data4[i] != B->Data4[i]) {
            return FALSE;
        }
    }

    return TRUE;
}

/*
 * Find a configuration table by GUID. Returns NULL when absent.
 */
static VOID *FindConfigTable(
    EFI_SYSTEM_TABLE *SystemTable,
    const EFI_GUID *Guid
)
{
    EFI_CONFIGURATION_TABLE *Table = SystemTable->ConfigurationTable;

    if (Table == NULL) {
        return NULL;
    }

    for (UINTN i = 0; i < SystemTable->NumberOfTableEntries; i++) {
        if (GuidEqual(&Table[i].VendorGuid, Guid)) {
            return Table[i].VendorTable;
        }
    }

    return NULL;
}

static void ClearBytes(VOID *Memory, UINTN Size)
{
    volatile UINT8 *Bytes = (volatile UINT8 *)Memory;

    for (UINTN i = 0; i < Size; i++) {
        Bytes[i] = 0;
    }
}

/*
 * Copy a UTF-16 string into a bounded ASCII buffer. Characters outside
 * printable ASCII become '?'. The result is always NUL-terminated.
 */
static void CopyAscii(char *Out, UINTN Capacity, const CHAR16 *In)
{
    UINTN i = 0;

    if (In != NULL) {
        for (; In[i] != 0 && i + 1 < Capacity; i++) {
            Out[i] = (In[i] >= 0x20 && In[i] < 0x7F) ? (char)In[i] : '?';
        }
    }

    Out[i] = '\0';
}

static void CopyText(char *Out, UINTN Capacity, const char *In)
{
    UINTN i = 0;

    for (; In[i] != '\0' && i + 1 < Capacity; i++) {
        Out[i] = In[i];
    }

    Out[i] = '\0';
}

/*
 * Read the Secure Boot state. Absence of the variable means the
 * firmware has no Secure Boot support, which is reported as disabled.
 */
static BOOLEAN ReadSecureBoot(EFI_SYSTEM_TABLE *SystemTable)
{
    UINT8 Value = 0;
    UINTN Size = sizeof(Value);

    if (SystemTable->RuntimeServices == NULL ||
        SystemTable->RuntimeServices->GetVariable == NULL) {
        return FALSE;
    }

    EFI_STATUS Status = SystemTable->RuntimeServices->GetVariable(
        L"SecureBoot",
        &GlobalVariableGuid,
        NULL,
        &Size,
        &Value
    );

    return (Status == EFI_SUCCESS && Value == 1) ? TRUE : FALSE;
}

/*
 * Ask the firmware RNG for entropy. Returns TRUE only when the full
 * seed came from the firmware; the buffer is left zeroed otherwise so
 * that no weak value can be mistaken for a random one.
 */
static BOOLEAN ReadRng(EFI_SYSTEM_TABLE *SystemTable, UINT8 *Seed)
{
    ORIGIN_EFI_RNG *Rng = NULL;

    EFI_STATUS Status = SystemTable->BootServices->LocateProtocol(
        &RngProtocolGuid,
        NULL,
        (VOID **)&Rng
    );

    if (Status != EFI_SUCCESS || Rng == NULL || Rng->GetRNG == NULL) {
        return FALSE;
    }

    Status = Rng->GetRNG(Rng, NULL, ORIGIN_BOOT_RNG_SEED_SIZE, Seed);

    if (Status != EFI_SUCCESS) {
        ClearBytes(Seed, ORIGIN_BOOT_RNG_SEED_SIZE);
        return FALSE;
    }

    return TRUE;
}

/**
 * Create and fill the kernel boot information structure.
 *
 * See boot_info.h for the contract. The structure is allocated from
 * EfiLoaderData so the memory stays reserved in the final memory map
 * until the kernel decides to reclaim it.
 */
EFI_STATUS BootInfoCreate(
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    const BOOT_INFO_PARAMS *Params,
    ORIGIN_BOOT_INFO **BootInfo
)
{
    if (SystemTable == NULL ||
        SystemTable->BootServices == NULL ||
        Params == NULL ||
        BootInfo == NULL) {

        return EFI_INVALID_PARAMETER;
    }

    *BootInfo = NULL;

    ORIGIN_BOOT_INFO *Info = NULL;

    EFI_STATUS Status = SystemTable->BootServices->AllocatePool(
        EfiLoaderData,
        sizeof(ORIGIN_BOOT_INFO),
        (VOID **)&Info
    );

    if (Status != EFI_SUCCESS) {
        return Status;
    }

    /* Zero everything first so padding and unset fields are defined. */
    ClearBytes(Info, sizeof(ORIGIN_BOOT_INFO));

    /* Protocol and bootloader identity. */
    Info->magic = ORIGIN_BOOT_MAGIC;

    Info->boot_protocol_major = ORIGIN_BOOT_PROTOCOL_MAJOR;
    Info->boot_protocol_minor = ORIGIN_BOOT_PROTOCOL_MINOR;

    Info->bootloader_major = ORIGIN_BOOTLOADER_MAJOR;
    Info->bootloader_minor = ORIGIN_BOOTLOADER_MINOR;

    Info->struct_size = (uint32_t)sizeof(ORIGIN_BOOT_INFO);
    Info->flags = ORIGIN_BOOT_FLAG_UEFI;

    CopyText(Info->bootloader_name, ORIGIN_BOOT_NAME_SIZE, "ORIGIN BOOT");

    /* Boot mode chosen in the menu. */
    Info->boot_mode = Params->BootMode == ORIGIN_BOOT_MODE_DEBUG
        ? ORIGIN_BOOT_MODE_DEBUG
        : ORIGIN_BOOT_MODE_NORMAL;

    if (Info->boot_mode == ORIGIN_BOOT_MODE_DEBUG) {
        Info->flags |= ORIGIN_BOOT_FLAG_DEBUG;
    }

    /*
     * Command line. It mirrors the boot mode so a kernel (or a human
     * reading a log) sees the same decision in text form.
     */
    {
        static const char NormalLine[] = "boot=normal";
        static const char DebugLine[]  = "boot=debug";

        const char *Line = Info->boot_mode == ORIGIN_BOOT_MODE_DEBUG
            ? DebugLine
            : NormalLine;

        UINTN Size = Info->boot_mode == ORIGIN_BOOT_MODE_DEBUG
            ? sizeof(DebugLine)
            : sizeof(NormalLine);

        char *Buffer = NULL;

        if (SystemTable->BootServices->AllocatePool(
                EfiLoaderData, Size, (VOID **)&Buffer
            ) == EFI_SUCCESS && Buffer != NULL) {

            for (UINTN i = 0; i < Size; i++) {
                Buffer[i] = Line[i];
            }

            Info->cmdline = (uint64_t)(UINTN)Buffer;
            Info->cmdline_size = (uint64_t)Size;
        }
    }

    /*
     * Framebuffer. A Blt-only mode (format 3) has no linear framebuffer
     * the kernel could draw into, so it is not advertised.
     */
    if (Gop != NULL && Gop->Mode != NULL && Gop->Mode->Info != NULL) {

        const EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *Mode = Gop->Mode->Info;

        Info->fb_base = Gop->Mode->FrameBufferBase;
        Info->fb_size = Gop->Mode->FrameBufferSize;

        Info->fb_width = Mode->HorizontalResolution;
        Info->fb_height = Mode->VerticalResolution;
        Info->fb_pixels_per_scanline = Mode->PixelsPerScanLine;
        Info->fb_pixel_format = Mode->PixelFormat;

        if (Mode->PixelFormat == 2) {
            Info->fb_red_mask = Mode->PixelInformation.RedMask;
            Info->fb_green_mask = Mode->PixelInformation.GreenMask;
            Info->fb_blue_mask = Mode->PixelInformation.BlueMask;
            Info->fb_reserved_mask = Mode->PixelInformation.ReservedMask;
        }

        if (Mode->PixelFormat != 3 && Info->fb_base != 0) {
            Info->flags |= ORIGIN_BOOT_FLAG_FRAMEBUFFER;
        }
    }

    /* ACPI: prefer the 2.0 table, fall back to the 1.0 one. */
    {
        VOID *Rsdp = FindConfigTable(SystemTable, &Acpi20Guid);
        BOOLEAN Modern = (Rsdp != NULL);

        if (Rsdp == NULL) {
            Rsdp = FindConfigTable(SystemTable, &Acpi10Guid);
        }

        if (Rsdp != NULL) {
            Info->acpi_rsdp = (uint64_t)(UINTN)Rsdp;
            Info->flags |= ORIGIN_BOOT_FLAG_ACPI;

            /* RSDP revision (offset 15) is 2 or more when an XSDT exists. */
            if (Modern && ((UINT8 *)Rsdp)[15] >= 2) {
                Info->flags |= ORIGIN_BOOT_FLAG_ACPI_XSDT;
            }
        }
    }

    /* SMBIOS: prefer the 64-bit entry point. */
    {
        VOID *Smbios = FindConfigTable(SystemTable, &Smbios3Guid);

        if (Smbios == NULL) {
            Smbios = FindConfigTable(SystemTable, &SmbiosGuid);
        }

        if (Smbios != NULL) {
            Info->smbios_entry = (uint64_t)(UINTN)Smbios;
            Info->flags |= ORIGIN_BOOT_FLAG_SMBIOS;
        }
    }

    /* Firmware identity and tables, for anything not extracted above. */
    Info->efi_system_table = (uint64_t)(UINTN)SystemTable;
    Info->efi_runtime_services = (uint64_t)(UINTN)SystemTable->RuntimeServices;
    Info->efi_config_tables = (uint64_t)(UINTN)SystemTable->ConfigurationTable;
    Info->efi_config_table_count = (uint64_t)SystemTable->NumberOfTableEntries;

    if (SystemTable->RuntimeServices != NULL) {
        Info->flags |= ORIGIN_BOOT_FLAG_RUNTIME;
    }

    Info->efi_revision = SystemTable->Hdr.Revision;
    Info->firmware_revision = SystemTable->FirmwareRevision;

    CopyAscii(
        Info->firmware_vendor,
        ORIGIN_BOOT_VENDOR_SIZE,
        SystemTable->FirmwareVendor
    );

    if (ReadSecureBoot(SystemTable)) {
        Info->flags |= ORIGIN_BOOT_FLAG_SECURE_BOOT;
    }

    /* Wall-clock time. */
    if (SystemTable->RuntimeServices != NULL &&
        SystemTable->RuntimeServices->GetTime != NULL) {

        EFI_TIME Time;

        ClearBytes(&Time, sizeof(Time));

        if (SystemTable->RuntimeServices->GetTime(&Time, NULL) ==
                EFI_SUCCESS && Time.Year >= 2000) {

            Info->boot_time_year = Time.Year;
            Info->boot_time_month = Time.Month;
            Info->boot_time_day = Time.Day;
            Info->boot_time_hour = Time.Hour;
            Info->boot_time_minute = Time.Minute;
            Info->boot_time_second = Time.Second;
            Info->flags |= ORIGIN_BOOT_FLAG_RTC;
        }
    }

    /* Entropy. */
    if (ReadRng(SystemTable, Info->rng_seed)) {
        Info->flags |= ORIGIN_BOOT_FLAG_RNG;
    }

    /* Kernel image placement. */
    Info->kernel_phys_base = Params->KernelPhysBase;
    Info->kernel_phys_size = Params->KernelPhysSize;
    Info->kernel_entry = Params->KernelEntry;

    /*
     * The memory-map fields are filled by the boot flow after the
     * final GetMemoryMap() / ExitBootServices() step.
     */
    Info->memory_map = 0;
    Info->memory_map_size = 0;
    Info->memory_descriptor_size = 0;
    Info->memory_descriptor_version = 0;

    *BootInfo = Info;

    return EFI_SUCCESS;
}

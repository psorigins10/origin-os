/*
 * ORIGIN OS
 * x86-64 Operating System
 *
 * Copyright (c) 2026 ORIGIN OS Contributors
 *
 * Licensed under the Apache License, Version 2.0.
 * See the LICENSE file in the project root for details.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <boot/boot_info.h>

static EFI_STATUS Alloc(EFI_MEMORY_TYPE T, UINTN S, VOID **P) { (void)T; *P = malloc(S); memset(*P, 0xAA, S); return EFI_SUCCESS; }
static EFI_STATUS Locate(EFI_GUID *G, VOID *R, VOID **I) { (void)G;(void)R; *I = NULL; return 0x800000000000000EULL; } /* no RNG */
static EFI_STATUS GetVar(CHAR16 *N, EFI_GUID *G, UINT32 *A, UINTN *S, VOID *D) { (void)G;(void)A; if (N[0]==L'S') { *(UINT8*)D = 1; *S = 1; return EFI_SUCCESS; } return 0x8000000000000014ULL; }
static EFI_STATUS GetTime(EFI_TIME *T, EFI_TIME_CAPABILITIES *C) { (void)C; T->Year=2026; T->Month=12; T->Day=13; T->Hour=9; T->Minute=5; T->Second=7; return EFI_SUCCESS; }

int main(void)
{
    static EFI_BOOT_SERVICES BS; static EFI_RUNTIME_SERVICES RT; static EFI_SYSTEM_TABLE ST;
    BS.AllocatePool = Alloc; BS.LocateProtocol = Locate; RT.GetVariable = GetVar; RT.GetTime = GetTime;
    static unsigned char Rsdp[36] = {0}; Rsdp[15] = 2;
    static unsigned char Smb3[24];
    EFI_CONFIGURATION_TABLE Tabs[2] = {
        {{0x8868E871,0xE4F1,0x11D3,{0xBC,0x22,0x00,0x80,0xC7,0x3C,0x88,0x81}}, Rsdp},
        {{0xF2FD1544,0x9794,0x4A2C,{0x99,0x2E,0xE5,0xBB,0xCF,0x20,0xE3,0x94}}, Smb3} };
    CHAR16 Vendor[] = L"EDK II";
    ST.BootServices = &BS; ST.RuntimeServices = &RT; ST.ConfigurationTable = Tabs; ST.NumberOfTableEntries = 2;
    ST.FirmwareVendor = Vendor; ST.FirmwareRevision = 0x10000; ST.Hdr.Revision = 0x2003C;

    EFI_GRAPHICS_OUTPUT_MODE_INFORMATION MI = {0}; MI.HorizontalResolution=1920; MI.VerticalResolution=1080; MI.PixelsPerScanLine=1920; MI.PixelFormat=1;
    EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE M = {0}; M.Info=&MI; M.FrameBufferBase=0x80000000; M.FrameBufferSize=1920*1080*4;
    EFI_GRAPHICS_OUTPUT_PROTOCOL G = {0}; G.Mode=&M;

    BOOT_INFO_PARAMS P = { ORIGIN_BOOT_MODE_DEBUG, 0x100000, 0x20000, 0x101000 };
    ORIGIN_BOOT_INFO *I = NULL;
    EFI_STATUS S = BootInfoCreate(&ST, &G, &P, &I);
    int bad = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL: %s\n", #c); bad++; } } while (0)
    CHECK(S == EFI_SUCCESS && I);
    CHECK(I->magic == ORIGIN_BOOT_MAGIC);
    CHECK(I->struct_size == sizeof(ORIGIN_BOOT_INFO));
    CHECK(I->boot_mode == ORIGIN_BOOT_MODE_DEBUG);
    CHECK(I->flags & ORIGIN_BOOT_FLAG_DEBUG);
    CHECK(I->flags & ORIGIN_BOOT_FLAG_FRAMEBUFFER);
    CHECK(I->flags & ORIGIN_BOOT_FLAG_ACPI); CHECK(I->flags & ORIGIN_BOOT_FLAG_ACPI_XSDT);
    CHECK(I->acpi_rsdp == (uint64_t)(UINTN)Rsdp);
    CHECK(I->flags & ORIGIN_BOOT_FLAG_SMBIOS); CHECK(I->smbios_entry == (uint64_t)(UINTN)Smb3);
    CHECK(I->flags & ORIGIN_BOOT_FLAG_SECURE_BOOT);
    CHECK(!(I->flags & ORIGIN_BOOT_FLAG_RNG));
    CHECK(I->rng_seed[0] == 0 && I->rng_seed[31] == 0);          /* no weak seed left behind */
    CHECK(I->flags & ORIGIN_BOOT_FLAG_RTC && I->boot_time_year == 2026 && I->boot_time_second == 7);
    CHECK(!strcmp(I->firmware_vendor, "EDK II")); CHECK(!strcmp(I->bootloader_name, "ORIGIN BOOT"));
    CHECK(I->cmdline && !strcmp((char *)(UINTN)I->cmdline, "boot=debug") && I->cmdline_size == 11);
    CHECK(I->kernel_phys_base == 0x100000 && I->kernel_phys_size == 0x20000 && I->kernel_entry == 0x101000);
    CHECK(I->efi_config_table_count == 2 && I->efi_revision == 0x2003C && I->firmware_revision == 0x10000);
    CHECK(I->memory_map == 0 && I->reserved0 == 0);
    if (bad) printf("%d FAILED\n", bad); else printf("all BootInfo checks passed (struct %zu bytes)\n", sizeof(ORIGIN_BOOT_INFO));
    return bad;
}

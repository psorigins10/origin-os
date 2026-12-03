#ifndef BOOT_INFO_MODULE_H
#define BOOT_INFO_MODULE_H

#include <origin/boot/boot_info.h>
#include <uefi/efi_system_table.h>
#include <uefi/protocols/efi_graphics_output.h>

/* Allocate and initialize all BootInfo fields known before memory-map exit. */
EFI_STATUS BootInfoCreate(
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    ORIGIN_BOOT_INFO **BootInfo
);

#endif

#ifndef BOOT_MANAGER_H
#define BOOT_MANAGER_H

#include <uefi/efi_system_table.h>
#include <uefi/efi_types.h>
#include <uefi/protocols/efi_graphics_output.h>

/* Initialize GOP and run the boot menu. */
EFI_STATUS BootManagerRun(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_GRAPHICS_OUTPUT_PROTOCOL **Gop
);

#endif

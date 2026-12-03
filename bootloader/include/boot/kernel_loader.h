#ifndef KERNEL_LOADER_H
#define KERNEL_LOADER_H

#include <uefi/efi_system_table.h>
#include <uefi/efi_types.h>

/* Read \\boot\\kernel.elf from the bootloader's own filesystem and ELF-load it. */
EFI_STATUS KernelLoadFromBootDevice(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable,
    UINT64 *KernelEntryPoint
);

#endif

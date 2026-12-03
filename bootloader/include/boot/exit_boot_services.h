#ifndef EXIT_BOOT_SERVICES_H
#define EXIT_BOOT_SERVICES_H

#include <uefi/efi_memory.h>
#include <uefi/efi_system_table.h>

/* Obtain the final memory map and successfully terminate Boot Services. */
EFI_STATUS ExitBootServicesAndGetMemoryMap(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_MEMORY_DESCRIPTOR **MemoryMap,
    UINTN *MemoryMapSize,
    UINTN *DescriptorSize
);

#endif

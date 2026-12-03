#ifndef BOOT_FLOW_H
#define BOOT_FLOW_H

#include <uefi/efi_system_table.h>

EFI_STATUS BootFlowRun(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable
);

#endif

#include <boot/boot_flow.h>

EFI_STATUS EFIAPI efi_main(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable
)
{
    EFI_STATUS Status = BootFlowRun(ImageHandle, SystemTable);

    /* A failed boot flow returns here while UEFI Boot Services are active. */
    (void)Status;
    for (;;) {
        __asm__ volatile ("hlt");
    }
}

#include <uefi/efi_types.h>
#include <uefi/efi_system_table.h>

EFI_STATUS EFIAPI efi_main(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable
)
{
    (void)ImageHandle;

    SystemTable->ConOut->OutputString(
        SystemTable->ConOut,
        L"Hello from ORIGIN TEST.EFI!\r\n"
    );

    SystemTable->ConOut->OutputString(
        SystemTable->ConOut,
        L"External EFI application launched successfully.\r\n"
    );
    for (;;) {
           __asm__ volatile ("hlt");
    }

    return EFI_SUCCESS;
}

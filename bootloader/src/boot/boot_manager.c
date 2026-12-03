#include <boot/boot_manager.h>
#include <boot/boot_menu.h>
#include <graphics/graphics.h>

EFI_STATUS BootManagerRun(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_GRAPHICS_OUTPUT_PROTOCOL **Gop
)
{
    if (SystemTable == NULL || Gop == NULL) {
        return EFI_INVALID_PARAMETER;
    }

    *Gop = NULL;

    EFI_STATUS Status = GraphicsInitialize(SystemTable, Gop);
    if (Status != EFI_SUCCESS) {
        return Status;
    }

    return BootMenuRun(ImageHandle, SystemTable, *Gop);
}

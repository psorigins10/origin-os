#include <boot/boot_info.h>

EFI_STATUS BootInfoCreate(
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    ORIGIN_BOOT_INFO **BootInfo
)
{
    if (SystemTable == NULL || SystemTable->BootServices == NULL ||
        Gop == NULL || Gop->Mode == NULL || Gop->Mode->Info == NULL ||
        BootInfo == NULL) {
        return EFI_INVALID_PARAMETER;
    }

    *BootInfo = NULL;

    EFI_STATUS Status = SystemTable->BootServices->AllocatePool(
        EfiLoaderData,
        sizeof(ORIGIN_BOOT_INFO),
        (VOID **)BootInfo
    );
    if (Status != EFI_SUCCESS) return Status;

    ORIGIN_BOOT_INFO *Info = *BootInfo;

    Info->magic = ORIGIN_BOOT_MAGIC;
    Info->boot_protocol_major = ORIGIN_BOOT_PROTOCOL_MAJOR;
    Info->boot_protocol_minor = ORIGIN_BOOT_PROTOCOL_MINOR;
    Info->bootloader_major = ORIGIN_BOOTLOADER_MAJOR;
    Info->bootloader_minor = ORIGIN_BOOTLOADER_MINOR;

    /* Filled only after the final GetMemoryMap/ExitBootServices succeeds. */
    Info->memory_map = 0;
    Info->memory_map_size = 0;
    Info->memory_descriptor_size = 0;

    Info->fb_base = Gop->Mode->FrameBufferBase;
    Info->fb_size = Gop->Mode->FrameBufferSize;
    Info->fb_width = Gop->Mode->Info->HorizontalResolution;
    Info->fb_height = Gop->Mode->Info->VerticalResolution;
    Info->fb_pixels_per_scanline = Gop->Mode->Info->PixelsPerScanLine;
    Info->fb_pixel_format = Gop->Mode->Info->PixelFormat;

    /* Not populated by the current bootloader yet. */
    Info->acpi_rsdp = 0;
    Info->cmdline = 0;
    Info->cmdline_size = 0;

    return EFI_SUCCESS;
}

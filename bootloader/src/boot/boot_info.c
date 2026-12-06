/*
 * ORIGIN OS
 * x86-64 Operating System
 *
 * Copyright (c) 2026 ORIGIN OS Contributors
 *
 * Author:     Parav Sharma (PSOrigins)
 * Contact:    psorigins10@gmail.com
 *
 * Licensed under the Apache License, Version 2.0.
 * See the LICENSE file in the project root for details.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <boot/boot_info.h>

/**
 * Create and initialize the kernel boot information structure.
 *
 * Allocates an ORIGIN_BOOT_INFO structure using UEFI Boot Services
 * and populates the boot protocol metadata and graphics framebuffer
 * information obtained from the Graphics Output Protocol.
 *
 * Memory-map fields are initialized to zero because the final memory
 * map is not available until the ExitBootServices transition.
 *
 * ACPI and command-line fields remain unset because the current
 * bootloader does not populate those values.
 *
 * @param SystemTable Pointer to the UEFI system table.
 * @param Gop Pointer to the initialized Graphics Output Protocol.
 * @param BootInfo Receives the allocated boot information structure.
 *
 * @return EFI_SUCCESS if the structure is allocated and initialized.
 *         EFI_INVALID_PARAMETER if a required argument or GOP field
 *         is unavailable. Otherwise, returns the allocation status.
 */
EFI_STATUS BootInfoCreate(
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    ORIGIN_BOOT_INFO **BootInfo
)
{
    /*
     * Validate the UEFI interfaces, graphics mode information,
     * and output pointer before accessing or allocating resources.
     */
    if (SystemTable == NULL ||
        SystemTable->BootServices == NULL ||
        Gop == NULL ||
        Gop->Mode == NULL ||
        Gop->Mode->Info == NULL ||
        BootInfo == NULL) {

        return EFI_INVALID_PARAMETER;
    }

    *BootInfo = NULL;

    /*
     * Allocate the boot information structure from UEFI loader data
     * memory. This allocation occurs before Boot Services are exited.
     */
    EFI_STATUS Status = SystemTable->BootServices->AllocatePool(
        EfiLoaderData,
        sizeof(ORIGIN_BOOT_INFO),
        (VOID **)BootInfo
    );

    if (Status != EFI_SUCCESS) {
        return Status;
    }

    ORIGIN_BOOT_INFO *Info = *BootInfo;

    /*
     * Initialize the boot protocol and bootloader version metadata.
     * The kernel can use these fields to identify the boot interface
     * version and the bootloader version that supplied the structure.
     */
    Info->magic = ORIGIN_BOOT_MAGIC;

    Info->boot_protocol_major = ORIGIN_BOOT_PROTOCOL_MAJOR;
    Info->boot_protocol_minor = ORIGIN_BOOT_PROTOCOL_MINOR;

    Info->bootloader_major = ORIGIN_BOOTLOADER_MAJOR;
    Info->bootloader_minor = ORIGIN_BOOTLOADER_MINOR;

    /*
     * The final memory-map information is assigned later, after
     * GetMemoryMap() and ExitBootServices() complete successfully.
     */
    Info->memory_map = 0;
    Info->memory_map_size = 0;
    Info->memory_descriptor_size = 0;

    /*
     * Populate framebuffer information from the active GOP mode.
     *
     * The physical framebuffer base and size describe the framebuffer
     * region, while the resolution, scanline stride, and pixel format
     * describe how the kernel should interpret its contents.
     */
    Info->fb_base = Gop->Mode->FrameBufferBase;
    Info->fb_size = Gop->Mode->FrameBufferSize;

    Info->fb_width = Gop->Mode->Info->HorizontalResolution;
    Info->fb_height = Gop->Mode->Info->VerticalResolution;

    Info->fb_pixels_per_scanline =
        Gop->Mode->Info->PixelsPerScanLine;

    Info->fb_pixel_format = Gop->Mode->Info->PixelFormat;

    /*
     * These fields are reserved for information that the current
     * bootloader does not discover or provide yet.
     */
    Info->acpi_rsdp = 0;

    Info->cmdline = 0;
    Info->cmdline_size = 0;

    return EFI_SUCCESS;
}
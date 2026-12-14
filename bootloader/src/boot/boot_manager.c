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

#include <boot/boot_manager.h>
#include <boot/boot_menu.h>
#include <graphics/graphics.h>
#include <input/keyboard.h>
#include <boot/boot_tunables&types.h>

/**
 * Initialize the boot graphics environment and run the boot menu.
 *
 * Initializes the Graphics Output Protocol through GraphicsInitialize()
 * and passes the resulting GOP interface to the boot menu.
 *
 * @param ImageHandle Handle of the currently executing EFI image.
 * @param SystemTable Pointer to the UEFI system table.
 * @param Gop Receives the initialized Graphics Output Protocol.
 *
 * @return EFI_SUCCESS if the boot menu completes successfully.
 *         EFI_INVALID_PARAMETER if a required argument is NULL.
 *         Otherwise, returns the status reported by graphics
 *         initialization or boot menu execution.
 */
EFI_STATUS BootManagerRun(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_GRAPHICS_OUTPUT_PROTOCOL **Gop
)
{
    /*
     * Validate the system table and output pointer before
     * attempting graphics initialization.
     */
    if (SystemTable == NULL || Gop == NULL) {
        return EFI_INVALID_PARAMETER;
    }

    *Gop = NULL;

    /*
     * Initialize the graphics subsystem and retrieve the GOP
     * interface for use by subsequent boot components.
     */
    EFI_STATUS Status = GraphicsInitialize(
        SystemTable,
        Gop
    );

    if (Status != EFI_SUCCESS) {
        return Status;
    }

    /*
     * Open the boot menu only when the hotkey is pressed repeatedly
     * right after the loader starts. Otherwise skip the menu and
     * continue straight to loading the kernel; the boot mode then
     * stays at its default, normal boot.
     */
    if (BOOT_MENU_HOTKEY_ENABLED &&
        !KeyboardHotkeyPressed(
            SystemTable,
            BOOT_MENU_HOTKEY_CHAR,
            BOOT_MENU_HOTKEY_PRESSES,
            BOOT_MENU_HOTKEY_WINDOW_MS
        )) {

        return EFI_SUCCESS;
    }

    /*
     * Transfer control to the boot menu using the initialized
     * graphics interface.
     */
    return BootMenuRun(
        ImageHandle,
        SystemTable,
        *Gop
    );
}
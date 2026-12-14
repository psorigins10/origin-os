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

#ifndef EFI_GRAPHICS_OUTPUT_H
#define EFI_GRAPHICS_OUTPUT_H

#include "uefi/efi_types.h"
#include "uefi/efi_annotations.h"

/*
 * Describes the bit positions used for each color channel when the
 * graphics mode uses a bitmask pixel format.
 */
typedef struct
{
    UINT32 RedMask;
    UINT32 GreenMask;
    UINT32 BlueMask;
    UINT32 ReservedMask;
} EFI_PIXEL_BITMASK;

/*
 * Describes the framebuffer format and resolution for a graphics mode.
 *
 * PixelFormat values:
 *   0 - RGBX pixel format.
 *   1 - BGRX pixel format.
 *
 * PixelInformation is used when the pixel format specifies a bitmask.
 */
typedef struct
{
    UINT32 Version;
    UINT32 HorizontalResolution;
    UINT32 VerticalResolution;
    UINT32 PixelFormat;
    EFI_PIXEL_BITMASK PixelInformation;
    UINT32 PixelsPerScanLine;
} EFI_GRAPHICS_OUTPUT_MODE_INFORMATION;

/*
 * Describes the currently selected graphics output mode and its
 * framebuffer configuration.
 */
typedef struct
{
    UINT32 Mode;
    UINT32 MaxMode;
    EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *Info;
    UINTN SizeOfInfo;
    UINT64 FrameBufferBase;
    UINTN FrameBufferSize;
} EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE;

/*
 * Forward declaration of the UEFI Graphics Output Protocol.
 */
typedef struct EFI_GRAPHICS_OUTPUT_PROTOCOL
    EFI_GRAPHICS_OUTPUT_PROTOCOL;

/*
 * Retrieves information about a graphics mode.
 */
typedef EFI_STATUS (EFIAPI *EFI_GRAPHICS_OUTPUT_PROTOCOL_QUERY_MODE)(
    IN EFI_GRAPHICS_OUTPUT_PROTOCOL *This,
    IN UINT32 ModeNumber,
    OUT UINTN *SizeOfInfo,
    OUT EFI_GRAPHICS_OUTPUT_MODE_INFORMATION **Info
);

/*
 * UEFI Graphics Output Protocol interface.
 *
 * QueryMode retrieves mode information. SetMode and Blt are retained
 * as opaque pointers until their corresponding function signatures
 * are defined.
 */
struct EFI_GRAPHICS_OUTPUT_PROTOCOL
{
    EFI_GRAPHICS_OUTPUT_PROTOCOL_QUERY_MODE QueryMode;
    VOID *SetMode;
    VOID *Blt;
    EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE *Mode;
};

#endif
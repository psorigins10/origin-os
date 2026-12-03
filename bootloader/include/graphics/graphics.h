#ifndef GRAPHICS_H
#define GRAPHICS_H

#include "uefi/efi_system_table.h"
#include "uefi/protocols/efi_graphics_output.h"

EFI_STATUS GraphicsInitialize(
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_GRAPHICS_OUTPUT_PROTOCOL **Gop
);

EFI_STATUS GraphicsPutPixel(
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    UINT32 X,
    UINT32 Y,
    UINT32 Color
);

EFI_STATUS GraphicsFillRect(
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    UINT32 X,
    UINT32 Y,
    UINT32 Width,
    UINT32 Height,
    UINT32 Color
);

EFI_STATUS GraphicsClear(
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    UINT32 Color
);

EFI_STATUS GraphicsDrawRect(
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    UINT32 X,
    UINT32 Y,
    UINT32 Width,
    UINT32 Height,
    UINT32 Thickness,
    UINT32 Color
);

EFI_STATUS GraphicsDrawChar(
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    UINT32 X,
    UINT32 Y,
    CHAR16 Character,
    UINT32 Color,
    UINT32 Scale
);

EFI_STATUS GraphicsDrawString(
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
    UINT32 X,
    UINT32 Y,
    const CHAR16 *String,
    UINT32 Color,
    UINT32 Scale
);

#endif
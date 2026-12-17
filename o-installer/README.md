# o-installer

The ORIGIN OS installer. It is a minimal UEFI application that writes its
name/version and `Hello, World!` to the UEFI text console, waits for a key,
and returns to the firmware. Its output is shown in the QEMU firmware window;
it is not a serial-console test.

## Layout

    o-installer/
    ├── include/o_installer.h   name/version strings
    ├── src/main.c              efi_main() entry point
    └── tests/run-qemu.sh       boots OINSTALL.EFI in QEMU and checks output

## Build

It is part of the normal build (`cmake --build --preset default`) and
produces `build/artifacts/installer/OINSTALL.EFI`. Same toolchain and flags
as the bootloader (MinGW-w64, PE/COFF, subsystem 10, entry `efi_main`).

## Ship

`cmake --build build --target esp` copies it to `EFI/BOOT/OINSTALL.EFI`
inside the ESP image. `tools/iso-creator/iso_creator.py` wraps that ESP as
`efi.img` (the El Torito boot image), so it is on the ISO. The ORIGIN boot
menu lists every `*.efi` in `\EFI\BOOT\`, so it appears as a menu entry.

## Test

Linux (Arch and other distributions):

    o-installer/tests/run-qemu.sh

Windows PowerShell:

    .\\o-installer\\tests\\run-qemu.ps1

Both launchers call the same Python runner. Install Python 3, QEMU x86-64,
and mtools (`mformat`, `mmd`, `mcopy`) and make them available on `PATH`.
The runner detects common OVMF locations. If detection fails, set `OVMF_CODE`
and `OVMF_VARS` to the full paths of a matching firmware pair. You can also
set `QEMU`, `MFORMAT`, `MMD`, and `MCOPY` to executable paths.

The test is intentionally interactive: QEMU opens a window, and the installer
waits for a key in the UEFI console. Press a key in the QEMU window, then close
QEMU. The previous script incorrectly searched captured terminal output for
text printed to the graphical UEFI console, so it could report a false failure.

AI disclosure (per AIPOLICY): written with Claude (Anthropic); needs human review.

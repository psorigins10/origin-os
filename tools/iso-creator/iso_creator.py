#!/usr/bin/env python3
"""
ORIGIN OS
x86-64 Operating System

Copyright (c) 2026 ORIGIN OS Contributors

Author:     Parav Sharma (PSOrigins)
Contact:    psorigins10@gmail.com

Licensed under the Apache License, Version 2.0.
See the LICENSE file in the project root for details.

SPDX-License-Identifier: Apache-2.0

Create a UEFI-bootable ORIGIN OS ISO image from the CMake build artifacts.

The ISO contains the bootloader and kernel as ordinary ISO files, plus the
generated FAT EFI System Partition image used by the UEFI El Torito boot entry.
This creates a UEFI-bootable ISO; it does not add legacy BIOS boot support.
"""

from __future__ import annotations

import argparse
import shutil
import shlex
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import List, Optional


SCRIPT_PATH = Path(__file__).resolve()

# The script is located at tools/iso-creator/iso_creator.py.
# parents[2] resolves to the ORIGIN OS project root.
REPO_ROOT = SCRIPT_PATH.parents[2]

DEFAULT_BUILD_DIR = REPO_ROOT / "build"
DEFAULT_OUTPUT = REPO_ROOT / "origin-os.iso"
DEFAULT_VOLUME_LABEL = "ORIGIN_OS"

BOOTLOADER_RELATIVE = Path("artifacts") / "bootloader" / "BOOTX64.EFI"
KERNEL_RELATIVE = Path("artifacts") / "kernel" / "kernel.elf"
ESP_RELATIVE = Path("esp") / "esp.img"


class IsoBuildError(RuntimeError):
    """Raised when ISO creation cannot be completed."""


def run_command(command: List[str], *, cwd: Optional[Path] = None) -> None:
    """Run a command and convert execution failures into a useful error."""
    try:
        subprocess.run(command, cwd=cwd, check=True)
    except FileNotFoundError as exc:
        raise IsoBuildError(
            f"Required command was not found: {command[0]}"
        ) from exc
    except subprocess.CalledProcessError as exc:
        if sys.platform == "win32":
            rendered_command = subprocess.list2cmdline(command)
        else:
            rendered_command = shlex.join(command)

        raise IsoBuildError(
            f"Command failed with exit code {exc.returncode}: "
            f"{rendered_command}"
        ) from exc


def require_file(path: Path, description: str) -> None:
    """Ensure a required build artifact exists and is not empty."""
    if not path.is_file():
        raise IsoBuildError(
            f"Missing {description}: {path}\n"
            "Build ORIGIN OS first, or omit --no-build to let this script "
            "build the ESP target."
        )

    if path.stat().st_size == 0:
        raise IsoBuildError(f"The {description} is empty: {path}")


def validate_volume_label(label: str) -> str:
    """Validate and normalize an ISO 9660 volume identifier."""
    normalized = label.strip().upper()

    if not normalized:
        raise IsoBuildError("The ISO volume label cannot be empty.")

    if len(normalized) > 32:
        raise IsoBuildError(
            "The ISO volume label cannot exceed 32 characters."
        )

    if any(
        character not in "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_"
        for character in normalized
    ):
        raise IsoBuildError(
            "The ISO volume label may contain only A-Z, 0-9, "
            "and underscores."
        )

    return normalized


def prepare_build(build_dir: Path, *, no_build: bool) -> None:
    """Build the CMake ESP target unless the caller explicitly skips it."""
    if no_build:
        return

    if not (build_dir / "CMakeCache.txt").is_file():
        raise IsoBuildError(
            f"No configured CMake build directory was found at: {build_dir}\n"
            "Configure the project first with: cmake --preset default"
        )

    cmake = shutil.which("cmake")

    if cmake is None:
        raise IsoBuildError("CMake was not found in PATH.")

    print("Building the ORIGIN OS EFI System Partition...")

    run_command(
        [cmake, "--build", str(build_dir), "--target", "esp"],
        cwd=REPO_ROOT,
    )


def stage_iso_contents(
    staging_dir: Path,
    bootloader: Path,
    kernel: Path,
    esp_image: Path,
) -> None:
    """Prepare the ISO filesystem tree and its embedded EFI boot image."""
    efi_boot_dir = staging_dir / "EFI" / "BOOT"
    kernel_dir = staging_dir / "boot"

    efi_boot_dir.mkdir(parents=True, exist_ok=True)
    kernel_dir.mkdir(parents=True, exist_ok=True)

    shutil.copy2(bootloader, efi_boot_dir / "BOOTX64.EFI")
    shutil.copy2(kernel, kernel_dir / "kernel.elf")

    # The FAT image is the actual UEFI El Torito boot image.
    shutil.copy2(esp_image, staging_dir / "efi.img")


def create_iso(
    *,
    xorriso: str,
    staging_dir: Path,
    output_path: Path,
    volume_label: str,
) -> None:
    """Create a UEFI El Torito ISO using xorriso's mkisofs compatibility mode."""
    temporary_output = output_path.with_name(
        f".{output_path.stem}.tmp{output_path.suffix or '.iso'}"
    )

    if temporary_output.exists():
        temporary_output.unlink()

    command = [
        xorriso,
        "-as",
        "mkisofs",
        "-iso-level",
        "3",
        "-R",
        "-J",
        "-V",
        volume_label,
        "-o",
        str(temporary_output),
        "-e",
        "efi.img",
        "-no-emul-boot",
        str(staging_dir),
    ]

    try:
        print("Creating UEFI-bootable ISO image...")
        run_command(command)

        if (
            not temporary_output.is_file()
            or temporary_output.stat().st_size == 0
        ):
            raise IsoBuildError(
                "xorriso did not produce a valid, non-empty ISO file."
            )

        output_path.parent.mkdir(parents=True, exist_ok=True)
        temporary_output.replace(output_path)

    finally:
        if temporary_output.exists():
            temporary_output.unlink()


def parse_arguments() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Create a UEFI-bootable ORIGIN OS ISO image."
    )

    parser.add_argument(
        "-b",
        "--build-dir",
        type=Path,
        default=DEFAULT_BUILD_DIR,
        help=f"CMake build directory (default: {DEFAULT_BUILD_DIR})",
    )

    parser.add_argument(
        "-o",
        "--output",
        type=Path,
        default=DEFAULT_OUTPUT,
        help=f"Output ISO path (default: {DEFAULT_OUTPUT})",
    )

    parser.add_argument(
        "--volume-label",
        default=DEFAULT_VOLUME_LABEL,
        help=f"ISO volume label (default: {DEFAULT_VOLUME_LABEL})",
    )

    parser.add_argument(
        "--xorriso",
        help="Path to xorriso executable (default: search PATH).",
    )

    parser.add_argument(
        "--no-build",
        action="store_true",
        help="Do not invoke CMake; use existing build artifacts.",
    )

    return parser.parse_args()


def main() -> int:
    arguments = parse_arguments()

    build_dir = arguments.build_dir.expanduser().resolve()
    output_path = arguments.output.expanduser().resolve()
    volume_label = validate_volume_label(arguments.volume_label)

    xorriso = arguments.xorriso or shutil.which("xorriso")

    if not xorriso:
        searched_name = (
            "xorriso.exe" if sys.platform == "win32" else "xorriso"
        )
        xorriso = shutil.which(searched_name)

    if not xorriso:
        if sys.platform == "win32":
            install_hint = (
                "On Windows, install MSYS2 and run `pacman -S xorriso` "
                "in an MSYS2 terminal. Add the MSYS2 usr\\bin directory "
                "to PATH, or pass --xorriso with the full path to xorriso.exe."
            )
        else:
            install_hint = (
                "Install xorriso with your distribution package manager."
            )

        raise IsoBuildError(f"xorriso was not found. {install_hint}")

    prepare_build(build_dir, no_build=arguments.no_build)

    bootloader = build_dir / BOOTLOADER_RELATIVE
    kernel = build_dir / KERNEL_RELATIVE
    esp_image = build_dir / ESP_RELATIVE

    require_file(bootloader, "UEFI bootloader")
    require_file(kernel, "ELF kernel")
    require_file(esp_image, "FAT EFI System Partition image")

    output_path.parent.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory(prefix="origin-iso-") as temporary_dir:
        staging_dir = Path(temporary_dir) / "iso-root"
        staging_dir.mkdir()

        stage_iso_contents(
            staging_dir,
            bootloader,
            kernel,
            esp_image,
        )

        create_iso(
            xorriso=xorriso,
            staging_dir=staging_dir,
            output_path=output_path,
            volume_label=volume_label,
        )

    print("\nORIGIN OS ISO created successfully.")
    print(f"  Output:     {output_path}")
    print("  Bootloader: EFI/BOOT/BOOTX64.EFI")
    print("  Kernel:     boot/kernel.elf")
    print("  Boot mode:  UEFI (El Torito, no emulation)")
    print(f"  Size:       {output_path.stat().st_size:,} bytes")

    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except IsoBuildError as error:
        print(f"error: {error}", file=sys.stderr)
        raise SystemExit(1)
    except KeyboardInterrupt:
        print("\nCancelled.", file=sys.stderr)
        raise SystemExit(130)

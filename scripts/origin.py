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

Portable host-side utilities for the ORIGIN OS build.

These helpers avoid mounting disk images. The EFI System Partition
image is populated using mtools, which supports Linux, Windows
(including MSYS2), and WSL without requiring administrator privileges.
"""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parent.parent

DEFAULT_BUILD_DIR = ROOT / "build"
ESP_IMAGE = DEFAULT_BUILD_DIR / "esp" / "esp.img"

BOOTLOADER = (
    DEFAULT_BUILD_DIR
    / "artifacts"
    / "bootloader"
    / "BOOTX64.EFI"
)

KERNEL = (
    DEFAULT_BUILD_DIR
    / "artifacts"
    / "kernel"
    / "kernel.elf"
)


def tool(name: str, env_name: str | None = None) -> str:
    """
    Resolve a required executable from PATH.

    An explicitly configured environment variable takes precedence
    over the default executable name.
    """
    requested = os.environ.get(env_name, "") if env_name else ""
    executable = requested or name

    resolved = shutil.which(executable)

    if not resolved:
        raise RuntimeError(
            f"Required tool '{executable}' was not found on PATH. "
            f"Install it or set {env_name or name.upper()} "
            "to its executable path."
        )

    return resolved


def run_checked(command: list[str]) -> None:
    """
    Execute a subprocess from the repository root.

    A nonzero subprocess exit status is propagated to the caller.
    """
    display_command = (
        subprocess.list2cmdline(command)
        if os.name == "nt"
        else " ".join(command)
    )

    print("+", display_command)

    subprocess.run(
        command,
        cwd=ROOT,
        check=True,
    )


def make_directory(path: str) -> None:
    """Create a directory and any missing parent directories."""
    Path(path).mkdir(parents=True, exist_ok=True)


def build_esp(
    size_mib: int = 64,
    bootloader: Path = BOOTLOADER,
    kernel: Path = KERNEL,
    esp_image: Path = ESP_IMAGE,
    installer: Path | None = None,
) -> None:
    """
    Create and populate a FAT32 EFI System Partition image.

    When an installer is supplied it is copied to EFI/BOOT/OINSTALL.EFI,
    where the ORIGIN boot menu discovers it like any other EFI application.

    The image is recreated before files are copied so that obsolete
    files from previous builds cannot remain in the resulting image.
    """
    for required in (bootloader, kernel):
        if not required.is_file():
            try:
                missing_path = required.relative_to(ROOT)
            except ValueError:
                missing_path = required

            raise RuntimeError(
                f"Build output is missing: {missing_path}. "
                "Build the bootloader and kernel before creating "
                "the ESP image."
            )

    esp_image.parent.mkdir(
        parents=True,
        exist_ok=True,
    )

    mformat = tool("mformat", "MFORMAT")
    mmd = tool("mmd", "MMD")
    mcopy = tool("mcopy", "MCOPY")

    # Recreate the image to prevent stale files between builds.
    with esp_image.open("wb") as image:
        image.truncate(size_mib * 1024 * 1024)

    run_checked([
        mformat,
        "-i",
        str(esp_image),
        "-F",
        "::",
    ])

    run_checked([
        mmd,
        "-i",
        str(esp_image),
        "::/EFI",
    ])

    run_checked([
        mmd,
        "-i",
        str(esp_image),
        "::/EFI/BOOT",
    ])

    run_checked([
        mmd,
        "-i",
        str(esp_image),
        "::/boot",
    ])

    run_checked([
        mcopy,
        "-i",
        str(esp_image),
        str(bootloader),
        "::/EFI/BOOT/BOOTX64.EFI",
    ])

    run_checked([
        mcopy,
        "-i",
        str(esp_image),
        str(kernel),
        "::/boot/kernel.elf",
    ])

    if installer is not None:
        if not installer.is_file():
            raise RuntimeError(
                f"Installer is missing: {installer}. "
                "Build the 'o-installer' target first."
            )

        run_checked([
            mcopy,
            "-i",
            str(esp_image),
            str(installer),
            "::/EFI/BOOT/OINSTALL.EFI",
        ])

    try:
        display_path = esp_image.relative_to(ROOT)
    except ValueError:
        display_path = esp_image

    print(
        f"ESP image ready: {display_path} "
        f"({size_mib} MiB)"
    )


def install_efi_test(
    efi_test: Path,
    esp_image: Path = ESP_IMAGE,
) -> None:
    """
    Install the standalone EFI diagnostic application into an ESP.

    The application is copied to EFI/BOOT/TEST.EFI using mtools.
    """
    if not esp_image.is_file():
        raise RuntimeError(
            f"ESP image not found: {esp_image}. "
            "Build the 'esp' target first."
        )

    if not efi_test.is_file():
        raise RuntimeError(
            f"EFI test application not found: {efi_test}. "
            "Build the 'efi-test' target first."
        )

    mcopy = tool("mcopy", "MCOPY")

    run_checked([
        mcopy,
        "-o",
        "-i",
        str(esp_image),
        str(efi_test),
        "::/EFI/BOOT/TEST.EFI",
    ])

    print(
        "EFI test application installed at EFI/BOOT/TEST.EFI"
    )


def find_firmware() -> Path:
    """
    Locate an OVMF/EDK2 firmware image.

    OVMF_CODE explicitly overrides the platform-specific search paths.
    """
    override = os.environ.get("OVMF_CODE")

    candidates = [Path(override)] if override else []

    candidates.extend([
        Path("/usr/share/edk2/x64/OVMF_CODE.4m.fd"),
        Path("/usr/share/edk2-ovmf/x64/OVMF_CODE.4m.fd"),
        Path("/usr/share/OVMF/OVMF_CODE.fd"),
        Path("/usr/share/OVMF/OVMF_CODE_4M.fd"),
        Path("/usr/share/qemu/OVMF_CODE.fd"),
        Path("/ucrt64/share/edk2-ovmf/x64/OVMF_CODE.fd"),
        Path("/ucrt64/share/edk2-ovmf/x64/OVMF_CODE.4m.fd"),
    ])

    program_files = os.environ.get(
        "ProgramFiles",
        r"C:\Program Files",
    )

    candidates.extend([
        Path(program_files)
        / "qemu"
        / "share"
        / "edk2-x86_64-code.fd",

        Path(program_files)
        / "qemu"
        / "share"
        / "OVMF_CODE.fd",

        Path(program_files)
        / "qemu"
        / "share"
        / "edk2-x86_64"
        / "OVMF_CODE.fd",
    ])

    for candidate in candidates:
        if candidate.is_file():
            return candidate.resolve()

    searched = "\n  ".join(
        str(path) for path in candidates
    )

    raise RuntimeError(
        "Could not locate OVMF firmware. Set OVMF_CODE to the "
        "full path of your OVMF_CODE firmware file.\n"
        "Searched:\n  "
        + searched
    )


def serial_arguments(mode: str, serial_file: Path) -> list[str]:
    """
    Translate a log-sink choice into QEMU's COM1 wiring.

    stdio - COM1 is your host terminal (Linux, Windows, WSL, MSYS2)
    file  - COM1 is written to a log file; the terminal stays quiet
    none  - COM1 is disconnected
    """
    if mode == "stdio":
        return ["-serial", "stdio"]

    if mode == "file":
        serial_file.parent.mkdir(parents=True, exist_ok=True)
        print(f"Serial output is being written to {serial_file}")
        return ["-serial", f"file:{serial_file}"]

    return ["-serial", "none"]


def launch_qemu(
    debug: bool = False,
    esp_image: Path = ESP_IMAGE,
    serial: str = "stdio",
    serial_file: Path = DEFAULT_BUILD_DIR / "serial.log",
    headless: bool = False,
) -> None:
    """
    Launch ORIGIN OS in QEMU using UEFI firmware.

    Debug mode enables the QEMU GDB server and pauses guest execution
    until a debugger connects.

    The serial option selects where COM1 (the kernel's serial log sink)
    goes. The framebuffer log sink always appears in the QEMU window,
    unless headless mode removes the window.
    """
    if not esp_image.is_file():
        raise RuntimeError(
            "ESP image not found. Build the CMake 'esp' or 'run' "
            "target first."
        )

    qemu = tool(
        "qemu-system-x86_64",
        "QEMU",
    )

    firmware = find_firmware()

    command = [qemu]

    if debug:
        command.extend([
            "-s",
            "-S",
        ])

    command.extend([
        "-device",
        "VGA,edid=on,xres=1920,yres=1080",

        "-drive",
        f"if=pflash,format=raw,readonly=on,file={firmware}",

        "-drive",
        f"format=raw,file={esp_image}",
    ])

    # ORIGIN_USB=1 attaches a USB keyboard and mouse to test the xHCI driver.
    if os.environ.get("ORIGIN_USB"):
        command.extend([
            "-device", "qemu-xhci",
            "-device", "usb-kbd",
            "-device", "usb-mouse",
        ])

    command.extend(serial_arguments(serial, serial_file))

    if headless:
        command.extend(["-display", "none"])

    run_checked(command)


def clean() -> None:
    """
    Remove generated build directories.

    Cleanup is performed using Python filesystem operations rather
    than host-specific shell utilities.
    """
    for relative in (
        "build",
        "bootloader/build",
        "kernel/build",
    ):
        path = ROOT / relative

        if path.exists():
            shutil.rmtree(path)
            print(f"Removed {relative}")


def main() -> int:
    """Parse arguments and dispatch the requested host utility."""
    parser = argparse.ArgumentParser(
        description="ORIGIN OS host build utilities"
    )

    subparsers = parser.add_subparsers(
        dest="command",
        required=True,
    )

    mkdir_parser = subparsers.add_parser(
        "mkdir",
        help="Create a build directory",
    )
    mkdir_parser.add_argument(
        "--path",
        required=True,
    )

    esp_parser = subparsers.add_parser(
        "esp",
        help="Create a FAT32 EFI System Partition image",
    )
    esp_parser.add_argument(
        "--size-mib",
        type=int,
        default=64,
    )
    esp_parser.add_argument(
        "--bootloader",
        type=Path,
        default=BOOTLOADER,
    )
    esp_parser.add_argument(
        "--kernel",
        type=Path,
        default=KERNEL,
    )
    esp_parser.add_argument(
        "--esp-image",
        type=Path,
        default=ESP_IMAGE,
    )
    esp_parser.add_argument(
        "--installer",
        type=Path,
        default=None,
        help="Optional OINSTALL.EFI to place in EFI/BOOT",
    )

    install_parser = subparsers.add_parser(
        "install-efi-test",
        help="Copy TEST.EFI into an ESP image",
    )
    install_parser.add_argument(
        "--efi-test",
        type=Path,
        required=True,
    )
    install_parser.add_argument(
        "--esp-image",
        type=Path,
        default=ESP_IMAGE,
    )

    run_parser = subparsers.add_parser(
        "run",
        help="Launch ORIGIN OS in QEMU",
    )
    run_parser.add_argument(
        "--esp-image",
        type=Path,
        default=ESP_IMAGE,
    )
    run_parser.add_argument(
        "--serial",
        choices=("stdio", "file", "none"),
        default="stdio",
        help="Where COM1 (serial log sink) goes",
    )
    run_parser.add_argument(
        "--serial-file",
        type=Path,
        default=DEFAULT_BUILD_DIR / "serial.log",
        help="Log file used with --serial file",
    )
    run_parser.add_argument(
        "--headless",
        action="store_true",
        help="Run without a QEMU window",
    )

    debug_parser = subparsers.add_parser(
        "debug",
        help="Launch QEMU paused with a GDB server",
    )
    debug_parser.add_argument(
        "--esp-image",
        type=Path,
        default=ESP_IMAGE,
    )
    debug_parser.add_argument(
        "--serial",
        choices=("stdio", "file", "none"),
        default="stdio",
        help="Where COM1 (serial log sink) goes",
    )
    debug_parser.add_argument(
        "--serial-file",
        type=Path,
        default=DEFAULT_BUILD_DIR / "serial.log",
        help="Log file used with --serial file",
    )
    debug_parser.add_argument(
        "--headless",
        action="store_true",
        help="Run without a QEMU window",
    )

    subparsers.add_parser(
        "clean",
        help="Remove generated build artifacts",
    )

    args = parser.parse_args()

    try:
        if args.command == "mkdir":
            make_directory(args.path)

        elif args.command == "esp":
            if args.size_mib < 32:
                raise RuntimeError(
                    "ESP image size must be at least 32 MiB."
                )

            build_esp(
                args.size_mib,
                args.bootloader,
                args.kernel,
                args.esp_image,
                args.installer,
            )

        elif args.command == "install-efi-test":
            install_efi_test(
                args.efi_test,
                args.esp_image,
            )

        elif args.command == "run":
            launch_qemu(
                esp_image=args.esp_image,
                serial=args.serial,
                serial_file=args.serial_file,
                headless=args.headless,
            )

        elif args.command == "debug":
            launch_qemu(
                debug=True,
                esp_image=args.esp_image,
                serial=args.serial,
                serial_file=args.serial_file,
                headless=args.headless,
            )

        elif args.command == "clean":
            clean()

        return 0

    except (
        RuntimeError,
        subprocess.CalledProcessError,
    ) as error:
        print(
            f"origin: error: {error}",
            file=sys.stderr,
        )

        if isinstance(error, subprocess.CalledProcessError):
            return error.returncode

        return 1


if __name__ == "__main__":
    raise SystemExit(main())
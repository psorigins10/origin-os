#!/usr/bin/env python3
"""
Portable host-side utilities for the ORIGIN OS build.

These helpers intentionally avoid mounting disk images.  The ESP image is
populated with mtools, which works on Linux, Windows (including MSYS2), and
WSL without requiring administrator privileges.
"""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ESP_IMAGE = ROOT / "bootloader" / "build" / "esp" / "esp.img"
BOOTLOADER = ROOT / "bootloader" / "build" / "efi" / "BOOTX64.EFI"
KERNEL = ROOT / "kernel" / "build" / "bin" / "kernel.elf"


def tool(name: str, env_name: str | None = None) -> str:
    """Resolve a required executable, honoring an explicit environment override."""
    requested = os.environ.get(env_name, "") if env_name else ""
    executable = requested or name
    resolved = shutil.which(executable)
    if not resolved:
        raise RuntimeError(
            f"Required tool '{executable}' was not found on PATH. "
            f"Install it or set {env_name or name.upper()} to its executable path."
        )
    return resolved


def run_checked(command: list[str]) -> None:
    """Run a subprocess and preserve its exit status for the caller."""
    print("+", subprocess.list2cmdline(command) if os.name == "nt" else " ".join(command))
    subprocess.run(command, cwd=ROOT, check=True)


def make_directory(path: str) -> None:
    Path(path).mkdir(parents=True, exist_ok=True)


def build_esp(size_mib: int = 64) -> None:
    """Create and populate a FAT32 ESP image using the portable mtools suite."""
    for required in (BOOTLOADER, KERNEL):
        if not required.is_file():
            raise RuntimeError(
                f"Build output is missing: {required.relative_to(ROOT)}. "
                "Run 'make all' before creating the ESP image."
            )

    ESP_IMAGE.parent.mkdir(parents=True, exist_ok=True)
    mformat = tool("mformat", "MFORMAT")
    mmd = tool("mmd", "MMD")
    mcopy = tool("mcopy", "MCOPY")

    # Recreate the image so stale files cannot survive between builds.
    with ESP_IMAGE.open("wb") as image:
        image.truncate(size_mib * 1024 * 1024)

    run_checked([mformat, "-i", str(ESP_IMAGE), "-F", "::"])
    run_checked([mmd, "-i", str(ESP_IMAGE), "::/EFI"])
    run_checked([mmd, "-i", str(ESP_IMAGE), "::/EFI/BOOT"])
    run_checked([mmd, "-i", str(ESP_IMAGE), "::/boot"])
    run_checked([
        mcopy, "-i", str(ESP_IMAGE), str(BOOTLOADER),
        "::/EFI/BOOT/BOOTX64.EFI",
    ])
    run_checked([
        mcopy, "-i", str(ESP_IMAGE), str(KERNEL), "::/boot/kernel.elf",
    ])
    print(f"ESP image ready: {ESP_IMAGE.relative_to(ROOT)} ({size_mib} MiB)")


def find_firmware() -> Path:
    """Find an OVMF/EDK2 code image or honor OVMF_CODE explicitly."""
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

    program_files = os.environ.get("ProgramFiles", r"C:\Program Files")
    candidates.extend([
        Path(program_files) / "qemu" / "share" / "edk2-x86_64-code.fd",
        Path(program_files) / "qemu" / "share" / "OVMF_CODE.fd",
        Path(program_files) / "qemu" / "share" / "edk2-x86_64" / "OVMF_CODE.fd",
    ])

    for candidate in candidates:
        if candidate.is_file():
            return candidate.resolve()

    searched = "\n  ".join(str(path) for path in candidates)
    raise RuntimeError(
        "Could not locate OVMF firmware. Set OVMF_CODE to the full path of "
        "your OVMF_CODE firmware file.\nSearched:\n  " + searched
    )


def launch_qemu(debug: bool = False) -> None:
    """Launch the generated ESP image in QEMU with UEFI firmware."""
    if not ESP_IMAGE.is_file():
        raise RuntimeError(
            "ESP image not found. Run 'make esp' (or 'make run') first."
        )

    qemu = tool("qemu-system-x86_64", "QEMU")
    firmware = find_firmware()
    command = [qemu]
    if debug:
        command.extend(["-s", "-S"])
    command.extend([
        "-device", "VGA,edid=on,xres=1920,yres=1080",
        "-drive", f"if=pflash,format=raw,readonly=on,file={firmware}",
        "-drive", f"format=raw,file={ESP_IMAGE}",
        "-serial", "stdio",
    ])
    run_checked(command)


def clean() -> None:
    """Remove generated outputs without relying on host shell utilities."""
    for relative in (
        "bootloader/build/obj",
        "bootloader/build/efi",
        "bootloader/build/esp",
        "kernel/build",
    ):
        path = ROOT / relative
        if path.exists():
            shutil.rmtree(path)
            print(f"Removed {relative}")


def main() -> int:
    parser = argparse.ArgumentParser(description="ORIGIN OS host build utilities")
    subparsers = parser.add_subparsers(dest="command", required=True)

    mkdir_parser = subparsers.add_parser("mkdir", help="Create a build directory")
    mkdir_parser.add_argument("--path", required=True)

    esp_parser = subparsers.add_parser("esp", help="Create a FAT32 EFI System Partition image")
    esp_parser.add_argument("--size-mib", type=int, default=64)

    subparsers.add_parser("run", help="Launch ORIGIN OS in QEMU")
    subparsers.add_parser("debug", help="Launch QEMU paused with a GDB server")
    subparsers.add_parser("clean", help="Remove generated build artifacts")

    args = parser.parse_args()
    try:
        if args.command == "mkdir":
            make_directory(args.path)
        elif args.command == "esp":
            if args.size_mib < 32:
                raise RuntimeError("ESP image size must be at least 32 MiB.")
            build_esp(args.size_mib)
        elif args.command == "run":
            launch_qemu()
        elif args.command == "debug":
            launch_qemu(debug=True)
        elif args.command == "clean":
            clean()
        return 0
    except (RuntimeError, subprocess.CalledProcessError) as error:
        print(f"origin: error: {error}", file=sys.stderr)
        return error.returncode if isinstance(error, subprocess.CalledProcessError) else 1


if __name__ == "__main__":
    raise SystemExit(main())

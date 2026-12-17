#!/usr/bin/env python3
"""Boot OINSTALL.EFI in a graphical QEMU/OVMF window (Linux and Windows)."""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_EFI = ROOT / "build" / "artifacts" / "installer" / "OINSTALL.EFI"


def find_tool(env_name: str, candidates: tuple[str, ...]) -> str:
    requested = os.environ.get(env_name)
    if requested:
        found = shutil.which(requested) or (requested if Path(requested).is_file() else None)
        if found:
            return str(found)
        raise RuntimeError(f"{env_name} points to a missing executable: {requested}")
    for candidate in candidates:
        found = shutil.which(candidate)
        if found:
            return found
    raise RuntimeError(
        f"Required tool not found: {' or '.join(candidates)}. "
        f"Install it and add it to PATH, or set {env_name}."
    )


def find_firmware(env_name: str, candidates: list[Path]) -> Path:
    override = os.environ.get(env_name)
    if override:
        path = Path(override).expanduser()
        if path.is_file():
            return path.resolve()
        raise RuntimeError(f"{env_name} does not exist: {path}")
    for path in candidates:
        if path.is_file():
            return path.resolve()
    searched = "\n  ".join(str(p) for p in candidates)
    raise RuntimeError(
        f"Could not find {env_name}. Set the environment variable to the "
        f"matching OVMF firmware file. Searched:\n  {searched}"
    )


def firmware_candidates() -> tuple[list[Path], list[Path]]:
    paths: list[Path] = [
        Path("/usr/share/edk2/x64"),
        Path("/usr/share/edk2-ovmf/x64"),
        Path("/usr/share/edk2/ovmf"),
        Path("/usr/share/OVMF"),
        Path("/usr/share/qemu"),
        Path("/usr/share/qemu/firmware"),
        Path("/ucrt64/share/edk2-ovmf/x64"),
        Path("/mingw64/share/edk2-ovmf/x64"),
    ]
    for var in ("ProgramFiles", "ProgramW6432"):
        base = os.environ.get(var)
        if base:
            paths.extend([
                Path(base) / "qemu" / "share",
                Path(base) / "qemu" / "share" / "edk2-x86_64",
            ])

    code_names = (
        "OVMF_CODE.4m.fd", "OVMF_CODE.fd", "OVMF_CODE_4M.fd",
        "edk2-x86_64-code.fd", "OVMF_CODE_4M.secboot.fd",
    )
    vars_names = (
        "OVMF_VARS.4m.fd", "OVMF_VARS.fd", "OVMF_VARS_4M.fd",
        "edk2-x86_64-vars.fd",
    )
    return (
        [directory / name for directory in paths for name in code_names],
        [directory / name for directory in paths for name in vars_names],
    )


def run(args: argparse.Namespace) -> int:
    efi = args.efi.resolve()
    if not efi.is_file():
        raise RuntimeError(
            f"Installer EFI not found: {efi}\n"
            "Build it first with: cmake --build build --target o-installer"
        )

    qemu = find_tool("QEMU", ("qemu-system-x86_64", "qemu-system-x86_64.exe"))
    mformat = find_tool("MFORMAT", ("mformat", "mformat.exe"))
    mmd = find_tool("MMD", ("mmd", "mmd.exe"))
    mcopy = find_tool("MCOPY", ("mcopy", "mcopy.exe"))
    code_candidates, vars_candidates = firmware_candidates()
    code = find_firmware("OVMF_CODE", code_candidates)
    vars_source = find_firmware("OVMF_VARS", vars_candidates)

    print(f"Installer: {efi}", flush=True)
    print(f"OVMF CODE: {code}", flush=True)
    print(f"OVMF VARS: {vars_source}", flush=True)
    print("A QEMU window will open. Close it to finish the test.", flush=True)

    with tempfile.TemporaryDirectory(prefix="origin-installer-") as temp:
        temp_path = Path(temp)
        esp = temp_path / "esp.img"
        vars_copy = temp_path / "vars.fd"
        with esp.open("wb") as image:
            image.truncate(64 * 1024 * 1024)
        shutil.copy2(vars_source, vars_copy)

        def checked(command: list[str]) -> None:
            subprocess.run(command, cwd=ROOT, check=True)

        checked([mformat, "-i", str(esp), "-F", "::"])
        checked([mmd, "-i", str(esp), "::/EFI"])
        checked([mmd, "-i", str(esp), "::/EFI/BOOT"])
        checked([
            mcopy, "-i", str(esp), str(efi),
            "::/EFI/BOOT/BOOTX64.EFI",
        ])

        command = [
            qemu,
            "-machine", "q35",
            "-m", "256",
            "-drive", f"if=pflash,format=raw,unit=0,readonly=on,file={code}",
            "-drive", f"if=pflash,format=raw,unit=1,file={vars_copy}",
            "-drive", f"format=raw,file={esp}",
        ]
        if args.display:
            command.extend(["-display", args.display])

        print("Launching QEMU:", " ".join(f'"{part}"' if " " in part else part
                                           for part in command), flush=True)
        result = subprocess.run(command, cwd=ROOT)
        if result.returncode:
            print(f"QEMU exited with status {result.returncode}", file=sys.stderr)
            return result.returncode
        print("QEMU closed. Check the firmware window for installer output.")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Boot OINSTALL.EFI in QEMU using OVMF."
    )
    parser.add_argument(
        "--efi", type=Path, default=DEFAULT_EFI,
        help="Path to OINSTALL.EFI (default: build/artifacts/installer/OINSTALL.EFI)",
    )
    parser.add_argument(
        "--display", default=None,
        help="Optional QEMU display backend, e.g. gtk, sdl, or win32.",
    )
    args = parser.parse_args()
    try:
        return run(args)
    except (RuntimeError, subprocess.CalledProcessError) as error:
        print(f"installer-test: error: {error}", file=sys.stderr)
        return error.returncode if isinstance(error, subprocess.CalledProcessError) else 1


if __name__ == "__main__":
    raise SystemExit(main())

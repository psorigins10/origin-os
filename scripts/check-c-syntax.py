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

C syntax-checking utility for the ORIGIN OS bootloader and kernel.
"""

from __future__ import annotations

import os
import shlex
import shutil
import subprocess
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parent.parent

WARNINGS = [
    "-Wall",
    "-Wextra",
    "-Wformat=2",
    "-Wundef",
    "-Wstrict-prototypes",
    "-Werror",
]


def command_from_env(variable: str, fallback: str) -> list[str]:
    """
    Resolve a compiler command from an environment variable.

    The fallback is used when the variable is not defined. Compiler
    arguments are parsed using shell-style quoting.
    """
    value = os.environ.get(variable, fallback)
    parts = shlex.split(value, posix=(os.name != "nt"))

    if not parts or not shutil.which(parts[0]):
        raise RuntimeError(
            f"Compiler '{value}' (from {variable}) was not found on PATH."
        )

    return parts


def check_sources(
    label: str,
    sources: list[Path],
    compiler: list[str],
    flags: list[str],
) -> None:
    """
    Run syntax-only compilation for each source file.

    Paths are passed relative to the repository root so compiler
    invocations remain independent of the caller's working directory.
    """
    print(f"[check-c] {label}: {len(sources)} source file(s)")

    for source in sources:
        command = compiler + flags + [
            "-fsyntax-only",
            str(source.relative_to(ROOT)),
        ]

        subprocess.run(command, cwd=ROOT, check=True)


def main() -> int:
    """Run kernel and UEFI source syntax checks."""
    try:
        windows = os.name == "nt"

        boot_cc = command_from_env(
            "BOOT_CC",
            "x86_64-w64-mingw32-gcc",
        )

        kernel_cc = command_from_env(
            "KERNEL_CC",
            "clang" if windows else "gcc",
        )

        kernel_target = shlex.split(
            os.environ.get(
                "KERNEL_TARGET_FLAGS",
                "--target=x86_64-unknown-elf -fuse-ld=lld"
                if windows
                else "",
            ),
            posix=(os.name != "nt"),
        )

        kernel_sources = sorted(
            path
            for directory in (
                ROOT / "kernel",
                ROOT / "drivers",
                ROOT / "arch" / "x86_64",
                ROOT / "mm",
                ROOT / "tests" / "memory",
            )
            for path in directory.rglob("*.c")
        )

        boot_sources = sorted(
            (ROOT / "bootloader" / "src").rglob("*.c")
        )
        boot_sources.append(ROOT / "tests" / "efi" / "test_app.c")

        check_sources(
            "Checking kernel C sources",
            kernel_sources,
            kernel_cc,
            kernel_target
            + [
                "-std=gnu11",
                "-ffreestanding",
                "-fno-pie",
                "-fno-stack-protector",
                "-mno-red-zone",
            ]
            + WARNINGS
            + [
                "-Iinclude",
                "-Ikernel/include",
            ],
        )

        check_sources(
            "Checking UEFI bootloader and EFI test C sources",
            boot_sources,
            boot_cc,
            [
                "-std=gnu11",
                "-fshort-wchar",
                "-ffreestanding",
            ]
            + WARNINGS
            + [
                "-Iinclude",
                "-Ibootloader/include",
            ],
        )

        print("[check-c] All C syntax checks passed.")
        return 0

    except (RuntimeError, subprocess.CalledProcessError) as error:
        print(f"[check-c] error: {error}", file=sys.stderr)

        if isinstance(error, subprocess.CalledProcessError):
            return error.returncode

        return 1


if __name__ == "__main__":
    raise SystemExit(main())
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

Create a bootable ORIGIN OS UEFI USB drive on Windows or Linux.

WARNING:
    This utility erases the selected USB disk. It requires administrator
    or root permissions and obtains explicit confirmation before modifying
    the selected device.
"""

from __future__ import annotations

import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[2]
BOOTLOADER = REPO_ROOT / "build" / "artifacts" / "bootloader" / "BOOTX64.EFI"
KERNEL = REPO_ROOT / "build" / "artifacts" / "kernel" / "kernel.elf"
PARTITION_SIZE_MIB = 30000  # Keep the FAT32 partition compatible with Windows tools.


def run(command: list[str], *, check: bool = True, capture: bool = False) -> subprocess.CompletedProcess:
    return subprocess.run(
        command,
        check=check,
        text=True,
        stdout=subprocess.PIPE if capture else None,
        stderr=subprocess.PIPE if capture else None,
    )


def require_artifacts() -> None:
    missing = [str(path.relative_to(REPO_ROOT)) for path in (BOOTLOADER, KERNEL) if not path.is_file()]
    if missing:
        print("Build Origin OS first. Missing required file(s):")
        for path in missing:
            print(f"  - {path}")
        print("\nFrom the repository root, run: cmake --preset default && cmake --build --preset default")
        raise SystemExit(1)


def confirm_erase(disk_label: str, identity: str) -> None:
    print("\nWARNING: ALL DATA ON THE SELECTED USB DISK WILL BE ERASED.")
    print(f"Selected device: {disk_label}")
    if identity:
        print(f"Device details: {identity}")
    answer = input("Type ERASE to continue: ").strip()
    if answer != "ERASE":
        print("Cancelled. No disk changes were made.")
        raise SystemExit(0)
    second = input(f"To confirm, type the device identifier '{disk_label}': ").strip()
    if second != disk_label:
        print("Confirmation did not match. Cancelled.")
        raise SystemExit(0)


def windows_is_admin() -> bool:
    try:
        import ctypes
        return bool(ctypes.windll.shell32.IsUserAnAdmin())
    except Exception:
        return False


def powershell_json(script: str):
    result = run(
        ["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", script],
        capture=True,
    )
    output = result.stdout.strip()
    if not output:
        return []
    return json.loads(output)


def windows_create() -> None:
    if not windows_is_admin():
        print("Please open PowerShell or Command Prompt as Administrator, then run:")
        print(f'  python "{Path(__file__).resolve()}"')
        raise SystemExit(1)

    script = (
        "Get-Disk | Where-Object { $_.BusType -eq 'USB' -and "
        "-not $_.IsBoot -and -not $_.IsSystem -and -not $_.IsReadOnly } | "
        "Select-Object Number,FriendlyName,Size,BusType,IsBoot,IsSystem,IsReadOnly | "
        "ConvertTo-Json -Compress"
    )
    disks = powershell_json(script)
    if isinstance(disks, dict):
        disks = [disks]
    if not disks:
        print("No eligible USB disks found. Connect a USB drive and try again.")
        raise SystemExit(1)

    print("\nDetected USB disks:")
    for disk in disks:
        size_gib = int(disk.get("Size", 0)) / (1024 ** 3)
        print(f"  Disk {disk['Number']}: {disk.get('FriendlyName', 'USB disk')} "
              f"({size_gib:.1f} GiB)")

    selected = input("\nEnter the USB disk number to use: ").strip()
    disk = next((d for d in disks if str(d["Number"]) == selected), None)
    if disk is None:
        print("Invalid disk number. No changes were made.")
        raise SystemExit(1)

    disk_label = f"Disk {disk['Number']}"
    identity = f"{disk.get('FriendlyName', 'USB disk')}, {int(disk.get('Size', 0))/(1024**3):.1f} GiB"
    confirm_erase(disk_label, identity)

    size_mib = int(disk.get("Size", 0)) // (1024 ** 2)
    partition_mib = min(PARTITION_SIZE_MIB, size_mib - 2)
    if partition_mib < 64:
        print("The selected disk is too small.")
        raise SystemExit(1)

    partition_size = f" size={partition_mib}" if size_mib > PARTITION_SIZE_MIB + 2 else ""
    diskpart_script = (
        f"select disk {int(disk['Number'])}\n"
        "clean\n"
        "convert gpt\n"
        f"create partition primary{partition_size}\n"
        "set id=c12a7328-f81f-11d2-ba4b-00a0c93ec93b\n"
        "format fs=fat32 quick label=ORIGIN\n"
        "assign\n"
        "exit\n"
    )
    with tempfile.NamedTemporaryFile("w", suffix=".txt", delete=False, encoding="utf-8") as temp:
        temp.write(diskpart_script)
        script_path = temp.name
    try:
        print("\nPartitioning and formatting USB...")
        run(["diskpart", "/s", script_path])
    finally:
        os.unlink(script_path)

    letter_script = (
        f"$p=Get-Partition -DiskNumber {int(disk['Number'])} "
        "| Where-Object PartitionNumber -eq 1; "
        "$v=$p | Get-Volume; "
        "if ($v.DriveLetter) { $v.DriveLetter }"
    )
    drive_letter = run(
        ["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", letter_script],
        capture=True,
    ).stdout.strip().splitlines()
    if not drive_letter:
        print("Could not determine the USB drive letter after formatting.")
        raise SystemExit(1)
    target = Path(f"{drive_letter[-1].strip()}:\\")
    copy_files(target)


def linux_is_root() -> bool:
    return hasattr(os, "geteuid") and os.geteuid() == 0


def walk_mountpoints(node: dict) -> list[str]:
    found = []
    for mountpoint in node.get("mountpoints") or []:
        if mountpoint:
            found.append(mountpoint)
    for child in node.get("children") or []:
        found.extend(walk_mountpoints(child))
    return found


def linux_create() -> None:
    if not linux_is_root():
        print("Disk preparation requires root permissions.")
        print(f"Run: sudo python3 '{Path(__file__).resolve()}'")
        raise SystemExit(1)

    required_commands = ["lsblk", "parted", "partprobe", "blockdev", "mkfs.fat", "mount", "umount", "findmnt"]
    missing = [name for name in required_commands if shutil.which(name) is None]
    if missing:
        print("Missing required command(s): " + ", ".join(missing))
        print("Install the corresponding disk and FAT filesystem utilities.")
        raise SystemExit(1)

    result = run(
        ["lsblk", "-J", "-b", "-o", "NAME,PATH,SIZE,TYPE,TRAN,RM,MODEL,SERIAL,RO,MOUNTPOINTS"],
        capture=True,
    )
    devices = json.loads(result.stdout).get("blockdevices", [])
    root_source = run(["findmnt", "-n", "-o", "SOURCE", "/"], capture=True, check=False).stdout.strip()
    if not root_source or not root_source.startswith("/dev/"):
        print(f"Could not safely identify the disk containing the root filesystem ({root_source or 'unknown'}).")
        print("Refusing to prepare a disk because the system disk cannot be excluded.")
        raise SystemExit(1)

    # Resolve root through dm-crypt/LVM/device-mapper layers to its physical disk(s).
    root_disk_paths = set()
    root_chain = run(
        ["lsblk", "-s", "-nrpo", "PATH,TYPE", root_source],
        capture=True,
        check=False,
    ).stdout
    for line in root_chain.splitlines():
        fields = line.split()
        if len(fields) >= 2 and fields[1] == "disk":
            root_disk_paths.add(fields[0])

    if not root_disk_paths:
        print(f"Could not trace {root_source} to a physical system disk.")
        print("Refusing to prepare a disk for safety. Check the root filesystem with lsblk.")
        raise SystemExit(1)

    candidates = []
    for disk in devices:
        if disk.get("type") != "disk":
            continue
        if disk.get("path") in root_disk_paths:
            continue
        if str(disk.get("ro", "0")) == "1":
            continue
        if not (str(disk.get("rm", "0")) == "1" or disk.get("tran") == "usb"):
            continue
        candidates.append(disk)

    if not candidates:
        print("No eligible removable USB disks found.")
        print("Make sure the USB is connected and not your system disk.")
        raise SystemExit(1)

    print("\nDetected USB disks:")
    for index, disk in enumerate(candidates, 1):
        size_gib = int(disk.get("size", 0)) / (1024 ** 3)
        details = " ".join(str(disk.get(key) or "") for key in ("model", "serial")).strip()
        print(f"  {index}. {disk.get('path')} — {size_gib:.1f} GiB {details}")

    choice = input("\nSelect a USB disk number: ").strip()
    if not choice.isdigit() or not (1 <= int(choice) <= len(candidates)):
        print("Invalid selection. No changes were made.")
        raise SystemExit(1)
    disk = candidates[int(choice) - 1]
    disk_path = disk["path"]
    disk_label = disk_path
    identity = " ".join(str(disk.get(key) or "") for key in ("model", "serial")).strip()

    mounts = walk_mountpoints(disk)
    if mounts:
        print("The selected USB has mounted partition(s):")
        for mountpoint in mounts:
            print(f"  {mountpoint}")
        print("Unmount these partitions, then run the creator again.")
        raise SystemExit(1)

    confirm_erase(disk_label, identity)

    size_mib = int(disk.get("size", 0)) // (1024 ** 2)
    end_mib = min(PARTITION_SIZE_MIB + 1, size_mib - 1)
    if end_mib < 64:
        print("The selected disk is too small.")
        raise SystemExit(1)

    print("\nCreating GPT and FAT32 partition...")
    run(["parted", "-s", disk_path, "mklabel", "gpt"])
    run(["parted", "-s", disk_path, "mkpart", "primary", "fat32", "1MiB", f"{end_mib}MiB"])
    run(["parted", "-s", disk_path, "set", "1", "esp", "on"])
    if shutil.which("udevadm"):
        run(["udevadm", "settle"], check=False)

    # Ask the kernel to reread the partition table, then wait for udev/lsblk.
    # This handles systems where parted writes the table but the partition node
    # (for example /dev/sda1) appears a little later.
    run(["partprobe", disk_path], check=False)
    run(["blockdev", "--rereadpt", disk_path], check=False)
    if shutil.which("udevadm"):
        run(["udevadm", "settle"], check=False)

    partition = ""
    for attempt in range(30):
        listing = run(
            ["lsblk", "-nrpo", "PATH,TYPE,PARTN", disk_path],
            capture=True,
            check=False,
        ).stdout
        partitions = []
        for line in listing.splitlines():
            fields = line.split()
            if len(fields) >= 2 and fields[1] == "part":
                part_number = fields[2] if len(fields) >= 3 else ""
                part_path = fields[0]
                partitions.append((part_number, part_path))
                if part_number == "1" and Path(part_path).exists():
                    partition = part_path
                    break

        # Fallback for lsblk versions that don't report PARTN reliably:
        # this is safe because this script creates exactly one partition.
        if not partition and len(partitions) == 1 and Path(partitions[0][1]).exists():
            partition = partitions[0][1]
        if partition:
            break
        if attempt in (5, 15) and shutil.which("udevadm"):
            run(["udevadm", "trigger", "--action=add", "--subsystem-match=block"], check=False)
            run(["udevadm", "settle"], check=False)
        time.sleep(0.5)

    if not partition:
        print("Could not locate the new USB partition after refreshing the kernel partition table.")
        print(f"Selected disk: {disk_path}")
        print("Partition table as reported by lsblk:")
        print(listing.strip() or "(no partition devices reported)")
        print("The USB may already have a GPT/FAT32 partition. Inspect it with:")
        print(f"  lsblk -f {disk_path}")
        print("Do not rerun the creator until you have checked the selected disk.")
        raise SystemExit(1)

    run(["mkfs.fat", "-F", "32", "-n", "ORIGIN", partition])
    with tempfile.TemporaryDirectory(prefix="origin-usb-") as mount_dir:
        run(["mount", partition, mount_dir])
        try:
            copy_files(Path(mount_dir))
            run(["sync"])
        finally:
            run(["umount", mount_dir])


def copy_files(target: Path) -> None:
    efi_dir = target / "EFI" / "BOOT"
    boot_dir = target / "boot"
    efi_dir.mkdir(parents=True, exist_ok=True)
    boot_dir.mkdir(parents=True, exist_ok=True)

    shutil.copy2(BOOTLOADER, efi_dir / "BOOTX64.EFI")
    shutil.copy2(KERNEL, boot_dir / "kernel.elf")

    expected = [
        efi_dir / "BOOTX64.EFI",
        boot_dir / "kernel.elf",
    ]
    for path in expected:
        if not path.is_file() or path.stat().st_size == 0:
            raise RuntimeError(f"File verification failed: {path}")

    print("\nOrigin OS USB created successfully!")
    print(f"  {efi_dir / 'BOOTX64.EFI'}")
    print(f"  {boot_dir / 'kernel.elf'}")
    print("\nSafely eject the USB, reboot, and select its UEFI boot entry.")


def main() -> None:
    if os.name not in ("nt", "posix"):
        print("This utility supports Windows and Linux.")
        raise SystemExit(1)
    require_artifacts()
    if os.name == "nt":
        windows_create()
    else:
        linux_create()


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as exc:
        print(f"\nCommand failed with exit code {exc.returncode}.")
        if exc.stderr:
            print(exc.stderr.strip())
        print("The USB may be partially prepared. Inspect it before retrying.")
        raise SystemExit(exc.returncode)
    except KeyboardInterrupt:
        print("\nCancelled. If disk operations had already started, inspect the USB before reuse.")
        raise SystemExit(130)

# Origin OS USB Creator

A standard-library Python utility to prepare a physical USB drive for booting Origin OS on x86_64 UEFI systems.

## Requirements

- Build ORIGIN OS first, from the repository root:
  ```sh
  cmake --preset default
  cmake --build --preset default
  ```
- Python 3.9 or newer
- Windows: run an elevated terminal (Administrator). The script uses PowerShell and DiskPart.
- Linux: run with root privileges. Required commands: `lsblk`, `parted`, `mkfs.fat`, `mount`, and `umount`. On Debian/Ubuntu, these are commonly provided by `util-linux`, `parted`, and `dosfstools`.

## Run

From the repository root:

### Windows

Open PowerShell or Command Prompt as Administrator:

```sh
python tools/usb-creator/origin_usb.py
```

### Linux

```sh
sudo python3 tools/usb-creator/origin_usb.py
```

The creator lists eligible USB disks. Choose the intended disk, then type `ERASE` and confirm the disk identifier. It creates a GPT partition table and a FAT32 EFI partition, then copies:

- `EFI/BOOT/BOOTX64.EFI`
- `boot/kernel.elf`

The creator limits the FAT32 partition to approximately 30,000 MiB for compatibility with common Windows formatting tools. Larger USB drives retain unused space.

## Safety

**The selected disk will be erased.** Back up its files first. Verify the model, capacity, and identifier before confirming. Do not select your system disk.

On Linux, unmount any partitions on the USB before running the tool. The creator refuses disks with mounted partitions. It also attempts to exclude the disk containing the root filesystem.

After successful creation, safely eject the USB, restart the target computer, and choose the USB's UEFI boot entry. Secure Boot may need to be disabled if the firmware does not trust the bootloader.

## Notes

- This is an initial command-line implementation; a graphical interface can be added later.
- It prepares the USB only. It does not change firmware boot order or guarantee that every computer will boot automatically.
- `scripts/build-esp.sh` remains the QEMU ESP-image workflow.

# Boot ORIGIN OS on Bare Metal

ORIGIN OS targets x86_64 computers with UEFI firmware. This guide describes building the project and preparing a physical USB drive.

## 1. Build

Clone the repository and build from its root:

```sh
git clone https://github.com/psorigins10/origin-os.git
cd origin-os
cmake --preset default
cmake --build --preset default
```

The build produces:

- `build/artifacts/bootloader/BOOTX64.EFI`
- `build/artifacts/kernel/kernel.elf`

CMake uses `x86_64-w64-mingw32-gcc` for the UEFI bootloader, the host GCC (or Windows Clang/LLD) for the kernel, and NASM for assembly sources. Install CMake, Ninja, Python 3, MinGW-w64 GCC, NASM, and the host-specific kernel compiler before building.

## 2. Create a bootable USB

The easiest way to prepare a physical USB drive is to use the Origin OS USB Creator.

### Windows

Open PowerShell or Command Prompt as Administrator, then run from the repository root:

```powershell
python tools/usb-creator/origin_usb.py
```

### Linux

Run from the repository root:

```sh
sudo python3 tools/usb-creator/origin_usb.py
```

The creator detects eligible USB disks, asks you to select one, and requires confirmation before erasing it. It creates a GPT partition table and a FAT32 partition, then copies the boot files.

**The selected USB disk will be erased.** Back up its contents and carefully verify the disk model and capacity before confirming. On Linux, unmount any partitions on the USB before running the creator.

For requirements and troubleshooting, see [USB Creator](../../tools/usb-creator/README.md).

## 3. USB directory layout

The USB must contain:

```text
EFI/
└── BOOT/
    └── BOOTX64.EFI

boot/
└── kernel.elf
```

The bootloader loads the kernel from `\\boot\\kernel.elf`.

## 4. Boot from the USB

1. Safely eject the USB drive.
2. Connect it to the target computer.
3. Restart and open the firmware boot menu.
4. Select the USB's UEFI boot entry.

The boot menu key varies by manufacturer; common keys include F12, F11, Esc, or F8.

The computer must boot in UEFI mode. If Secure Boot rejects the bootloader, disable Secure Boot for testing, if permitted by your firmware configuration.

The creator prepares the USB but does not force the computer to boot from it or change firmware boot order. You may need to select the USB manually.

## 5. Boot flow

The ORIGIN OS UEFI bootloader:

1. Locates its filesystem and opens `\\boot\\kernel.elf`.
2. Loads the ELF64 x86-64 kernel.
3. Obtains GOP framebuffer information and the UEFI memory map.
4. Constructs `ORIGIN_BOOT_INFO`.
5. Calls `ExitBootServices()`.
6. Transfers control to `kernel_entry`, which proceeds to `kernel_main()`.

## 6. QEMU versus physical USB

Use `cmake --build build --target run` to build and run ORIGIN OS in QEMU with OVMF.

The script `scripts/build-esp.sh` prepares the ESP image used by the QEMU workflow. It is not the physical USB creator. For a real computer, use the USB Creator or manually copy the boot files to a FAT32 USB partition.

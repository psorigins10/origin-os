# ORIGIN Boot

The ORIGIN bootloader is a UEFI application responsible for preparing the
system for kernel execution.

## Structure

```text
bootloader/
├── include/    # UEFI interfaces and bootloader headers
├── src/        # Bootloader source
│   └── boot/
│       ├── ui/  # Boot-menu framebuffer and drawing implementation
│       └── ...  # Boot discovery, actions, loading and handoff
└── build/      # Generated build artifacts
```

## Build

Build the bootloader and kernel from the repository root with CMake + Ninja.
See the [cross-platform build guide](../docs/development/cross-platform-build.md)
for host setup and toolchain requirements:

```bash
cmake --preset default
cmake --build build --target bootloader
```

The bootloader is produced as:

```text
build/artifacts/bootloader/BOOTX64.EFI
```

## Run

Build the bootable ESP and run ORIGIN with QEMU and OVMF:

```bash
cmake --build build --target run
```

## Boot Responsibilities

The bootloader currently:

- Initializes access to the UEFI System Table and Boot Services.
- Provides UEFI console output.
- Shows the boot menu: Boot ORIGIN OS, Boot ORIGIN OS in debug mode,
  Restart, Shutdown, Firmware Setup and other discovered boot options.
- Locates the filesystem through the UEFI Simple File System Protocol.
- Opens and reads `\boot\kernel.elf`.
- Loads and parses the kernel ELF image.
- Obtains the kernel entry point.
- Locates the UEFI Graphics Output Protocol.
- Obtains framebuffer information.
- Obtains the UEFI memory map.
- Collects ACPI, SMBIOS, firmware, Secure Boot, RTC and entropy information.
- Constructs the `ORIGIN_BOOT_INFO` structure.
- Obtains the final memory map required for `ExitBootServices()`.
- Terminates UEFI Boot Services.
- Transfers control to the ORIGIN kernel.

## Kernel Handoff

The bootloader passes an `ORIGIN_BOOT_INFO *` pointer to the kernel entry
point.

The boot information (protocol 0.2) contains:

- Protocol and bootloader version, structure size and validity flags.
- Boot mode (normal or debug) and the command line.
- Final UEFI memory map address, size, descriptor size and version.
- Framebuffer base, size, resolution, stride, pixel format and channel masks.
- Kernel image physical base, size and entry address.
- ACPI RSDP and SMBIOS entry point.
- UEFI system table, runtime services and configuration tables.
- Firmware vendor and revision, Secure Boot state, RTC time and entropy.

The kernel entry point is `kernel_entry`.

See:

- [Boot Process](../docs/boot/architecture/boot-process.md)
- [Boot Protocol](../docs/boot/architecture/boot-protocol.md)
- [Boot Menu](../docs/boot/architecture/boot-menu.md)

## UEFI Interfaces

The bootloader maintains its own declarations for the UEFI interfaces it
uses.

Relevant interfaces include:

- UEFI System Table
- UEFI Boot Services
- UEFI Runtime Services
- Loaded Image Protocol
- Simple File System Protocol
- File Protocol
- Graphics Output Protocol

See:

- [UEFI](../docs/boot/uefi/uefi.md)
- [Memory Map](../docs/boot/uefi/memory-map.md)
# ORIGIN OS

ORIGIN OS is an open source operating system project being developed from the ground up.

## Project Structure

```text
origin-os/
├── arch/          # Architecture-specific kernel entry and low-level code
├── bootloader/    # UEFI bootloader
├── docs/          # Architecture, design, boot, and research documentation
├── include/       # Shared headers and subsystem interfaces
├── kernel/        # ORIGIN kernel
├── mm/            # Memory management
├── sched/         # Scheduling and process management
├── drivers/       # Hardware drivers
├── fs/            # Filesystem and VFS
├── scripts/       # Build and development scripts
├── tests/         # Unit and integration tests
├── Makefile
├── README.md
└── LICENSE
```

## Build

Build the bootloader and kernel from the repository root:

```bash
make
```

Bootloader output:

```text
bootloader/build/efi/BOOTX64.EFI
```

Kernel output:

```text
kernel/build/bin/kernel.elf
```

The kernel ELF contains debugging information when built with the `-g` compiler flag.

## Run

Build the EFI System Partition (ESP) image and run ORIGIN OS using QEMU and OVMF:

```bash
make run
```

QEMU uses OVMF to provide the UEFI firmware environment. Serial output is redirected to the host terminal.

## Create a Bare-Metal USB

After building Origin OS with `make`, you can prepare a physical UEFI USB drive using the cross-platform Python USB creator:

Windows (run an elevated terminal):

```powershell
python tools/usb-creator/origin_usb.py
```

Linux:

```sh
sudo python3 tools/usb-creator/origin_usb.py
```

**The selected USB drive will be erased.** The creator asks you to confirm the selected disk before formatting it. See [USB Creator documentation](tools/usb-creator/README.md) for requirements and details.


See the [Bare-Metal Boot Guide](docs/boot/BARE_METAL.md) for the complete physical-hardware workflow.

## Kernel Debugging

ORIGIN OS supports source-level kernel debugging with GDB and QEMU.

Start QEMU in debugging mode:

```bash
make debug
```

In a second terminal, connect GDB to QEMU:

```bash
make debug-gdb
```

The debug configuration pauses the virtual CPU at startup, exposes the GDB remote stub on TCP port `1234`, and automatically sets a breakpoint at `kernel_main`.

See [Kernel Debugging](docs/boot/development/debugging.md) for setup details and GDB commands.

## Boot Flow

```text
UEFI Firmware
    |
    v
BOOTX64.EFI
    |
    v
UEFI Bootloader
    |
    ├── Locate boot device
    ├── Open filesystem
    ├── Load boot/kernel.elf
    ├── Load ELF64 kernel image
    ├── Obtain framebuffer information
    ├── Obtain final UEFI memory map
    ├── Construct ORIGIN_BOOT_INFO
    ├── ExitBootServices()
    |
    v
kernel_entry
    |
    v
kernel_main()
```

## Current Implementation

Implemented components include:

- UEFI bootloader and kernel loading
- Boot protocol and boot information transfer
- Framebuffer initialization and early kernel console output
- x86-64 port-mapped I/O primitives
- COM1 serial driver with polling-based transmission
- QEMU and GDB kernel debugging workflow

Read [DOCUMENTAION](docs//README.md) for more information.

Want to contibute? Read [How to contribute?](CONTRIBUTING.md)

## Screenshorts from QEMU

### Kernel Boot
![KernelBoot](docs/screenshots/BootIntoKernel.png)

### Memory Map Acquired
![Memory Map](docs/screenshots/MemoryMap.png)

## Development Status

ORIGIN OS is under active development. Implemented functionality, architectural design, research, and planned work are documented separately. Components listed as planned or under research should not be considered implemented.

## Achievements
### Milestone: First Successful Boots on Real Hardware

The kernel has successfully booted on two separate physical machines:

| Hardware | CPU Vendor | Manufacturer |
|---|---|---|
| Machine 1 | Intel | Lenovo |
| Machine 2 | AMD | ASUS |

Successfully tested on real hardware from different manufacturers and with CPUs from both Intel and AMD.

## License

See [LICENSE](LICENSE).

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

### Physical Machine Boot Demo
![Watch the boot animation](docs/screenshots/clips/ORIGIN-OS_PM_Boot_1_.webp)

## Development Status

ORIGIN OS is under active development. Implemented functionality, architectural design, research, and planned work are documented separately. Components listed as planned or under research should not be considered implemented.

## Achievements
### Milestone: First Successful Boots on Real Hardware

The kernel has successfully booted on two separate physical machines:

| Hardware | CPU Vendor | Manufacturer | Processor |
|---|---|---|---|
| Machine 1 | Intel | Lenovo | i5-13450HX |
| Machine 2 | AMD | ASUS | Ryzen 9 8940HX |

Successfully tested on real hardware from different manufacturers and with CPUs from both Intel and AMD.


Want ORIGIN OS to run natively? Follow [How Run on bare metal?](docs/boot/BARE_METAL.md)

## License

See [LICENSE](LICENSE).

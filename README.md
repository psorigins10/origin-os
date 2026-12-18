# ORIXIN OS

**ORIXIN OS** is an experimental, open-source operating system being developed
from the ground up. The current implementation targets x86-64 UEFI systems and
focuses on establishing a small, understandable kernel foundation.

> **Project status:** early development. Interfaces and implementation details
> may change. Documentation distinguishes implemented behavior from research
> and planned work; do not interpret a design document as a shipped feature.

## Repository layout

```text
.
├── arch/          # CPU architecture code and assembly entry points
├── bootloader/    # UEFI application and boot protocol implementation
├── docs/          # Architecture, design, boot, and research documentation
├── drivers/       # Kernel device drivers
├── include/       # Interfaces shared across build components
├── kernel/        # Kernel initialization, console, panic, and video
├── mm/            # Memory-management work
├── sched/         # Scheduling and process-management work
├── fs/            # Filesystem and VFS work
├── scripts/       # Build, emulator, and debugging helpers
├── CMakeLists.txt # Complete CMake build configuration
├── CMakePresets.json # Ninja build preset
└── cmake/        # Build-system documentation and configuration
```

Directories may contain work in progress. See the documentation index for
implementation status and subsystem notes.

## Boot flow

```text
UEFI firmware
    |
    v
EFI/BOOT/BOOTX64.EFI
    |
    v
UEFI bootloader
    |-- discover boot device and load kernel ELF
    |-- collect framebuffer and memory-map information
    |-- populate ORIXIN_BOOT_INFO
    |-- request ExitBootServices()
    |
    v
x86-64 kernel entry
    |
    v
kernel_main()
    |-- initialize COM1 diagnostics
    |-- validate the boot protocol
    |-- initialize framebuffer and console
    |-- load GDT and TSS
    |-- install and load the IDT
    |
    v
early kernel idle loop
```

The exact boot protocol and firmware hand-off are documented in
[Boot architecture](docs/boot/README.md).

## Documentation

Start with the [documentation index](docs/README.md). Key references:

- [Kernel architecture and initialization](docs/kernel/README.md)
- [Boot protocol](docs/boot/architecture/boot-protocol.md)
- [Boot process](docs/boot/architecture/boot-process.md)
- [Bare-metal boot guide](docs/boot/BARE_METAL.md)
- [Serial driver documentation](docs/architecture/drivers/serial/README.md)
- [Contribution guide](CONTRIBUTING.md)

### Want to build yourself?? [Read How to build?](docs/boot/HowToBuild.md)

## Contributing

Contributions are welcome: bug fixes, hardware testing, documentation, design
reviews, and implementation work. Please read [CONTRIBUTING.md](CONTRIBUTING.md)
before opening a pull request. Changes should be focused, documented, and
tested with the available toolchain.

## Screenshots and demonstrations

### ORIXIN BOOT
![ORIXIN BOOT MENU](docs/screenshots/ORIXIN-BOOT.png)

### Kernel boot

![ORIXIN OS DEBUG Shell](docs/screenshots/ORIXIN-Debug-Shell.png)

### Firmware memory map

![ORIXIN OS Memory Logs](docs/screenshots/ORIXIN-Memory-Logs.png)

### Physical-machine boot demonstration

> **Note:** This is not the latest boot demonstration.
> To see the latest boot flow we recommend you to build the project yourself
> ***OR*** wait for the documentation updates.

![ORIXIN OS physical-machine boot demonstration](docs/screenshots/clips/ORIXIN-OS_PM_Boot_1_.webp)

## Development achievements

The project has successfully booted on two reported physical systems:

| System | CPU vendor | Manufacturer | Processor |
| --- | --- | --- | --- |
| Machine 1 | Intel | Lenovo | i5-13450HX |
| Machine 2 | AMD | ASUS | Ryzen 9 8940HX |

These are project-reported test results, not a guarantee of compatibility with
all systems or firmware configurations.

### Want to run nativey? See [How to run natively?](docs/boot/BARE_METAL.md)

## License

See [LICENSE](LICENSE).

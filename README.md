# ORIGIN OS

**ORIGIN OS** is an experimental, open-source operating system being developed
from the ground up. The current implementation targets x86-64 UEFI systems and
focuses on establishing a small, understandable kernel foundation.

> **Project status:** early development. Interfaces and implementation details
> may change. Documentation distinguishes implemented behavior from research
> and planned work; do not interpret a design document as a shipped feature.

## Project at a glance

| Area | Current scope |
| --- | --- |
| Firmware interface | UEFI bootloader |
| Kernel architecture | x86-64 |
| Kernel image | ELF64 |
| Early output | Framebuffer console and COM1 serial |
| CPU descriptors | GDT, TSS, and IDT foundations |
| Debugging | QEMU and GDB workflows |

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
    |-- populate ORIGIN_BOOT_INFO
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

## Build requirements

The build system supports Linux, native Windows 10/11 (through the MSYS2
UCRT64 environment), and WSL2. All three produce the same UEFI bootloader,
ELF64 kernel, and FAT32 ESP image. Native Windows uses Clang/LLD for the ELF
kernel and MinGW-w64 GCC for the UEFI application; Linux and WSL2 use host GCC
for the kernel.

See [Cross-platform build setup](docs/development/cross-platform-build.md)
for installation instructions, toolchain configuration, QEMU/OVMF setup, and
troubleshooting.

Configure and build with CMake + Ninja from the repository root:

```sh
cmake --preset default
cmake --build --preset default
cmake --build build --target check-c
cmake --build build --target esp
cmake --build build --target run
cmake --build build --target debug
cmake --build build --target clean
```

ESP creation uses `mtools`; it does not mount a loop device and does not require
administrator privileges. QEMU and OVMF are needed only for emulator targets.
Build outputs are written beneath `build/` and should not be committed.

## Documentation

Start with the [documentation index](docs/README.md). Key references:

- [Kernel architecture and initialization](docs/kernel/README.md)
- [Boot protocol](docs/boot/architecture/boot-protocol.md)
- [Boot process](docs/boot/architecture/boot-process.md)
- [Bare-metal boot guide](docs/boot/BARE_METAL.md)
- [Serial driver documentation](docs/architecture/drivers/serial/README.md)
- [Contribution guide](CONTRIBUTING.md)

## Contributing

Contributions are welcome: bug fixes, hardware testing, documentation, design
reviews, and implementation work. Please read [CONTRIBUTING.md](CONTRIBUTING.md)
before opening a pull request. Changes should be focused, documented, and
tested with the available toolchain.

## Screenshots and demonstrations

### Kernel boot

![ORIGIN OS kernel boot](docs/screenshots/BootIntoKernel.png)

### Firmware memory map

![ORIGIN OS memory map](docs/screenshots/MemoryMap.png)

### Physical-machine boot demonstration

![ORIGIN OS physical-machine boot demonstration](docs/screenshots/clips/ORIGIN-OS_PM_Boot_1_.webp)

## Development achievements

The project has successfully booted on two reported physical systems:

| System | CPU vendor | Manufacturer | Processor |
| --- | --- | --- | --- |
| Machine 1 | Intel | Lenovo | i5-13450HX |
| Machine 2 | AMD | ASUS | Ryzen 9 8940HX |

These are project-reported test results, not a guarantee of compatibility with
all systems or firmware configurations.

## License

See [LICENSE](LICENSE).

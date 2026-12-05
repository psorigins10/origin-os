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
└── Makefile       # Top-level build entry point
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

The top-level build expects the following tools:

- `x86_64-w64-mingw32-gcc` — UEFI bootloader compiler
- `gcc` — freestanding kernel compiler
- `nasm` — x86-64 assembly
- GNU Make and a POSIX-compatible shell

For the QEMU workflow, also install:

- `qemu-system-x86_64`
- OVMF/EDK2 firmware (the supplied run script currently expects
  `/usr/share/edk2/x64/OVMF_CODE.4m.fd`)
- `dosfstools` (`mkfs.fat`)
- `mount` and `sudo` access for creating the FAT EFI System Partition image

Build the bootloader and kernel:

```sh
make
```

List available targets and run host-compiler C syntax checks:

```sh
make help
make check-c
```

`make check-c` is a fast source-level check. It does not replace building with
the required MinGW/NASM toolchain or booting the resulting image.

Remove generated artifacts:

```sh
make clean
```

The build outputs are written beneath `bootloader/build/` and `kernel/build/`.
These directories are generated and should not be committed.

## Run in QEMU

```sh
make run
```

The ESP image helper mounts a disk image and therefore requires permission to
mount loop devices. Review `scripts/build-esp.sh` before running it on a host
with different mount policies or firmware paths.

For debugging, use:

```sh
make debug
```

The GDB helper is:

```sh
make debug-gdb
```

See [Build and development](docs/boot/development/build-system.md) and
[Debugging](docs/boot/development/debugging.md) for details.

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

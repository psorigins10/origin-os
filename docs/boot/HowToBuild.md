# Build ORIGIN OS

ORIGIN OS uses CMake with Ninja. Install CMake, Ninja, Python 3, NASM,
MinGW-w64 GCC, and the host-specific kernel compiler. QEMU, OVMF, and mtools
are additionally required for the emulator workflow.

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

Configure and build from the repository root:

```sh
cmake --preset default
cmake --build --preset default
```

Build outputs:

```text
build/artifacts/bootloader/BOOTX64.EFI
build/artifacts/kernel/kernel.elf
```

Create the FAT32 EFI System Partition and launch QEMU:

```sh
cmake --build build --target run
```

## Useful targets

```sh
cmake --build build --target bootloader
cmake --build build --target kernel
cmake --build build --target esp
cmake --build build --target check-c
cmake --build build --target test
cmake --build build --target clean
```

## Kernel debugging

Start QEMU paused with its GDB remote stub:

```sh
cmake --build build --target debug
```

In a second terminal, attach GDB:

```sh
cmake --build build --target debug-gdb
```

See [Kernel Debugging](development/debugging.md) for setup details and GDB
commands. See [Cross-platform build setup](../development/cross-platform-build.md)
for compiler installation and Windows/Linux/WSL2 configuration.

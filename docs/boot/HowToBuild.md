# Build ORIGIN OS

ORIGIN OS uses CMake with Ninja. Install CMake, Ninja, Python 3, NASM,
MinGW-w64 GCC, and the host-specific kernel compiler. QEMU, OVMF, and mtools
are additionally required for the emulator workflow.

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

## Want To Build Yourself??
### Follow this quick build guide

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



Build the EFI System Partition (ESP) image and run ORIGIN OS using QEMU and OVMF:

```bash
make run
```

QEMU uses OVMF to provide the UEFI firmware environment. Serial output is redirected to the host terminal.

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

See [Kernel Debugging](development/debugging.md) for setup details and GDB commands.
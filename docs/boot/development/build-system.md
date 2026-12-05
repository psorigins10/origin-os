# Build system

ORIGIN OS uses a single GNU Make entry point for Linux, native Windows 10/11,
and WSL2. The Makefile builds the UEFI application and freestanding x86-64
kernel. Host operations are delegated to `scripts/origin.py`, avoiding Linux-
only commands such as `mount`, `umount`, `sudo`, `truncate`, and `rm -rf`.

See [Cross-platform build setup](../../development/cross-platform-build.md)
for full installation instructions and host-specific configuration.

## Toolchain roles

| Tool | Role |
| --- | --- |
| `x86_64-w64-mingw32-gcc` | Build the PE/COFF UEFI application |
| Linux/WSL `gcc` | Compile and link the ELF64 kernel |
| Windows `clang` + `lld` | Compile and link the ELF64 kernel using `x86_64-unknown-elf` |
| `nasm` | Assemble x86-64 entry and low-level routines as ELF64 objects |
| GNU Make | Resolve source dependencies and orchestrate targets |
| Python 3 | Portable host-side build, image, cleanup, and QEMU utilities |
| `mtools` | Create and populate the FAT32 ESP image without mounting it |

The bootloader and kernel are separate binaries with different platform
assumptions. Do not substitute a Windows PE/COFF-targeting compiler for the
ELF-targeting kernel compiler.

## Targets

Run these commands from the repository root:

```sh
make          # Build bootloader and kernel
make help     # Show supported targets
make bootloader
make kernel
make esp      # Create the FAT32 EFI System Partition image
make run      # Build and launch QEMU
make debug    # Launch QEMU paused with a GDB server
make clean
make check-c
```

The default target is `all`. C compiler dependency files are generated with
`-MMD -MP` and included by Make so header changes trigger recompilation.

`make check-c` runs warning-as-error syntax checks over the C translation
units. It uses the configured kernel compiler for kernel sources and the
configured UEFI compiler for bootloader sources. The bootloader pass uses
`-fshort-wchar` to model UEFI's 16-bit `CHAR16` string literals. This is a fast
source check, not a replacement for target linking or a boot test.

## Outputs

- `bootloader/build/efi/BOOTX64.EFI` — UEFI application.
- `kernel/build/bin/kernel.elf` — ELF64 kernel.
- `bootloader/build/obj/` and `kernel/build/obj/` — intermediate objects and
  dependency files.
- `bootloader/build/esp/esp.img` — generated FAT32 EFI System Partition image.

Generated build outputs should not be committed.

## ESP image creation

`make esp` invokes `scripts/origin.py esp`. The helper recreates a 64 MiB FAT32
image using `mformat`, creates the directory structure with `mmd`, and copies
the bootloader and kernel with `mcopy`. It does not mount a loop device, assign
a drive letter, or request administrator privileges. Install `mtools` on the
host and ensure `mformat`, `mmd`, and `mcopy` are available on `PATH`.

## Compiler configuration

The Makefile selects defaults based on the host. Override tool names or paths
without modifying project files:

```sh
make BOOT_CC=x86_64-w64-mingw32-gcc KERNEL_CC=gcc NASM=nasm PYTHON=python3
```

On native Windows, the kernel compiler must target ELF64. The configured
default is Clang with `--target=x86_64-unknown-elf -fuse-ld=lld`. The UEFI
compiler remains MinGW-w64 GCC. See the cross-platform guide for the exact
MSYS2 packages and override examples.

## QEMU workflow

`make run` builds the project, creates the ESP image, locates
`qemu-system-x86_64`, discovers an OVMF code firmware image, and launches QEMU.
`make debug` adds QEMU's `-s -S` options so a GDB client can attach before the
CPU starts. Firmware and emulator paths can be overridden with `OVMF_CODE` and
`QEMU` environment variables.

For example:

```sh
OVMF_CODE=/path/to/OVMF_CODE.fd QEMU=/path/to/qemu-system-x86_64 make run
```

OVMF packaging differs by distribution and QEMU installation. If automatic
discovery fails, set `OVMF_CODE` to the full path of the firmware code image.
The variables firmware image is not used by the current launch helper.

## Diagnostics and limitations

Both C compilation paths enable common warnings (`-Wall`, `-Wextra`,
`-Wformat=2`, `-Wundef`, and `-Wstrict-prototypes`). Warnings are not promoted
to errors during the full build because compiler versions and firmware headers
can vary; the syntax-check target does use `-Werror`.

Host build support does not guarantee that every compiler/firmware combination
or physical machine has been validated. Native Windows is supported through
the MSYS2 UCRT64 GNU Make environment; plain Command Prompt or PowerShell is
not the supported shell for the Makefile workflow.

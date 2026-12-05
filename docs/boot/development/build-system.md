# Build system

The repository uses a top-level GNU Makefile to build the UEFI application and
the freestanding x86-64 kernel.

## Toolchain roles

| Tool | Role |
| --- | --- |
| `x86_64-w64-mingw32-gcc` | Build the PE/COFF UEFI application |
| `gcc` | Compile freestanding kernel C |
| `nasm` | Assemble x86-64 entry and low-level routines |
| `make` | Resolve source dependencies and orchestrate targets |

The bootloader and kernel are separate binaries with different platform
assumptions. Do not substitute the host compiler for the MinGW compiler when
producing the UEFI executable.

## Targets

Run these commands from the repository root:

```sh
make          # Build bootloader and kernel
make help     # Show supported targets
make bootloader
make kernel
make clean
make check-c
```

The default target is `all`. C compiler dependency files are generated with
`-MMD -MP` and included by Make so header changes trigger recompilation.

`make check-c` runs warning-as-error syntax checks for all C translation units
using the host GCC. The bootloader pass uses `-fshort-wchar` to model UEFI's
16-bit `CHAR16` string literals. This check is useful for quick feedback but
does not validate target-specific code generation, assembly, linking, or boot
behavior.

## Outputs

- `bootloader/build/efi/BOOTX64.EFI` — UEFI application.
- `kernel/build/bin/kernel.elf` — ELF64 kernel.
- `bootloader/build/obj/` and `kernel/build/obj/` — intermediate objects and
  dependency files.
- `bootloader/build/esp/` — generated EFI System Partition image.

Generated build outputs should not be committed.

## Diagnostics

Both C compilation paths enable common warnings (`-Wall`, `-Wextra`,
`-Wformat=2`, `-Wundef`, and `-Wstrict-prototypes`). Warnings are not promoted
to errors by default because compiler versions and firmware headers can vary;
contributors should nevertheless resolve newly introduced warnings.

## QEMU workflow

`make run` builds the project, creates or updates the ESP image, and launches
QEMU using `scripts/run-qemu.sh`. The current scripts assume a Linux host,
loop-device mount support, `sudo`, `mkfs.fat`, QEMU, and the OVMF firmware path
documented in the root README.

Review `scripts/build-esp.sh` before use: it mounts a disk image and invokes
privileged filesystem operations. Host distributions may package OVMF at a
different path; adjust the run script for the local installation rather than
assuming the path is universal.

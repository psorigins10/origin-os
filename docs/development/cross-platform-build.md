# Cross-platform build system

ORIGIN OS uses one GNU Make entry point and a small set of Python host tools to
support Linux, native Windows 10/11, and Windows Subsystem for Linux (WSL2).
The target artifacts are the same on all hosts: `BOOTX64.EFI`, the ELF64
`kernel.elf`, and a FAT32 EFI System Partition image.

## Supported host environments

| Host | Build environment | Kernel compiler default |
| --- | --- | --- |
| Linux x86-64 | GNU Make, GCC, MinGW-w64, NASM | host `gcc` |
| Windows 10/11 | MSYS2 UCRT64 terminal and GNU Make | Clang targeting `x86_64-unknown-elf`, linked by LLD |
| WSL2 (Ubuntu/Debian) | Linux toolchain inside WSL | host `gcc` |

WSL2 follows the Linux configuration. Native Windows support does not require
WSL, but the recommended Windows command environment is MSYS2 UCRT64. This
provides a consistent POSIX-compatible GNU Make runtime while all compilers,
Python utilities, QEMU, and generated artifacts run on Windows itself.

## Linux and WSL2 prerequisites

On Debian or Ubuntu, install the build and emulator tools:

```sh
sudo apt update
sudo apt install build-essential gcc-mingw-w64-x86-64 nasm make python3 mtools qemu-system-x86 ovmf
```

Package names can vary by distribution. Ensure `x86_64-w64-mingw32-gcc`,
`gcc`, `nasm`, `mformat`, `mmd`, `mcopy`, `qemu-system-x86_64`, and an OVMF
firmware image are available on `PATH` or configured explicitly.

## Native Windows 10/11 setup

1. Install [MSYS2](https://www.msys2.org/).
2. Open the **MSYS2 UCRT64** terminal (not the plain MSYS terminal).
3. Update the package database and install the toolchain:

```sh
pacman -Syu
# If the terminal closes during the update, reopen UCRT64 and run the update again.
pacman -S --needed \
  mingw-w64-ucrt-x86_64-gcc \
  mingw-w64-ucrt-x86_64-clang \
  mingw-w64-ucrt-x86_64-lld \
  mingw-w64-ucrt-x86_64-nasm \
  mingw-w64-ucrt-x86_64-mtools \
  mingw-w64-ucrt-x86_64-python \
  make
```

Install QEMU for Windows and an x86-64 OVMF firmware package/build. Ensure
`qemu-system-x86_64.exe` is on `PATH`. If firmware auto-detection does not find
your OVMF code image, set `OVMF_CODE` to its full path (for example, from the
QEMU/EDK2 installation). Use forward slashes or quote paths containing spaces.

Run commands from the UCRT64 terminal at the repository root:

```sh
make help
make
make check-c
make run
```

The Windows kernel compiler default is Clang with the ELF target and LLD. The
UEFI application uses the MinGW-w64 cross compiler. If your toolchain is
installed under different executable names, override the variables, e.g.:

```sh
make BOOT_CC=/ucrt64/bin/x86_64-w64-mingw32-gcc.exe
make KERNEL_CC=clang KERNEL_TARGET_FLAGS="--target=x86_64-unknown-elf -fuse-ld=lld"
```

The `.cmd` helpers in `scripts/` are optional entry points for Windows
Command Prompt when Python is installed and available through the `py` launcher.
The complete Make workflow is documented and tested from the MSYS2 UCRT64
terminal; a plain `cmd.exe`/PowerShell session is not the supported GNU Make
shell environment.

## WSL2 setup

Install a Linux distribution (Ubuntu is a common choice) under WSL2, then use
the Linux prerequisites above. Keep the working tree inside the WSL filesystem
(e.g. `~/src/origin-os`) for more predictable permissions and better build
performance. The Makefile detects WSL as Linux, so no separate WSL-specific
build configuration is required.

QEMU can run inside WSL2 with the appropriate WSLg/graphics configuration, or
you can build in WSL and run the resulting ESP image with a Windows QEMU
installation. For the latter, set `QEMU` and `OVMF_CODE` to the relevant
executables/files visible from the WSL environment; Windows paths are usually
available below `/mnt/c/`.

## Build targets

| Command | Purpose |
| --- | --- |
| `make` / `make all` | Build the UEFI bootloader and ELF kernel |
| `make bootloader` | Build `BOOTX64.EFI` |
| `make kernel` | Build `kernel.elf` |
| `make esp` | Create and populate `bootloader/build/esp/esp.img` |
| `make run` | Build everything, create the ESP, and launch QEMU |
| `make debug` | Launch QEMU paused with its GDB server enabled |
| `make debug-gdb` | Attach GDB using `scripts/kernel.gdb` |
| `make check-c` | Run host compiler syntax checks |
| `make clean` | Remove generated build artifacts |

## ESP image creation

`scripts/origin.py esp` creates a FAT32 image with `mformat`, then copies the
bootloader and kernel into it with `mmd` and `mcopy`. This avoids loop-device
mounting, `sudo`, drive-letter mounting, and administrator privileges. Install
the `mtools` package on every host used to create the image.

The image is recreated on each `make esp` invocation, so obsolete files cannot
remain from a previous build. The default size is 64 MiB; use the helper directly
to select another size:

```sh
python scripts/origin.py esp --size-mib 96
```

## QEMU and firmware configuration

The run helper locates `qemu-system-x86_64` on `PATH` and searches common Linux,
MSYS2, and Windows QEMU locations for OVMF. Override discovery when needed:

```sh
QEMU=/path/to/qemu-system-x86_64 OVMF_CODE=/path/to/OVMF_CODE.fd make run
```

In Windows UCRT64, use the corresponding `.exe` paths. `OVMF_CODE` must point
to a read-only UEFI code firmware image, not a variables image. Firmware
packaging differs between distributions and QEMU builds, so explicit override
is the reliable fallback.

## Toolchain overrides

All tool names can be overridden without editing the Makefile:

```sh
make BOOT_CC=x86_64-w64-mingw32-gcc KERNEL_CC=gcc NASM=nasm PYTHON=python3
```

For native Windows, keep the kernel compiler targeting ELF64. A normal
Windows-targeting MinGW compiler produces PE/COFF objects and is not a
substitute for the ELF kernel toolchain.

## Troubleshooting

- **`mformat`, `mmd`, or `mcopy` not found:** install `mtools` and ensure its
  executables are on `PATH`.
- **OVMF not found:** set `OVMF_CODE` to the exact firmware code image path.
- **QEMU not found:** install QEMU and set `QEMU` to its executable if needed.
- **Windows kernel link errors:** verify Clang is using
  `--target=x86_64-unknown-elf` and LLD is installed. Do not use the default
  Windows PE target for the kernel.
- **GNU Make cannot run a recipe on Windows:** use the MSYS2 UCRT64 terminal
  and its `make` package, rather than launching a Unix-oriented Makefile from
  plain Command Prompt.
- **WSL file permission/performance problems:** keep the repository under the
  WSL Linux home directory instead of `/mnt/c`.

## Scope and limitations

Cross-platform host support means the build and emulator utilities are
available on these environments. It does not imply that every host has been
validated against every compiler/firmware combination, nor that ORIGIN OS boots
on every physical machine. Native Windows builds require the stated ELF-target
Clang/LLD toolchain; Linux and WSL builds use the host GCC default.

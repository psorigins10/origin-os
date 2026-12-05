# Build system

ORIGIN OS uses **CMake with Ninja** as its primary build system. CMake manages
the freestanding x86-64 ELF kernel, the separately compiled PE/COFF UEFI
bootloader, NASM assembly, diagnostics, ESP image creation, and QEMU/GDB
workflows. Python host utilities and `mtools` keep ESP creation portable and
avoid privileged disk mounting.

See [Cross-platform build setup](../../development/cross-platform-build.md)
for installation instructions and platform-specific notes.

## Toolchain roles

| Tool | Role |
| --- | --- |
| CMake | Configure and generate the build graph |
| Ninja | Execute incremental builds (recommended generator) |
| `x86_64-w64-mingw32-gcc` | Build the PE/COFF UEFI application |
| Linux/WSL `gcc` | Compile and link the ELF64 kernel |
| Windows `clang` + `lld` | Compile and link the ELF64 kernel using `x86_64-unknown-elf` |
| `nasm` | Assemble x86-64 entry and low-level routines as ELF64 objects |
| Python 3 | Portable ESP-image and QEMU helper utilities |
| `mtools` | Create and populate the FAT32 ESP image without mounting it |

The bootloader and kernel are separate binaries with different platform
assumptions. The UEFI sources are compiled with MinGW-w64; the kernel uses the
host GCC on Linux/WSL or Clang/LLD on native Windows.

## Configure and build

From the repository root:

```sh
cmake --preset default
cmake --build --preset default
```

The default preset uses Ninja and creates the build tree in `build/`. To
configure manually:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

## Build targets

```sh
cmake --build build --target bootloader
cmake --build build --target kernel
cmake --build build --target esp
cmake --build build --target run
cmake --build build --target debug
cmake --build build --target debug-gdb
cmake --build build --target check-c
cmake --build build --target test
cmake --build build --target test-memory-map
cmake --build build --target efi-test
cmake --build build --target efi-test-deploy
cmake --build build --target efi-test-run
cmake --build build --target clean
```

The default build builds the UEFI bootloader and kernel. The memory-map
diagnostic is compiled into the kernel and called from `kernel/init/kernel.c`
after the boot information and memory map have been validated. `test-memory-map`
rebuilds that kernel target. `efi-test` builds the standalone UEFI application
in `tests/efi/`.

`check-c` runs warning-as-error syntax checks over kernel and bootloader C
translation units. The bootloader pass uses `-fshort-wchar` to model UEFI's
16-bit `CHAR16` string literals. This is a fast source check, not a replacement
for target linking or a boot test.

## Outputs

- `build/artifacts/bootloader/BOOTX64.EFI` — UEFI application.
- `build/artifacts/kernel/kernel.elf` — ELF64 kernel with debug information.
- `build/artifacts/tests/efi/TEST.EFI` — standalone EFI test application.
- `build/esp/esp.img` — generated FAT32 EFI System Partition image.
- `build/obj/` — intermediate object and dependency files.

Generated build outputs should not be committed.

## ESP image creation

`cmake --build build --target esp` invokes `scripts/origin.py esp`. The helper
recreates a 64 MiB FAT32 image using `mformat`, creates the directory structure
with `mmd`, and copies the bootloader and kernel with `mcopy`. It does not mount
a loop device, assign a drive letter, or request administrator privileges.
Install `mtools` and ensure `mformat`, `mmd`, and `mcopy` are available on
`PATH`. Set `-DORIGIN_ESP_SIZE_MIB=96` at configure time to change the image size.

## Compiler configuration

CMake selects the kernel compiler from the host. Linux and WSL use the default
C compiler (normally GCC). Native Windows selects Clang and the
`x86_64-unknown-elf` target, with LLD for linking. The UEFI compiler remains
MinGW-w64 GCC. Override tool paths at configure time:

```sh
cmake -S . -B build -G Ninja \
  -DORIGIN_BOOT_CC=/path/to/x86_64-w64-mingw32-gcc \
  -DORIGIN_NASM=/path/to/nasm
```

To select a different kernel compiler, configure a fresh build directory and
set `-DCMAKE_C_COMPILER=/path/to/compiler`. Native Windows kernel builds must
use an ELF-capable Clang toolchain and LLD.

## QEMU workflow

`cmake --build build --target run` builds the project, creates the ESP image,
locates `qemu-system-x86_64`, discovers an OVMF code firmware image, and launches
QEMU. `debug` adds QEMU's `-s -S` options so GDB can attach before the CPU
starts. Set `ORIGIN_OVMF_CODE` at configure time or `OVMF_CODE` in the
environment if automatic firmware discovery does not find the code image.
The QEMU executable can be overridden with `-DORIGIN_QEMU=/path/to/qemu`
at configure time or with the `QEMU` environment variable.

For example:

```sh
OVMF_CODE=/path/to/OVMF_CODE.fd QEMU=/path/to/qemu-system-x86_64 \
  cmake --build build --target run
```

## Clean builds

```sh
cmake --build build --target clean
```

This removes generated Ninja/CMake outputs in the selected build directory.
To start over with a fresh configuration, remove `build/` and configure again.

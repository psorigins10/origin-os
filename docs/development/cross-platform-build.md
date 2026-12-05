# Cross-platform build system

ORIGIN OS uses **CMake + Ninja** and Python host utilities to support Linux,
native Windows 10/11, and Windows Subsystem for Linux (WSL2). The target
artifacts are the same on all hosts: `BOOTX64.EFI`, the ELF64 `kernel.elf`, and
a FAT32 EFI System Partition image.

## Supported host environments

| Host | Build environment | Kernel compiler default |
| --- | --- | --- |
| Linux x86-64 | CMake, Ninja, GCC, MinGW-w64, NASM | host `gcc` |
| Windows 10/11 | MSYS2 UCRT64, CMake, Ninja, Clang/LLD, MinGW-w64, NASM | Clang targeting `x86_64-unknown-elf` |
| WSL2 (Ubuntu/Debian) | Linux toolchain inside WSL | host `gcc` |

WSL2 follows the Linux configuration. Native Windows builds are recommended
from the MSYS2 UCRT64 terminal so compiler, Python, NASM, mtools, and QEMU
executables are available in one environment.

## Linux and WSL2 prerequisites

On Debian or Ubuntu, install the build and emulator tools:

```sh
sudo apt update
sudo apt install cmake ninja-build gcc gcc-mingw-w64-x86-64 nasm python3 mtools qemu-system-x86 ovmf gdb
```

Ensure `cmake`, `ninja`, `gcc`, `x86_64-w64-mingw32-gcc`, `nasm`, `mformat`,
`mmd`, `mcopy`, `qemu-system-x86_64`, and an OVMF firmware image are available.

## Native Windows 10/11 setup

1. Install [MSYS2](https://www.msys2.org/).
2. Open the **MSYS2 UCRT64** terminal.
3. Update the package database and install the toolchain:

```sh
pacman -Syu
# If the terminal closes during the update, reopen UCRT64 and run the update again.
pacman -S --needed \
  mingw-w64-ucrt-x86_64-cmake \
  mingw-w64-ucrt-x86_64-ninja \
  mingw-w64-ucrt-x86_64-gcc \
  mingw-w64-ucrt-x86_64-clang \
  mingw-w64-ucrt-x86_64-lld \
  mingw-w64-ucrt-x86_64-nasm \
  mingw-w64-ucrt-x86_64-mtools \
  mingw-w64-ucrt-x86_64-python \
  mingw-w64-ucrt-x86_64-gdb
```

Install QEMU for Windows and an x86-64 OVMF firmware package/build. Ensure
`qemu-system-x86_64.exe` is on `PATH`. If firmware auto-detection does not find
your OVMF code image, set `OVMF_CODE` to its full path.

## Configure and build

From the repository root on any supported host:

```sh
cmake --preset default
cmake --build --preset default
```

The preset selects Ninja and a Debug build in `build/`. Equivalent explicit
commands are:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

On native Windows, CMake automatically selects Clang for the kernel and
configures the `x86_64-unknown-elf` target. MinGW-w64 GCC is used separately
for the UEFI bootloader. If the MinGW compiler has a non-standard executable
name or path, pass it during configuration:

```sh
cmake -S . -B build -G Ninja \
  -DORIGIN_BOOT_CC=/ucrt64/bin/x86_64-w64-mingw32-gcc.exe
```

Other configurable tools include `ORIGIN_NASM`, `ORIGIN_QEMU`, `ORIGIN_GDB`,
and `ORIGIN_OVMF_CODE`. A different kernel compiler can be selected with
`-DCMAKE_C_COMPILER=/path/to/compiler`; native Windows must retain an
ELF-targeting Clang/LLD toolchain.

## Build targets

| Command | Purpose |
| --- | --- |
| `cmake --build build` | Build the UEFI bootloader and ELF kernel |
| `cmake --build build --target bootloader` | Build `BOOTX64.EFI` |
| `cmake --build build --target kernel` | Build `kernel.elf` |
| `cmake --build build --target esp` | Create and populate `build/esp/esp.img` |
| `cmake --build build --target run` | Build everything, create the ESP, and launch QEMU |
| `cmake --build build --target debug` | Launch QEMU paused with its GDB server enabled |
| `cmake --build build --target debug-gdb` | Attach GDB using `scripts/kernel.gdb` |
| `cmake --build build --target check-c` | Run host compiler syntax checks |
| `cmake --build build --target test` | Build kernel diagnostics and the standalone EFI test |
| `cmake --build build --target efi-test-deploy` | Copy `TEST.EFI` into the ESP image |
| `cmake --build build --target efi-test-run` | Launch QEMU with `TEST.EFI` installed |
| `cmake --build build --target clean` | Remove generated CMake build artifacts |

## ESP image creation

The `esp` target creates a FAT32 image with `mformat`, then copies the
bootloader and kernel into it with `mmd` and `mcopy`. This avoids loop-device
mounting, `sudo`, drive-letter mounting, and administrator privileges. Install
`mtools` on every host used to create the image. The default image size is
64 MiB and can be changed with `-DORIGIN_ESP_SIZE_MIB=96` at configure time.

## QEMU and OVMF

The `run` and `debug` targets use the Python helper to locate QEMU and OVMF.
Set `QEMU` to override the QEMU executable and `OVMF_CODE` to specify the full
path to the firmware code image. `debug` starts QEMU with `-s -S`; in a second
terminal run:

```sh
cmake --build build --target debug-gdb
```

## WSL2 notes

Install a Linux distribution (Ubuntu is common) under WSL2 and use the Linux
prerequisites above. Keep the working tree inside the WSL filesystem (for
example, `~/src/origin-os`) for more predictable permissions and build
performance. QEMU can run inside WSL2 with suitable WSLg configuration, or the
ESP image can be run by a Windows QEMU installation.

## Build outputs

- `build/artifacts/bootloader/BOOTX64.EFI`
- `build/artifacts/kernel/kernel.elf`
- `build/artifacts/tests/efi/TEST.EFI`
- `build/esp/esp.img`

All generated outputs are ignored by Git and should not be committed.

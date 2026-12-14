# ORIGIN OS — Cross Platform Build System & Development Setup

> **Documentation notice:** This document is generated with the assistance of a Large Language Model (LLM). It may contain mistakes, outdated information, or incorrect commands. Always verify commands and package availability against official documentation when necessary.

ORIGIN OS uses **CMake + Ninja** and Python host utilities to support Linux, native Windows 10/11, and Windows Subsystem for Linux (WSL2).

The build system produces the same target artifacts across all supported hosts:

- `BOOTX64.EFI` — UEFI bootloader.
- `kernel.elf` — ELF64 kernel.
- `esp.img` — FAT32 EFI System Partition image.

Windows requires additional setup because its build environment combines multiple toolchains and utilities. This guide provides a detailed Windows installation procedure, firmware configuration, common failure fixes, and verification steps.

---

# 1. Supported Host Environments

| Host | Build environment | Kernel compiler default |
|---|---|---|
| Linux x86-64 | CMake, Ninja, GCC, MinGW-w64, NASM | Host GCC |
| Windows 10/11 | MSYS2 UCRT64, CMake, Ninja, Clang/LLD, MinGW-w64, NASM | Clang targeting `x86_64-unknown-elf` |
| WSL2 (Ubuntu/Debian) | Linux toolchain inside WSL | Host GCC |

**Recommended environments:**

- Linux: Native Linux development environment.
- Windows: MSYS2 UCRT64 terminal.
- WSL2: Ubuntu or Debian inside WSL.

Native Windows development should preferably be performed entirely inside MSYS2 UCRT64 to avoid mixing incompatible executables, libraries, and environment paths.

---

# 2. Linux and WSL2 Setup

Linux and WSL2 use the same configuration.

## 2.1 Install prerequisites

On Ubuntu or Debian:

```bash
sudo apt update

sudo apt install \
    cmake \
    ninja-build \
    gcc \
    gcc-mingw-w64-x86-64 \
    nasm \
    python3 \
    mtools \
    qemu-system-x86 \
    ovmf \
    gdb
```

## 2.2 Verify installations

```bash
cmake --version
ninja --version
gcc --version
x86_64-w64-mingw32-gcc --version
nasm -v
python3 --version
qemu-system-x86_64 --version
```

Check for OVMF:

```bash
find /usr/share -type f \
    \( -name 'OVMF_CODE*.fd' -o -name 'OVMF_VARS*.fd' \)
```

If necessary, configure the firmware manually:

```bash
export OVMF_CODE=/usr/share/OVMF/OVMF_CODE.fd
```

Use the actual path returned by `find`.

## 2.3 Configure and build

```bash
cmake --preset default
cmake --build --preset default
```

Launch:

```bash
cmake --build build --target run
```

Linux and WSL2 users can skip the native Windows instructions below.

---

# 3. Native Windows 10/11 Setup

Windows requires a little more preparation because ORIGIN OS uses different compilers and tools for its UEFI bootloader, kernel, disk image, and emulator.

The recommended setup uses:

- MSYS2 UCRT64.
- CMake.
- Ninja.
- Clang and LLD.
- MinGW-w64 GCC.
- NASM.
- Python.
- mtools.
- QEMU.
- OVMF (UEFI firmware).

## 3.1 Install MSYS2

Download MSYS2 from:

https://www.msys2.org/

Install it using the default location:

```text
C:\msys64
```

After installation, open:

**MSYS2 UCRT64**

Do not use the following terminals for the recommended native Windows build:

- MSYS2 MSYS.
- MSYS2 MINGW64.
- Windows CMD.
- PowerShell.

The UCRT64 environment is important because it provides a consistent set of executables and libraries.

## 3.2 Update MSYS2

Before installing development tools, update the package database and system.

```bash
pacman -Syu
```

If MSYS2 asks you to close the terminal, close it.

Reopen MSYS2 UCRT64 and execute:

```bash
pacman -Syu
```

Repeat until there are no remaining updates.

**Important:** Do not interrupt package installation or manually delete package database files.

If package signature verification fails, see the troubleshooting section before proceeding.

## 3.3 Install the development toolchain

Execute:

```bash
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

These packages provide the tools required for compilation and EFI image creation.

### Why are two compilers required?

ORIGIN OS uses separate toolchains for its bootloader and kernel.

**UEFI bootloader:**

```text
MinGW-w64 GCC
```

This produces the Windows-compatible EFI executable:

```text
BOOTX64.EFI
```

**Kernel:**

```text
Clang + LLD
Target: x86_64-unknown-elf
```

This produces:

```text
kernel.elf
```

The kernel must be compiled for the ELF target rather than the normal Windows executable target.

Do not replace the kernel compiler with ordinary MinGW GCC unless the build configuration explicitly supports it.

## 3.4 Install and configure QEMU

QEMU is responsible for emulating the x86-64 machine.

Install it through MSYS2:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-qemu
```

Verify:

```bash
qemu-system-x86_64 --version
```

Check the executable location:

```bash
which qemu-system-x86_64
```

The expected location is generally:

```text
/ucrt64/bin/qemu-system-x86_64.exe
```

In Windows, this corresponds to:

```text
C:\msys64\ucrt64\bin\qemu-system-x86_64.exe
```

If QEMU is installed but ORIGIN OS cannot locate it, configure its path:

```bash
export QEMU=/ucrt64/bin/qemu-system-x86_64.exe
```

Alternatively, from PowerShell:

```powershell
$env:QEMU = "C:\msys64\ucrt64\bin\qemu-system-x86_64.exe"
```

These environment variables apply only to the current terminal session.

---

# 4. OVMF Installation and Configuration on Windows

**This is one of the most important steps in the Windows setup.**

QEMU alone cannot provide a complete UEFI boot environment.

ORIGIN OS requires UEFI firmware to initialize the virtual machine and load `BOOTX64.EFI`.

OVMF (Open Virtual Machine Firmware) provides this functionality.

Without OVMF, QEMU may start but cannot boot the EFI System Partition using UEFI.

## 4.1 Understand the firmware files

OVMF commonly provides two firmware images:

| Firmware file | Purpose |
|---|---|
| `OVMF_CODE.fd` | UEFI firmware executable/code |
| `OVMF_VARS.fd` | Writable UEFI variable storage |

Some distributions use different names:

```text
OVMF_CODE.4m.fd
OVMF_VARS.4m.fd
edk2-x86_64-code.fd
edk2-i386-vars.fd
```

The exact filenames depend on the distribution and firmware build.

**Important:** Do not assume that every firmware filename is interchangeable. CODE and VARS images must be compatible, including their flash layout and size.

## 4.2 Install OVMF

On Windows, OVMF may be distributed separately from QEMU.

Possible sources include:

- QEMU Windows distributions: https://qemu.weilnetz.de/
- Official EDK II project: https://github.com/tianocore/edk2
- MSYS2 package repository: https://packages.msys2.org/

If using MSYS2, search the available package database:

```bash
pacman -Ss ovmf
```

You can also search package file databases:

```bash
pacman -Fy
pacman -Fx OVMF_CODE.fd
```

If a package containing the firmware is available, install the package identified by the search results.

Do not assume that installing QEMU automatically installs OVMF.

## 4.3 Locate the installed firmware

In PowerShell, search the MSYS2 installation:

```powershell
Get-ChildItem C:\msys64 -Recurse `
    -Include OVMF_CODE*.fd,edk2-x86_64-code.fd `
    -File -ErrorAction SilentlyContinue |
    Select-Object -ExpandProperty FullName
```

If you installed QEMU separately, check its installation directory too.

Common locations include:

```text
C:\Program Files\qemu\share\
C:\msys64\ucrt64\share\qemu\
C:\msys64\ucrt64\share\edk2-ovmf\
```

These are possible locations, not guaranteed installation paths.

## 4.4 Configure OVMF_CODE

Once you locate the actual firmware code image, configure:

PowerShell:

```powershell
$env:OVMF_CODE = "C:\path\to\OVMF_CODE.fd"
```

MSYS2 UCRT64:

```bash
export OVMF_CODE=/path/to/OVMF_CODE.fd
```

Alternatively, pass the firmware path to CMake during configuration:

```bash
cmake -S . -B build -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug \
    -DORIGIN_OVMF_CODE=/path/to/OVMF_CODE.fd
```

Use the actual Windows or MSYS2 path.

## 4.5 Configure OVMF_VARS when required

Some QEMU configurations also require a writable firmware variables image.

Locate the matching VARS image:

```powershell
Get-ChildItem C:\ -Recurse `
    -Include OVMF_VARS*.fd `
    -File -ErrorAction SilentlyContinue |
    Select-Object -ExpandProperty FullName
```

The QEMU command typically uses separate pflash drives for CODE and VARS.

A writable copy of the VARS image should be used rather than modifying the original firmware distribution file.

If the ORIGIN OS launcher currently supports only `OVMF_CODE`, it should be extended to support `OVMF_VARS` as well.

Do not pass a VARS image as the CODE image.

---

# 5. Verify the Complete Windows Toolchain

Before configuring the project, verify the required programs.

Open MSYS2 UCRT64 and execute:

```bash
cmake --version
ninja --version
gcc --version
clang --version
ld.lld --version
nasm -v
python --version
mformat --version
qemu-system-x86_64 --version
```

Verify the MinGW compiler:

```bash
which x86_64-w64-mingw32-gcc
```

Verify QEMU:

```bash
which qemu-system-x86_64
```

Verify the environment:

```bash
echo $MSYSTEM
```

Expected output:

```text
UCRT64
```

If these commands work, the basic development environment is ready.

---

# 6. Configure and Build ORIGIN OS on Windows

Open MSYS2 UCRT64 and navigate to the repository.

For example:

```bash
cd /c/PSOrigins/Projects/origin-os
```

Configure the project:

```bash
cmake --preset default
```

Build:

```bash
cmake --build --preset default
```

Alternatively:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

On native Windows, CMake automatically selects Clang for the kernel and configures the ELF target.

MinGW-w64 GCC is used separately for the bootloader.

If the MinGW compiler has a non-standard executable name or path, specify it:

```bash
cmake -S . -B build -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug \
    -DORIGIN_BOOT_CC=/ucrt64/bin/x86_64-w64-mingw32-gcc.exe
```

If you change compiler configuration after the initial CMake configuration, consider using a fresh build directory to avoid cached compiler settings.

---

# 7. Build Targets

| Command | Purpose |
|---|---|
| `cmake --build build` | Build bootloader and kernel |
| `cmake --build build --target bootloader` | Build `BOOTX64.EFI` |
| `cmake --build build --target kernel` | Build `kernel.elf` |
| `cmake --build build --target esp` | Create and populate the ESP image |
| `cmake --build build --target run` | Build everything and launch QEMU |
| `cmake --build build --target debug` | Launch QEMU paused with GDB server |
| `cmake --build build --target debug-gdb` | Attach GDB |
| `cmake --build build --target check-c` | Run host compiler syntax checks |
| `cmake --build build --target test` | Build diagnostics and EFI tests |
| `cmake --build build --target efi-test-deploy` | Deploy `TEST.EFI` into the ESP |
| `cmake --build build --target efi-test-run` | Launch QEMU with EFI test installed |
| `cmake --build build --target clean` | Remove generated build artifacts |

---

# 8. EFI System Partition Creation

ORIGIN OS uses `mtools` to create the FAT32 EFI System Partition image.

This approach avoids:

- Administrator privileges.
- Loop-device mounting.
- Manual drive mounting.
- Linux-only disk utilities.

The default ESP image size is 64 MiB.

The image contains:

```text
EFI/
└── BOOT/
    └── BOOTX64.EFI

boot/
└── kernel.elf
```

The ESP is created automatically:

```bash
cmake --build build --target esp
```

Expected output:

```text
build/esp/esp.img
```

To change the image size:

```bash
cmake -S . -B build \
    -DORIGIN_ESP_SIZE_MIB=96
```

Rebuild after changing the configuration.

---

# 9. Launch ORIGIN OS in QEMU

After the build completes, configure the firmware if automatic detection does not work.

PowerShell:

```powershell
$env:OVMF_CODE = "C:\path\to\OVMF_CODE.fd"
```

Then:

```powershell
cmake --build build --target run
```

Or, from MSYS2 UCRT64:

```bash
export OVMF_CODE=/path/to/OVMF_CODE.fd

cmake --build build --target run
```

The launcher should:

1. Locate QEMU.
2. Locate OVMF.
3. Prepare the firmware configuration.
4. Attach the ESP image.
5. Start the virtual machine.

If everything works, QEMU should launch and begin the UEFI boot process.

---

# 10. Windows Troubleshooting Guide

This section covers common problems encountered while setting up and running ORIGIN OS on Windows.

## 10.1 QEMU is not recognized

**Error:**

```text
qemu-system-x86_64: command not found
```

Or:

```text
Could not locate QEMU executable.
```

**Cause:**

QEMU is not installed or its executable directory is missing from PATH.

**Solution:**

Verify installation:

```powershell
where.exe qemu-system-x86_64
```

Expected:

```text
C:\msys64\ucrt64\bin\qemu-system-x86_64.exe
```

If installed but not found, add its directory to the current PowerShell session:

```powershell
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
```

Or explicitly configure:

```powershell
$env:QEMU = "C:\msys64\ucrt64\bin\qemu-system-x86_64.exe"
```

## 10.2 OVMF firmware cannot be located

**Error:**

```text
origin: error: Could not locate OVMF firmware.

Set OVMF_CODE to the full path of your OVMF_CODE firmware file.
```

**Cause:**

The launcher cannot find the firmware image.

Installing QEMU does not necessarily install OVMF.

**Solution:**

Search for the firmware:

```powershell
Get-ChildItem C:\ -Recurse `
    -Include OVMF_CODE*.fd,edk2-x86_64-code.fd `
    -File -ErrorAction SilentlyContinue
```

If found:

```powershell
$env:OVMF_CODE = "C:\actual\path\to\firmware.fd"
```

Verify:

```powershell
Test-Path $env:OVMF_CODE
```

Expected:

```text
True
```

If no file is found, install an appropriate x86-64 OVMF distribution.

Do not repeatedly change `OVMF_CODE` to paths that do not exist.

**Important:** If the installed firmware uses a different filename, the launcher must support that firmware format and its matching VARS image. Renaming a firmware file does not make incompatible firmware compatible.

## 10.3 OVMF_CODE is configured but the launcher still fails

**Possible causes:**

- Incorrect firmware path.
- Firmware file does not exist.
- Environment variable is not inherited by the build process.
- Launcher only checks its own configuration variable.
- CMake cached a different firmware setting.

Check:

```powershell
$env:OVMF_CODE
Test-Path $env:OVMF_CODE
```

Check the CMake cache:

```powershell
Select-String -Path build\CMakeCache.txt -Pattern "OVMF"
```

Try configuring explicitly:

```powershell
cmake -S . -B build -G Ninja `
    -DCMAKE_BUILD_TYPE=Debug `
    -DORIGIN_OVMF_CODE="$env:OVMF_CODE"
```

Then:

```powershell
cmake --build build --target run
```

The Python launcher must also correctly recognize the configured variable.

## 10.4 QEMU starts but cannot boot the EFI image

**Possible causes:**

- Incorrect EFI System Partition.
- Missing `BOOTX64.EFI`.
- Incorrect QEMU drive configuration.
- Firmware is not configured for UEFI boot.
- Firmware variables image is missing or incompatible.

Verify the ESP contents:

```bash
mdir -i build/esp/esp.img ::
mdir -i build/esp/esp.img ::/EFI/BOOT
mdir -i build/esp/esp.img ::/boot
```

Expected files:

```text
EFI/BOOT/BOOTX64.EFI
boot/kernel.elf
```

If files are missing, rebuild:

```bash
cmake --build build --target esp
```

## 10.5 MSYS2 package signature verification fails

**Error:**

```text
error: mingw64: signature from "..." is invalid
```

**Possible causes:**

- Outdated MSYS2 installation.
- Outdated package database.
- Outdated keyring.
- Incorrect system clock.
- Corrupted or inconsistent package metadata.

**Solution:**

First verify that Windows has the correct date, time, and time zone.

Then open MSYS2 UCRT64 and run:

```bash
pacman -Syu
```

If the package database needs refreshing:

```bash
pacman -Syy
```

Update the keyring if the repository provides an applicable keyring package:

```bash
pacman -S --needed msys2-keyring
```

Then retry:

```bash
pacman -Syu
```

If verification still fails, inspect the exact package signature error and follow the official MSYS2 troubleshooting documentation:

https://www.msys2.org/docs/package-management/

**Never disable package signature verification as a workaround.**

## 10.6 CMake cannot locate Ninja

**Error:**

```text
CMake was unable to find a build program corresponding to Ninja.
```

Verify:

```bash
ninja --version
which ninja
```

If missing:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-ninja
```

Reconfigure:

```bash
cmake --preset default
```

## 10.7 Clang cannot produce an ELF kernel

**Possible error:**

```text
unsupported target
```

Or linker errors involving Windows PE/COFF output instead of ELF.

**Cause:**

The kernel is being compiled with the wrong target triple or linker.

The intended target is:

```text
x86_64-unknown-elf
```

Verify Clang:

```bash
clang --version
clang -print-targets
ld.lld --version
```

The kernel build must use the ELF-targeting Clang configuration and LLD.

Do not use the default Windows target for kernel compilation.

## 10.8 mformat, mmd, or mcopy cannot be found

**Error:**

```text
mformat: command not found
```

**Cause:**

mtools is missing or not on PATH.

Install:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-mtools
```

Verify:

```bash
mformat --version
mmd --help
mcopy --help
```

## 10.9 Python is not recognized

Verify:

```bash
python --version
which python
```

Install if missing:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-python
```

Use the UCRT64 Python installation consistently with the rest of the build environment.

## 10.10 Build works in MSYS2 but fails in PowerShell

This usually indicates an environment mismatch.

For example:

- PowerShell uses one Python installation.
- CMake uses another.
- Ninja comes from a different installation.
- MSYS2 executables are missing from PATH.

The recommended solution is to perform configuration, compilation, ESP creation, and QEMU execution from the same MSYS2 UCRT64 terminal.

Avoid mixing MSYS2, standalone Windows, and unrelated Python installations unless you intentionally configure their paths.

## 10.11 CMake uses an old compiler or cached configuration

CMake caches compiler and toolchain information.

If you change compilers or move between environments, an old build directory may contain invalid configuration.

Create a clean build directory:

```bash
rm -rf build
```

Then:

```bash
cmake --preset default
cmake --build --preset default
```

On Windows, perform these commands from MSYS2 UCRT64.

---

# 11. Debugging ORIGIN OS

ORIGIN OS supports QEMU-based kernel debugging.

Launch QEMU paused:

```bash
cmake --build build --target debug
```

In another terminal, attach GDB:

```bash
cmake --build build --target debug-gdb
```

The debug target starts QEMU with:

```text
-s -S
```

This enables the GDB server and pauses the virtual CPU until the debugger connects.

Use the provided GDB script:

```text
scripts/kernel.gdb
```

---

# 12. WSL2 Setup Notes

WSL2 follows the Linux configuration.

Install Ubuntu or another supported Linux distribution.

Inside WSL2:

```bash
sudo apt update

sudo apt install \
    cmake \
    ninja-build \
    gcc \
    gcc-mingw-w64-x86-64 \
    nasm \
    python3 \
    mtools \
    qemu-system-x86 \
    ovmf \
    gdb
```

Keep the repository inside the Linux filesystem:

```text
~/src/origin-os
```

This provides more predictable permissions and better filesystem performance than building directly inside `/mnt/c`.

QEMU can run inside WSL2 with suitable WSLg configuration, or the generated ESP image can be launched using a Windows QEMU installation.

---

# 13. Build Outputs

After a successful build, the following artifacts are generated:

```text
build/
├── artifacts/
│   ├── bootloader/
│   │   └── BOOTX64.EFI
│   ├── kernel/
│   │   └── kernel.elf
│   └── tests/
│       └── efi/
│           └── TEST.EFI
│
└── esp/
    └── esp.img
```

Generated build outputs are ignored by Git and should not be committed.

---

# 14. Useful External Resources

| Resource | Link |
|---|---|
| MSYS2 | https://www.msys2.org/ |
| MSYS2 Package Database | https://packages.msys2.org/ |
| QEMU | https://www.qemu.org/ |
| QEMU Windows Builds | https://qemu.weilnetz.de/ |
| TianoCore EDK II | https://github.com/tianocore/edk2 |
| CMake | https://cmake.org/ |
| Ninja | https://ninja-build.org/ |
| Clang | https://clang.llvm.org/ |
| NASM | https://www.nasm.us/ |

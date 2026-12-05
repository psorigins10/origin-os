# ORIGIN OS EFI Test Application

This directory contains a small standalone UEFI application used to test the bootloader's ability to discover and launch an external EFI executable.

## Purpose

`test_app.c` provides a minimal test target for the boot manager's external EFI application path. When launched, it writes two status messages to the UEFI console:

- `Hello from ORIGIN TEST.EFI!`
- `External EFI application launched successfully.`

After printing the messages, the application enters an infinite CPU halt loop. It does not return to the bootloader during normal execution.

## Implementation

The application entry point is:

```c
EFI_STATUS EFIAPI efi_main(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable
)
```

It uses the UEFI system table's `ConOut` text-output protocol and its `OutputString()` method. `ImageHandle` is currently unused.

The source includes the project's UEFI type and system-table definitions:

- `<uefi/efi_types.h>`
- `<uefi/efi_system_table.h>`

## Build

Build this test application from the repository root with CMake:

```sh
cmake --preset default
cmake --build build --target efi-test
```

The output is `build/artifacts/tests/efi/TEST.EFI`. Toolchain options are
configured by the root `CMakeLists.txt`. To copy it into the generated ESP and
launch QEMU, use:

```sh
cmake --build build --target efi-test-run
```

The `efi-test-deploy` target only installs the application into the ESP image.

## Run / test

Place the resulting EFI executable where the ORIGIN OS bootloader's EFI application discovery mechanism can find it on the EFI System Partition. Boot ORIGIN OS in a UEFI environment and select the test application from the boot menu.

A successful launch should display both status messages on the UEFI console. The application then halts indefinitely, so it is expected not to return to the boot menu. Reset or stop the virtual machine to continue testing.

## Scope and limitations

This is a bootloader integration test, not a kernel test. It checks the external EFI application launch path and basic UEFI console output. It does not test kernel loading, the ORIGIN boot information protocol, memory management, or kernel handoff.

The test assumes that the application is launched with a valid UEFI system table and an available console output protocol.

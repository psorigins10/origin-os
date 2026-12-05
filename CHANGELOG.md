# Changelog

All notable project changes should be recorded here. This project is under
active development; entries describe repository changes, not a stable release
promise.

## Unreleased

### Build system

- Migrated the project build from GNU Make to CMake with Ninja as the default
  generator. The UEFI bootloader remains a MinGW-w64 PE/COFF build while the
  kernel remains a freestanding x86-64 ELF build.
- Added CMake targets for bootloader, kernel, ESP creation, QEMU run/debug,
  C syntax checks, memory-map diagnostics, and the standalone EFI test app.
- Moved generated outputs under the CMake build directory and updated the
  USB creator and build documentation to use the new artifact paths.


### Added

- Introduced the initial kernel memory-management subsystem under `kernel/mm/`
  with UEFI memory-map validation, 4 KiB page-frame helpers, and a bounded
  bitmap-based physical page allocator.

### Improved

- Added a shared host utility for portable directory creation, cleanup, FAT32
  ESP image creation, and QEMU launch across Linux, native Windows, and WSL2.
- Replaced privileged loop-device ESP mounting with `mtools` image population;
  `make esp`, `make run`, and `make debug` no longer require administrator access.
- Added native Windows toolchain defaults using MinGW-w64 for UEFI and
  ELF-targeting Clang/LLD for the kernel.
- Added Windows command wrappers, cross-platform setup documentation, and
  Linux/Windows GitHub Actions build jobs.
- Standardized root-level project, contribution, and documentation guidance.
- Added editor configuration and a shared C formatting profile.
- Added pull-request and issue templates plus a security reporting policy.
- Added common compiler warning flags and documented build targets.
- Added `make check-c` for host-compiler syntax validation of kernel and
  bootloader C sources.

### Fixed

- Initialize the x86-64 GDT and TSS before loading an IDT that uses IST1 for
  the double-fault gate.
- Validate framebuffer metadata and use a 64-bit pitch-based pixel index
  bounded by the supplied framebuffer size.
- Bound serial transmit polling and ignore null serial strings to avoid
  unbounded waits and null-pointer dereferences in diagnostic paths.
- Guard console output when boot metadata does not provide usable text columns.
- Corrected relative documentation links in the bootloader guide.

### Validation

- Kernel C sources, including the new MM subsystem, passed GCC syntax checks
  with warnings treated as errors.
- A host-side MM test verified UEFI descriptor-stride handling, conventional
  memory filtering, page allocation, valid release, and rejection of invalid
  or reserved-page releases.
- `make check-c` passed with host GCC and warnings treated as errors.
- Shell syntax checks passed for the project helper scripts.
- Markdown relative-link check found no broken local links.
- A full target build was not possible in the validation environment because
  the MinGW UEFI cross-compiler and NASM were unavailable.

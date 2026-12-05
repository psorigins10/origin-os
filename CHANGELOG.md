# Changelog

All notable project changes should be recorded here. This project is under
active development; entries describe repository changes, not a stable release
promise.

## Unreleased

### Improved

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

- `make check-c` passed with host GCC and warnings treated as errors.
- Shell syntax checks passed for the project helper scripts.
- Markdown relative-link check found no broken local links.
- A full target build was not possible in the validation environment because
  the MinGW UEFI cross-compiler and NASM were unavailable.

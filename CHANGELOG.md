# Changelog

All notable project changes should be recorded here. This project is under
active development; entries describe repository changes, not a stable release
promise.

## Unreleased

### Added

- Build-time kernel log presets (`cmake --preset memory`, `input`, `mouse`,
  `interrupts`, `video`, `drivers`, `full`, ...) with per-preset sink
  selection: QEMU window (`screen`), host terminal (`serial`) or `both`.
  See `docs/development/logging.md`.
- `KLOG_ERROR/WARN/INFO/DEBUG/TRACE` channel-based logging that compiles
  away when disabled, an IRQ-safe log queue, a freestanding `printf`
  formatter, and `printkf()` / `printkf_color()`.
- QEMU launcher options `--serial stdio|file|none` and `--headless`.

### Fixed

- Mouse scroll wheel direction was inverted: PS/2 reports wheel-up as a
  negative Z value, which the driver treated as positive.
- Early boot output was erased by a late `console_clear()`; the console is
  now cleared once, before any logging.
- Console redrew the entire framebuffer on every new line once the screen
  was full, making large dumps take tens of seconds. Rendering is now lazy
  and the framebuffer cell/clear paths write whole scanlines.
- Console now handles `\b`, `\t` and `\r`; typing echo supports Backspace.
- Fatal exception and boot-error messages are always written to both screen
  and serial and are flushed before halting.
- Logging from interrupt handlers no longer performs serial/framebuffer
  I/O in interrupt context, so it cannot delay or drop keyboard/mouse bytes.

### Changed

- Hard-coded debug switches (`ORIGIN_MOUSE_REPORT_*`, `ORIGIN_PIT_HEARTBEAT`,
  the unconditional memory-map dump) are now log channels. The memory-map
  dump prints one line per descriptor instead of seven.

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

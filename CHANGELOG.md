# Changelog

All notable project changes should be recorded here. This project is under
active development; entries describe repository changes, not a stable release
promise.

## Unreleased

### Added

- New boot menu: a minimal centered design with a short fade-in, a gliding
  highlight, a per-entry description and a quiet footer. Entries are Boot
  ORIXIN OS, Boot ORIXIN OS - Debug Mode, Restart, Shutdown, Firmware Setup
  and discovered boot options. Drawing uses damage regions on top of the
  existing back buffer and diff flush, animation is driven by a calibrated
  clock, and the loop sleeps on key/timer events instead of polling. See
  `docs/boot/architecture/boot-menu.md`.
- Boot protocol 0.2: `struct_size`, validity `flags`, `boot_mode`, framebuffer
  channel masks, kernel image placement, memory descriptor version, ACPI
  revision flag, SMBIOS entry point, UEFI system/runtime/configuration table
  addresses, firmware vendor and revision, Secure Boot state, RTC time at boot,
  firmware entropy and a command line. Layout is guarded by `_Static_assert`.
  See `docs/boot/architecture/boot-protocol.md`.
- Debug boot mode: the kernel prints the full kernel log to the screen and COM1,
  streams new lines, and starts the developer terminal.
- Host test rig for the boot menu and boot information in
  `tests/boot-menu-host/`.

- In-kernel command line (`help`, `clear`, `log`) driven by the keyboard,
  with Backspace line editing. See `docs/development/kernel-shell.md`.
- Runtime log inspection: every kernel log line is recorded per component
  (boot, memory, cpu, irq, timer, ps2, keyboard, mouse, video, console,
  serial). `log list`, `log show <component|all> [--display|--serial|--both]
  [--level L] [-n N]`, `log watch`, `log unwatch`, `log clear`, and a
  `log` mode that drops the `log` prefix.
- `KLOG_ERROR/WARN/INFO/DEBUG/TRACE` logging API (IRQ-safe) and a
  freestanding `printf`-style formatter; `printkf()` / `printkf_color()`.

### Fixed

- Mouse scroll wheel direction was inverted: PS/2 reports wheel-up as a
  negative Z value, which the driver treated as positive.
- Early boot output was erased by a late `console_clear()`; the console is
  now cleared once, before any logging.
- Console redrew the whole framebuffer on every new line once the screen
  was full, so large dumps took tens of seconds. Rendering is now lazy and
  the framebuffer cell/clear paths write whole scanlines.
- Console now handles `\b`, `\t` and `\r`.
- Fatal exception and boot-error messages are flushed to the screen
  before halting.

### Changed

- `BootInfoCreate()`, `KernelLoadFromBootDevice()` and
  `ExitBootServicesAndGetMemoryMap()` take extra parameters for the boot mode,
  kernel placement and descriptor version. `LoadKernelImage()` is new;
  `LoadKernel()` remains as a wrapper. Protocol 0.1 fields did not move.
- The kernel reads protocol 0.2 fields only when the bootloader reports them.
- Boot no longer floods the screen: the memory-map dump, mouse reports and
  PIT heartbeat are recorded as logs and shown on request instead of
  being hard-coded. The memory dump is one line per descriptor.
- Typed characters are echoed by the shell instead of the keyboard driver.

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

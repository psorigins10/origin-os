# Boot menu host tests

Builds the real `boot_menu.c`, `graphics.c` and `boot_info.c` for the host and
runs them against a fake UEFI firmware.

```sh
sh tests/boot-menu-host/run.sh
```

## What is faked

- Boot Services: memory, events, timers, `WaitForEvent`, `Stall`.
- A framebuffer in RAM (any resolution, BGRX or RGBX).
- The clock (`-DORIGIN_UI_HOST_TEST` replaces the TSC reading), so runs are
  deterministic and idle time is skipped.
- Key presses from a script, and a few extra boot entries.

## Scenarios

`menu_host <scenario> [width height pixel_format extra_entries]`

| Scenario | Checks |
|---|---|
| `intro` | Frames of the fade-in |
| `nav` | Glide, key bursts, Home/End, per-frame framebuffer writes |
| `debug` | Selecting the debug entry sets `BootMenuGetBootMode()` to 1 |
| `fail` | A refused restart rebuilds the screen and shows a status line |
| `many` | Scrolling with many entries (use a small screen and 24 extra entries) |

Screenshots are written as `.ppm` (and `.png` when Pillow is installed) to
`tests/boot-menu-host/out/`, or to `$OUT`. A scenario that ends with the script
out of keys while the menu is idle stops with "deadlock"; that means the script
ended, not that the menu hung.

`boot_info_test` builds a fake system table (ACPI 2.0, SMBIOS 3, Secure Boot on,
no RNG) and checks every field of `ORIGIN_BOOT_INFO`.

## Limits

This does not run the PE/COFF build or real firmware. Timer behaviour, TSC
calibration and framebuffer write speed still need a run under QEMU/OVMF and
on real hardware.

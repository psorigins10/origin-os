# ORIXIN Boot Protocol

The ORIXIN boot protocol is the interface between the UEFI bootloader and the
ORIXIN kernel. The bootloader collects everything the kernel needs from the
firmware while UEFI Boot Services are still available, then terminates Boot
Services and jumps to the kernel entry point.

The shared definition lives in `include/orixin/boot/boot_info.h`. The
bootloader and the kernel include the same file.

## Versions

```text
Protocol  0.2   (ORIXIN_BOOT_PROTOCOL_MAJOR / _MINOR)
Bootloader 0.2  (ORIXIN_BOOTLOADER_MAJOR / _MINOR)
```

| Protocol | Added |
|---|---|
| 0.1 | magic, versions, memory map, framebuffer, ACPI RSDP, command line |
| 0.2 | `struct_size`, `flags`, boot mode, framebuffer masks, kernel image placement, UEFI tables, SMBIOS, firmware identity, RTC time, entropy |

Compatibility rules:

- The **major** number changes when an existing field changes meaning or
  position. A kernel rejects a major number it does not know.
- The **minor** number changes when fields are **appended**. The 0.1 fields
  never move.
- A kernel reads an appended field only when `boot_protocol_minor` is high
  enough **and** `struct_size` covers it. The kernel in this repository does
  this with `ORIXIN_BOOT_INFO_SIZE_V0_2`.

A kernel that only knows protocol 0.1 keeps working with a 0.2 bootloader, and
a 0.2 kernel keeps working (with less information) with a 0.1 bootloader.

## Structure

`ORIXIN_BOOT_INFO` is 336 bytes. Every field is naturally aligned and the
bootloader zeroes the whole structure before filling it, so padding and unset
fields are always zero.

```text
offset  field
------  ------------------------------------------------------------
  0     magic                       0x4F524947494E424F ("ORIXINBO")
  8     boot_protocol_major/minor   uint16 x2
 12     bootloader_major/minor      uint16 x2
 16     memory_map                  address of the final UEFI memory map
 24     memory_map_size             bytes
 32     memory_descriptor_size      bytes, use as the stride
 40     fb_base, fb_size
 56     fb_width, fb_height, fb_pixels_per_scanline, fb_pixel_format
 72     acpi_rsdp
 80     cmdline, cmdline_size
------  protocol 0.2 starts here ------------------------------------
 96     struct_size, flags, boot_mode, memory_descriptor_version
112     fb_red_mask, fb_green_mask, fb_blue_mask, fb_reserved_mask
128     kernel_phys_base, kernel_phys_size, kernel_entry
152     efi_system_table, efi_runtime_services
168     efi_config_tables, efi_config_table_count
184     smbios_entry
192     efi_revision, firmware_revision
200     boot_time_year/month/day/hour/minute/second
208     rng_seed[32]
240     bootloader_name[32]
272     firmware_vendor[64]
```

The layout is enforced at build time with `_Static_assert` checks in the
header. The bootloader (MinGW) and the kernel (ELF) use different compilers, so
any drift fails the build instead of producing a wrong value at run time.

## Flags

`flags` tells the kernel which information is valid. A clear bit means the
firmware did not provide it.

| Flag | Meaning |
|---|---|
| `ORIXIN_BOOT_FLAG_UEFI` | Booted through UEFI. |
| `ORIXIN_BOOT_FLAG_FRAMEBUFFER` | `fb_*` fields describe a usable linear framebuffer. Not set for Blt-only modes. |
| `ORIXIN_BOOT_FLAG_ACPI` | `acpi_rsdp` is valid. |
| `ORIXIN_BOOT_FLAG_ACPI_XSDT` | The RSDP is ACPI 2.0 or newer, so an XSDT exists. |
| `ORIXIN_BOOT_FLAG_SMBIOS` | `smbios_entry` is valid. |
| `ORIXIN_BOOT_FLAG_SECURE_BOOT` | Secure Boot was enabled. |
| `ORIXIN_BOOT_FLAG_RNG` | `rng_seed` came from the firmware RNG protocol. |
| `ORIXIN_BOOT_FLAG_RTC` | `boot_time_*` are valid. |
| `ORIXIN_BOOT_FLAG_RUNTIME` | `efi_system_table` and `efi_runtime_services` are valid. |
| `ORIXIN_BOOT_FLAG_DEBUG` | The debug boot mode was selected. |

## Boot mode

`boot_mode` records the choice made in the [boot menu](boot-menu.md):

| Value | Constant | Menu entry |
|---|---|---|
| 0 | `ORIXIN_BOOT_MODE_NORMAL` | Boot ORIXIN OS |
| 1 | `ORIXIN_BOOT_MODE_DEBUG` | Boot ORIXIN OS - Debug Mode |

The command line carries the same decision as text: `boot=normal` or
`boot=debug`. `cmdline` is a NUL-terminated ASCII string and `cmdline_size`
includes the NUL.

What the kernel does with it today:

- **Debug:** prints the full kernel log to the screen and COM1, streams new log
  lines as they are written, and starts the developer terminal.
- **Normal:** meant to start the graphical shell. The shell does not exist yet,
  so the kernel prints a one-line notice and starts the terminal.

## Memory map

`memory_map` is the address of the final map obtained for `ExitBootServices()`.
`memory_map_size` is the valid length in bytes. `memory_descriptor_size` is the
stride between descriptors; the kernel must use it and must not assume
`sizeof(EFI_MEMORY_DESCRIPTOR)`. `memory_descriptor_version` is the descriptor
version UEFI reported with the map.

The boot information structure, the command line and the memory map buffer are
allocated as `EfiLoaderData`. They show up as loader memory in the map and must
stay reserved until the kernel has copied what it needs.

The `MapKey` is not part of the structure. It is only needed by the bootloader
to terminate Boot Services.

## Framebuffer

`fb_base` and `fb_size` describe the linear framebuffer from the Graphics
Output Protocol. `fb_pixels_per_scanline` is the stride in pixels and can be
larger than `fb_width`.

`fb_pixel_format`:

| Value | Layout |
|---|---|
| 0 | RGBX, 8 bits per channel |
| 1 | BGRX, 8 bits per channel |
| 2 | Bit mask: use `fb_red_mask`, `fb_green_mask`, `fb_blue_mask`, `fb_reserved_mask` |

The masks are zero for formats 0 and 1. A Blt-only GOP mode has no linear
framebuffer; the bootloader leaves `ORIXIN_BOOT_FLAG_FRAMEBUFFER` clear.

## Kernel image

`kernel_phys_base` and `kernel_phys_size` are the page-aligned range the ELF
loader reserved for the kernel. `kernel_entry` is the address the bootloader
jumped to. The kernel can use them to mark its own image as used without
searching the memory map for it.

## Firmware information

| Field | Content |
|---|---|
| `acpi_rsdp` | Physical address of the RSDP. The ACPI 2.0 table is preferred over the 1.0 one. |
| `smbios_entry` | SMBIOS 3.x entry point if present, otherwise the 2.x one. |
| `efi_system_table`, `efi_runtime_services` | Physical addresses. Runtime services (time, reset, variables) stay available after `ExitBootServices()` once the kernel maps them. |
| `efi_config_tables`, `efi_config_table_count` | The raw configuration table array, for tables not extracted above. |
| `efi_revision`, `firmware_revision` | UEFI specification revision and the vendor's firmware revision. |
| `firmware_vendor` | Vendor name converted to ASCII. Characters outside printable ASCII become `?`. |
| `boot_time_*` | RTC time when the bootloader started, as reported by the firmware. The time zone is whatever the firmware clock uses. |
| `bootloader_name` | `ORIXIN BOOT`. |

## Entropy

`rng_seed` holds 32 bytes from `EFI_RNG_PROTOCOL` and `ORIXIN_BOOT_FLAG_RNG` is
set when the firmware delivered them. If the protocol is missing or fails, the
seed stays all zero and the flag stays clear. The bootloader never fills the
seed with a weak substitute, so a set flag is a statement the kernel can rely on.

## Kernel entry contract

The bootloader calls the kernel ELF entry point (`kernel_entry`) through a
function pointer declared with the System V AMD64 ABI:

```c
typedef void (__attribute__((sysv_abi)) *KERNEL_ENTRY)(ORIXIN_BOOT_INFO *);
```

On entry:

```text
RDI = ORIXIN_BOOT_INFO *
interrupts disabled (cli)
UEFI Boot Services terminated
```

`kernel_entry` keeps `RDI`, sets up a 16 KiB bootstrap stack, clears `RBP` and
calls `kernel_main(ORIXIN_BOOT_INFO *)`. The bootloader is built with MinGW
(Microsoft x64 ABI) and the kernel with the System V ABI, which is why the
function pointer type carries `sysv_abi`.

## Order of operations

```text
boot menu          user picks a mode
kernel load        \boot\kernel.elf -> physical memory, entry + placement
BootInfoCreate     framebuffer, ACPI, SMBIOS, firmware, Secure Boot,
                   RTC, entropy, command line, kernel placement, mode
GetMemoryMap       final map and map key
ExitBootServices   Boot Services end here
memory_map*        filled in right after the exit; no further UEFI calls
cli
kernel_entry(RDI = ORIXIN_BOOT_INFO *)
```

After `ExitBootServices()` succeeds the bootloader performs no further UEFI
calls and the kernel must not use Boot Services. The system table is passed
only so Runtime Services can be reached later.

## Not provided yet

These are not part of protocol 0.2:

- An initial ramdisk or boot modules (assets for the future desktop will need
  this).
- A higher-half kernel mapping or page tables prepared by the bootloader. The
  kernel still runs on the firmware's identity mapping.
- CPU topology, device tree or other platform data beyond ACPI and SMBIOS.

They would be added as appended fields with a minor version bump.

## Contract stability

`ORIXIN_BOOT_INFO` is an ABI-level structure. Changing a field's order, type or
width changes the binary contract. Append fields, bump the minor version, add
the matching `ORIXIN_BOOT_FLAG_*` bit if the data can be absent, and extend the
`_Static_assert` checks.

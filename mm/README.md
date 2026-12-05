# Kernel Memory Management (`mm/`)

The `mm/` directory contains the architecture-independent foundations of
ORIGIN OS memory management.

## Initial scope

- `memory_map.c` validates and imports the final UEFI memory map.
- `phys.c` tracks 4 KiB physical frames with a fixed bitmap allocator.
- `page.c` reserves a translation unit for page-level operations.
- `include/origin/mm/` contains the public MM types and interfaces.

## Current behavior and limits

The initial physical allocator:

- makes only UEFI `EfiConventionalMemory` available;
- leaves firmware, loader, boot-services, ACPI, MMIO and reserved ranges
  unavailable;
- reserves physical memory below 1 MiB;
- tracks physical addresses below 4 GiB;
- allocates and frees one 4 KiB frame at a time;
- returns physical addresses, not usable C pointers.

The two static bitmaps occupy 256 KiB in the kernel image. This storage is
part of the loaded kernel image and is not included in conventional RAM.

## Deliberate non-goals

This milestone does not implement virtual-memory mapping, page-table
management, a direct physical map, heap allocation (`kmalloc`), slab
allocation, demand paging, swapping, NUMA, DMA zones, or SMP locking.

The allocator is intended for early single-CPU bring-up only. Do not
dereference a returned physical address until the kernel has established a
mapping for it. Do not use this allocator concurrently from multiple CPUs.

## Initialization order

`kernel_main()` validates the boot protocol first, then imports the final
memory map before initializing the display and entering the idle loop.

# Kernel Memory Management (`mm/`)

The `mm/` directory contains the architecture-independent foundations of
ORIXIN OS memory management.

## Initial scope

- `memory_init.c` is the entry point (`orixin_memory_init()`): it validates
  the final UEFI memory map and registers usable RAM with the allocator.
- `pmm/buddy.c` is the physical memory manager: a buddy allocator over
  4 KiB frames (orders 0-10, up to 4 MiB blocks).
- `page.c` reserves a translation unit for page-level operations.
- `include/orixin/mm/` contains the public MM types and interfaces.

## Current behavior and limits

The buddy allocator is currently **initialization only**: `reset`, region
registration and statistics exist; block allocation, freeing, splitting and
merging do not yet.

The initial physical allocator:

- makes only UEFI `EfiConventionalMemory` available;
- leaves firmware, loader, boot-services, ACPI, MMIO and reserved ranges
  unavailable;
- reserves physical memory below 1 MiB;
- tracks physical addresses below 4 GiB;
- splits each region into the largest naturally aligned power-of-two blocks
  and marks them free at their order;
- counts overlapping memory-map regions only once;
- never dereferences physical addresses (state lives in bitmaps).

Metadata is one "present" bitmap plus one free-block bitmap per order, about
384 KiB of static storage in the kernel image. This storage is part of the
loaded kernel image and is not included in conventional RAM.

## Deliberate non-goals

This milestone does not implement virtual-memory mapping, page-table
management, a direct physical map, heap allocation (`kmalloc`), slab
allocation, demand paging, swapping, NUMA, DMA zones, or SMP locking.

The allocator is intended for early single-CPU bring-up only. Do not
dereference a returned physical address until the kernel has established a
mapping for it. Do not use this allocator concurrently from multiple CPUs.

## Initialization order

`kernel_main()` validates the boot protocol first, then calls
`orixin_memory_init()` to import the final memory map before initializing the display and entering the idle loop.

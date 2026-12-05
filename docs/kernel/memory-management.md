# Memory Management

ORIGIN OS starts with a deliberately small memory-management subsystem under
`kernel/mm/`, following the Linux kernel's practice of keeping memory
management responsibilities in a dedicated `mm/` area.

## Boot-time memory map

The bootloader obtains the final UEFI memory map as part of
`ExitBootServices`. `ORIGIN_BOOT_INFO` passes the map address, total byte size,
and descriptor stride to the kernel.

The kernel must use the firmware-provided descriptor stride. It must not
assume that descriptors are tightly packed at `sizeof(descriptor)` intervals:
firmware may return a descriptor size larger than the standard structure.

Only descriptors whose type is `EfiConventionalMemory` are candidates for
the initial free-page pool. Loader and boot-services allocations remain
reserved because they can contain the kernel, bootloader data, the memory
map itself, and other live boot artifacts.

## Physical page frames

`phys.c` implements a simple bitmap allocator for 4 KiB frames below 4 GiB.
It tracks both:

- frames known to be usable conventional RAM; and
- frames currently allocated from that usable set.

Keeping these states separate prevents `free_page()` from accidentally
releasing firmware or loader-owned memory.

Physical addresses are not C pointers. The current kernel does not yet
provide a direct physical map or a virtual-memory manager, so callers must
not dereference an address returned by `origin_phys_alloc_page()`.

The allocator reserves memory below 1 MiB and intentionally has a 4 GiB
physical-address ceiling. Both are bootstrap constraints, not architectural
limits of x86-64.

## Public interfaces

Headers are in `include/origin/mm/`:

| Header | Responsibility |
|---|---|
| `types.h` | Physical-address and page-frame types; 4 KiB helpers |
| `memory_map.h` | UEFI descriptor layout and memory-map import |
| `phys.h` | Physical page allocation, release and counters |
| `page.h` | Page-alignment helper |

## Initialization

After validating `ORIGIN_BOOT_INFO`, `kernel_main()` calls
`origin_memory_map_init()`. This resets the physical allocator and imports
usable conventional-memory regions. A malformed or empty map causes early
kernel initialization to halt rather than silently running with an
uninitialized allocator.

## Future work

The next safe milestones are:

1. establish and document the kernel's virtual-address layout;
2. implement page-table inspection and mapping primitives;
3. add a direct physical map or another explicit physical-to-virtual mapping
   mechanism;
4. add allocator synchronization before enabling SMP;
5. replace the fixed bitmap ceiling with memory-map-sized metadata;
6. introduce a kernel heap only after page allocation and mapping are stable.

## Linux kernel design reference

Linux separates early boot memory discovery/allocation from the normal page
allocator. Its `memblock` code tracks memory and reserved regions during early
boot, then releases eligible pages to the normal page allocator later.
ORIGIN OS borrows this separation of responsibilities, not Linux's complete
implementation or API surface.

Reference: [Linux kernel — Boot time memory management](https://www.kernel.org/doc/html/latest/core-api/boot-time-mm.html).

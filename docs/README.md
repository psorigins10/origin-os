# ORIGIN OS documentation

This directory contains implementation notes, architecture records, boot
instructions, design material, and research. Documents should identify whether
they describe **implemented behavior**, an **in-progress implementation**, or
a **proposal/research direction**.

## Start here

| Document | Purpose |
| --- | --- |
| [Boot documentation](boot/README.md) | Firmware hand-off and boot workflow |
| [Kernel documentation](kernel/README.md) | Kernel initialization and low-level subsystems |\n| [Memory management](kernel/memory-management.md) | UEFI memory map and initial physical page allocator |
| [Initial kernel architecture](architecture/initial-kernel-architecture.md) | Current architectural outline |
| [Console design](design/console/README.md) | Early framebuffer console |
| [Serial driver](architecture/drivers/serial/README.md) | COM1 driver interface and behavior |
| [Research index](research/README.md) | Exploratory kernel and scheduler research |

## Documentation map

- `boot/` — UEFI, boot protocol, memory map, build, testing, debugging, and
  bare-metal instructions.
- `kernel/` — entry, initialization, descriptor tables, exceptions, and panic
  behavior.
- `architecture/` — architecture-level design and driver documentation.
- `design/` — subsystem design notes, including console rendering.
- `research/` — hypotheses and comparative research. Research documents are
  not declarations of implemented functionality.
- `screenshots/` — project screenshots and demonstration media.

## Documentation conventions

1. Prefer describing observable behavior over aspirational behavior.
2. Mark assumptions, limitations, and hardware dependencies explicitly.
3. Keep commands copyable and state the directory from which they run.
4. Link to the implementation when a document describes a concrete interface.
5. Update the relevant document in the same change as a behavior or interface
   change.
6. Use consistent terminology: *bootloader*, *kernel*, *framebuffer*,
   *memory map*, *interrupt descriptor table (IDT)*, and
   *global descriptor table (GDT)*.

## Development

- [Cross-platform build setup](development/cross-platform-build.md) — Linux, native Windows, WSL2, ESP image creation, and QEMU configuration.
- [Kernel logging and build presets](development/logging.md) — choose which debug logs are built in and whether they show in QEMU, the terminal, or both.

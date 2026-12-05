
# Memory Map Diagnostic

This directory contains diagnostic utilities for ORIGIN OS memory management.

## memory_map_dump.c

Prints the UEFI memory map received from the bootloader.

### Information displayed

- Memory descriptor type
- Physical starting address
- Number of pages
- Region size
- Memory attributes
- Total descriptor count

### Purpose

This utility is intended for early kernel development and debugging.

It does not modify memory descriptors or allocate physical pages.

### Usage

Call `origin_test_dump_memory_map()` after validating the boot information.

The memory map should be inspected before physical memory allocator initialization.

### Notes

- Uses the descriptor size supplied by the bootloader.
- Does not assume descriptors are tightly packed by the C structure size.
- Requires a valid memory map pointer and descriptor metadata.

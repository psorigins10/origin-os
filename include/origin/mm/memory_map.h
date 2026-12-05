#ifndef ORIGIN_MM_MEMORY_MAP_H
#define ORIGIN_MM_MEMORY_MAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <origin/boot/boot_info.h>
#include <origin/mm/types.h>

/*
 * UEFI memory type values are part of the boot protocol. The kernel only
 * releases EfiConventionalMemory to the initial physical page allocator.
 * Loader, boot-services, runtime, ACPI, MMIO and reserved regions stay out
 * of the free-page pool.
 */
#define ORIGIN_EFI_CONVENTIONAL_MEMORY 7U

/*
 * UEFI EFI_MEMORY_DESCRIPTOR's standard fields occupy 40 bytes. Firmware
 * may report a larger descriptor stride; callers must advance by the stride
 * from BootInfo rather than sizeof this structure.
 */
typedef struct {
    uint32_t type;
    uint32_t padding;
    uint64_t physical_start;
    uint64_t virtual_start;
    uint64_t number_of_pages;
    uint64_t attribute;
} ORIGIN_EFI_MEMORY_DESCRIPTOR;

#define ORIGIN_EFI_MEMORY_DESCRIPTOR_MIN_SIZE \
    ((uint64_t)sizeof(ORIGIN_EFI_MEMORY_DESCRIPTOR))

typedef struct {
    uint64_t descriptor_count;
    uint64_t conventional_region_count;
    uint64_t conventional_bytes;
} ORIGIN_MEMORY_MAP_INFO;

/*
 * Validate and import the final UEFI memory map.
 *
 * The map buffer is owned by the bootloader and remains reserved. The
 * function does not copy or modify it.
 */
bool origin_memory_map_init(
    const ORIGIN_BOOT_INFO *boot_info,
    ORIGIN_MEMORY_MAP_INFO *info
);

#endif /* ORIGIN_MM_MEMORY_MAP_H */

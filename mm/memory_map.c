/*
 * ORIGIN OS — UEFI memory-map import.
 *
 * The final memory map is supplied by the bootloader after ExitBootServices.
 * The kernel uses the firmware descriptor stride, validates the buffer
 * bounds, and exposes only conventional RAM to the bootstrap page allocator.
 */

#include <stdbool.h>
#include <stdint.h>

#include <origin/boot/boot_info.h>
#include <origin/mm/memory_map.h>
#include <origin/mm/phys.h>

_Static_assert(sizeof(ORIGIN_EFI_MEMORY_DESCRIPTOR) == 40,
    "UEFI memory descriptor layout must remain 40 bytes");

bool origin_memory_map_init(
    const ORIGIN_BOOT_INFO *boot_info,
    ORIGIN_MEMORY_MAP_INFO *info
)
{
    if (boot_info == NULL ||
        boot_info->memory_map == 0 ||
        boot_info->memory_map_size == 0 ||
        boot_info->memory_descriptor_size <
            ORIGIN_EFI_MEMORY_DESCRIPTOR_MIN_SIZE ||
        boot_info->memory_descriptor_size > boot_info->memory_map_size ||
        boot_info->memory_map > UINTPTR_MAX - boot_info->memory_map_size ||
        (boot_info->memory_map_size % boot_info->memory_descriptor_size) != 0)
    {
        return false;
    }

    origin_phys_reset();

    ORIGIN_MEMORY_MAP_INFO local_info = {0};
    const uint8_t *map = (const uint8_t *)(uintptr_t)boot_info->memory_map;
    const uint64_t stride = boot_info->memory_descriptor_size;
    const uint64_t count = boot_info->memory_map_size / stride;

    for (uint64_t index = 0; index < count; ++index)
    {
        const ORIGIN_EFI_MEMORY_DESCRIPTOR *descriptor =
            (const ORIGIN_EFI_MEMORY_DESCRIPTOR *)(const void *)
                (map + (index * stride));

        ++local_info.descriptor_count;

        if (descriptor->type != ORIGIN_EFI_CONVENTIONAL_MEMORY ||
            descriptor->number_of_pages == 0)
        {
            continue;
        }

        /* UEFI reports page counts; reject multiplication overflow. */
        if (descriptor->number_of_pages >
            UINT64_MAX / ORIGIN_PAGE_SIZE)
        {
            continue;
        }

        uint64_t region_size =
            descriptor->number_of_pages * ORIGIN_PAGE_SIZE;

        /* Do not pass a wrapping physical range into the allocator. */
        if (region_size > UINT64_MAX - descriptor->physical_start)
            continue;

        origin_phys_add_usable_region(
            descriptor->physical_start,
            region_size
        );

        ++local_info.conventional_region_count;
        local_info.conventional_bytes += region_size;
    }

    if (info != NULL)
        *info = local_info;

    return local_info.descriptor_count != 0;
}

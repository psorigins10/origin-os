
#include <stdint.h>
#include <stddef.h>
#include <limits.h>

#include <origin/boot/boot_info.h>
#include <origin/mm/memory_map.h>
#include <origin/printk/printk.h>

#define MM_BUFFER_SIZE 32

static void print_u64(uint64_t value)
{
    char buffer[MM_BUFFER_SIZE];
    size_t i = sizeof(buffer);

    buffer[--i] = '\0';

    do {
        buffer[--i] = (char)('0' + (value % 10));
        value /= 10;
    } while (value != 0 && i > 0);

    printk(&buffer[i]);
}

static void print_hex64(uint64_t value)
{
    static const char digits[] = "0123456789ABCDEF";
    char buffer[19];

    buffer[0] = '0';
    buffer[1] = 'x';

    for (size_t i = 0; i < 16; ++i) {
        unsigned int shift = (unsigned int)((15 - i) * 4);
        buffer[i + 2] = digits[(value >> shift) & 0xF];
    }

    buffer[18] = '\0';
    printk(buffer);
}

static const char *memory_type_name(uint32_t type)
{
    switch (type) {
        case 0:  return "EfiReservedMemoryType";
        case 1:  return "EfiLoaderCode";
        case 2:  return "EfiLoaderData";
        case 3:  return "EfiBootServicesCode";
        case 4:  return "EfiBootServicesData";
        case 5:  return "EfiRuntimeServicesCode";
        case 6:  return "EfiRuntimeServicesData";
        case 7:  return "EfiConventionalMemory";
        case 8:  return "EfiUnusableMemory";
        case 9:  return "EfiACPIReclaimMemory";
        case 10: return "EfiACPIMemoryNVS";
        case 11: return "EfiMemoryMappedIO";
        case 12: return "EfiMemoryMappedIOPortSpace";
        case 13: return "EfiPalCode";
        case 14: return "EfiPersistentMemory";
        default: return "UnknownMemoryType";
    }
}

void origin_test_dump_memory_map(const ORIGIN_BOOT_INFO *boot_info)
{
    if (boot_info == NULL) {
        printk("[MM-TEST] ERROR: Boot info is NULL\n");
        return;
    }

    if (boot_info->memory_map == 0 ||
        boot_info->memory_map_size == 0 ||
        boot_info->memory_descriptor_size <
            ORIGIN_EFI_MEMORY_DESCRIPTOR_MIN_SIZE ||
        boot_info->memory_descriptor_size >
            boot_info->memory_map_size ||
        boot_info->memory_map >
            UINTPTR_MAX - boot_info->memory_map_size ||
        boot_info->memory_map_size %
            boot_info->memory_descriptor_size != 0) {
        printk("[MM-TEST] ERROR: Invalid memory map\n");
        return;
    }

    const uint8_t *map =
        (const uint8_t *)(uintptr_t)boot_info->memory_map;

    const uint64_t stride = boot_info->memory_descriptor_size;
    const uint64_t count = boot_info->memory_map_size / stride;

    uint64_t total_pages = 0;
    uint64_t total_bytes = 0;

    printk("\n========================================\n");
    printk("       ORIGIN OS MEMORY MAP DUMP        \n");
    printk("========================================\n");

    printk("[MM-TEST] Map size: ");
    print_u64(boot_info->memory_map_size);
    printk(" bytes\n");

    printk("[MM-TEST] Descriptor size: ");
    print_u64(stride);
    printk(" bytes\n");

    printk("[MM-TEST] Descriptor count: ");
    print_u64(count);
    printk("\n");

    for (uint64_t i = 0; i < count; ++i) {
        const ORIGIN_EFI_MEMORY_DESCRIPTOR *desc =
            (const ORIGIN_EFI_MEMORY_DESCRIPTOR *)(const void *)
                (map + i * stride);

        if (desc->number_of_pages >
            UINT64_MAX / ORIGIN_PAGE_SIZE) {
            printk("[MM-TEST] Invalid descriptor size; skipping\n");
            continue;
        }

        uint64_t size =
            desc->number_of_pages * ORIGIN_PAGE_SIZE;

        printk("\n[MM-TEST] Descriptor #");
        print_u64(i);
        printk("\n  Type:       ");
        printk(memory_type_name(desc->type));
        printk(" (");
        print_u64(desc->type);
        printk(")\n  Physical:   ");
        print_hex64(desc->physical_start);
        printk("\n  Pages:      ");
        print_u64(desc->number_of_pages);
        printk("\n  Size:       ");
        print_u64(size);
        printk(" bytes\n  Attributes: ");
        print_hex64(desc->attribute);
        printk("\n");

        if (UINT64_MAX - total_pages >= desc->number_of_pages &&
            UINT64_MAX - total_bytes >= size) {
            total_pages += desc->number_of_pages;
            total_bytes += size;
        }
    }

    printk("\n========================================\n");
    printk("[MM-TEST] Total descriptor pages: ");
    print_u64(total_pages);
    printk("\n[MM-TEST] Total described bytes: ");
    print_u64(total_bytes);
    printk("\n========================================\n\n");
}

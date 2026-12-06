/*
 * ORIGIN OS
 * x86-64 Operating System
 *
 * Copyright (c) 2026 ORIGIN OS Contributors
 *
 * Author:     Parav Sharma (PSOrigins)
 * Contact:    psorigins10@gmail.com
 *
 * Licensed under the Apache License, Version 2.0.
 * See the LICENSE file in the project root for details.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "memory/memory_map_dump.h"
#include "console/console.h"

/**
 * Dumps the UEFI memory map to the system console.
 *
 * Iterates through the memory-map buffer using the descriptor
 * size reported by UEFI and prints the memory type, page count,
 * and physical starting address of each memory region.
 *
 * Descriptor traversal uses byte offsets rather than direct
 * array indexing to accommodate firmware-specific descriptor
 * sizes.
 *
 * @param SystemTable    Pointer to the UEFI system table.
 * @param MemoryMap      Pointer to the memory-map buffer.
 * @param MemoryMapSize  Total size of the retrieved memory map.
 * @param DescriptorSize Size of an individual memory descriptor.
 */
void DumpMemoryMap(
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_MEMORY_DESCRIPTOR *MemoryMap,
    UINTN MemoryMapSize,
    UINTN DescriptorSize
)
{
    UINTN Offset = 0;

    /*
     * Traverse the memory-map buffer until all reported
     * descriptor data has been processed.
     */
    while (Offset < MemoryMapSize) {

        /*
         * Resolve the current descriptor using its byte offset.
         *
         * UEFI may report a descriptor size larger than the
         * locally defined structure size, so traversal uses
         * the firmware-provided DescriptorSize.
         */
        EFI_MEMORY_DESCRIPTOR *Descriptor =
            (EFI_MEMORY_DESCRIPTOR *)(
                (UINT8 *)MemoryMap + Offset
            );

        /*
         * Display the UEFI memory type assigned to this region.
         */
        Print(L"Type: ", SystemTable);
        PrintHex64(Descriptor->Type, SystemTable);

        /*
         * Display the number of physical memory pages
         * represented by the descriptor.
         */
        Print(L"  Pages: ", SystemTable);
        PrintHex64(Descriptor->NumberOfPages, SystemTable);

        /*
         * Display the physical starting address of the region.
         */
        Print(L"  Physical: ", SystemTable);
        PrintHex64(Descriptor->PhysicalStart, SystemTable);

        Print(L"\r\n", SystemTable);

        /*
         * Advance to the next descriptor using the size
         * reported by the UEFI firmware.
         */
        Offset += DescriptorSize;
    }
}
#include "memory/memory_map_dump.h"
#include "console/console.h"

void DumpMemoryMap(
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_MEMORY_DESCRIPTOR *MemoryMap,
    UINTN MemoryMapSize,
    UINTN DescriptorSize
)
{
    UINTN Offset = 0;

    while (Offset < MemoryMapSize) {

        EFI_MEMORY_DESCRIPTOR *Descriptor =
            (EFI_MEMORY_DESCRIPTOR *)(
                (UINT8 *)MemoryMap + Offset
            );

        Print(L"Type: ", SystemTable);
        PrintHex64(Descriptor->Type, SystemTable);

        Print(L"  Pages: ", SystemTable);
        PrintHex64(Descriptor->NumberOfPages, SystemTable);

        Print(L"  Physical: ", SystemTable);
        PrintHex64(Descriptor->PhysicalStart, SystemTable);

        Print(L"\r\n", SystemTable);

        Offset += DescriptorSize;
    }
}
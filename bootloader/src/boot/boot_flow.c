#include <boot/boot_flow.h>

#include <boot/boot_info.h>
#include <boot/boot_manager.h>
#include <boot/exit_boot_services.h>
#include <boot/kernel_loader.h>
#include <console/console.h>
#include <memory/memory_map.h>
#include <memory/memory_map_dump.h>
#include <origin/boot/boot_info.h>
#include <uefi/efi_memory.h>
#include <uefi/protocols/efi_graphics_output.h>

#ifndef ORIGIN_BOOT_DEBUG
#define ORIGIN_BOOT_DEBUG 0
#endif

#define DEBUG_PRINT(Text, Table) do { \
    if (ORIGIN_BOOT_DEBUG) Print((CHAR16 *)(Text), (Table)); \
} while (0)

#define DEBUG_STATUS(Value, Table) do { \
    if (ORIGIN_BOOT_DEBUG) { \
        Print(L"Status: ", (Table)); \
        PrintHex64((UINT64)(Value), (Table)); \
        Print(L"\r\n", (Table)); \
    } \
} while (0)

static void HaltCpu(void)
{
    for (;;) __asm__ volatile ("hlt");
}

typedef void (__attribute__((sysv_abi)) *KERNEL_ENTRY)(ORIGIN_BOOT_INFO *);

EFI_STATUS BootFlowRun(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable
)
{
    if (SystemTable == NULL || SystemTable->BootServices == NULL)
        return EFI_INVALID_PARAMETER;

    EFI_STATUS Status;
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop = NULL;

    DEBUG_PRINT(L"Welcome To ORIGIN Boot\r\n", SystemTable);

    Status = BootManagerRun(ImageHandle, SystemTable, &Gop);
    if (Status != EFI_SUCCESS) {
        DEBUG_PRINT(L"Boot manager failed\r\n", SystemTable);
        DEBUG_STATUS(Status, SystemTable);
        return Status;
    }

#if ORIGIN_BOOT_DEBUG
    /* This is an early diagnostic map, not the map passed to the kernel. */
    EFI_MEMORY_DESCRIPTOR *InitialMap = NULL;
    UINTN InitialMapSize = 0;
    UINTN InitialMapKey = 0;
    UINTN InitialDescriptorSize = 0;
    UINT32 InitialDescriptorVersion = 0;

    Status = GetMemoryMap(
        SystemTable,
        &InitialMap,
        &InitialMapSize,
        &InitialMapKey,
        &InitialDescriptorSize,
        &InitialDescriptorVersion
    );
    if (Status == EFI_SUCCESS) {
        Print(L"Initial memory map:\r\n", SystemTable);
        DumpMemoryMap(SystemTable, InitialMap, InitialMapSize,
                      InitialDescriptorSize);
    } else {
        Print(L"Initial GetMemoryMap failed\r\n", SystemTable);
        DEBUG_STATUS(Status, SystemTable);
    }
#endif

    UINT64 KernelEntryPoint = 0;
    Status = KernelLoadFromBootDevice(
        ImageHandle,
        SystemTable,
        &KernelEntryPoint
    );
    if (Status != EFI_SUCCESS) {
        DEBUG_PRINT(L"Kernel load failed\r\n", SystemTable);
        DEBUG_STATUS(Status, SystemTable);
        return Status;
    }
    DEBUG_PRINT(L"Kernel ELF loaded\r\n", SystemTable);

    ORIGIN_BOOT_INFO *BootInfo = NULL;
    Status = BootInfoCreate(SystemTable, Gop, &BootInfo);
    if (Status != EFI_SUCCESS) {
        DEBUG_PRINT(L"BootInfo allocation failed\r\n", SystemTable);
        DEBUG_STATUS(Status, SystemTable);
        return Status;
    }

    EFI_MEMORY_DESCRIPTOR *FinalMap = NULL;
    UINTN FinalMapSize = 0;
    UINTN FinalDescriptorSize = 0;

    DEBUG_PRINT(L"Exiting UEFI Boot Services...\r\n", SystemTable);
    Status = ExitBootServicesAndGetMemoryMap(
        ImageHandle,
        SystemTable,
        &FinalMap,
        &FinalMapSize,
        &FinalDescriptorSize
    );
    if (Status != EFI_SUCCESS) {
        /* Boot Services are still active when this function returns an
           error. If it had succeeded, it would have returned success. */
        DEBUG_PRINT(L"ExitBootServices failed\r\n", SystemTable);
        DEBUG_STATUS(Status, SystemTable);
        return Status;
    }

    /* No UEFI Boot Services from here onward. */
    BootInfo->memory_map = (uint64_t)(UINTN)FinalMap;
    BootInfo->memory_map_size = (uint64_t)FinalMapSize;
    BootInfo->memory_descriptor_size = (uint64_t)FinalDescriptorSize;

    __asm__ volatile ("cli");
    ((KERNEL_ENTRY)(UINTN)KernelEntryPoint)(BootInfo);

    HaltCpu();
    return EFI_SUCCESS;
}

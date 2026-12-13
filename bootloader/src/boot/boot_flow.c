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

#include <boot/boot_flow.h>

#include <boot/boot_info.h>
#include <boot/boot_manager.h>
#include <boot/boot_menu.h>
#include <boot/exit_boot_services.h>
#include <boot/kernel_loader.h>
#include <console/console.h>
#include <memory/memory_map.h>
#include <memory/memory_map_dump.h>
#include <origin/boot/boot_info.h>
#include <uefi/efi_memory.h>
#include <uefi/protocols/efi_graphics_output.h>

/*
 * Enable additional boot diagnostics when ORIGIN_BOOT_DEBUG
 * is defined as a non-zero value by the build configuration.
 */
#ifndef ORIGIN_BOOT_DEBUG
#define ORIGIN_BOOT_DEBUG 0
#endif

/*
 * Print a diagnostic string only when boot debugging is enabled.
 */
#define DEBUG_PRINT(Text, Table) do { \
    if (ORIGIN_BOOT_DEBUG) Print((CHAR16 *)(Text), (Table)); \
} while (0)

/*
 * Print a 64-bit EFI status value in hexadecimal when debugging
 * is enabled. This keeps status reporting consistent across
 * the boot flow without adding output to normal boot operation.
 */
#define DEBUG_STATUS(Value, Table) do { \
    if (ORIGIN_BOOT_DEBUG) { \
        Print(L"Status: ", (Table)); \
        PrintHex64((UINT64)(Value), (Table)); \
        Print(L"\r\n", (Table)); \
    } \
} while (0)

/**
 * Halt the processor indefinitely.
 *
 * The HLT instruction stops instruction execution until the
 * processor receives an interrupt or other supported wake event.
 * The loop prevents execution from continuing if the kernel entry
 * function unexpectedly returns.
 */
static void HaltCpu(void)
{
    for (;;) {
        __asm__ volatile ("hlt");
    }
}

/*
 * Kernel entry-point calling convention.
 *
 * The kernel is entered using the System V AMD64 ABI, with a pointer
 * to ORIGIN_BOOT_INFO passed as its first argument.
 */
typedef void (__attribute__((sysv_abi)) *KERNEL_ENTRY)(
    ORIGIN_BOOT_INFO *
);

/**
 * Execute the main UEFI boot sequence.
 *
 * The boot flow initializes the boot manager, loads the kernel ELF
 * image, constructs the boot information structure, obtains the
 * final memory map, and exits UEFI Boot Services.
 *
 * After ExitBootServices() succeeds, the loader transfers control
 * to the kernel entry point using the System V AMD64 ABI.
 *
 * @param ImageHandle Handle of the currently executing EFI image.
 * @param SystemTable Pointer to the UEFI system table.
 *
 * @return EFI_SUCCESS is not normally reached. EFI error statuses
 *         are returned when an operation fails before the kernel
 *         handoff.
 */
EFI_STATUS BootFlowRun(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable
)
{
    /*
     * Boot Services are required throughout the UEFI boot sequence.
     */
    if (SystemTable == NULL ||
        SystemTable->BootServices == NULL) {

        return EFI_INVALID_PARAMETER;
    }

    EFI_STATUS Status;
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop = NULL;

    DEBUG_PRINT(
        L"Welcome To ORIGIN Boot\r\n",
        SystemTable
    );

    /*
     * Run the boot manager.
     *
     * The manager performs boot-device discovery and selection,
     * and returns the graphics output interface for later use
     * when constructing the kernel boot information.
     */
    Status = BootManagerRun(
        ImageHandle,
        SystemTable,
        &Gop
    );

    if (Status != EFI_SUCCESS) {
        DEBUG_PRINT(L"Boot manager failed\r\n", SystemTable);
        DEBUG_STATUS(Status, SystemTable);

        return Status;
    }

#if ORIGIN_BOOT_DEBUG
    /*
     * Capture an early memory-map snapshot for diagnostics.
     *
     * This map is not passed to the kernel. Additional allocations
     * and boot operations may change the memory map before the
     * final GetMemoryMap() call used by ExitBootServices().
     */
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

        DumpMemoryMap(
            SystemTable,
            InitialMap,
            InitialMapSize,
            InitialDescriptorSize
        );
    } else {
        Print(L"Initial GetMemoryMap failed\r\n", SystemTable);
        DEBUG_STATUS(Status, SystemTable);
    }
#endif

    /*
     * Load the kernel ELF image from the selected boot device.
     *
     * KernelEntryPoint receives the address at which execution
     * must begin after UEFI Boot Services have been terminated.
     */
    UINT64 KernelEntryPoint = 0;
    UINT64 KernelPhysBase = 0;
    UINT64 KernelPhysSize = 0;

    Status = KernelLoadFromBootDevice(
        ImageHandle,
        SystemTable,
        &KernelEntryPoint,
        &KernelPhysBase,
        &KernelPhysSize
    );

    if (Status != EFI_SUCCESS) {
        DEBUG_PRINT(L"Kernel load failed\r\n", SystemTable);
        DEBUG_STATUS(Status, SystemTable);

        return Status;
    }

    DEBUG_PRINT(L"Kernel ELF loaded\r\n", SystemTable);

    /*
     * Construct the boot information structure.
     *
     * Everything the kernel needs from the firmware is collected here
     * while Boot Services are still available: framebuffer, ACPI and
     * SMBIOS pointers, firmware identity, Secure Boot state, RTC time,
     * entropy, the kernel placement and the boot mode picked in the
     * menu.
     */
    BOOT_INFO_PARAMS BootParams;

    BootParams.BootMode = BootMenuGetBootMode();
    BootParams.KernelPhysBase = KernelPhysBase;
    BootParams.KernelPhysSize = KernelPhysSize;
    BootParams.KernelEntry = KernelEntryPoint;

    ORIGIN_BOOT_INFO *BootInfo = NULL;

    Status = BootInfoCreate(
        SystemTable,
        Gop,
        &BootParams,
        &BootInfo
    );

    if (Status != EFI_SUCCESS) {
        DEBUG_PRINT(L"BootInfo allocation failed\r\n", SystemTable);
        DEBUG_STATUS(Status, SystemTable);

        return Status;
    }

    /*
     * Prepare storage for the final UEFI memory-map information.
     *
     * This map is obtained as part of the ExitBootServices
     * operation and is the one supplied to the kernel.
     */
    EFI_MEMORY_DESCRIPTOR *FinalMap = NULL;

    UINTN FinalMapSize = 0;
    UINTN FinalDescriptorSize = 0;
    UINT32 FinalDescriptorVersion = 0;

    DEBUG_PRINT(
        L"Exiting UEFI Boot Services...\r\n",
        SystemTable
    );

    /*
     * Retrieve the final memory map and terminate UEFI Boot Services.
     *
     * The memory map must correspond to the map key accepted by
     * ExitBootServices(). After a successful exit, UEFI Boot Services
     * must no longer be used.
     */
    Status = ExitBootServicesAndGetMemoryMap(
        ImageHandle,
        SystemTable,
        &FinalMap,
        &FinalMapSize,
        &FinalDescriptorSize,
        &FinalDescriptorVersion
    );

    if (Status != EFI_SUCCESS) {
        /*
         * The exit helper reports failure before returning control
         * to this function. The boot flow therefore does not proceed
         * with the kernel handoff.
         */
        DEBUG_PRINT(L"ExitBootServices failed\r\n", SystemTable);
        DEBUG_STATUS(Status, SystemTable);

        return Status;
    }

    /*
     * Boot Services are no longer available.
     *
     * Complete the boot information structure using the final
     * memory-map buffer and its descriptor metadata.
     */
    BootInfo->memory_map = (uint64_t)(UINTN)FinalMap;
    BootInfo->memory_map_size = (uint64_t)FinalMapSize;
    BootInfo->memory_descriptor_size =
        (uint64_t)FinalDescriptorSize;
    BootInfo->memory_descriptor_version = FinalDescriptorVersion;

    /*
     * Disable maskable interrupts before transferring control
     * to the kernel entry point.
     */
    __asm__ volatile ("cli");

    /*
     * Transfer execution to the kernel.
     *
     * The entry point is called using the declared System V AMD64
     * function-pointer type, with BootInfo passed as its first
     * argument.
     */
    ((KERNEL_ENTRY)(UINTN)KernelEntryPoint)(BootInfo);

    /*
     * A correctly entered kernel is not expected to return.
     * Halt the processor if control unexpectedly reaches this point.
     */
    HaltCpu();

    return EFI_SUCCESS;
}
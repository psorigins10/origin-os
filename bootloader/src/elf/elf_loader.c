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

#include "elf/elf_loader.h"
#include "uefi/efi_types.h"
#include "console/console.h"

/*
 * EFI status values used for more useful diagnostics.
 *
 * These definitions provide the status codes needed by the loader
 * without requiring every value to be declared in efi_types.h.
 */
#define EFI_NOT_FOUND         0x800000000000000EULL
#define EFI_OUT_OF_RESOURCES  0x8000000000000009ULL
#define EFI_ACCESS_DENIED     0x800000000000000FULL

/**
 * Load an x86-64 ELF executable into its required physical memory range.
 *
 * The loader validates the ELF header and program-header table,
 * determines the memory range occupied by PT_LOAD segments, reserves
 * that range through UEFI, and copies the segment contents into place.
 *
 * Memory required by a segment but not present in the file is
 * explicitly zeroed. This includes sections such as .bss.
 *
 * The kernel is expected to be linked for fixed physical addresses.
 * Consequently, the loader uses AllocateAddress rather than allowing
 * UEFI to choose an arbitrary destination.
 *
 * @param SystemTable    Pointer to the UEFI system table.
 * @param KernelFile     Pointer to the in-memory ELF image.
 * @param KernelFileSize Size of the ELF image in bytes.
 * @param EntryPoint     Receives the ELF entry-point address.
 * @param PhysBase       Optionally receives the page-aligned physical
 *                       base of the loaded image (may be NULL).
 * @param PhysSize       Optionally receives the page-aligned size of
 *                       the loaded image in bytes (may be NULL).
 *
 * @return EFI_SUCCESS on success, or an EFI error status on failure.
 */
EFI_STATUS LoadKernelImage(
    EFI_SYSTEM_TABLE *SystemTable,
    VOID *KernelFile,
    UINTN KernelFileSize,
    UINT64 *EntryPoint,
    UINT64 *PhysBase,
    UINT64 *PhysSize
)
{
    /*
     * Validate the required pointers before accessing the ELF image
     * or invoking any UEFI services.
     */
    if (SystemTable == NULL ||
        KernelFile == NULL ||
        EntryPoint == NULL) {

        return EFI_INVALID_PARAMETER;
    }

    if (KernelFileSize < sizeof(ELF64_EHDR)) {
        Print(L"ELF: file too small\r\n", SystemTable);
        return EFI_INVALID_PARAMETER;
    }

    /*
     * Interpret the beginning of the input buffer as an ELF64 header.
     * The minimum file-size check above ensures the complete header
     * is present in the supplied image.
     */
    ELF64_EHDR *Header = (ELF64_EHDR *)KernelFile;

    /*
     * Validate the ELF identification bytes.
     *
     * The first four bytes contain the ELF magic sequence:
     * 0x7F followed by the characters 'E', 'L', and 'F'.
     */
    if (Header->e_ident[0] != 0x7F ||
        Header->e_ident[1] != 'E'  ||
        Header->e_ident[2] != 'L'  ||
        Header->e_ident[3] != 'F') {

        Print(L"ELF: invalid magic\r\n", SystemTable);
        return EFI_INVALID_PARAMETER;
    }

    /*
     * ELFCLASS64 identifies a 64-bit ELF executable.
     */
    if (Header->e_ident[4] != 2) {
        Print(L"ELF: not 64-bit\r\n", SystemTable);
        return EFI_INVALID_PARAMETER;
    }

    /*
     * Validate the ELF data encoding.
     *
     * Value 1 represents little-endian encoding, which is required
     * by the x86-64 executable format used by this kernel.
     */
    if (Header->e_ident[5] != 1) {
        Print(L"ELF: not little-endian\r\n", SystemTable);
        return EFI_INVALID_PARAMETER;
    }

    /*
     * Validate the ELF identification version.
     *
     * EV_CURRENT is represented by the value 1.
     */
    if (Header->e_ident[6] != 1) {
        Print(L"ELF: Invalid ELF version\r\n", SystemTable);
        return EFI_INVALID_PARAMETER;
    }

    if (Header->e_version != 1) {
        Print(L"ELF: Invalid ELF e_version\r\n", SystemTable);
        return EFI_INVALID_PARAMETER;
    }

    /*
     * EM_X86_64 identifies the x86-64 machine architecture.
     */
    if (Header->e_machine != 0x3E) {
        Print(L"ELF: not x86-64\r\n", SystemTable);
        return EFI_INVALID_PARAMETER;
    }

    /*
     * ET_EXEC identifies a fixed-address executable.
     *
     * The current kernel is linked for fixed physical addresses,
     * so relocatable ELF images are not accepted here.
     */
    if (Header->e_type != 2) {
        Print(L"ELF: kernel is not executable\r\n", SystemTable);
        return EFI_INVALID_PARAMETER;
    }

    /*
     * Ensure the declared ELF header size matches the structure
     * used by this loader.
     */
    if (Header->e_ehsize != sizeof(ELF64_EHDR)) {
        Print(L"ELF: invalid ELF header size\r\n", SystemTable);
        return EFI_INVALID_PARAMETER;
    }

    /*
     * Validate the program-header table before accessing its entries.
     * Each entry describes a segment or other information required
     * by the executable loader.
     */
    if (Header->e_phoff >= KernelFileSize) {
        Print(L"ELF: invalid program-header offset\r\n", SystemTable);
        return EFI_INVALID_PARAMETER;
    }

    if (Header->e_phentsize != sizeof(ELF64_PHDR)) {
        Print(L"ELF: invalid program-header size\r\n", SystemTable);
        return EFI_INVALID_PARAMETER;
    }

    if (Header->e_phnum == 0) {
        Print(L"ELF: no program headers\r\n", SystemTable);
        return EFI_INVALID_PARAMETER;
    }

    /*
     * Calculate the complete size of the program-header table.
     */
    UINT64 ProgramHeaderTableSize =
        (UINT64)Header->e_phnum * Header->e_phentsize;

    /*
     * Ensure the complete table lies within the supplied ELF image.
     * Subtracting the validated offset from the file size avoids
     * relying on an unchecked offset-plus-size calculation.
     */
    if (ProgramHeaderTableSize >
        KernelFileSize - Header->e_phoff) {

        Print(L"ELF: program-header table outside file\r\n",
              SystemTable);

        return EFI_INVALID_PARAMETER;
    }

    /*
     * Locate the program-header table within the ELF image.
     * The table is traversed using the validated entry size above.
     */
    ELF64_PHDR *ProgramHeaders =
        (ELF64_PHDR *)(
            (UINT8 *)KernelFile + Header->e_phoff
        );

    /*
     * Determine the physical memory range required by all PT_LOAD
     * segments. The range is represented by its lowest starting
     * address and highest ending address.
     */
    UINT64 LoadBase = UINT64_MAX;
    UINT64 LoadEnd = 0;

    BOOLEAN FoundLoadSegment = 0;

    /*
     * First pass:
     *
     * Validate every loadable segment and determine the complete
     * physical address range needed by the kernel.
     */
    for (UINT16 i = 0; i < Header->e_phnum; i++) {

        ELF64_PHDR *ProgramHeader = &ProgramHeaders[i];

        /*
         * Only PT_LOAD entries describe segments that must be
         * copied into the kernel's physical memory image.
         */
        if (ProgramHeader->p_type != ELF64_PT_LOAD) {
            continue;
        }

        FoundLoadSegment = 1;

        /*
         * A segment's in-memory size must be at least as large
         * as its file-backed contents.
         */
        if (ProgramHeader->p_filesz > ProgramHeader->p_memsz) {

            Print(L"ELF: filesz > memsz\r\n", SystemTable);

            return EFI_INVALID_PARAMETER;
        }

        /*
         * Verify that the segment's file offset is within the
         * supplied kernel image.
         */
        if (ProgramHeader->p_offset > KernelFileSize) {

            Print(L"ELF: segment offset outside file\r\n",
                  SystemTable);

            return EFI_INVALID_PARAMETER;
        }

        /*
         * Ensure the complete file-backed segment contents fit
         * within the ELF image.
         */
        if (ProgramHeader->p_filesz >
            KernelFileSize - ProgramHeader->p_offset) {

            Print(L"ELF: segment data outside file\r\n",
                  SystemTable);

            return EFI_INVALID_PARAMETER;
        }

        /*
         * Check that adding the segment's memory size to its
         * physical address cannot overflow the 64-bit address range.
         */
        if (ProgramHeader->p_paddr >
            UINT64_MAX - ProgramHeader->p_memsz) {

            Print(L"ELF: segment address overflow\r\n",
                  SystemTable);

            return EFI_INVALID_PARAMETER;
        }

        UINT64 SegmentEnd =
            ProgramHeader->p_paddr +
            ProgramHeader->p_memsz;

        /*
         * Track the lowest physical address occupied by a
         * loadable segment.
         */
        if (ProgramHeader->p_paddr < LoadBase) {
            LoadBase = ProgramHeader->p_paddr;
        }

        /*
         * Track the highest ending address occupied by a
         * loadable segment.
         */
        if (SegmentEnd > LoadEnd) {
            LoadEnd = SegmentEnd;
        }
    }

    /*
     * A valid kernel image must contain at least one PT_LOAD segment.
     */
    if (!FoundLoadSegment) {

        Print(L"ELF: no PT_LOAD segments\r\n", SystemTable);

        return EFI_INVALID_PARAMETER;
    }

    /*
     * Reject an invalid or empty physical load range.
     */
    if (LoadBase == UINT64_MAX ||
        LoadEnd <= LoadBase) {

        Print(L"ELF: invalid load range\r\n", SystemTable);

        return EFI_INVALID_PARAMETER;
    }

    /*
     * Validate the ELF entry point against the overall physical
     * address range occupied by the loadable segments.
     *
     * The entry point must fall within this range before it can
     * be returned to the boot flow.
     */
    if (Header->e_entry < LoadBase ||
        Header->e_entry >= LoadEnd) {

        Print(L"ELF: entry point outside kernel\r\n",
              SystemTable);

        return EFI_INVALID_PARAMETER;
    }

    /*
     * UEFI page allocation operates on 4 KiB pages.
     * Align the required physical range to these page boundaries
     * before requesting the allocation.
     */
    UINT64 PageSize = 0x1000;

    /*
     * Round the beginning of the load range down to the nearest
     * page boundary so the allocation covers the first segment.
     */
    UINT64 AlignedLoadBase =
        LoadBase & ~(PageSize - 1);

    /*
     * Check for overflow before rounding the ending address upward.
     */
    if (LoadEnd > UINT64_MAX - (PageSize - 1)) {

        Print(L"ELF: load-end alignment overflow\r\n",
              SystemTable);

        return EFI_INVALID_PARAMETER;
    }

    /*
     * Round the ending address up to the next page boundary.
     * This ensures the allocation includes the final byte of
     * the highest-addressed loadable segment.
     */
    UINT64 AlignedLoadEnd =
        (LoadEnd + PageSize - 1) &
        ~(PageSize - 1);

    /*
     * Calculate the total page-aligned memory range required
     * for the kernel image.
     */
    UINT64 LoadSize =
        AlignedLoadEnd - AlignedLoadBase;

    if (LoadSize == 0) {

        Print(L"ELF: zero load size\r\n", SystemTable);

        return EFI_INVALID_PARAMETER;
    }

    /*
     * Convert the required byte count into a number of 4 KiB pages.
     */
    UINTN Pages =
        (UINTN)(LoadSize / PageSize);

    if (Pages == 0) {

        Print(L"ELF: zero pages\r\n", SystemTable);

        return EFI_INVALID_PARAMETER;
    }

    /*
     * Reserve the physical memory range required by the kernel.
     *
     * AllocateAddress requires UEFI to allocate memory at the
     * exact physical address supplied through KernelAddress.
     * This is necessary for the current fixed-address kernel layout.
     */
    EFI_PHYSICAL_ADDRESS KernelAddress =
        (EFI_PHYSICAL_ADDRESS)AlignedLoadBase;

    Print(
        L"ELF: allocating kernel pages...\r\n",
        SystemTable
    );

    EFI_STATUS Status =
        SystemTable->BootServices->AllocatePages(
            AllocateAddress,
            EfiLoaderData,
            Pages,
            &KernelAddress
        );

    /*
     * Handle allocation failures and provide diagnostics for
     * the status values currently recognized by this loader.
     */
    if (Status != EFI_SUCCESS) {

        Print(
            L"ELF: AllocatePages FAILED\r\n",
            SystemTable
        );

        if (Status == EFI_NOT_FOUND) {

            /*
             * AllocateAddress could not satisfy the requested
             * physical address range.
             */
            Print(
                L"ELF: requested physical range unavailable\r\n",
                SystemTable
            );

        }
        else if (Status == EFI_OUT_OF_RESOURCES) {

            Print(
                L"ELF: firmware is out of resources\r\n",
                SystemTable
            );

        }
        else if (Status == EFI_INVALID_PARAMETER) {

            Print(
                L"ELF: AllocatePages invalid parameter\r\n",
                SystemTable
            );

        }
        else if (Status == EFI_ACCESS_DENIED) {

            Print(
                L"ELF: requested memory is protected\r\n",
                SystemTable
            );

        }
        else {

            /*
             * Keep the fallback diagnostic generic because
             * this loader does not currently use a hexadecimal
             * formatter for EFI status values.
             */
            Print(
                L"ELF: unknown AllocatePages error\r\n",
                SystemTable
            );
        }

        return Status;
    }

    Print(
        L"ELF: AllocatePages OK\r\n",
        SystemTable
    );

    /*
     * Second pass:
     *
     * Copy each PT_LOAD segment into its specified physical
     * destination. Any memory required beyond the segment's
     * file-backed contents is initialized to zero.
     *
     * This zero-filled region accommodates data such as .bss,
     * which occupies memory but does not occupy space in the ELF file.
     */
    for (UINT16 i = 0; i < Header->e_phnum; i++) {

        ELF64_PHDR *ProgramHeader = &ProgramHeaders[i];

        if (ProgramHeader->p_type != ELF64_PT_LOAD) {
            continue;
        }

        /*
         * Source points to the segment's file-backed contents
         * inside the loaded ELF image.
         */
        UINT8 *Source =
            (UINT8 *)KernelFile +
            ProgramHeader->p_offset;

        /*
         * Destination points to the physical address specified
         * by the segment's p_paddr field.
         */
        UINT8 *Destination =
            (UINT8 *)(UINTN)ProgramHeader->p_paddr;

        /*
         * Copy the bytes stored in the ELF file to the segment's
         * physical destination.
         */
        for (UINT64 j = 0;
             j < ProgramHeader->p_filesz;
             j++) {

            Destination[j] = Source[j];
        }

        /*
         * Zero the remaining memory when the segment's memory
         * size exceeds its file size.
         */
        for (UINT64 j = ProgramHeader->p_filesz;
             j < ProgramHeader->p_memsz;
             j++) {

            Destination[j] = 0;
        }
    }

    /*
     * Return the entry point recorded in the ELF header.
     * The boot flow can use this address to transfer control
     * to the loaded kernel.
     */
    *EntryPoint = Header->e_entry;

    if (PhysBase != NULL) {
        *PhysBase = AlignedLoadBase;
    }

    if (PhysSize != NULL) {
        *PhysSize = LoadSize;
    }

    Print(
        L"ELF: kernel loaded successfully\r\n",
        SystemTable
    );

    return EFI_SUCCESS;
}

/**
 * Load an ELF64 kernel image and retrieve only its entry point.
 *
 * Convenience wrapper around LoadKernelImage() for callers that do
 * not need the physical placement of the image.
 */
EFI_STATUS LoadKernel(
    EFI_SYSTEM_TABLE *SystemTable,
    VOID *KernelFile,
    UINTN KernelFileSize,
    UINT64 *EntryPoint
)
{
    return LoadKernelImage(
        SystemTable,
        KernelFile,
        KernelFileSize,
        EntryPoint,
        NULL,
        NULL
    );
}

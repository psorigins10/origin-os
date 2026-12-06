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

#ifndef EFI_FILE_H
#define EFI_FILE_H

#include "efi_types.h"

/*
 * Information structure describing a file or directory.
 *
 * FileName is a variable-length UTF-16 filename.
 * FileName[1] marks the beginning of the filename buffer;
 * additional characters follow it in memory.
 *
 * Size specifies the total size of the information structure.
 * FileSize specifies the logical file size in bytes.
 * PhysicalSize specifies the allocated file size in bytes.
 * CreateTime records the file creation timestamp.
 * LastAccessTime records the most recent access timestamp.
 * ModificationTime records the last modification timestamp.
 * Attribute contains the file attribute flags.
 */
typedef struct {
    UINT64 Size;
    UINT64 FileSize;
    UINT64 PhysicalSize;

    EFI_TIME CreateTime;
    EFI_TIME LastAccessTime;
    EFI_TIME ModificationTime;

    UINT64 Attribute;
    CHAR16 FileName[1];
} EFI_FILE_INFO;

/*
 * File access mode flags.
 */
#define EFI_FILE_MODE_READ       0x0000000000000001ULL
#define EFI_FILE_MODE_WRITE      0x0000000000000002ULL
#define EFI_FILE_MODE_CREATE     0x8000000000000000ULL

/*
 * File attribute flags.
 */
#define EFI_FILE_DIRECTORY       0x0000000000000010ULL

/*
 * GUID identifying the EFI_FILE_INFO structure.
 */
#define EFI_FILE_INFO_ID \
    { 0x09576e92, 0x6d3f, 0x11d2, \
      { 0x8e, 0x39, 0x00, 0xa0, 0xc9, 0x69, 0x72, 0x3b } }

/*
 * Forward declaration of the UEFI File Protocol structure.
 *
 * The protocol is represented by a table of function pointers.
 * Its complete definition follows the operation declarations.
 */
typedef struct _EFI_FILE_PROTOCOL EFI_FILE_PROTOCOL;

/*
 * Open a file or directory relative to the current file handle.
 *
 * This identifies the protocol instance performing the operation.
 * NewHandle receives the opened file or directory handle.
 * FileName specifies the null-terminated UTF-16 path.
 * OpenMode specifies the requested access mode.
 * Attributes specifies attributes applied when creating a file.
 */
typedef EFI_STATUS (EFIAPI *EFI_FILE_OPEN)(
    EFI_FILE_PROTOCOL *This,
    EFI_FILE_PROTOCOL **NewHandle,
    CHAR16 *FileName,
    UINT64 OpenMode,
    UINT64 Attributes
);

/*
 * Close the file or directory represented by the current handle.
 */
typedef EFI_STATUS (EFIAPI *EFI_FILE_CLOSE)(
    EFI_FILE_PROTOCOL *This
);

/*
 * Delete the file or directory represented by the current handle.
 */
typedef EFI_STATUS (EFIAPI *EFI_FILE_DELETE)(
    EFI_FILE_PROTOCOL *This
);

/*
 * Read data from the current file position.
 *
 * BufferSize specifies the destination buffer capacity on input
 * and receives the number of bytes actually read on output.
 * Buffer points to the destination memory.
 */
typedef EFI_STATUS (EFIAPI *EFI_FILE_READ)(
    EFI_FILE_PROTOCOL *This,
    UINTN *BufferSize,
    VOID *Buffer
);

/*
 * Write data to the current file position.
 *
 * BufferSize specifies the requested write size and receives
 * the number of bytes actually written.
 * Buffer points to the source memory.
 */
typedef EFI_STATUS (EFIAPI *EFI_FILE_WRITE)(
    EFI_FILE_PROTOCOL *This,
    UINTN *BufferSize,
    VOID *Buffer
);

/*
 * Retrieve the current byte position within the file.
 *
 * Position receives the current file position.
 */
typedef EFI_STATUS (EFIAPI *EFI_FILE_GET_POSITION)(
    EFI_FILE_PROTOCOL *This,
    UINT64 *Position
);

/*
 * Set the current byte position within the file.
 *
 * Position specifies the requested file position.
 */
typedef EFI_STATUS (EFIAPI *EFI_FILE_SET_POSITION)(
    EFI_FILE_PROTOCOL *This,
    UINT64 Position
);

/*
 * Retrieve information about a file or directory.
 *
 * InformationType identifies the requested information structure.
 * BufferSize specifies the buffer capacity and receives the
 * required or returned size.
 * Buffer receives the requested information.
 */
typedef EFI_STATUS (EFIAPI *EFI_FILE_GET_INFO)(
    EFI_FILE_PROTOCOL *This,
    EFI_GUID *InformationType,
    UINTN *BufferSize,
    VOID *Buffer
);

/*
 * Update information associated with a file or directory.
 *
 * InformationType identifies the information structure.
 * BufferSize specifies the size of the supplied information.
 * Buffer points to the information being written.
 */
typedef EFI_STATUS (EFIAPI *EFI_FILE_SET_INFO)(
    EFI_FILE_PROTOCOL *This,
    EFI_GUID *InformationType,
    UINTN BufferSize,
    VOID *Buffer
);

/*
 * Flush pending file data and metadata associated with the handle.
 */
typedef EFI_STATUS (EFIAPI *EFI_FILE_FLUSH)(
    EFI_FILE_PROTOCOL *This
);

/*
 * Extended version of the file-open operation.
 *
 * Token provides the asynchronous operation context.
 */
typedef EFI_STATUS (EFIAPI *EFI_FILE_OPEN_EX)(
    EFI_FILE_PROTOCOL *This,
    EFI_FILE_PROTOCOL **NewHandle,
    CHAR16 *FileName,
    UINT64 OpenMode,
    UINT64 Attributes,
    VOID *Token
);

/*
 * Extended version of the file-read operation.
 *
 * Token describes the asynchronous request and its completion state.
 */
typedef EFI_STATUS (EFIAPI *EFI_FILE_READ_EX)(
    EFI_FILE_PROTOCOL *This,
    VOID *Token
);

/*
 * Extended version of the file-write operation.
 *
 * Token describes the asynchronous request and its completion state.
 */
typedef EFI_STATUS (EFIAPI *EFI_FILE_WRITE_EX)(
    EFI_FILE_PROTOCOL *This,
    VOID *Token
);

/*
 * Extended version of the file-flush operation.
 *
 * Token describes the asynchronous request and its completion state.
 */
typedef EFI_STATUS (EFIAPI *EFI_FILE_FLUSH_EX)(
    EFI_FILE_PROTOCOL *This,
    VOID *Token
);

/*
 * UEFI File Protocol.
 *
 * Represents a file or directory handle and exposes file operations
 * through a table of function pointers.
 *
 * The member order is part of the UEFI protocol ABI and must remain
 * compatible with the firmware-defined structure layout.
 */
struct _EFI_FILE_PROTOCOL {

    /* File Protocol revision. */
    UINT64 Revision;

    /* Synchronous file and directory operations. */
    EFI_FILE_OPEN Open;
    EFI_FILE_CLOSE Close;
    EFI_FILE_DELETE Delete;
    EFI_FILE_READ Read;
    EFI_FILE_WRITE Write;
    EFI_FILE_GET_POSITION GetPosition;
    EFI_FILE_SET_POSITION SetPosition;
    EFI_FILE_GET_INFO GetInfo;
    EFI_FILE_SET_INFO SetInfo;
    EFI_FILE_FLUSH Flush;

    /* Extended file operations. */
    EFI_FILE_OPEN_EX OpenEx;
    EFI_FILE_READ_EX ReadEx;
    EFI_FILE_WRITE_EX WriteEx;
    EFI_FILE_FLUSH_EX FlushEx;
};

#endif
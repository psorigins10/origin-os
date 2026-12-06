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

#ifndef EFI_TYPES_H
#define EFI_TYPES_H

/*
 * Fundamental null and integer-limit definitions.
 */
#ifndef NULL
#define NULL ((VOID *)0)
#endif

#ifndef UINT64_MAX
#define UINT64_MAX 0xFFFFFFFFFFFFFFFFULL
#endif

/*
 * Basic UEFI-compatible primitive types.
 *
 * These definitions target the ORIGIN OS x86-64 UEFI environment.
 */
typedef void                VOID;

typedef unsigned char       UINT8;
typedef unsigned short      UINT16;
typedef unsigned int        UINT32;
typedef unsigned long long  UINT64;

typedef unsigned short      CHAR16;

typedef signed short        INT16;
typedef signed int          INT32;

/*
 * Native-width unsigned integer.
 *
 * ORIGIN currently targets x86-64 UEFI, where UINTN is 64 bits.
 */
typedef unsigned long long UINTN;

/*
 * Boolean representation used by UEFI interfaces.
 */
typedef unsigned char BOOLEAN;

#ifndef TRUE
#define TRUE 1
#endif

#ifndef FALSE
#define FALSE 0
#endif

/*
 * Opaque handle identifying a UEFI firmware object.
 */
typedef VOID *EFI_HANDLE;

/*
 * Task Priority Level used by UEFI event and synchronization services.
 */
typedef UINTN EFI_TPL;

/*
 * UEFI status codes.
 *
 * EFI_STATUS is 64 bits in the current x86-64 ORIGIN OS target.
 * Error values use the high bit to distinguish failure statuses.
 */
typedef unsigned long long EFI_STATUS;

#define EFI_SUCCESS             0
#define EFI_LOAD_ERROR          0x8000000000000001ULL
#define EFI_INVALID_PARAMETER   0x8000000000000002ULL
#define EFI_UNSUPPORTED         0x8000000000000003ULL
#define EFI_BUFFER_TOO_SMALL    0x8000000000000005ULL
#define EFI_NOT_READY           0x8000000000000006ULL
#define EFI_NOT_FOUND           0x800000000000000EULL

/*
 * Physical and virtual address representations.
 */
typedef UINT64 EFI_PHYSICAL_ADDRESS;
typedef UINT64 EFI_VIRTUAL_ADDRESS;

/*
 * Globally unique identifier used to identify UEFI protocols,
 * firmware variables, and other firmware objects.
 */
typedef struct {
    UINT32 Data1;
    UINT16 Data2;
    UINT16 Data3;
    UINT8  Data4[8];
} EFI_GUID;

/*
 * Identifies the interface type used when installing or locating
 * UEFI protocols.
 */
typedef enum {
    EFI_NATIVE_INTERFACE
} EFI_INTERFACE_TYPE;

/*
 * Specifies the search method used by UEFI protocol-location services.
 */
typedef enum {
    AllHandles,
    ByRegisterNotify,
    ByProtocol
} EFI_LOCATE_SEARCH_TYPE;

/*
 * Opaque event handle used by UEFI event and timer services.
 */
typedef VOID *EFI_EVENT;

/*
 * Specifies the operating mode of a UEFI timer event.
 */
typedef enum {
    TimerCancel,
    TimerPeriodic,
    TimerRelative
} EFI_TIMER_DELAY;

/*
 * EFI Device Path Protocol header.
 *
 * Each device-path node begins with a type, subtype, and
 * two-byte length field.
 */
typedef struct _EFI_DEVICE_PATH_PROTOCOL {
    UINT8 Type;
    UINT8 SubType;
    UINT8 Length[2];
} EFI_DEVICE_PATH_PROTOCOL;

/*
 * Describes an existing open relationship for a UEFI protocol.
 *
 * AgentHandle identifies the entity that opened the protocol.
 * ControllerHandle identifies the associated controller.
 * Attributes describes the protocol-opening mode.
 * OpenCount records the number of opens.
 */
typedef struct {
    EFI_HANDLE AgentHandle;
    EFI_HANDLE ControllerHandle;
    UINT32     Attributes;
    UINT32     OpenCount;
} EFI_OPEN_PROTOCOL_INFORMATION_ENTRY;

/*
 * Represents the current time exposed through UEFI Runtime Services.
 */
typedef struct {
    UINT16 Year;
    UINT8  Month;
    UINT8  Day;
    UINT8  Hour;
    UINT8  Minute;
    UINT8  Second;
    UINT8  Pad1;
    UINT32 Nanosecond;
    INT16  TimeZone;
    UINT8  Daylight;
    UINT8  Pad2;
} EFI_TIME;

/*
 * Describes the capabilities of the firmware real-time clock.
 */
typedef struct {
    UINT32  Resolution;
    UINT32  Accuracy;
    BOOLEAN SetsToZero;
} EFI_TIME_CAPABILITIES;

/*
 * Specifies the reset operation requested through UEFI Runtime Services.
 */
typedef enum {
    EfiResetCold,
    EfiResetWarm,
    EfiResetShutdown,
    EfiResetPlatformSpecific
} EFI_RESET_TYPE;

/*
 * Describes the header of a UEFI firmware capsule.
 *
 * CapsuleGuid identifies the capsule format.
 * HeaderSize specifies the capsule header size.
 * Flags contains capsule-specific attributes.
 * CapsuleImageSize specifies the total capsule image size.
 */
typedef struct {
    EFI_GUID CapsuleGuid;
    UINT32   HeaderSize;
    UINT32   Flags;
    UINT32   CapsuleImageSize;
} EFI_CAPSULE_HEADER;

#endif
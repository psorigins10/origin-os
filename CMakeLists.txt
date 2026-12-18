# ORIXIN OS
# x86-64 Operating System
#
# Copyright (c) 2026 ORIXIN OS Contributors
#
# Author:     Parav Sharma (PSOrixins)
# Contact:    psorixins@gmail.com
#
# Licensed under the Apache License, Version 2.0.
# See the LICENSE file in the project root for details.
#
# SPDX-License-Identifier: Apache-2.0
#
# Root CMake configuration for the ORIXIN OS UEFI bootloader,
# freestanding x86-64 kernel, diagnostic applications, and host tools.

cmake_minimum_required(VERSION 3.24)

# On native Windows, use Clang/LLD for the freestanding ELF kernel. The UEFI
# application is compiled separately with MinGW-w64 because it targets PE/COFF.
if(CMAKE_HOST_WIN32)
    set(CMAKE_SYSTEM_NAME Generic CACHE STRING "Freestanding ELF kernel target" FORCE)
    set(CMAKE_SYSTEM_PROCESSOR x86_64 CACHE STRING "Kernel architecture" FORCE)
    if(NOT DEFINED CMAKE_C_COMPILER)
        find_program(ORIXIN_CLANG_EXECUTABLE NAMES clang REQUIRED)
        set(CMAKE_C_COMPILER "${ORIXIN_CLANG_EXECUTABLE}" CACHE FILEPATH "Kernel C compiler")
    endif()
    if(NOT DEFINED CMAKE_C_COMPILER_TARGET)
        set(CMAKE_C_COMPILER_TARGET "x86_64-unknown-elf" CACHE STRING "Kernel compiler target")
    endif()
    set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
endif()

project(ORIXIN_OS VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Python3 3.8 REQUIRED COMPONENTS Interpreter)

# ---------------------------------------------------------------------------
# Host tools and configurable paths
# ---------------------------------------------------------------------------

set(ORIXIN_BOOT_CC "x86_64-w64-mingw32-gcc" CACHE STRING
    "Compiler used for the PE/COFF UEFI bootloader")
set(ORIXIN_NASM "nasm" CACHE STRING "NASM executable")
set(ORIXIN_QEMU "" CACHE STRING "Optional QEMU executable override (otherwise use QEMU env var or PATH)")
set(ORIXIN_GDB "gdb" CACHE STRING "GDB executable")
set(ORIXIN_OVMF_CODE "" CACHE FILEPATH "Optional path to OVMF_CODE firmware")
set(ORIXIN_KERNEL_TARGET_FLAGS "" CACHE STRING
    "Additional kernel compiler/linker flags (normally empty; Windows uses CMAKE_C_COMPILER_TARGET)")
set(ORIXIN_KERNEL_LINKER_FLAGS "" CACHE STRING
    "Additional kernel linker flags")
set(ORIXIN_ESP_SIZE_MIB "64" CACHE STRING "Generated FAT32 ESP size in MiB")

if(IS_ABSOLUTE "${ORIXIN_BOOT_CC}")
    set(ORIXIN_BOOT_CC_PATH "${ORIXIN_BOOT_CC}")
else()
    find_program(ORIXIN_BOOT_CC_PATH NAMES "${ORIXIN_BOOT_CC}" NO_CACHE)
endif()
if(NOT ORIXIN_BOOT_CC_PATH)
    message(FATAL_ERROR
        "UEFI compiler '${ORIXIN_BOOT_CC}' was not found. Install MinGW-w64 or configure -DORIXIN_BOOT_CC=/path/to/compiler.")
endif()

if(IS_ABSOLUTE "${ORIXIN_NASM}")
    set(ORIXIN_NASM_PATH "${ORIXIN_NASM}")
else()
    find_program(ORIXIN_NASM_PATH NAMES "${ORIXIN_NASM}" NO_CACHE)
endif()
if(NOT ORIXIN_NASM_PATH)
    message(FATAL_ERROR
        "NASM '${ORIXIN_NASM}' was not found. Install NASM or configure -DORIXIN_NASM=/path/to/nasm.")
endif()

if(CMAKE_HOST_WIN32 AND CMAKE_C_COMPILER_ID STREQUAL "Clang")
    if(NOT ORIXIN_KERNEL_LINKER_FLAGS)
        set(ORIXIN_KERNEL_LINKER_FLAGS "-fuse-ld=lld")
    endif()
endif()
separate_arguments(ORIXIN_KERNEL_TARGET_FLAGS_LIST NATIVE_COMMAND
    "${ORIXIN_KERNEL_TARGET_FLAGS}")
separate_arguments(ORIXIN_KERNEL_LINKER_FLAGS_LIST NATIVE_COMMAND
    "${ORIXIN_KERNEL_LINKER_FLAGS}")

# All generated files live in the selected CMake build directory. This keeps
# source directories clean and allows independent build directories.
set(ORIXIN_ARTIFACT_DIR "${CMAKE_BINARY_DIR}/artifacts")
set(ORIXIN_BOOTLOADER_OUTPUT "${ORIXIN_ARTIFACT_DIR}/bootloader/BOOTX64.EFI")
set(ORIXIN_KERNEL_OUTPUT "${ORIXIN_ARTIFACT_DIR}/kernel/kernel.elf")
set(ORIXIN_ESP_IMAGE "${CMAKE_BINARY_DIR}/esp/esp.img")
set(ORIXIN_INSTALLER_OUTPUT "${ORIXIN_ARTIFACT_DIR}/installer/OINSTALL.EFI")

# ---------------------------------------------------------------------------
# UEFI bootloader (MinGW-w64 PE/COFF)
# ---------------------------------------------------------------------------

file(GLOB_RECURSE ORIXIN_BOOTLOADER_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/bootloader/src/*.c")

set(ORIXIN_BOOTLOADER_OBJECTS)
foreach(source IN LISTS ORIXIN_BOOTLOADER_SOURCES)
    file(RELATIVE_PATH relative_source
        "${CMAKE_SOURCE_DIR}/bootloader/src" "${source}")
    set(object "${CMAKE_BINARY_DIR}/obj/bootloader/${relative_source}.o")
    set(depfile "${object}.d")
    get_filename_component(object_dir "${object}" DIRECTORY)

    add_custom_command(
        OUTPUT "${object}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${object_dir}"
        COMMAND "${ORIXIN_BOOT_CC_PATH}"
            -std=gnu11 -fshort-wchar -ffreestanding -fno-stack-protector
            -Wall -Wextra -Wformat=2 -Wundef -Wstrict-prototypes
            "-I${CMAKE_SOURCE_DIR}/include"
            "-I${CMAKE_SOURCE_DIR}/bootloader/include"
            -MMD -MP -MF "${depfile}"
            -c "${source}" -o "${object}"
        DEPENDS "${source}"
        DEPFILE "${depfile}"
        COMMENT "UEFI CC ${relative_source}"
        VERBATIM)
    list(APPEND ORIXIN_BOOTLOADER_OBJECTS "${object}")
endforeach()

add_custom_command(
    OUTPUT "${ORIXIN_BOOTLOADER_OUTPUT}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory
        "${ORIXIN_ARTIFACT_DIR}/bootloader"
    COMMAND "${ORIXIN_BOOT_CC_PATH}"
        -nostdlib
        -Wl,--subsystem,10
        -Wl,--entry,efi_main
        ${ORIXIN_BOOTLOADER_OBJECTS}
        -o "${ORIXIN_BOOTLOADER_OUTPUT}"
    DEPENDS ${ORIXIN_BOOTLOADER_OBJECTS}
    COMMENT "Linking UEFI bootloader"
    VERBATIM)

add_custom_target(bootloader ALL DEPENDS "${ORIXIN_BOOTLOADER_OUTPUT}")

# ---------------------------------------------------------------------------
# ORIXIN OS installer (MinGW-w64 PE/COFF UEFI application)
# ---------------------------------------------------------------------------

file(GLOB_RECURSE ORIXIN_INSTALLER_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/o-installer/src/*.c")

add_custom_command(
    OUTPUT "${ORIXIN_INSTALLER_OUTPUT}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory
        "${ORIXIN_ARTIFACT_DIR}/installer"
    COMMAND "${ORIXIN_BOOT_CC_PATH}"
        -std=gnu11 -fshort-wchar -ffreestanding -fno-stack-protector
        -Wall -Wextra -Wformat=2 -Wundef -Wstrict-prototypes
        "-I${CMAKE_SOURCE_DIR}/include"
        "-I${CMAKE_SOURCE_DIR}/bootloader/include"
        "-I${CMAKE_SOURCE_DIR}/o-installer/include"
        -nostdlib -Wl,--subsystem,10 -Wl,--entry,efi_main
        ${ORIXIN_INSTALLER_SOURCES} -o "${ORIXIN_INSTALLER_OUTPUT}"
    DEPENDS ${ORIXIN_INSTALLER_SOURCES}
        "${CMAKE_SOURCE_DIR}/o-installer/include/o_installer.h"
    COMMENT "Building ORIXIN OS installer (OINSTALL.EFI)"
    VERBATIM)
add_custom_target(o-installer ALL DEPENDS "${ORIXIN_INSTALLER_OUTPUT}")

# ---------------------------------------------------------------------------
# Kernel (freestanding x86-64 ELF)
# ---------------------------------------------------------------------------

set(ORIXIN_KERNEL_C_SOURCES
    kernel/init/kernel.c
    kernel/video/framebuffer.c
    kernel/console/console.c
    kernel/printk/printk.c
    kernel/log/log.c
    kernel/shell/shell.c
    kernel/panic/panic.c
    kernel/panic/format.c
    kernel/lib/string.c
    kernel/lib/format.c
    mm/memory_init.c
    mm/pmm/buddy.c
    mm/page.c
    drivers/serial/serial.c
    drivers/pic/pic.c
    drivers/timer/pit.c
    drivers/input/ps2.c
    drivers/input/keyboard.c
    drivers/input/mouse.c
    drivers/usb/xhci.c
    arch/x86_64/gdt/gdt.c
    arch/x86_64/idt/idt.c
    arch/x86_64/idt/irq.c
    arch/x86_64/idt/exception.c
    tests/memory/memory_map_dump.c
)

set(ORIXIN_KERNEL_NASM_SOURCES
    arch/x86_64/boot/kernel_entry.asm
    arch/x86_64/drivers/port_io.asm
    arch/x86_64/panic/register_capture.asm
    arch/x86_64/gdt/gdt_load.asm
    arch/x86_64/idt/idt_load.asm
    arch/x86_64/gdt/gdt_read.asm
    arch/x86_64/idt/exception_handlers.asm
)

set(ORIXIN_KERNEL_ASM_OBJECTS)
foreach(source IN LISTS ORIXIN_KERNEL_NASM_SOURCES)
    set(object "${CMAKE_BINARY_DIR}/obj/kernel/${source}.o")
    get_filename_component(object_dir "${object}" DIRECTORY)
    add_custom_command(
        OUTPUT "${object}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${object_dir}"
        COMMAND "${ORIXIN_NASM_PATH}" -f elf64 "${CMAKE_SOURCE_DIR}/${source}" -o "${object}"
        DEPENDS "${CMAKE_SOURCE_DIR}/${source}"
        COMMENT "NASM ${source}"
        VERBATIM)
    list(APPEND ORIXIN_KERNEL_ASM_OBJECTS "${object}")
endforeach()

add_executable(orixin_kernel ${ORIXIN_KERNEL_C_SOURCES} ${ORIXIN_KERNEL_ASM_OBJECTS})
set_source_files_properties(${ORIXIN_KERNEL_ASM_OBJECTS} PROPERTIES
    GENERATED TRUE EXTERNAL_OBJECT TRUE)

target_include_directories(orixin_kernel PRIVATE
    "${CMAKE_SOURCE_DIR}/include"
    "${CMAKE_SOURCE_DIR}/kernel/include")

target_compile_options(orixin_kernel PRIVATE
    -g
    -Wall -Wextra -Wformat=2 -Wundef -Wstrict-prototypes
    -ffreestanding -fno-pie -fno-stack-protector -mno-red-zone
    ${ORIXIN_KERNEL_TARGET_FLAGS_LIST})

target_link_options(orixin_kernel PRIVATE
    -nostdlib -nodefaultlibs -nostartfiles -no-pie
    -Wl,-e,kernel_entry
    "-T${CMAKE_SOURCE_DIR}/kernel/linker.ld"
    ${ORIXIN_KERNEL_TARGET_FLAGS_LIST}
    ${ORIXIN_KERNEL_LINKER_FLAGS_LIST})

set_target_properties(orixin_kernel PROPERTIES
    OUTPUT_NAME kernel
    SUFFIX ".elf"
    RUNTIME_OUTPUT_DIRECTORY "${ORIXIN_ARTIFACT_DIR}/kernel"
    LINK_DEPENDS "${CMAKE_SOURCE_DIR}/kernel/linker.ld")

add_custom_target(kernel DEPENDS orixin_kernel)

# ---------------------------------------------------------------------------
# Standalone EFI diagnostic application
# ---------------------------------------------------------------------------

set(ORIXIN_EFI_TEST_SOURCE "${CMAKE_SOURCE_DIR}/tests/efi/test_app.c")
set(ORIXIN_EFI_TEST_OUTPUT "${ORIXIN_ARTIFACT_DIR}/tests/efi/TEST.EFI")
add_custom_command(
    OUTPUT "${ORIXIN_EFI_TEST_OUTPUT}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory
        "${ORIXIN_ARTIFACT_DIR}/tests/efi"
    COMMAND "${ORIXIN_BOOT_CC_PATH}"
        -std=gnu11 -fshort-wchar -ffreestanding -fno-stack-protector
        -Wall -Wextra -Wformat=2 -Wundef -Wstrict-prototypes
        "-I${CMAKE_SOURCE_DIR}/include"
        "-I${CMAKE_SOURCE_DIR}/bootloader/include"
        -nostdlib -Wl,--subsystem,10 -Wl,--entry,efi_main
        "${ORIXIN_EFI_TEST_SOURCE}" -o "${ORIXIN_EFI_TEST_OUTPUT}"
    DEPENDS "${ORIXIN_EFI_TEST_SOURCE}"
    COMMENT "Building standalone UEFI test application"
    VERBATIM)
add_custom_target(efi-test DEPENDS "${ORIXIN_EFI_TEST_OUTPUT}")
add_custom_target(efi-test-deploy
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/orixin.py"
        install-efi-test
        --efi-test "${ORIXIN_EFI_TEST_OUTPUT}"
        --esp-image "${ORIXIN_ESP_IMAGE}"
    DEPENDS esp efi-test
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    USES_TERMINAL
    COMMENT "Installing TEST.EFI into the ESP image")
add_custom_target(efi-test-run
    COMMAND "${CMAKE_COMMAND}" -E env ${_orixin_runtime_env}
        "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/orixin.py" run
        --esp-image "${ORIXIN_ESP_IMAGE}"
    DEPENDS efi-test-deploy
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    USES_TERMINAL
    COMMENT "Launching QEMU with the standalone EFI test installed")

# The memory-map diagnostic is compiled into orixin_kernel and is invoked by
# kernel/init/kernel.c after boot information validation.
add_custom_target(test-memory-map
    DEPENDS orixin_kernel
    COMMENT "Building kernel with the UEFI memory-map diagnostic")
add_custom_target(test DEPENDS test-memory-map efi-test)

# ---------------------------------------------------------------------------
# Host-side validation, ESP image, QEMU, and GDB
# ---------------------------------------------------------------------------

set(_check_kernel_target_flags "${ORIXIN_KERNEL_TARGET_FLAGS}")
if(CMAKE_C_COMPILER_TARGET)
    string(APPEND _check_kernel_target_flags " --target=${CMAKE_C_COMPILER_TARGET}")
endif()
set(_check_c_env
    "BOOT_CC=${ORIXIN_BOOT_CC_PATH}"
    "KERNEL_CC=${CMAKE_C_COMPILER}"
    "KERNEL_TARGET_FLAGS=${_check_kernel_target_flags}")
add_custom_target(check-c
    COMMAND "${CMAKE_COMMAND}" -E env ${_check_c_env}
        "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check-c-syntax.py"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    USES_TERMINAL
    COMMENT "Checking kernel and UEFI C source syntax")

add_custom_command(
    OUTPUT "${ORIXIN_ESP_IMAGE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/orixin.py" esp
        --bootloader "${ORIXIN_BOOTLOADER_OUTPUT}"
        --kernel "${ORIXIN_KERNEL_OUTPUT}"
        --esp-image "${ORIXIN_ESP_IMAGE}"
        --installer "${ORIXIN_INSTALLER_OUTPUT}"
        --size-mib "${ORIXIN_ESP_SIZE_MIB}"
    DEPENDS bootloader orixin_kernel o-installer "${CMAKE_SOURCE_DIR}/scripts/orixin.py"
    COMMENT "Creating FAT32 EFI System Partition image"
    VERBATIM)
add_custom_target(esp DEPENDS "${ORIXIN_ESP_IMAGE}")

set(_orixin_runtime_env)
if(ORIXIN_QEMU)
    list(APPEND _orixin_runtime_env "QEMU=${ORIXIN_QEMU}")
endif()
if(ORIXIN_OVMF_CODE)
    list(APPEND _orixin_runtime_env "OVMF_CODE=${ORIXIN_OVMF_CODE}")
endif()

add_custom_target(run
    COMMAND "${CMAKE_COMMAND}" -E env ${_orixin_runtime_env}
        "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/orixin.py" run
        --esp-image "${ORIXIN_ESP_IMAGE}"
    DEPENDS esp
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    USES_TERMINAL
    COMMENT "Launching ORIXIN OS in QEMU")

add_custom_target(debug
    COMMAND "${CMAKE_COMMAND}" -E env ${_orixin_runtime_env}
        "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/orixin.py" debug
        --esp-image "${ORIXIN_ESP_IMAGE}"
    DEPENDS esp
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    USES_TERMINAL
    COMMENT "Launching ORIXIN OS in QEMU with GDB stub")

add_custom_target(debug-gdb
    COMMAND "${ORIXIN_GDB}" -x "${CMAKE_SOURCE_DIR}/scripts/kernel.gdb"
        "${ORIXIN_KERNEL_OUTPUT}"
    DEPENDS orixin_kernel
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    USES_TERMINAL
    COMMENT "Connecting GDB to the QEMU remote stub")

add_custom_target(help-orixin
    COMMAND "${CMAKE_COMMAND}" -E echo "ORIXIN OS CMake targets:"
    COMMAND "${CMAKE_COMMAND}" -E echo "  all             Build the UEFI bootloader and kernel (default)"
    COMMAND "${CMAKE_COMMAND}" -E echo "  bootloader      Build BOOTX64.EFI"
    COMMAND "${CMAKE_COMMAND}" -E echo "  kernel          Build kernel.elf"
    COMMAND "${CMAKE_COMMAND}" -E echo "  o-installer     Build OINSTALL.EFI (installer)"
    COMMAND "${CMAKE_COMMAND}" -E echo "  esp             Create the FAT32 ESP image"
    COMMAND "${CMAKE_COMMAND}" -E echo "  run             Build and launch QEMU"
    COMMAND "${CMAKE_COMMAND}" -E echo "  debug           Launch QEMU paused with a GDB stub"
    COMMAND "${CMAKE_COMMAND}" -E echo "  debug-gdb       Attach GDB using scripts/kernel.gdb"
    COMMAND "${CMAKE_COMMAND}" -E echo "  check-c         Run host-compiler syntax checks"
    COMMAND "${CMAKE_COMMAND}" -E echo "  test            Build kernel diagnostic and standalone EFI test"
    COMMAND "${CMAKE_COMMAND}" -E echo "  efi-test        Build tests/efi/test_app.c"
    COMMAND "${CMAKE_COMMAND}" -E echo "  efi-test-deploy Install TEST.EFI into the generated ESP image"
    COMMAND "${CMAKE_COMMAND}" -E echo "  efi-test-run    Launch QEMU with TEST.EFI installed"
    COMMAND "${CMAKE_COMMAND}" -E echo "  clean           Remove generated build artifacts"
    VERBATIM)

message(STATUS "ORIXIN OS build configuration")
message(STATUS "  Generator:       ${CMAKE_GENERATOR}")
message(STATUS "  Kernel compiler: ${CMAKE_C_COMPILER}")
message(STATUS "  UEFI compiler:   ${ORIXIN_BOOT_CC_PATH}")
message(STATUS "  NASM:            ${ORIXIN_NASM_PATH}")
message(STATUS "  Build outputs:   ${ORIXIN_ARTIFACT_DIR}")
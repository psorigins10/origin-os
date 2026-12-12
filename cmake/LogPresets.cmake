# ORIGIN OS
# x86-64 Operating System
#
# Copyright (c) 2026 ORIGIN OS Contributors
#
# Author:     Parav Sharma (PSOrigins)
# Contact:    psorigins10@gmail.com
#
# Licensed under the Apache License, Version 2.0.
# See the LICENSE file in the project root for details.
#
# SPDX-License-Identifier: Apache-2.0
#
# Kernel log presets.
#
# A log preset decides WHICH kernel debug logs are compiled in and WHERE
# they are shown. Nothing is hard-coded in the kernel sources any more:
#
#   cmake --preset memory                      # memory-map logs, both outputs
#   cmake --preset input-serial                # keyboard/mouse logs, terminal only
#   cmake --preset default -DORIGIN_LOG_CHANNELS="MM;MOUSE" -DORIGIN_LOG_LEVEL=trace
#
# Knobs (all CMake cache variables):
#
#   ORIGIN_LOG_PRESET    named group of channels + level (list below)
#   ORIGIN_LOG_SINKS     both | screen | serial
#                          screen - framebuffer console (the QEMU window)
#                          serial - COM1 (your Linux/Windows terminal)
#                          both   - the same lines on both
#   ORIGIN_LOG_CHANNELS  optional override: list of channels, ALL or NONE
#   ORIGIN_LOG_LEVEL     optional override: error|warn|info|debug|trace
#   ORIGIN_LOG_ANSI      AUTO | ON | OFF   colors in the serial/terminal output
#   ORIGIN_KEYBOARD_ECHO ON | OFF          echo typed characters (a feature,
#                                          not a log)

set(ORIGIN_LOG_ALL_CHANNELS
    BOOT MM CPU IRQ PIT PS2 KBD MOUSE VIDEO CONSOLE SERIAL)

# origin_define_log_preset(<name> "<description>" <level> <channels...>)
set(ORIGIN_LOG_PRESET_NAMES)
function(origin_define_log_preset name description level)
    set(_ORIGIN_LOG_PRESET_${name}_DESCRIPTION "${description}" PARENT_SCOPE)
    set(_ORIGIN_LOG_PRESET_${name}_LEVEL "${level}" PARENT_SCOPE)
    set(_ORIGIN_LOG_PRESET_${name}_CHANNELS "${ARGN}" PARENT_SCOPE)
    set(_names ${ORIGIN_LOG_PRESET_NAMES} "${name}")
    set(ORIGIN_LOG_PRESET_NAMES "${_names}" PARENT_SCOPE)
endfunction()

#                        name        description                                  level  channels
origin_define_log_preset(quiet      "No debug logs (banner and errors only)"      error)
origin_define_log_preset(default    "Everyday: init summary, key/mouse events"    info   BOOT MM CPU IRQ PS2 KBD MOUSE)
origin_define_log_preset(boot       "Whole boot sequence, every subsystem"        info   BOOT MM CPU IRQ PIT PS2 KBD MOUSE VIDEO CONSOLE SERIAL)
origin_define_log_preset(memory     "UEFI memory map, one line per descriptor"    debug  BOOT MM)
origin_define_log_preset(cpu        "GDT / TSS / IDT setup"                       debug  BOOT CPU)
origin_define_log_preset(interrupts "PIC remap, IRQ registration, PIT uptime"     debug  BOOT CPU IRQ PIT)
origin_define_log_preset(input      "Keyboard + mouse events (keys, buttons, wheel)" debug BOOT PS2 KBD MOUSE)
origin_define_log_preset(keyboard   "Keyboard only, down to raw scancodes"        trace  BOOT PS2 KBD)
origin_define_log_preset(mouse      "Mouse only, down to raw packets and motion"  trace  BOOT PS2 MOUSE)
origin_define_log_preset(video      "Framebuffer and text console"                debug  BOOT VIDEO CONSOLE)
origin_define_log_preset(drivers    "All drivers: IRQ, PIT, PS/2, keyboard, mouse, serial" debug BOOT IRQ PIT PS2 KBD MOUSE SERIAL)
origin_define_log_preset(full       "Every channel at DEBUG"                      debug  ${ORIGIN_LOG_ALL_CHANNELS})
origin_define_log_preset(trace      "Every channel at TRACE (very noisy)"         trace  ${ORIGIN_LOG_ALL_CHANNELS})

string(REPLACE ";" "|" _ORIGIN_LOG_PRESET_HELP "${ORIGIN_LOG_PRESET_NAMES}")

set(ORIGIN_LOG_PRESET "default" CACHE STRING
    "Kernel log preset: ${_ORIGIN_LOG_PRESET_HELP}")
set_property(CACHE ORIGIN_LOG_PRESET PROPERTY STRINGS ${ORIGIN_LOG_PRESET_NAMES})

set(ORIGIN_LOG_SINKS "both" CACHE STRING
    "Where kernel logs are shown: both|screen|serial")
set_property(CACHE ORIGIN_LOG_SINKS PROPERTY STRINGS both screen serial)

set(ORIGIN_LOG_CHANNELS "" CACHE STRING
    "Override the preset's channels: list of ${ORIGIN_LOG_ALL_CHANNELS}, ALL, or NONE")
set(ORIGIN_LOG_LEVEL "" CACHE STRING
    "Override the preset's level: error|warn|info|debug|trace")
set(ORIGIN_LOG_ANSI "AUTO" CACHE STRING
    "ANSI colors in serial output: AUTO|ON|OFF (AUTO = on except native Windows)")
set_property(CACHE ORIGIN_LOG_ANSI PROPERTY STRINGS AUTO ON OFF)
option(ORIGIN_KEYBOARD_ECHO "Echo typed characters to the log sinks" ON)
option(ORIGIN_QEMU_HEADLESS "Run QEMU without a window (serial/terminal only)" OFF)

# --- resolve the preset ------------------------------------------------------

if(NOT ORIGIN_LOG_PRESET IN_LIST ORIGIN_LOG_PRESET_NAMES)
    message(FATAL_ERROR
        "Unknown ORIGIN_LOG_PRESET '${ORIGIN_LOG_PRESET}'. "
        "Choose one of: ${_ORIGIN_LOG_PRESET_HELP}")
endif()

string(TOLOWER "${ORIGIN_LOG_SINKS}" _sinks)
if(NOT _sinks MATCHES "^(both|screen|serial)$")
    message(FATAL_ERROR
        "ORIGIN_LOG_SINKS must be both, screen or serial (got '${ORIGIN_LOG_SINKS}')")
endif()

set(_channels "${_ORIGIN_LOG_PRESET_${ORIGIN_LOG_PRESET}_CHANNELS}")
set(_level "${_ORIGIN_LOG_PRESET_${ORIGIN_LOG_PRESET}_LEVEL}")
set(_preset_label "${ORIGIN_LOG_PRESET}")

if(NOT "${ORIGIN_LOG_CHANNELS}" STREQUAL "")
    string(REGEX REPLACE "[ ,]+" ";" _override "${ORIGIN_LOG_CHANNELS}")
    string(TOUPPER "${_override}" _override)
    if(_override STREQUAL "ALL")
        set(_channels ${ORIGIN_LOG_ALL_CHANNELS})
    elseif(_override STREQUAL "NONE")
        set(_channels)
    else()
        foreach(_ch IN LISTS _override)
            if(NOT _ch IN_LIST ORIGIN_LOG_ALL_CHANNELS)
                message(FATAL_ERROR
                    "Unknown log channel '${_ch}'. "
                    "Valid channels: ${ORIGIN_LOG_ALL_CHANNELS}")
            endif()
        endforeach()
        set(_channels ${_override})
    endif()
    set(_preset_label "${ORIGIN_LOG_PRESET}+channels")
endif()

if(NOT "${ORIGIN_LOG_LEVEL}" STREQUAL "")
    string(TOLOWER "${ORIGIN_LOG_LEVEL}" _level)
    set(_preset_label "${_preset_label}+level")
endif()

set(_level_error 1)
set(_level_warn 2)
set(_level_info 3)
set(_level_debug 4)
set(_level_trace 5)
if(NOT DEFINED _level_${_level})
    message(FATAL_ERROR
        "Unknown log level '${_level}'. Use error, warn, info, debug or trace.")
endif()

if(ORIGIN_LOG_ANSI STREQUAL "AUTO")
    if(CMAKE_HOST_WIN32)
        set(_ansi 0)
    else()
        set(_ansi 1)
    endif()
elseif(ORIGIN_LOG_ANSI)
    set(_ansi 1)
else()
    set(_ansi 0)
endif()

# --- values consumed by log_config.h.in and the run targets ------------------

set(ORIGIN_LOG_LEVEL_VALUE "${_level_${_level}}")
set(ORIGIN_LOG_LEVEL_TEXT "${_level}")
set(ORIGIN_LOG_PRESET_TEXT "${_preset_label}")
set(ORIGIN_LOG_SINKS_TEXT "${_sinks}")
set(ORIGIN_LOG_ANSI_VALUE "${_ansi}")

set(ORIGIN_LOG_SCREEN_VALUE 0)
set(ORIGIN_LOG_SERIAL_VALUE 0)
if(_sinks STREQUAL "both" OR _sinks STREQUAL "screen")
    set(ORIGIN_LOG_SCREEN_VALUE 1)
endif()
if(_sinks STREQUAL "both" OR _sinks STREQUAL "serial")
    set(ORIGIN_LOG_SERIAL_VALUE 1)
endif()

if(ORIGIN_KEYBOARD_ECHO)
    set(ORIGIN_KEYBOARD_ECHO_VALUE 1)
else()
    set(ORIGIN_KEYBOARD_ECHO_VALUE 0)
endif()

set(ORIGIN_LOG_CHANNEL_DEFINES "")
foreach(_ch IN LISTS ORIGIN_LOG_ALL_CHANNELS)
    if(_ch IN_LIST _channels)
        string(APPEND ORIGIN_LOG_CHANNEL_DEFINES "#define ORIGIN_LOG_CH_${_ch} 1\n")
    else()
        string(APPEND ORIGIN_LOG_CHANNEL_DEFINES "#define ORIGIN_LOG_CH_${_ch} 0\n")
    endif()
endforeach()

if(_channels)
    string(REPLACE ";" " " ORIGIN_LOG_CHANNELS_TEXT "${_channels}")
else()
    set(ORIGIN_LOG_CHANNELS_TEXT "none")
endif()

# QEMU serial wiring. A screen-only build keeps COM1 in a file instead of
# the terminal so fatal-error output is never lost.
if(_sinks STREQUAL "screen")
    set(ORIGIN_QEMU_SERIAL_MODE "file")
else()
    set(ORIGIN_QEMU_SERIAL_MODE "stdio")
endif()
set(ORIGIN_QEMU_SERIAL_FILE "${CMAKE_BINARY_DIR}/serial.log")

set(ORIGIN_QEMU_EXTRA_ARGS)
if(ORIGIN_QEMU_HEADLESS)
    list(APPEND ORIGIN_QEMU_EXTRA_ARGS --headless)
endif()

set(ORIGIN_LOG_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated")
configure_file(
    "${CMAKE_SOURCE_DIR}/cmake/log_config.h.in"
    "${ORIGIN_LOG_GENERATED_DIR}/origin/log/log_config.h"
    @ONLY)

message(STATUS "ORIGIN OS kernel log configuration")
message(STATUS "  Preset:   ${ORIGIN_LOG_PRESET_TEXT}  (${_ORIGIN_LOG_PRESET_${ORIGIN_LOG_PRESET}_DESCRIPTION})")
message(STATUS "  Level:    ${ORIGIN_LOG_LEVEL_TEXT}")
message(STATUS "  Channels: ${ORIGIN_LOG_CHANNELS_TEXT}")
message(STATUS "  Sinks:    ${ORIGIN_LOG_SINKS_TEXT}  (screen=${ORIGIN_LOG_SCREEN_VALUE} serial=${ORIGIN_LOG_SERIAL_VALUE} ansi=${ORIGIN_LOG_ANSI_VALUE})")

.DEFAULT_GOAL := all

.PHONY: all bootloader kernel esp clean run debug debug-gdb check-c test test-memory-map help

# ---------------------------------------------------------------------------
# Host-aware toolchain configuration
#
# Linux and WSL use the host GCC for the ELF kernel.
# Native Windows uses Clang/LLD with an ELF target.
# The UEFI application uses the MinGW-w64 UEFI-capable GCC toolchain.
# Every variable can be overridden on the command line or in the environment.
# ---------------------------------------------------------------------------

NASM ?= nasm

ifeq ($(OS),Windows_NT)
    PYTHON ?= python
    BOOT_CC ?= x86_64-w64-mingw32-gcc
    KERNEL_CC ?= clang
    KERNEL_TARGET_FLAGS ?= --target=x86_64-unknown-elf -fuse-ld=lld
else
    PYTHON ?= python3
    BOOT_CC ?= x86_64-w64-mingw32-gcc
    KERNEL_CC ?= gcc
    KERNEL_TARGET_FLAGS ?=
endif

export BOOT_CC KERNEL_CC KERNEL_TARGET_FLAGS PYTHON

# ---------------------------------------------------------------------------
# Include directories
# ---------------------------------------------------------------------------

SHARED_INC := -Iinclude
BOOT_INC   := -Ibootloader/include
KERNEL_INC := -Ikernel/include

# ---------------------------------------------------------------------------
# Compiler and linker flags
# ---------------------------------------------------------------------------

COMMON_WARNINGS := -Wall -Wextra -Wformat=2 -Wundef -Wstrict-prototypes

BOOT_CFLAGS  := -ffreestanding $(COMMON_WARNINGS) $(SHARED_INC) $(BOOT_INC) -MMD -MP
BOOT_LDFLAGS := -nostdlib -Wl,--subsystem,10 -Wl,--entry,efi_main

KERNEL_CFLAGS := $(KERNEL_TARGET_FLAGS) -g $(COMMON_WARNINGS) -ffreestanding -fno-pie -fno-stack-protector \
                 -mno-red-zone $(SHARED_INC) $(KERNEL_INC) -MMD -MP

KERNEL_LDFLAGS := $(KERNEL_TARGET_FLAGS) -nostdlib -nodefaultlibs -nostartfiles -no-pie \
                  -Wl,-e,kernel_entry

NASMFLAGS := -f elf64

# ---------------------------------------------------------------------------
# Build directories and output files
# ---------------------------------------------------------------------------

BOOT_OBJ_DIR   := bootloader/build/obj
BOOT_EFI_DIR   := bootloader/build/efi
KERNEL_OBJ_DIR := kernel/build/obj
KERNEL_BIN_DIR := kernel/build/bin

BOOTLOADER := $(BOOT_EFI_DIR)/BOOTX64.EFI
KERNEL     := $(KERNEL_BIN_DIR)/kernel.elf

KERNEL_LINKER_SCRIPT := kernel/linker.ld

KERNEL_TEST_OBJ := $(KERNEL_OBJ_DIR)/tests/memory/memory_map_dump.o
KERNEL_TEST_OBJS := $(KERNEL_TEST_OBJ)

# ---------------------------------------------------------------------------
# Source files
# ---------------------------------------------------------------------------

BOOT_SRCS := \
    bootloader/src/main.c \
    bootloader/src/boot/boot_menu.c \
    bootloader/src/boot/boot_action.c \
    bootloader/src/boot/boot_discovery.c \
    bootloader/src/input/keyboard.c \
    bootloader/src/graphics/graphics.c \
    bootloader/src/console/console.c \
    bootloader/src/memory/memory_map.c \
    bootloader/src/memory/memory_map_dump.c \
    bootloader/src/boot/boot_flow.c \
    bootloader/src/boot/boot_manager.c \
    bootloader/src/boot/kernel_loader.c \
    bootloader/src/boot/boot_info.c \
    bootloader/src/boot/exit_boot_services.c \
    bootloader/src/elf/elf_loader.c

KERNEL_C_SRCS := \
    kernel/init/kernel.c \
    kernel/video/framebuffer.c \
    kernel/console/console.c \
    kernel/printk/printk.c \
    kernel/panic/panic.c \
    kernel/panic/format.c \
    mm/memory_map.c \
    mm/phys.c \
    mm/page.c \
    drivers/serial/serial.c \
    arch/x86_64/gdt/gdt.c \
    arch/x86_64/idt/idt.c \
    arch/x86_64/idt/exception.c

KERNEL_ASM_SRCS := \
    arch/x86_64/boot/kernel_entry.asm \
    arch/x86_64/drivers/port_io.asm \
    arch/x86_64/panic/register_capture.asm \
    arch/x86_64/gdt/gdt_load.asm \
    arch/x86_64/idt/idt_load.asm \
    arch/x86_64/gdt/gdt_read.asm \
    arch/x86_64/idt/exception_handlers.asm

# ---------------------------------------------------------------------------
# Object-file lists
# ---------------------------------------------------------------------------

BOOT_OBJS := \
    $(patsubst bootloader/src/%.c,$(BOOT_OBJ_DIR)/%.o,$(BOOT_SRCS))

KERNEL_C_OBJS := \
    $(patsubst kernel/%.c,$(KERNEL_OBJ_DIR)/%.o,$(filter kernel/%.c,$(KERNEL_C_SRCS))) \
    $(patsubst mm/%.c,$(KERNEL_OBJ_DIR)/mm/%.o,$(filter mm/%.c,$(KERNEL_C_SRCS))) \
    $(patsubst drivers/%.c,$(KERNEL_OBJ_DIR)/drivers/%.o,$(filter drivers/%.c,$(KERNEL_C_SRCS))) \
    $(patsubst arch/%.c,$(KERNEL_OBJ_DIR)/arch/%.o,$(filter arch/%.c,$(KERNEL_C_SRCS)))

KERNEL_ASM_OBJS := \
    $(patsubst arch/%.asm,$(KERNEL_OBJ_DIR)/arch/%.o,$(KERNEL_ASM_SRCS))

# ---------------------------------------------------------------------------
# Default target
# ---------------------------------------------------------------------------

all: bootloader kernel

# ---------------------------------------------------------------------------
# Bootloader
# ---------------------------------------------------------------------------

bootloader: $(BOOTLOADER)
	@echo "Bootloader built: $(BOOTLOADER)"

$(BOOTLOADER): $(BOOT_OBJS)
	@$(PYTHON) scripts/origin.py mkdir --path "$(dir $@)"
	$(BOOT_CC) $(BOOT_LDFLAGS) $^ -o $@

$(BOOT_OBJ_DIR)/%.o: bootloader/src/%.c
	@$(PYTHON) scripts/origin.py mkdir --path "$(dir $@)"
	$(BOOT_CC) $(BOOT_CFLAGS) -c $< -o $@

# ---------------------------------------------------------------------------
# Kernel
# ---------------------------------------------------------------------------

kernel: $(KERNEL)
	@echo "Kernel built: $(KERNEL)"

$(KERNEL): $(KERNEL_ASM_OBJS) $(KERNEL_C_OBJS) $(KERNEL_TEST_OBJS) $(KERNEL_LINKER_SCRIPT)
	@$(PYTHON) scripts/origin.py mkdir --path "$(dir $@)"
	$(KERNEL_CC) $(KERNEL_LDFLAGS) -T $(KERNEL_LINKER_SCRIPT) \
	    $(KERNEL_ASM_OBJS) $(KERNEL_C_OBJS) $(KERNEL_TEST_OBJS) -o $@

# Build the memory-map test object through tests/memory/Makefile.
$(KERNEL_TEST_OBJ):
	$(MAKE) -C tests/memory memory-map

# Kernel C sources
$(KERNEL_OBJ_DIR)/%.o: kernel/%.c
	@$(PYTHON) scripts/origin.py mkdir --path "$(dir $@)"
	$(KERNEL_CC) $(KERNEL_CFLAGS) -c $< -o $@

# Root-level memory management C sources
$(KERNEL_OBJ_DIR)/mm/%.o: mm/%.c
	@$(PYTHON) scripts/origin.py mkdir --path "$(dir $@)"
	$(KERNEL_CC) $(KERNEL_CFLAGS) -c $< -o $@

# Driver C sources
$(KERNEL_OBJ_DIR)/drivers/%.o: drivers/%.c
	@$(PYTHON) scripts/origin.py mkdir --path "$(dir $@)"
	$(KERNEL_CC) $(KERNEL_CFLAGS) -c $< -o $@

# Architecture assembly sources
$(KERNEL_OBJ_DIR)/arch/%.o: arch/%.asm
	@$(PYTHON) scripts/origin.py mkdir --path "$(dir $@)"
	$(NASM) $(NASMFLAGS) $< -o $@

# Architecture C sources
$(KERNEL_OBJ_DIR)/arch/%.o: arch/%.c
	@$(PYTHON) scripts/origin.py mkdir --path "$(dir $@)"
	$(KERNEL_CC) $(KERNEL_CFLAGS) -c $< -o $@

# ---------------------------------------------------------------------------
# Header dependencies
# ---------------------------------------------------------------------------

-include $(BOOT_OBJS:.o=.d)
-include $(KERNEL_C_OBJS:.o=.d)
-include $(KERNEL_TEST_OBJS:.o=.d)

# ---------------------------------------------------------------------------
# ESP image, run, and debug
# ---------------------------------------------------------------------------

esp: all
	$(PYTHON) scripts/origin.py esp

run: esp
	$(PYTHON) scripts/origin.py run

debug: esp
	$(PYTHON) scripts/origin.py debug

debug-gdb:
	gdb -x scripts/kernel.gdb $(KERNEL)

# ---------------------------------------------------------------------------
# Clean and source-level validation
# ---------------------------------------------------------------------------

clean:
	$(PYTHON) scripts/origin.py clean

check-c:
	$(PYTHON) scripts/check-c-syntax.py

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------

test:
	$(MAKE) -C tests/memory all

test-memory-map: $(KERNEL_TEST_OBJ)
	@echo "Memory-map test object built: $(KERNEL_TEST_OBJ)"

# ---------------------------------------------------------------------------
# Help
# ---------------------------------------------------------------------------

help:
	@echo "ORIGIN OS build targets:"
	@echo "  all         Build the UEFI bootloader and kernel (default)"
	@echo "  bootloader  Build BOOTX64.EFI"
	@echo "  kernel      Build the ELF64 kernel"
	@echo "  esp         Build and create a FAT32 ESP image (requires mtools)"
	@echo "  run         Build, create the ESP image, and launch QEMU"
	@echo "  debug       Build, create the ESP image, and launch QEMU with GDB"
	@echo "  debug-gdb   Attach GDB using scripts/kernel.gdb"
	@echo "  clean       Remove generated build artifacts"
	@echo "  check-c     Run host-compiler C syntax checks"
	@echo ""
	@echo "Windows: use the MSYS2 UCRT64 terminal with GNU Make, MinGW-w64, Clang/LLD, NASM, mtools, and Python."
	@echo "Linux/WSL: install GCC, MinGW-w64, NASM, mtools, Python, QEMU, and OVMF."
	@echo "  help        Display this help"

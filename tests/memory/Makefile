.DEFAULT_GOAL := all

.PHONY: all memory-map clean

PROJECT_ROOT := ../..
BUILD_DIR := $(PROJECT_ROOT)/kernel/build/obj/tests/memory

CC ?= gcc

CFLAGS := -Wall -Wextra -Wformat=2 -Wundef -Wstrict-prototypes \
          -ffreestanding -fno-pie -fno-stack-protector -mno-red-zone \
          -I../../include -I../../kernel/include -MMD -MP

SOURCE := memory_map_dump.c
OBJECT := $(BUILD_DIR)/memory_map_dump.o
DEPENDENCY := $(OBJECT:.o=.d)

all: memory-map

memory-map: $(OBJECT)
	@echo "[TEST] Memory map diagnostic compiled."

$(OBJECT): $(SOURCE)
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD_DIR)

-include $(DEPENDENCY)

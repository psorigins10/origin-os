
# ============================================================================
# ORIGIN OS - EFI Test Application Build System
# ============================================================================

CC := x86_64-w64-mingw32-gcc

CFLAGS := -ffreestanding -I../../include -I../../bootloader/include
LDFLAGS := -nostdlib -Wl,--subsystem,10 -Wl,--entry,efi_main

SOURCE := test_app.c
TARGET := build/TEST.EFI

# Project paths
ESP_IMAGE := ../../bootloader/build/esp/esp.img
MOUNT_POINT := /tmp/origin-efi-test

.PHONY: all build deploy run clean

all: build

# ============================================================================
# Build TEST.EFI
# ============================================================================

build: $(TARGET)

$(TARGET): $(SOURCE)
	@mkdir -p build
	@echo ""
	@echo "==> Building ORIGIN EFI test application..."
	$(CC) $(CFLAGS) $(LDFLAGS) $(SOURCE) -o $(TARGET)
	@echo "==> TEST.EFI built successfully!"

# ============================================================================
# Deploy to ESP
# ============================================================================

deploy: $(TARGET)
	@echo ""
	@echo "==> Building ORIGIN bootloader and kernel..."
	$(MAKE) -C ../.. all

	@echo ""
	@echo "==> Preparing ESP..."
	@mkdir -p ../../bootloader/build/esp
	cd ../.. && ./scripts/build-esp.sh

	@echo ""
	@echo "==> Installing TEST.EFI into ESP..."
	@set -e; \
	mkdir -p "$(MOUNT_POINT)"; \
	sudo mount -o loop "$(ESP_IMAGE)" "$(MOUNT_POINT)"; \
	trap 'sudo umount "$(MOUNT_POINT)"' EXIT; \
	sudo cp "$(TARGET)" "$(MOUNT_POINT)/EFI/BOOT/TEST.EFI"; \
	echo "==> TEST.EFI installed successfully!"

# ============================================================================
# Run QEMU
# ============================================================================

run: deploy
	@echo ""
	@echo "==> Launching ORIGIN OS in QEMU..."
	cd ../.. && ./scripts/run-qemu.sh

# ============================================================================
# Clean
# ============================================================================

clean:
	rm -rf build
	@echo "==> EFI test build cleaned."

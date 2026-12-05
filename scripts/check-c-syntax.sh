#!/bin/sh
#
# Run host-compiler syntax checks over the C translation units.
#
# This is a fast source-level check, not a replacement for the actual
# MinGW/ NASM link or a boot test.  -fshort-wchar models UEFI's 16-bit
# CHAR16 string literals when checking bootloader sources with host GCC.

set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
CC=${CC:-gcc}
WARNINGS="-Wall -Wextra -Wformat=2 -Wundef -Wstrict-prototypes -Werror"

cd "$ROOT_DIR"

echo "[check-c] Checking kernel C sources..."
find kernel drivers arch/x86_64 -type f -name '*.c' -print |
while IFS= read -r source; do
    "$CC" -std=gnu11 -ffreestanding -fno-pie -fno-stack-protector \
        -mno-red-zone $WARNINGS -Iinclude -Ikernel/include \
        -fsyntax-only "$source"
done

echo "[check-c] Checking UEFI bootloader C sources..."
find bootloader/src -type f -name '*.c' -print |
while IFS= read -r source; do
    "$CC" -std=gnu11 -fshort-wchar -ffreestanding $WARNINGS \
        -Iinclude -Ibootloader/include -fsyntax-only "$source"
done

echo "[check-c] All C syntax checks passed."

#!/usr/bin/env sh
#
# Builds and runs the host-side boot menu and boot information tests.
# Needs a host gcc and, for PNG output, python3 with Pillow.
#
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd)
OUT=${OUT:-$HERE/out}
mkdir -p "$OUT"

CFLAGS="-std=gnu11 -fshort-wchar -Wall -Wextra -Wno-unused-parameter \
  -I$ROOT/include -I$ROOT/bootloader/include"

# Boot information: checks every field BootInfoCreate() fills.
gcc $CFLAGS "$HERE/boot_info_test.c" "$ROOT/bootloader/src/boot/boot_info.c" -o "$OUT/boot_info_test"
"$OUT/boot_info_test"

# Boot menu: ORIGIN_UI_HOST_TEST swaps the TSC clock for the fake one.
gcc -O2 $CFLAGS -DORIGIN_UI_HOST_TEST "$HERE/menu_host.c" \
  "$ROOT/bootloader/src/boot/boot_menu.c" "$ROOT/bootloader/src/graphics/graphics.c" \
  -o "$OUT/menu_host"

# usage: menu_host <scenario> [width height pixel_format extra_entries]
export OUT
"$OUT/menu_host" intro  1920 1080 1 3
"$OUT/menu_host" nav    1920 1080 1 3
"$OUT/menu_host" debug  1920 1080 1 3
"$OUT/menu_host" nav    1280  720 0 2

if python3 -c "import PIL" 2>/dev/null; then
    python3 - "$OUT" <<'PY'
import glob, sys
from PIL import Image
for f in glob.glob(sys.argv[1] + "/*.ppm"):
    Image.open(f).save(f[:-4] + ".png")
PY
fi
echo "screenshots: $OUT"

#!/usr/bin/env python3
"""
Generate include/boot/ui/ui_font_data.h for the ORIGIN boot menu.

The boot menu draws text from signed distance fields (SDF).  One small
8-bit field per glyph can be drawn sharply at any pixel size, so the
bootloader needs no font library and no per-resolution font tables.

Requirements (host only, not needed to build the bootloader):

    pip install pillow numpy scipy fonttools uharfbuzz

Usage:

    python3 tools/gen_ui_font.py \
        --text-font    /path/to/Inter-Medium.otf \
        --display-font /path/to/InterDisplay-SemiBold.otf

Inter is licensed under the SIL Open Font License 1.1, see
licenses/Inter-OFL.txt.  The generated header contains derived glyph
data and is covered by the same license.
"""

import argparse
import math
import os
import sys

import numpy as np
import uharfbuzz as hb
from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont
from scipy.ndimage import distance_transform_edt

SS = 8                      # supersampling used to build the field
UPM = 2048                  # advances and kerning are stored in 1/2048 em

TEXT_CODES = (
    list(range(0x20, 0x7F))
    + [0x00B7, 0x2022, 0x2026, 0x2191, 0x2193, 0x21B5]
)
DISPLAY_CODES = (
    list(range(ord("A"), ord("Z") + 1))
    + list(range(ord("0"), ord("9") + 1))
    + [ord(" "), ord("."), ord("-"), ord("?")]
)

FACES = {
    "Text":    dict(em=36, spread=4, codes=TEXT_CODES),
    "Display": dict(em=48, spread=5, codes=DISPLAY_CODES),
}


def build_face(path, em, spread, codes):
    tt = TTFont(path)
    upm = tt["head"].unitsPerEm
    cmap = tt.getBestCmap()
    hmtx = tt["hmtx"]
    cap = round(tt["OS/2"].sCapHeight * UPM / upm)

    pil = ImageFont.truetype(path, em * SS, layout_engine=ImageFont.Layout.BASIC)

    blob = hb.Blob.from_file_path(path)
    hbfont = hb.Font(hb.Face(blob))
    feats = {"kern": True, "calt": False, "liga": False, "clig": False}

    glyphs = []
    pixels = bytearray()

    for code in sorted(codes):
        ch = chr(code)
        adv = round(hmtx[cmap[code]][0] * UPM / upm)

        l, t, r, b = pil.getbbox(ch, anchor="ls")
        empty = (r <= l) or (b <= t) or ch == " "

        if empty:
            glyphs.append(dict(code=code, off=len(pixels), adv=adv,
                               w=0, h=0, bx=0, by=0))
            continue

        x0 = math.floor(l / SS) - spread
        y0 = math.floor(t / SS) - spread
        x1 = math.ceil(r / SS) + spread
        y1 = math.ceil(b / SS) + spread
        ow, oh = x1 - x0, y1 - y0

        img = Image.new("L", (ow * SS, oh * SS), 0)
        ImageDraw.Draw(img).text((-x0 * SS, -y0 * SS), ch, font=pil,
                                 fill=255, anchor="ls")

        inside = np.asarray(img) > 127
        d_in = distance_transform_edt(inside)
        d_out = distance_transform_edt(~inside)
        sd = np.where(inside, d_in - 0.5, -(d_out - 0.5)) / SS   # em pixels

        h2 = SS // 2
        c = sd.reshape(oh, SS, ow, SS)[:, h2 - 1:h2 + 1, :, h2 - 1:h2 + 1]
        tex = c.mean(axis=(1, 3))

        enc = np.clip(np.rint(128 + tex / spread * 127), 0, 255).astype(np.uint8)

        assert ow < 256 and oh < 256
        assert -128 <= x0 < 128 and -128 <= -y0 < 128

        glyphs.append(dict(code=code, off=len(pixels), adv=adv,
                           w=ow, h=oh, bx=x0, by=-y0))
        pixels += enc.tobytes()

    # Kerning from the font's own GPOS table, measured with HarfBuzz.
    def shape(s):
        buf = hb.Buffer()
        buf.add_str(s)
        buf.guess_segment_properties()
        hb.shape(hbfont, buf, feats)
        return buf.glyph_infos, buf.glyph_positions

    alone = {}
    for g in glyphs:
        infos, pos = shape(chr(g["code"]))
        alone[g["code"]] = (infos[0].codepoint, pos[0].x_advance)

    kern = []
    for ia, ga in enumerate(glyphs):
        for ib, gb in enumerate(glyphs):
            infos, pos = shape(chr(ga["code"]) + chr(gb["code"]))
            if len(infos) != 2:
                continue
            if infos[0].codepoint != alone[ga["code"]][0]:
                continue
            if infos[1].codepoint != alone[gb["code"]][0]:
                continue
            k = round((pos[0].x_advance - alone[ga["code"]][1]) * UPM / upm)
            if abs(k) >= 8:
                kern.append(((ia << 8) | ib, k))

    return dict(em=em, spread=spread, cap=cap, glyphs=glyphs,
                pixels=bytes(pixels), kern=kern)


def fmt_bytes(data, per_line=32):
    lines = []
    for i in range(0, len(data), per_line):
        lines.append("    " + ",".join(str(b) for b in data[i:i + per_line]))
    return ",\n".join(lines)


def emit_face(name, f):
    out = []
    out.append(f"static const UINT8 Ui{name}Pixels[] = {{\n{fmt_bytes(f['pixels'])}\n}};\n")

    rows = []
    for g in f["glyphs"]:
        rows.append(
            f"    {{ 0x{g['code']:04X}, {g['adv']}, {g['off']}, "
            f"{g['w']}, {g['h']}, {g['bx']}, {g['by']} }}"
        )
    out.append(f"static const UI_FONT_GLYPH Ui{name}Glyphs[] = {{\n"
               + ",\n".join(rows) + "\n};\n")

    rows = [f"    {{ 0x{k:04X}, {v} }}" for k, v in f["kern"]]
    out.append(f"static const UI_FONT_KERN Ui{name}Kern[] = {{\n"
               + ",\n".join(rows) + "\n};\n")

    out.append(
        f"static const UI_FONT_FACE UiFace{name} = {{\n"
        f"    {f['em']}, {f['spread']}, {f['cap']},\n"
        f"    {len(f['glyphs'])}, Ui{name}Glyphs, Ui{name}Pixels,\n"
        f"    {len(f['kern'])}, Ui{name}Kern\n"
        f"}};\n"
    )
    return "\n".join(out)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    ap = argparse.ArgumentParser()
    ap.add_argument("--text-font", required=True)
    ap.add_argument("--display-font", required=True)
    ap.add_argument("--out", default=os.path.join(
        here, "..", "include", "boot", "ui", "ui_font_data.h"))
    a = ap.parse_args()

    faces = {
        "Text": build_face(a.text_font, **FACES["Text"]),
        "Display": build_face(a.display_font, **FACES["Display"]),
    }

    with open(a.out, "w") as fh:
        fh.write(
            "/*\n"
            " * GENERATED by tools/gen_ui_font.py - do not edit by hand.\n"
            " *\n"
            " * Signed distance field glyphs derived from Inter\n"
            " * (Copyright The Inter Project Authors), SIL Open Font License 1.1.\n"
            " * See licenses/Inter-OFL.txt.\n"
            " *\n"
            f" * Text:    {os.path.basename(a.text_font)}\n"
            f" * Display: {os.path.basename(a.display_font)}\n"
            " */\n\n"
            "#ifndef BOOT_UI_FONT_DATA_H\n#define BOOT_UI_FONT_DATA_H\n\n"
            "#include <boot/ui/ui_font.h>\n\n"
        )
        for name, f in faces.items():
            fh.write(emit_face(name, f))
            fh.write("\n")
        fh.write("#endif\n")

    for name, f in faces.items():
        print(f"{name}: {len(f['glyphs'])} glyphs, {len(f['pixels'])} bytes, "
              f"{len(f['kern'])} kern pairs")
    print("wrote", os.path.abspath(a.out))


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""DejaVu Sans Mono'dan 1-bit bitmap font tablosu uretir -> src/font_data.h
   Hucre 7x14 piksel. Turkce harfler (Ç Ğ İ Ö Ş Ü ç ğ ı ö ş ü), oklar ve birkac sembol dahil."""
import sys
from PIL import Image, ImageDraw, ImageFont
paths = ["/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf", "/usr/share/fonts/TTF/DejaVuSansMono.ttf"]
font = None
for p in paths:
    try: font = ImageFont.truetype(p, 12); break
    except Exception: pass
if font is None: sys.exit("DejaVuSansMono.ttf bulunamadi")
W, H = 7, 14
extra = [0xC7,0x11E,0x130,0xD6,0x15E,0xDC,0xE7,0x11F,0x131,0xF6,0x15F,0xFC,0xB0,0xB7,0x2013,0x2019,0x2190,0x2191,0x2192,0x2193,0x2713,0xE2]
cps = list(range(32,127)) + sorted(set(e for e in extra if e != 0xE2))
rows = []
for cp in cps:
    im = Image.new("L", (W*4, H*4), 0)
    d = ImageDraw.Draw(im)
    d.text((W*2 - W//2, H*2 - 8), chr(cp), font=font, fill=255, anchor="ls" if False else None)
    # glifi hucreye oturt: sabit taban cizgisi
    im = Image.new("L", (W, H), 0); d = ImageDraw.Draw(im)
    d.text((0, -1), chr(cp), font=font, fill=255)
    px = im.load()
    glyph = []
    for y in range(H):
        b = 0
        for x in range(W):
            if px[x, y] > 110: b |= 1 << (W-1-x)
        glyph.append(b)
    rows.append((cp, glyph))
with open("src/font_data.h", "w") as f:
    f.write("/* otomatik uretildi: tools/gen_font.py (DejaVu Sans Mono, 7x14) */\n#define FONT_W 7\n#define FONT_H 14\n")
    f.write("#define FONT_N %d\nstatic const unsigned short FONT_CP[FONT_N] = {" % len(rows))
    f.write(",".join("0x%X" % cp for cp, _ in rows)); f.write("};\n")
    f.write("static const unsigned char FONT_BITS[FONT_N][FONT_H] = {\n")
    for cp, g in rows: f.write("  {" + ",".join("0x%02X" % b for b in g) + "}, /* U+%04X */\n" % cp)
    f.write("};\n")
print("glif sayisi:", len(rows))
# onizleme
prev = Image.new("L", (W*64, H*6), 0)
sample = "Deprem Lab: Çöküş ğüşıİ ÇĞÖŞÜ 0123456789 → ↑↓ Mw 6.5 %"
for i,ch in enumerate(sample):
    cp = ord(ch)
    for k,(c,g) in enumerate(rows):
        if c == cp:
            for y in range(H):
                for x in range(W):
                    if g[y] & (1 << (W-1-x)): prev.putpixel((i*W+x, y+2), 255)
prev = prev.resize((prev.width*3, prev.height*3), Image.NEAREST); prev.save("/tmp/font_preview.png")

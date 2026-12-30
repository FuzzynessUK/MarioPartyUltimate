# The letters of the players' names on the boards' panels (Paytone One, SIL Open Font License, github.com/google/fonts
# ofl/paytoneone) as src/src/game/ultimate_name_font.h: each drawn white, and with its dark edge. python tools/gen_name_font.py FONT
import sys
from PIL import Image, ImageDraw, ImageFont
CH = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_ "
H, PAD, S, SIZE, EDGE, TRACK, BASE = 44, 4, 8, 28, 2.6, 0.8, 31
f = ImageFont.truetype(sys.argv[1], SIZE * S)
if "Fredoka" in sys.argv[1]: f.set_variation_by_axes([700, 100])
fill, dark, at = [], [], []
for c in CH:
    adv = f.getlength(c.replace("-", "\u2013")) / S + TRACK + (0.8 if c in "0123456789-" else 2 if c == " " else 0)
    w = int(adv) + 1 + 2 * PAD
    a = []
    for edge in (0, int(EDGE * S)):
        im = Image.new("L", (w * S, H * S), 0)
        ImageDraw.Draw(im).text((PAD * S, BASE * S), c.replace("-", "\u2013"), font=f, fill=255, anchor="ls", stroke_width=edge, stroke_fill=255)
        a.append(list(im.resize((w, H), Image.BOX).tobytes()))
    at.append((len(fill), w, round(adv * 16)))
    fill += a[0]
    dark += a[1]
with open("src/src/game/ultimate_name_font.h", "w", newline="\n") as o:
    o.write("#pragma once\n// Made by tools/gen_name_font.py from Paytone One (SIL Open Font License): a letter is w x kNameH, 8 bits, kNamePad clear before it.\n#include <cstdint>\n")
    o.write("constexpr int kNameH = %d, kNamePad = %d;\nconstexpr char kNameLetters[] = \"%s\";\n" % (H, PAD, CH))
    o.write("struct NameLetter { uint32_t at; uint16_t w, step; }; // (the step to the next in sixteenths)\nconst NameLetter kNameAt[] = { " + ", ".join("{ %d, %d, %d }" % a for a in at) + " };\n")
    for n, v in (("kNameFill", fill), ("kNameDark", dark)):
        o.write("const uint8_t %s[] = {\n" % n)
        for i in range(0, len(v), 60): o.write(",".join(map(str, v[i:i+60])) + ",\n")
        o.write("};\n")
print(len(fill))

# contact sheet: sheet.py OUT.png COLS IMG...
import sys
from PIL import Image
o, c, f = sys.argv[1], int(sys.argv[2]), sys.argv[3:]
im = [Image.open(x).convert("RGB").resize((480, 360)) for x in f]
s = Image.new("RGB", (480 * c, 360 * ((len(im) + c - 1) // c)))
for i, m in enumerate(im): s.paste(m, (480 * (i % c), 360 * (i // c)))
s.save(o)

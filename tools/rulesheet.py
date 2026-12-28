"""rulesheet.py OUT.png GAME [tag] [x0,y0,x1,y1 in 320x240]: the characters on each swept game's rules screen, enlarged"""
import sys, glob, os
from PIL import Image, ImageDraw
out, g = sys.argv[1:3]; tag = sys.argv[3] if len(sys.argv) > 3 else "all"
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
b = [int(v) for v in (sys.argv[4] if len(sys.argv) > 4 else "10,75,140,155").split(",")]
ds = sorted(glob.glob(f"{R}/shots/{tag}_{g}_*"), key=lambda d: int(d.rsplit("_", 1)[1])); T = []
for d in ds:
    f = sorted(glob.glob(f"{d}/mp{g}/f*.png"))
    if f:
        im = Image.open(f[0]).convert("RGB"); s = im.width / 320; T.append((d.rsplit("_", 1)[1], im.crop([int(v * s) for v in b]).resize(((b[2]-b[0])*3, (b[3]-b[1])*3))))
W, H = (b[2]-b[0])*3, (b[3]-b[1])*3 + 12; C = 1950 // W; S = Image.new("RGB", (C*W, -(-len(T)//C)*H)); D = ImageDraw.Draw(S)
for i, (n, im) in enumerate(T): S.paste(im, (i%C*W, i//C*H+12)); D.text((i%C*W+3, i//C*H), f"{g}:{n}", fill=(255,255,0))
S.save(out); print(len(T), S.size)

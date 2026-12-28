"""sweepsheet.py OUT.png GAME FIRST COUNT [frames per game] [tag]: rows of the sweep's frames"""
import sys, glob, re, os
from PIL import Image, ImageDraw
out, g, first, count = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]); per = int(sys.argv[5]) if len(sys.argv) > 5 else 3; tag = sys.argv[6] if len(sys.argv) > 6 else "sw"
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
names = {(m[0], int(m[1])): m[2] for m in re.findall(r'\{ (\d), (\d+), \d, "([^"]+)"', open(R + "/src/patches/ultimate_minigames.h").read())}
ds = sorted(glob.glob(f"{R}/shots/{tag}_{g}_*"), key=lambda d: int(d.rsplit("_", 1)[1]))[first:first + count]
W, H = 300, 225; cols = 2; S = Image.new("RGB", (cols * per * W, -(-len(ds) // cols) * (H + 12))); dr = ImageDraw.Draw(S)
for k, d in enumerate(ds):
    i = int(d.rsplit("_", 1)[1]); fs = [f for f in sorted(glob.glob(f"{d}/mp{g}/f*.png")) if max(x[1] for x in Image.open(f).convert("RGB").getextrema()) > 60]
    fs = fs[:: max(1, len(fs) // per)][-per:]; X, Y = k % cols * per * W, k // cols * (H + 12); dr.text((X + 3, Y), f"{g}:{i} {names.get((g, i))}", fill=(255, 255, 0))
    for j, f in enumerate(fs): S.paste(Image.open(f).convert("RGB").resize((W, H)), (X + j * W, Y + 12))
S.save(out); print(len(ds), S.size)

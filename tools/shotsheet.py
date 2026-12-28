"""shotsheet.py OUT.png COLS WxH DIR...: the pictures of test runs' folders in one sheet, black ones left out"""
import sys, glob
from PIL import Image
out, cols, (w, h) = sys.argv[1], int(sys.argv[2]), map(int, sys.argv[3].split('x')); ims = []
for d in sys.argv[4:]:
    for f in sorted(glob.glob(d + '/f*.png')):
        m = Image.open(f).convert('RGB').resize((w, h))
        if max(x for _, x in m.getextrema()) > 20: ims.append(m)
s = Image.new('RGB', (cols * w, max(1, (len(ims) + cols - 1) // cols) * h))
for i, m in enumerate(ims): s.paste(m, (i % cols * w, i // cols * h))
s.save(out); print(len(ims), s.size)

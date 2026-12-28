"""ending_heroes.py OUT.png TAG...: a row for each ending of mp2_events.ps1 runs (shots/<tag>, tmp/<tag>.log), its
pictures spread over its length, with its name (board.winner) at the left"""
import sys, glob, re
from PIL import Image, ImageDraw
out, tags = sys.argv[1], sys.argv[2:]; rows = []
for t in tags:
    end = 0
    fs = [(float(re.search(r'_(\d+\.\d)s', f)[1]), f) for f in sorted(glob.glob('shots/%s/f*.png' % t))]
    for l in open('tmp/%s.log' % t):
        m = re.match(r'\s*([\d.]+) (\S+) ([\d.]+) s', l) 
        if not m: 
            if 'NO RESULT' in l: rows.append((l.split()[1] + ' NONE', [f for s, f in fs if s >= end]))
            continue
        b = float(m[1]); rows.append((m[2], [f for s, f in fs if b - float(m[3]) <= s <= b])); end = b
W, H, N = 160, 120, 14
S = Image.new('RGB', (60 + W * N, H * max(1, len(rows)))); d = ImageDraw.Draw(S)
for i, (n, fs) in enumerate(rows):
    d.text((4, i * H + 50), n, fill='yellow')
    fs = fs[int(len(fs) * .28):]
    pick = fs if len(fs) <= N else [fs[int(k * len(fs) / N)] for k in range(N)]
    for k, f in enumerate(pick): S.paste(Image.open(f).convert('RGB').resize((W, H)), (60 + k * W, i * H))
S.save(out); print(len(rows), S.size)

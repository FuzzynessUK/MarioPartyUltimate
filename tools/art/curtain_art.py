# curtain_art.py: the stage curtains beside the pictures of Game Guy's minigames (src/assets/ultimate/curtain_<colour>.png), the
# left one: folds, darker outward and to the floor, a gold edge toward the picture. Drawn here, no art from the game.
import math
from PIL import Image
W, H = 320, 720
def make(name, dark, light):
    im = Image.new('RGB', (W, H)); px = im.load()
    for y in range(H):
        for x in range(W):
            u = x / W
            f = u * 5.0 + 0.06 * math.sin(y / H * 5 + u * 7) + 0.10 * (y / H) * math.sin(u * 9)
            s = 0.5 + 0.5 * math.sin(f * 2 * math.pi)
            s = s ** 1.4 * 0.85 + 0.08 * (0.5 + 0.5 * math.sin(f * 4 * math.pi + 1))
            s *= 0.55 + 0.45 * u                      # darker outward
            s *= 1.0 - 0.45 * max(0, y / H - 0.55) / 0.45  # and to the floor
            if y < 60: s *= 0.55 + 0.45 * y / 60
            c = [d + (l - d) * min(1, s) for d, l in zip(dark, light)]
            e = W - 1 - x
            if e < 14:                                 # the gold edge
                g = math.sin((e + 0.5) / 14 * math.pi) * (0.86 + 0.14 * math.sin(y / 6))
                c = [90 + 150 * g, 52 + 138 * g, 8 + 60 * g]
            elif e < 24: c = [v * (0.45 + 0.055 * (e - 14)) for v in c]
            px[x, y] = tuple(int(max(0, min(255, v))) for v in c)
    im.save(f'src/assets/ultimate/curtain_{name}.png', optimize=True)
    im.transpose(Image.FLIP_LEFT_RIGHT).save(f'src/assets/ultimate/curtain_{name}_r.png', optimize=True)
make('red', (34, 2, 8), (196, 22, 34))
make('purple', (22, 4, 40), (126, 40, 178))

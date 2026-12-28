# game_logos.py: our own signs for the games, "MARIO PARTY n" in white (the minigame wheels' rows, the board page's fourth
# tab). Drawn here with Lilita One (OFL, src/assets) and button_art.py's helpers: nothing from the games or their logos.
# Needs pillow, numpy, shapely.
# python tools/art/game_logos.py [OUTDIR]
import sys
src = open('tools/art/button_art.py', encoding='utf8').read()
exec(compile(src[:src.index('\ndef button(')], 'button_art.py', 'exec'))
WHITE = [(0.3, (255, 255, 255)), (0.7, (226, 230, 250))]
def sign(n, w, h, scale): # w x h, the words as large as they go
    global S
    S = scale; W, H = 260 * S, 60 * S; im = Image.new('RGBA', (W, H))
    def lay(col, m): im.alpha_composite(Image.merge('RGBA', (*(col if isinstance(col, Image.Image) else Image.new('RGB', (W, H), col)).split(), m)))
    m = lettering(f'MARIO PARTY {n}', 30, W, H, 130, 30, 1)
    lay(INK, moved(fatter(m, 2.6), 0, 1.2)); lay(INK, fatter(m, 2.6)); lay(grad(W, H, WHITE), m)
    im = im.crop(im.getbbox()); k = min(w / im.width, h / im.height); im = im.resize((int(im.width * k), int(im.height * k)), Image.LANCZOS)
    to = Image.new('RGBA', (w, h)); to.paste(im, ((w - im.width) // 2, (h - im.height) // 2)); return to
if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else 'src/assets/ultimate'
    for n in (1, 2, 3): sign(n, 864, 240, 8).save(f'{out}/wheel_mp{n}.png', optimize=True)
    sign(4, 1846, 456, 12).save(f'{out}/mp4.png', optimize=True) # (its place on the page is 923x228)

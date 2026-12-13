# Puts the drawn panels and cards (uitest.exe output) on a made-up game picture so they can be judged: python uitest_view.py <raw folder> <H> <out png> <what: panel type fam | card n | sheet>
import struct, sys, os
from PIL import Image, ImageDraw, ImageFilter
import random

def load(path):
    d = open(path, 'rb').read(); w, h = struct.unpack('<ii', d[:8])
    im = Image.frombuffer('RGBA', (w, h), d[8:], 'raw', 'BGRA', 0, 1)      # premultiplied
    return im

def scene(W, H, bright):
    im = Image.new('RGB', (W, H)); px = im.load(); random.seed(5)
    for y in range(H):
        for x in range(W):
            t = y / H
            if bright: c = (int(120 + 90 * (1 - t)), int(150 + 70 * (1 - t)), int(170 + 60 * (1 - t))) if t < 0.62 else (int(60 + 40 * random.random()), int(85 + 50 * random.random()), int(45 + 30 * random.random()))
            else: c = (int(20 + 25 * (1 - t)), int(25 + 30 * (1 - t)), int(40 + 30 * (1 - t))) if t < 0.62 else (int(14 + 10 * random.random()), int(22 + 14 * random.random()), int(12 + 8 * random.random()))
            px[x, y] = c
    return im

def over(bg, fg, x, y):
    # fg premultiplied RGBA over bg
    W, H = fg.size; bgc = bg.crop((x, y, x + W, y + H)).convert('RGB'); fp = fg.load(); bp = bgc.load()
    for j in range(H):
        for i in range(W):
            r, g, b, a = fp[i, j]; br, bg_, bb = bp[i, j]; k = 255 - a
            bp[i, j] = (min(255, r + br * k // 255), min(255, g + bg_ * k // 255), min(255, b + bb * k // 255))
    bg.paste(bgc, (x, y))

if __name__ == '__main__':
    folder, H, outp, what = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4:]
    W = H * 16 // 9
    bright = 'bright' in what
    bg = scene(W, H, bright)
    if what[0] == 'panel':
        im = load(os.path.join(folder, 'panel_%s_%s.raw' % (what[1], what[2])))
        over(bg, im, int(W * 0.992) - im.size[0], int(H * 0.975) - im.size[1])
    elif what[0] == 'bar':
        for k in range(6):
            im = load(os.path.join(folder, 'bar_%d.raw' % k)); over(bg, im, (W - im.size[0]) // 2, int(H * 0.972) - im.size[1] - (5 - k) * int(H * 0.06))
    elif what[0] == 'card':
        im = load(os.path.join(folder, 'card_%s.raw' % what[1]))
        over(bg, im, (W - im.size[0]) // 2, int(H * 0.74))
    bg.save(outp)

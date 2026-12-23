"""LiveArea original del port (dibujada aqui, sin arte del juego): mansion y luna. Uso: python tools/make_livearea.py"""
import os, random
from PIL import Image, ImageDraw, ImageFont
B = os.path.join(os.path.dirname(__file__), '..', 'motor', 'vita', 'sce_sys'); C = os.path.join(B, 'livearea', 'contents'); os.makedirs(C, exist_ok=True)
F = os.environ.get('FUENTE_LIVEAREA', 'Pixelify Sans.ttf')   # fuente libre (OFL): ruta al TTF
def escena(w, h, cx, base, e, texto=None, tam=0, tx=0, ty=0):
    im = Image.new('RGB', (w, h)); d = ImageDraw.Draw(im); r = random.Random(7)
    for y in range(h):
        k = y / h; d.line((0, y, w, y), fill=(int(22 + 60 * k), int(12 + 14 * k), int(44 + 30 * k)))
    for _ in range(w * h // 2600): x, y = r.randrange(w), r.randrange(int(h * .6)); d.point((x, y), fill=(200, 190, 230))
    R = int(46 * e); lx, ly = cx + int(48 * e), base - int(98 * e); d.ellipse((lx - R, ly - R, lx + R, ly + R), fill=(240, 222, 160))
    n = (10, 6, 18); P = lambda *q: d.polygon([(cx + int(a * e), base - int(b * e)) for a, b in q], fill=n); Q = lambda a, b, c, f, col=n: d.rectangle((cx + int(a * e), base - int(f * e), cx + int(c * e), base - int(b * e)), fill=col)
    d.rectangle((0, base, w, h), fill=n); Q(-50, 0, 50, 48); P((-58, 48), (0, 80), (58, 48)); Q(-66, 0, -40, 72); P((-72, 72), (-53, 104), (-34, 72)); Q(40, 0, 66, 60); P((34, 60), (53, 90), (72, 60)); Q(18, 60, 26, 86)
    for a, b in ((-58, 48), (-30, 24), (-6, 26), (18, 24), (48, 36), (-58, 18), (48, 10)): Q(a, b, a + 9, b + 13, (226, 60, 66))
    Q(-7, 0, 7, 18, (120, 24, 40))
    if texto:
        f = ImageFont.truetype(F, tam)
        for k, t in enumerate(texto): y = ty + int(k * tam * .95); d.text((tx + 3, y + 3), t, font=f, fill=(20, 6, 20)); d.text((tx, y), t, font=f, fill=(236, 70, 76) if k == 0 else (244, 230, 200))
    return im
def guarda(im, p):
    q = im.quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG); pal = q.getpalette()[:768]; q.putpalette(pal + [0] * (768 - len(pal))); q.save(p, optimize=True, bits=8)
    t = Image.open(p); assert t.mode == 'P', p; print(p, t.size, os.path.getsize(p))
guarda(escena(128, 128, 62, 112, .82), B + '/icon0.png')
guarda(escena(960, 544, 640, 470, 3.2, ['DEAD', 'ESTATE'], 110, 60, 60), B + '/pic0.png')
guarda(escena(840, 500, 690, 440, 1.7, ['DEAD', 'ESTATE'], 72, 24, 60), C + '/bg.png')
guarda(escena(280, 158, 140, 118, .95), C + '/startup.png')
open(C + '/template.xml', 'w', newline='\n').write('<?xml version="1.0" encoding="utf-8"?>\n<livearea style="a1" format-ver="01.00" content-rev="1">\n  <livearea-background>\n    <image>bg.png</image>\n  </livearea-background>\n  <gate>\n    <startup-image>startup.png</startup-image>\n  </gate>\n</livearea>\n')

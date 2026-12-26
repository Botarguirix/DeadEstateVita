"""motor/vita/sce_sys_pruebas: el arte de make_livearea.py con una banda PRUEBAS, para distinguir el paquete de pruebas.

Uso:  python tools/make_livearea_pruebas.py
"""
import os, struct, zlib
from PIL import Image, ImageDraw, ImageFont

V = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'motor', 'vita'); A, B = os.path.join(V, 'sce_sys'), os.path.join(V, 'sce_sys_pruebas')
BANDA = {'icon0.png': ((0, 50, 128, 78), 20), 'livearea/contents/startup.png': ((0, 8, 280, 40), 24)}


def guarda(im, ruta):   # PNG de 8 bits con paleta completa (768 bytes) y sin tRNS: sin ella la consola da 0x8010113D
    p = im.convert('RGB').quantize(256, dither=0); pal = bytes(p.getpalette()[:768]).ljust(768, b'\0'); w, h = p.size; d = p.tobytes()
    t = lambda n, c: struct.pack('>I', len(c)) + n + c + struct.pack('>I', zlib.crc32(n + c))
    os.makedirs(os.path.dirname(ruta), exist_ok=True)
    with open(ruta, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + t(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 3, 0, 0, 0)) + t(b'PLTE', pal) + t(b'IDAT', zlib.compress(b''.join(b'\0' + d[y * w:(y + 1) * w] for y in range(h)), 9)) + t(b'IEND', b''))


for n in ('icon0.png', 'pic0.png', 'livearea/contents/bg.png', 'livearea/contents/startup.png'):
    im = Image.open(os.path.join(A, n)).convert('RGB')
    if n in BANDA:
        (x0, y0, x1, y1), t = BANDA[n]; d = ImageDraw.Draw(im); d.rectangle((x0, y0, x1, y1), fill=(200, 30, 40))
        d.text(((x0 + x1) / 2, (y0 + y1) / 2), 'PRUEBAS', font=ImageFont.truetype(r'C:\Windows\Fonts\segoeuib.ttf', t), fill=(255, 255, 255), anchor='mm')
    guarda(im, os.path.join(B, n)); print(n, im.size)

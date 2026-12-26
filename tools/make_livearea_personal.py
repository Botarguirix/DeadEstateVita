"""LiveArea con el arte elegido por el usuario (no va en git ni en el VPK publico).
Uso: python tools/make_livearea_personal.py FONDO.png ICONO.png LOGO.png CARGA.png   (960x544, 128x128, con transparencia, 960x544)"""
import os, sys
from PIL import Image, ImageFilter
B = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'motor', 'vita', 'sce_sys_personal'); C = os.path.join(B, 'livearea', 'contents'); os.makedirs(C, exist_ok=True)
fondo, icono, logo, carga = (Image.open(p) for p in sys.argv[1:5]); fondo, icono, carga = (i.convert('RGB') for i in (fondo, icono, carga)); logo = logo.convert('RGBA')
def pon(im, x, y, w):   # logo con sombra roja oscura
    l = logo.resize((w, round(logo.height * w / logo.width)), Image.LANCZOS); a = l.getchannel('A'); s = Image.new('RGB', l.size, (110, 8, 20))
    n = Image.new('L', im.size); n.paste(a, (x, y)); im.paste((8, 4, 10), (0, 0), n.filter(ImageFilter.GaussianBlur(5))); im.paste(s, (x + 1, y + 3), a); im.paste(l.convert('RGB'), (x, y), a); return im
def guarda(im, p):
    q = im.quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG); pal = q.getpalette()[:768]; q.putpalette(pal + [0] * (768 - len(pal))); q.save(p, optimize=True, bits=8)
    t = Image.open(p); assert t.mode == 'P' and len(t.getpalette()) == 768 and 'transparency' not in t.info, p; print(os.path.basename(p), t.size, os.path.getsize(p))
guarda(icono.resize((128, 128), Image.LANCZOS) if icono.size != (128, 128) else icono, B + '/icon0.png')
guarda(carga.resize((960, 544), Image.LANCZOS) if carga.size != (960, 544) else carga, B + '/pic0.png')
f = fondo.resize((882, 500), Image.LANCZOS).crop((42, 0, 882, 500)); guarda(pon(f, 16, 64, 244), C + '/bg.png')   # la puerta tapa x 280-560, y 139-297; los botones, arriba desde x 270
p = fondo.crop((500, 150, 960, 410)).resize((280, 158), Image.LANCZOS); guarda(pon(p, 6, 10, 92), C + '/startup.png')   # "Iniciar" tapa y 121-153

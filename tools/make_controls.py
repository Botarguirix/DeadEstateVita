"""docs/controls.png: mapa de controles de Dead Estate PSVITA (espanol / ingles), dibujado a mano (sin arte del juego).

Uso:  python -I tools/make_controls.py
Sale de motor/src/main_vita.cpp (Vita -> mando) y de los botones por defecto del juego.
"""
import os
from PIL import Image, ImageDraw, ImageFont

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'docs', 'controls.png')
TITLE, VERSION = 'Dead Estate PSVITA', 'v0.2.4-alpha'
SCREEN = ('DEAD ESTATE', 'Port no oficial / Unofficial port', 'CONTROLES / CONTROLS  ·  motor propio / own engine')
W, H = 1800, 1120
BG, INK, SUB, LINE = (238, 242, 247), (24, 38, 58), (60, 72, 90), (70, 130, 170)
BODY, EDGE, DARK, SCR = (32, 42, 58), (90, 104, 124), (14, 20, 30), (36, 62, 92)
F = r'C:\Windows\Fonts\segoeui.ttf'; FB = r'C:\Windows\Fonts\segoeuib.ttf'; SYM = r'C:\Windows\Fonts\seguisym.ttf'


def font(size, bold=False):
    return ImageFont.truetype(FB if bold else F, size)


img = Image.new('RGB', (W, H), BG)
d = ImageDraw.Draw(img)
d.text((70, 55), TITLE, font=font(54, True), fill=INK)
d.text((70, 122), 'PS VITA  •  CONTROLES / CONTROLS', font=font(26), fill=SUB)
d.text((W - 70, 85), VERSION, font=font(28, True), fill=INK, anchor='rm')

# consola
d.rounded_rectangle((380, 275, 580, 320), radius=22, fill=EDGE)            # L
d.rounded_rectangle((1220, 275, 1420, 320), radius=22, fill=EDGE)          # R
d.rounded_rectangle((330, 300, 1470, 825), radius=190, fill=BODY, outline=EDGE, width=4)
d.rounded_rectangle((570, 345, 1230, 755), radius=22, fill=DARK, outline=EDGE, width=3)
d.rounded_rectangle((590, 365, 1210, 715), radius=12, fill=SCR)
d.text((900, 440), SCREEN[0], font=font(38, True), fill='white', anchor='mm')
d.text((900, 500), SCREEN[1], font=font(34), fill=(150, 200, 230), anchor='mm')
d.text((900, 565), SCREEN[2], font=font(19), fill=(210, 220, 230), anchor='mm')
d.text((900, 736), 'PS VITA', font=font(20), fill=(220, 225, 235), anchor='mm')
# cruceta, sticks, PS
d.rounded_rectangle((427, 395, 473, 525), radius=6, fill=DARK, outline=EDGE, width=2)
d.rounded_rectangle((385, 437, 515, 483), radius=6, fill=DARK, outline=EDGE, width=2)
for cx in (450, 1350):
    d.ellipse((cx - 46, 598, cx + 46, 690), fill=DARK, outline=EDGE, width=3)
    d.ellipse((cx - 30, 614, cx + 30, 674), fill=BODY, outline=EDGE, width=2)
d.ellipse((430, 735, 470, 775), outline=EDGE, width=2)
d.text((450, 755), 'PS', font=font(13), fill=(200, 205, 215), anchor='mm')
# botones de cara
FACE = {'tri': (1350, 402, (90, 200, 170), '△'), 'sq': (1285, 465, (220, 150, 210), '□'),
        'ci': (1415, 465, (235, 110, 110), '○'), 'x': (1350, 528, (130, 170, 245), '✕')}
for x, y, c, s in FACE.values():
    d.ellipse((x - 29, y - 29, x + 29, y + 29), fill=DARK, outline=EDGE, width=3)
    d.text((x, y + 1), s, font=ImageFont.truetype(SYM, 32), fill=c, anchor='mm')
for x, t in ((1305, 'SELECT'), (1390, 'START')):
    d.rounded_rectangle((x - 28, 735, x + 28, 749), radius=7, fill=EDGE)
    d.text((x, 770), t, font=font(14), fill=(200, 205, 215), anchor='mm')


def label(x, y, head, sub, anchor='l', sym=None):
    """Texto de una accion. sym = (simbolo, color) se dibuja con la fuente de simbolos delante del titulo."""
    fh = font(27, True)
    w = d.textlength(head, font=fh) + (40 if sym else 0)
    x0 = x if anchor == 'l' else x - w
    if sym:
        d.text((x0 + 14, y + 17), sym[0], font=ImageFont.truetype(SYM, 28), fill=sym[1], anchor='mm')
        x0 += 40
    d.text((x0, y), head, font=fh, fill=INK)
    if sub: d.text((x if anchor == 'l' else x - d.textlength(sub, font=font(23)), y + 38), sub, font=font(23), fill=SUB)


def line(*pts):
    d.line(pts, fill=LINE, width=3)


def col(k): return FACE[k][3], FACE[k][2]


# hombros
label(505, 205, 'L  ·  Saltar / Jump', None, 'r'); line((480, 245), (480, 275))
label(1295, 205, 'R  ·  Disparar / Shoot', None); line((1320, 245), (1320, 275))
# izquierda
label(55, 330, 'Cruceta / D-pad', 'Moverse / Move'); line((60, 430), (350, 440), (385, 460))
label(55, 560, 'Stick izq. / L-stick', 'Moverse / Move'); line((60, 640), (350, 640), (404, 660))
# derecha
label(1500, 330, 'Reciclar', 'Recycle', sym=col('tri')); line((1379, 395), (1460, 360), (1490, 360))
label(1500, 450, 'Saltar', 'Jump', sym=col('ci')); line((1444, 470), (1490, 480))
label(1500, 570, 'Disparar / Aceptar', 'Shoot / Confirm', sym=col('x')); line((1376, 545), (1460, 595), (1490, 595))
label(1500, 690, 'Stick der. / R-stick', 'Apuntar / Aim'); line((1396, 650), (1460, 718), (1490, 718))
label(1120, 860, 'SELECT  \u00b7  Mapa / Map', None, 'r', sym=col('sq')); line((1270, 490), (1255, 800), (1000, 800), (1000, 850)); line((1305, 790), (1305, 800), (1255, 800))
label(55, 860, 'L + R + SELECT', 'Menú MODS / MODS menu')
label(1745, 860, 'START  ·  Pausa / Pause', None, 'r'); line((1390, 785), (1390, 845), (1500, 845))
# tactil: las dos mitades, de la pantalla o del panel trasero
for x0, x1, t1, t2 in ((600, 895, 'Táctil izq. / Left touch', 'Especial / Special'), (905, 1200, 'Táctil der. / Right touch', 'Reciclar / Recycle')):
    d.rounded_rectangle((x0, 640, x1, 708), radius=10, outline=(150, 200, 230), width=2)
    d.text(((x0 + x1) // 2, 660), t1, font=font(19, True), fill='white', anchor='mm')
    d.text(((x0 + x1) // 2, 689), t2, font=font(18), fill=(210, 220, 230), anchor='mm')

d.rounded_rectangle((65, 1000, 1735, 1080), radius=22, fill=(214, 228, 240))
d.text((900, 1022), "Controles de mando por defecto del juego / The game's default gamepad controls", font=font(24, True), fill=INK, anchor='mm')
d.text((900, 1058), 'El toque vale en la pantalla o en el panel trasero / Touch works on the screen or the rear pad', font=font(19), fill=SUB, anchor='mm')
img.save(OUT, optimize=True)
print('->', os.path.normpath(OUT))

"""Resumen de un data.win de GameMaker Studio 2. Uso: datos.py data.win"""
import struct, sys
b = open(sys.argv[1], 'rb').read(); u = lambda o: struct.unpack_from('<I', b, o)[0]
st = lambda o: b[o:b.index(b'\0', o)].decode('utf8', 'replace') if 0 < o < len(b) else '?'
ch = {}; o = 8
while o < len(b) - 8: n = b[o:o+4].decode('latin1'); ch[n] = (o + 8, u(o + 4)); o += 8 + u(o + 4)
print(*('%s:%d' % (k, v[1]) for k, v in ch.items()))
g = ch['GEN8'][0]; print('bytecode', b[g + 1], st(u(g + 4)), 'version', struct.unpack_from('<4I', b, g + 44), 'ventana', u(g + 60), u(g + 64))
for c in ch:
    if c not in ('GEN8', 'STRG', 'CODE', 'VARI', 'FUNC', 'OPTN', 'LANG') and ch[c][1] >= 4: print(c, u(ch[c][0]), u(ch[c][0] + 4) if ch[c][1] > 4 else '', end='; ')
print(); print('CODE', ch.get('CODE'), 'entradas', u(ch['CODE'][0]) if ch.get('CODE', (0, 0))[1] else 0)
t = ch['TXTR'][0]; n = u(t); print('texturas', n)
for k in range(min(n, 400)):
    p = u(t + 4 + 4 * k); w = struct.unpack_from('<9I', b, p)
    q = next((x for x in w[1:] if x > t and x < len(b) and b[x:x+4] in (b'\x89PNG', b'2zoq', b'fioq')), 0)
    if k < 4 or k == n - 1: print(k, w[:8], b[q:q+12] if q else None)
s = ch['SCPT'][0]; print('scripts', u(s))
if 'EXTN' in ch: e = ch['EXTN'][0]; print('EXTN', u(e), [st(u(u(e + 4 + 4 * k) + 4)) for k in range(min(u(e), 40))] if u(e) < 100 else '')

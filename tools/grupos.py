"""Memoria por grupo de texturas. Uso: grupos.py data.win"""
import struct, sys
b = open(sys.argv[1], 'rb').read(); u = lambda o: struct.unpack_from('<I', b, o)[0]; st = lambda o: b[o:b.index(b'\0', o)].decode()
ch = {}; o = 8
while o < len(b) - 8: ch[b[o:o+4].decode('latin1')] = (o + 8, u(o + 4)); o += 8 + u(o + 4)
T = [u(ch['TXTR'][0] + 4 + 4 * k) for k in range(u(ch['TXTR'][0]))]; g = ch['TGIN'][0]; R = []
p0 = u(g + 8); print([hex(u(p0 + 4 * k)) for k in range(12)])
for k in range(u(g + 4)):
    p = u(g + 8 + 4 * k); nm = st(u(p))
    for j in range(1, 10):   # primera lista simple = paginas
        q = u(p + 4 * j)
        if g < q < g + ch['TGIN'][1] and 0 < u(q) < 200 and all(u(q + 4 + 4 * i) < len(T) for i in range(u(q))):
            pg = [u(q + 4 + 4 * i) for i in range(u(q))]; R.append((sum(u(T[i] + 12) * u(T[i] + 16) for i in pg) / 2**20, nm, [(u(T[i] + 12), u(T[i] + 16)) for i in pg if u(T[i] + 12) >= 1024])); break
for x in sorted(R, reverse=True)[:14]: print('%.1f MiB en DXT5' % x[0], x[1], x[2])

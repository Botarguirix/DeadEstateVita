"""Texturas, funciones, opcodes y salas de un data.win GMS2 (bytecode 17). Uso: detalle.py data.win"""
import struct, sys, collections
b = open(sys.argv[1], 'rb').read(); u = lambda o: struct.unpack_from('<I', b, o)[0]
st = lambda o: b[o:b.index(b'\0', o)].decode('utf8', 'replace') if 0 < o < len(b) else '?'
ch = {}; o = 8
while o < len(b) - 8: ch[b[o:o+4].decode('latin1')] = (o + 8, u(o + 4)); o += 8 + u(o + 4)
L = lambda c: [u(ch[c][0] + 4 + 4 * k) for k in range(u(ch[c][0]))]
tam = collections.Counter(); px = 0
for p in L('TXTR'): w, h = u(p + 12), u(p + 16); tam[(w, h)] += 1; px += w * h
print('texturas', sum(tam.values()), 'RGBA MiB %.0f DXT5 MiB %.0f' % (px * 4 / 2**20, px / 2**20), tam.most_common(12))
# area realmente usada por los recortes
area = 0; pag = collections.Counter()
for p in L('TPAG'): sx, sy, sw, sh = struct.unpack_from('<4H', b, p); t = struct.unpack_from('<h', b, p + 20)[0]; area += sw * sh; pag[t] += sw * sh
print('recortes', len(L('TPAG')), 'area util DXT5 MiB %.0f' % (area / 2**20))
T = L('TXTR'); grande = [(k, pag[k] / (u(T[k] + 12) * u(T[k] + 16))) for k in range(len(T)) if u(T[k] + 12) >= 4096]; print('paginas >=4096:', len(grande), 'ocupacion', [round(x[1], 2) for x in grande][:30])
# TGIN: grupos de texturas
g = ch['TGIN'][0]; n = u(g + 4); G = []
for k in range(n):
    p = u(g + 8 + 4 * k); G.append(st(u(p)))
print('grupos de texturas', n, G)
# funciones
f = ch['FUNC'][0]; F = []
for k in range(u(f)): nm, c, _ = struct.unpack_from('<Iii', b, f + 4 + 12 * k); F.append((c, st(nm)))
us = [x for x in F if x[0] > 0]; bi = [x for x in us if not x[1].startswith('gml_')]
open('work/funciones.txt', 'w').write('\n'.join('%s %d' % (n, c) for c, n in sorted(bi, reverse=True))); print('funciones usadas', len(us), 'integradas', len(bi))
# codigo
c = ch['CODE'][0]; E = L('CODE'); tot = 0; ops = collections.Counter(); brk = collections.Counter(); tipos = collections.Counter(); hijas = 0
for p in E:
    ln, _, _, rel, off = struct.unpack_from('<IHHiI', b, p + 4)
    if off: hijas += 1; continue
    a = p + 12 + rel; e = a + ln; tot += ln
    while a < e:
        w = u(a); op = w >> 24; t1 = w >> 16 & 15; ops[op] += 1; s = 4
        if op in (0xC0, 0xC1, 0xC2, 0xC3): s = 12 if t1 in (0, 3) else 4 if t1 == 15 else 8
        elif op == 0x45: s = 4 if t1 == 15 else 8
        elif op == 0xD9: s = 8
        elif op == 0xFF: v = w & 0xffff; v = v - 65536 if v > 32767 else v; brk[v] += 1; s = 8 if t1 == 2 else 4
        elif op == 0x99: pass
        a += s
print('codigo', len(E), 'entradas,', hijas, 'funciones internas, KiB', tot // 1024, 'instrucciones', sum(ops.values())); print('opcodes', {hex(k): v for k, v in ops.most_common()}); print('break', dict(brk))
print('shaders', [st(u(p)) for p in L('SHDR')])
# salas (GMS2: capas)
R = []; vis = collections.Counter()
for p in L('ROOM'):
    n, _, w, h, sp = struct.unpack_from('<5I', b, p); bg, vw, ob, tl = struct.unpack_from('<4I', b, p + 40); v = u(vw + 4); r = struct.unpack_from('<9i', b, v); vis[(r[0], r[3:5], r[7:9])] += 1; R.append((u(ob), st(n), w, h, sp))
print('vistas', vis.most_common(5)); R.sort(reverse=True); print('salas', len(R), 'media inst', sum(x[0] for x in R) / len(R), R[:12]); print([x[1:] for x in R if x[1].lower() in ('rm_title', 'rm_init', 'init')])

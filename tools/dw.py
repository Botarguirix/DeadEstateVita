"""Lector de data.win (GameMaker 2.3+, bytecode 17) para analisis local. import dw; d = dw.DW(ruta)"""
import struct
class DW:
    def __init__(s, ruta):
        s.b = b = open(ruta, 'rb').read(); s.ch = {}; o = 8
        while o < len(b) - 8: s.ch[b[o:o+4].decode('latin1')] = (o + 8, s.u(o + 4)); o += 8 + s.u(o + 4)
        # nombres de variables y funciones por posicion de uso
        s.vars = {}; s.funs = {}; s.varl = []; s.funl = []
        p, n = s.ch['VARI']; q = p + 12
        while q + 20 <= p + n:
            nm, it, vid, cnt, first = struct.unpack_from('<IiiiI', b, q); q += 20; N = s.st(nm); s.varl.append((N, it, vid, cnt)); a = first
            for _ in range(cnt):
                s.vars[a + 4] = len(s.varl) - 1; a += s.u(a + 4) & 0x7ffffff
        p, n = s.ch['FUNC']; c = s.u(p); q = p + 4
        for k in range(c):
            nm, cnt, first = struct.unpack_from('<IiI', b, q); q += 12; N = s.st(nm); s.funl.append(N); a = first
            for _ in range(cnt):
                s.funs[a] = k; a += s.u(a) & 0x7ffffff
        s.code = []
        for p in s.L('CODE'):
            nm, ln, nl, na, rel, off = struct.unpack_from('<IIHHiI', b, p); s.code.append((s.st(nm), p + 12 + rel, ln, nl, na, off))
    def u(s, o): return struct.unpack_from('<I', s.b, o)[0]
    def st(s, o): return s.b[o:s.b.index(b'\0', o)].decode('utf8', 'replace') if 0 < o < len(s.b) else '?'
    def L(s, c): o = s.ch[c][0]; return [s.u(o + 4 + 4 * k) for k in range(s.u(o))]

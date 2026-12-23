"""Desensamblador para analisis local. Uso: desens.py data.win NOMBRE [NOMBRE...]  |  desens.py data.win --break N [max]"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import dw, struct
OP = {7:'conv',8:'mul',9:'div',10:'rem',11:'mod',12:'add',13:'sub',14:'and',15:'or',16:'xor',17:'neg',18:'not',19:'shl',20:'shr',21:'cmp',0x45:'pop',0x84:'pushi',0x86:'dup',0x99:'callv',0x9c:'ret',0x9d:'exit',0x9e:'popz',0xb6:'b',0xb7:'bt',0xb8:'bf',0xba:'pushenv',0xbb:'popenv',0xc0:'push',0xc1:'pushloc',0xc2:'pushglb',0xc3:'pushbltn',0xd9:'call',0xff:'break'}
T = 'dfilbvs________e'
def lineas(d, a, ln):
    b = d.b; e = a + ln; a0 = a
    while a < e:
        w = d.u(a); op = w >> 24; t1 = w >> 16 & 15; t2 = w >> 20 & 15; lo = w & 0xffff; sl = lo - 65536 if lo > 32767 else lo; s = 4; x = ''
        if op in (0xc0, 0xc1, 0xc2, 0xc3):
            if t1 == 0: s = 12; x = struct.unpack_from('<d', b, a + 4)[0]
            elif t1 == 3: s = 12; x = struct.unpack_from('<q', b, a + 4)[0]
            elif t1 == 5: s = 8; x = '%d.%s [%x]' % (sl, d.varl[d.vars[a + 4]][0], d.u(a + 4) >> 24)
            elif t1 == 6: s = 8; k = d.u(a + 4); x = repr(d.st(d.u(d.ch['STRG'][0] + 4 + 4 * k) + 4))
            elif t1 == 15: x = sl
            else: s = 8; x = 'F:' + d.funl[d.funs[a + 4]] if a + 4 in d.funs else struct.unpack_from('<i', b, a + 4)[0]
        elif op == 0x84: x = sl
        elif op == 0x45: s = 8; x = '%d.%s [%x]' % (sl, d.varl[d.vars[a + 4]][0], d.u(a + 4) >> 24)
        elif op == 0xd9: s = 8; x = '%s(%d)' % (d.funl[d.funs[a + 4]], lo)
        elif op == 0x99: x = lo
        elif op == 0x86: x = '%d %d' % (lo & 255, lo >> 8)
        elif op == 21: x = ['', '<', '<=', '==', '!=', '>=', '>'][lo >> 8]
        elif op in (0xb6, 0xb7, 0xb8, 0xba, 0xbb): o = w & 0x7fffff; o = o - 0x800000 if o & 0x400000 else o; x = '->%d' % (a - a0 + 4 * o) if w & 0xffffff != 0xf00000 else 'salir'
        elif op == 0xff:
            x = sl
            if t1 == 2: s = 8; x = '%d %s' % (sl, d.funl[d.funs[a + 4]] if a + 4 in d.funs else hex(d.u(a + 4)))
        yield a - a0, op, sl, '%s.%s.%s %s' % (OP.get(op, hex(op)), T[t1], T[t2], x); a += s
if __name__ == '__main__':
    d = dw.DW(sys.argv[1])
    if sys.argv[2] == '--break':
        n = int(sys.argv[3]); m = int(sys.argv[4]) if len(sys.argv) > 4 else 4
        for c in d.code:
            if c[5] or m <= 0: continue
            L = list(lineas(d, c[1], c[2]))
            for i, l in enumerate(L):
                if l[1] == 0xff and l[2] == n and m > 0: m -= 1; print('--', c[0]); print(*('%6d %s' % (x[0], x[3]) for x in L[max(0, i - 9):i + 9]), sep='\n')
    else:
        for c in d.code:
            if c[0] in sys.argv[2:]:
                print('==', c); print(*('%6d %s' % (x[0], x[3]) for x in lineas(d, c[1], c[2])), sep='\n')

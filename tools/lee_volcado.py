#!/usr/bin/env python3
"""lee_volcado.py VOLCADO.psp2dmp ELF : hilos, motivo de parada y pila aproximada de un volcado de la Vita (ELF comprimido con notas)."""
import sys, gzip, struct, subprocess, shutil
d = open(sys.argv[1], "rb").read(); d = gzip.decompress(d) if d[:2] == b"\x1f\x8b" else d
assert d[:4] == b"\x7fELF", "no es un ELF"
u = lambda o: struct.unpack_from("<I", d, o)[0]; h = lambda o: struct.unpack_from("<H", d, o)[0]
pho, phs, phn = u(28), h(42), h(44); segs, notas = [], {}
for k in range(phn):
    t, off, va, _, fs = struct.unpack_from("<5I", d, pho + k * phs)
    if t == 1: segs.append((va, off, fs))
    elif t == 4:
        p = off
        while p + 12 <= off + fs:
            ns, ds, nt = struct.unpack_from("<3I", d, p); nom = d[p + 12:p + 12 + ns].split(b"\0")[0].decode("latin1"); q = p + 12 + ((ns + 3) & ~3)
            notas[nom] = (nt, q, ds); p = q + ((ds + 3) & ~3)
print("notas:", {k: v[2] for k, v in notas.items()})
def mem(a):
    for va, off, fs in segs:
        if va <= a < va + fs - 3: return u(off + a - va)
def cstr(o, n=32): return d[o:o + n].split(b"\0")[0].decode("latin1")
mods = []
if "MODULE_INFO" in notas:
    p = notas["MODULE_INFO"][1]; n = u(p + 4); p += 8
    for _ in range(n):
        nom = cstr(p + 0x24); ns = u(p + 0x4c); p += 0x50; ss = []
        for _ in range(ns): ss.append((u(p + 8), u(p + 12))); p += 0x14
        p += 0x10; mods.append((nom, ss))
print("modulos:", [(m, [(hex(a), hex(b)) for a, b in s]) for m, s in mods[:3]])
def donde(a):
    for m, ss in mods:
        for i, (b, t) in enumerate(ss):
            if b <= a < b + t: return m, i, a - b
motivos = {0: "sin error", 0x30002: "instruccion no definida", 0x30003: "prefetch abort", 0x30004: "data abort", 0x60080: "division por cero"}
nm = []; exe = shutil.which("arm-vita-eabi-addr2line") or "C:/vitasdk/bin/arm-vita-eabi-addr2line.exe"
def simb(l):
    r = subprocess.run([exe, "-e", sys.argv[2], "-f", "-C", "-s"] + [hex(0x81000000 + o) for o in l], capture_output=True, text=True).stdout.splitlines(); return [r[i][:90] for i in range(0, len(r) - 1, 2)]
eb = mods[0][0] if mods else ""
hil = {}
if "THREAD_INFO" in notas:
    p = notas["THREAD_INFO"][1]; n = u(p + 4); p += 8
    for _ in range(n):
        t = u(p); hil[u(p + 4)] = dict(nom=cstr(p + 8), est=h(p + 0x30), mot=u(p + 0x74), pc=u(p + 0x9c)); p += t
regs = {}
if "THREAD_REG_INFO" in notas:
    p = notas["THREAD_REG_INFO"][1]; n = u(p + 4); p += 8
    for _ in range(n):
        t = u(p); regs[u(p + 4)] = [u(p + 8 + 4 * k) for k in range(16)]; p += t
for i, t in sorted(hil.items(), key=lambda x: x[1]["mot"] == 0):
    print(f"\n{'***' if t['mot'] else '   '} {t['nom']} ({i:#x}) estado {t['est']} motivo {t['mot']:#x} {motivos.get(t['mot'], '')}"); r = regs.get(i)
    if not r: continue
    print("  ", " ".join(f"{'r%d' % k if k < 13 else ('sp', 'lr', 'pc')[k - 13]}={v:08x}" for k, v in enumerate(r)))
    cand = [("pc", r[15]), ("lr", r[14])] + [(f"+{o:x}", v) for o in range(0, 0x600 if t["mot"] or t["nom"].startswith(("de_", "dead", "eboot", eb)) else 0x100, 4) if (v := mem(r[13] + o))]
    s = [(n, donde(v & ~1), v) for n, v in cand]; s = [x for x in s if x[1]]; mios = [x for x in s if x[1][0] == eb and x[1][1] == 0]
    nom = dict(zip([x[0] for x in mios], simb([x[1][2] for x in mios]))) if mios else {}
    for n, w, v in s[:40]: print(f"   {n:>5} {w[0]}@{w[1]}+{w[2]:#x} {nom.get(n, '')}")

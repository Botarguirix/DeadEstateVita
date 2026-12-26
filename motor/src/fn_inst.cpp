// Instancias, colisiones, objetos, capas, camaras, salas, rejillas de camino (mp_grid) y entrada.
#include "rt.h"
#include <queue>
#include <unordered_map>
#define N(k) (k < n ? a[k].num() : 0.0)
#define I(k) (k < n ? a[k].ival() : 0)
#define S(k) cadRef(a[k])
static Inst* self(Ctx& c) { return c.self && c.self->kind == O_INST ? (Inst*)c.self : nullptr; }
static Value idOf(Inst* i) { return Value(i ? i->id : -4); }
Inst* findInst(const Value& v, Ctx& c) { Obj* o = resolveObj(v, c); return o && o->kind == O_INST ? (Inst*)o : nullptr; }

// ---- busqueda por objetivo: objeto (con descendientes), instancia o all (-3). f devuelve true para parar
template <class F> static bool each(const Value& v, Ctx& c, F f) {
    if (v.t == V_ARR) { for (auto& e : v.a->v) if (each(e, c, f)) return true; return false; }
    if (!v.isNum() && v.t != V_OBJ) return false;
    int k = v.t == V_OBJ ? -1 : v.ival();
    if (v.isNum() && k == -3) { for (size_t q = 0; q < G.insts.size(); q++) if (G.insts[q]->active && !G.insts[q]->dead && f(G.insts[q])) return true; return false; }
    if (v.isNum() && k >= 0 && k < 100000) { if (k >= (int)G.objs.size()) return false; for (int o : G.vivos(k)) { auto& l = G.byObj[o]; for (size_t q = 0; q < l.size(); q++) if (f(l[q])) return true; } return false; }
    Inst* i = findInst(v, c); return i && i->active && !i->dead && f(i);
}
bool saltaMapa(Ctx& c, const Value& v);
FN(instance_exists) { if (saltaMapa(c, a[0])) return Value(false); if (a[0].t == V_OBJ) return Value(a[0].o->kind == O_INST); if (!a[0].isNum()) return Value(false); return Value(each(a[0], c, [](Inst*) { return true; })); }
FN(instance_number) { int k = 0; each(a[0], c, [&](Inst*) { k++; return false; }); return Value(k); }
FN(instance_find) { int k = I(1); Inst* r = nullptr; each(a[0], c, [&](Inst* i) { if (k-- == 0) { r = i; return true; } return false; }); return idOf(r); }
static Value nearest(Ctx& c, Value* a, int n, bool far) { Inst* r = nullptr; double b = far ? -1 : 1e300; each(a[2], c, [&](Inst* i) { double d = std::hypot(i->x - N(0), i->y - N(1)); if (far ? d > b : d < b) { b = d; r = i; } return false; }); return idOf(r); }
FN(instance_nearest) { return nearest(c, a, n, false); }
FN(instance_furthest) { return nearest(c, a, n, true); }
FN(instance_create_depth) { extern Obj* gIniciales; gIniciales = n > 4 && a[4].isObj() ? a[4].o : nullptr; return idOf(G.create(N(0), N(1), I(3), -1, N(2), false)); }
FN(instance_create_layer) { LayerRt* l = G.layer(a[2]); extern Obj* gIniciales; gIniciales = n > 4 && a[4].isObj() ? a[4].o : nullptr; return idOf(G.create(N(0), N(1), I(3), l ? l->id : -1, l ? l->depth : 0, l != nullptr)); }
FN(instance_destroy) { bool ev = n < 2 || a[1].truthy(); if (!n) { if (Inst* i = self(c)) G.destroy(i, ev); return Value(); } std::vector<Inst*> l; resolveAll(a[0], c, l); if (l.empty()) if (Inst* i = a[0].isNum() && a[0].num() >= 100000 ? findInst(a[0], c) : nullptr) l.push_back(i); for (Inst* i : l) G.destroy(i, ev); return Value(); }
FN(instance_change) { if (Inst* i = self(c)) { int o = I(0); bool ev = n < 2 || a[1].truthy(); if (o < 0 || o >= (int)G.objs.size()) return Value(); if (ev) G.runEvent(i, 1, 0); auto& l = G.byObj[i->object]; l.erase(std::remove(l.begin(), l.end(), i), l.end()); ValVec f; f.swap(i->f); Layout* ol = i->lay; i->lay = &G.objs[o].lay; for (size_t k = 0; k < f.size(); k++) if (f[k].t != V_UNSET) i->ref(ol->ids[k]) = f[k]; i->object = o; G.byObj[o].push_back(i); G.objSello++; i->sprite = G.objs[o].sprite; i->maskIdx = G.objs[o].mask; i->depth = G.objs[o].depth; i->bbOk = false; G.orderDirty = true; if (ev) { G.runEvent(i, 14, 0); G.runEvent(i, 0, 0); } } return Value(); }
FN(alarm_set) { Inst* i = self(c); if (i && I(0) >= 0 && I(0) < 12) i->alarm[I(0)] = I(1); return Value(); }
FN(alarm_get) { Inst* i = self(c); return Value(i && I(0) >= 0 && I(0) < 12 ? i->alarm[I(0)] : -1); }
FN(event_perform) { if (Inst* i = self(c)) G.runEvent(i, I(0), I(1)); return Value(); }
FN(event_user) { if (Inst* i = self(c)) G.runEvent(i, 7, 10 + I(0)); return Value(); }
static void deact(const Value& v, Ctx& c, bool on, bool notme) { Inst* me = self(c); std::vector<Inst*> l; int k = v.isNum() ? v.ival() : 0; for (Inst* i : G.insts) if (!i->dead && i->active != on && (k == -3 || (k >= 100000 ? i->id == k : k >= 0 ? G.isA(i->object, k) : i == findInst(v, c)))) l.push_back(i); for (Inst* i : l) if (!(notme && i == me)) G.setActive(i, on); }
FN(instance_deactivate_all) { deact(Value(-3), c, false, n && a[0].truthy()); return Value(); }
FN(instance_deactivate_object) { deact(a[0], c, false, false); return Value(); }
FN(instance_activate_object) { deact(a[0], c, true, false); return Value(); }
FN(instance_activate_all) { deact(Value(-3), c, true, false); return Value(); }
FN(instance_deactivate_layer) { LayerRt* l = G.layer(a[0]); if (l) { auto v = G.insts; for (Inst* i : v) if (i->layer == l->id) G.setActive(i, false); } return Value(); }
FN(instance_deactivate_region) { double x0 = N(0), y0 = N(1), x1 = x0 + N(2), y1 = y0 + N(3); bool in = a[4].truthy(), nm = a[5].truthy(); auto v = G.insts; for (Inst* i : v) { const float* b = G.bbox(i); bool ins = b[0] < x1 && b[2] > x0 && b[1] < y1 && b[3] > y0; if (ins == in && !(nm && i == self(c))) G.setActive(i, false); } return Value(); }

// ---- objetos
static ObjDef* od(const Value& v) { int k = v.isNum() ? v.ival() : -1; return k >= 0 && k < (int)G.objs.size() ? &G.objs[k] : nullptr; }
FN(object_exists) { return Value(od(a[0]) != nullptr); }
FN(object_get_name) { ObjDef* o = od(a[0]); return Value(o ? o->name : std::string("<undefined>")); }
FN(object_get_parent) { ObjDef* o = od(a[0]); return Value(o ? (o->parent >= 0 ? o->parent : -100) : -100); }
FN(object_get_sprite) { ObjDef* o = od(a[0]); return Value(o ? o->sprite : -1); }
FN(object_is_ancestor) { int o = I(0), p = I(1); return Value(od(a[0]) && o != p && G.isA(G.objs[o].parent, p)); }
FN(asset_get_index) { auto it = G.assetIdx.find(S(0)); return Value(it == G.assetIdx.end() ? -1 : it->second); }
static const std::vector<std::string>* tagsOf(const Value& v, int type) { std::string nm; int k = v.isNum() ? v.ival() : -1; if (v.isStr()) nm = v.s->s; else if (k >= 0) switch (type) { case 0: if (k < (int)G.objs.size()) nm = G.objs[k].name; break; case 1: if (k < (int)G.sprites.size()) nm = G.sprites[k].name; break; case 2: if (k < (int)G.sounds.size()) nm = G.sounds[k].name; break; case 3: if (k < (int)G.rooms.size()) nm = G.rooms[k].name; break; case 6: if (k < (int)G.fonts.size()) nm = G.fonts[k].name; break; } auto it = G.tags.find(nm); return it == G.tags.end() ? nullptr : &it->second; }
FN(asset_get_tags) { ArrObj* r = newArr(); if (auto* t = tagsOf(a[0], n > 1 ? I(1) : 0)) for (auto& s : *t) r->v.push_back(Value(s)); return Value(r); }
FN(asset_has_tags) { auto* t = tagsOf(a[0], n > 2 ? I(2) : 0); if (!t) return Value(false); std::vector<std::string> q; if (a[1].isArr()) for (auto& v : a[1].a->v) q.push_back(v.str()); else q.push_back(S(1)); for (auto& s : q) if (std::find(t->begin(), t->end(), s) == t->end()) return Value(false); return Value(true); }
FN(tag_get_assets) { ArrObj* r = newArr(); std::string s = S(0); for (auto& e : G.tags) if (std::find(e.second.begin(), e.second.end(), s) != e.second.end()) r->v.push_back(Value(e.first)); return Value(r); }

// ---- mascaras
struct Mask { const Sprite* s = nullptr; const uint8_t* bits = nullptr; int stride = 0; double x, y, ix, iy, c, n; bool simple = true; };
static Mask maskFor(Inst* i) { Mask m; int k = G.maskOf(i); if (k < 0 || k >= (int)G.sprites.size()) return m; const Sprite& s = G.sprites[k]; m.s = &s; m.x = i->x; m.y = i->y; m.ix = i->xs ? 1.0 / i->xs : 0; m.iy = i->ys ? 1.0 / i->ys : 0; if (i->ang == 0) { m.c = 1; m.n = 0; } else { double r = i->ang * M_PI / 180; m.c = std::cos(r); m.n = std::sin(r); } m.simple = s.sep != 1 && (i->ang == 0 || s.sep == 0); m.stride = (s.w + 7) / 8;
    if (s.sep == 1) { if (!s.ownMask.empty()) m.bits = s.ownMask.data(); else if (s.nmask > 0) { int f = (int)i->img % s.nmask; if (f < 0) f = 0; m.bits = (s.entera.empty() ? &G.d.b[s.masks] : s.entera.data()) + (size_t)f * m.stride * s.h; } else m.simple = i->ang == 0; } return m; }
static inline int suelo(double d) { int k = (int)d; return k - (d < k); }   // floor sin llamar a la biblioteca
static inline bool hit(const Mask& m, double px, double py) { double dx = px - m.x, dy = py - m.y, u = (dx * m.c - dy * m.n) * m.ix + m.s->ox, v = (dx * m.n + dy * m.c) * m.iy + m.s->oy; int x = suelo(u), y = suelo(v); if (x < m.s->l || x > m.s->r || y < m.s->t || y > m.s->b || x < 0 || y < 0 || x >= m.s->w || y >= m.s->h) return false; return !m.bits || (m.bits[y * m.stride + (x >> 3)] & (0x80 >> (x & 7))); }
static bool hasMask(Inst* i) { int k = G.maskOf(i); return k >= 0 && k < (int)G.sprites.size(); }
// Distancia (en pixeles, la mayor de las dos direcciones) de cada punto de una mascara grande al pixel lleno mas cercano: una linea puede saltar esos
// pasos sin mirar, porque ninguno puede tocar nada. Solo mascaras del archivo del juego, que no cambian. Se calcula una vez por mascara.
static const uint8_t* lejania(const Mask& m) {
    if (!m.bits || !m.s->ownMask.empty() || m.s->w * m.s->h < 4096 || m.c != 1 || m.n != 0 || std::fabs(m.ix) != 1 || std::fabs(m.iy) != 1) return nullptr;
    static std::unordered_map<const uint8_t*, std::vector<uint8_t>> D; auto it = D.find(m.bits); if (it != D.end()) return it->second.data(); if (D.size() >= 12) D.clear();
    const int w = m.s->w, h = m.s->h; auto& d = D[m.bits]; d.assign((size_t)w * h, 255); auto lleno = [&](int x, int y) { return x >= m.s->l && x <= m.s->r && y >= m.s->t && y <= m.s->b && (m.bits[y * m.stride + (x >> 3)] & (0x80 >> (x & 7))); };
    auto mira = [&](int& v, int x, int y) { if (x >= 0 && y >= 0 && x < w && y < h) v = std::min(v, d[(size_t)y * w + x] + 1); };
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int v = 255; if (lleno(x, y)) v = 0; else { mira(v, x - 1, y); mira(v, x, y - 1); mira(v, x - 1, y - 1); mira(v, x + 1, y - 1); } d[(size_t)y * w + x] = (uint8_t)std::min(v, 255); }
    for (int y = h - 1; y >= 0; y--) for (int x = w - 1; x >= 0; x--) { int v = d[(size_t)y * w + x]; if (v) { mira(v, x + 1, y); mira(v, x, y + 1); mira(v, x + 1, y + 1); mira(v, x - 1, y + 1); } d[(size_t)y * w + x] = (uint8_t)std::min(v, 255); }
    return d.data();
}
// Mascara sin huecos dentro de su recuadro (paredes, cajas): no hace falta mirar sus bits. Solo mascaras del archivo del juego, que no cambian.
static bool maciza(const Mask& m) {
    if (!m.bits || !m.s->ownMask.empty()) return false;
    static std::unordered_map<const uint8_t*, bool> C; auto it = C.find(m.bits); if (it != C.end()) return it->second;
    const Sprite& s = *m.s; bool ok = true; for (int y = std::max(0, s.t); ok && y <= std::min(s.b, s.h - 1); y++) for (int x = std::max(0, s.l); x <= std::min(s.r, s.w - 1); x++) if (!(m.bits[y * m.stride + (x >> 3)] & (0x80 >> (x & 7)))) { ok = false; break; }
    return C[m.bits] = ok;
}
// n (<= 24) bits seguidos de una fila desde la columna u, el primero en el bit mas alto; paso -1 = dibujo reflejado
static inline uint32_t tramo(const uint8_t* f, int u, int n, int paso) {
    if (paso < 0) { uint32_t r = 0; for (int k = 0; k < n; k++) if (f[(u - k) >> 3] & (0x80 >> ((u - k) & 7))) r |= 0x80000000u >> k; return r; }
    const int o = u >> 3, d = u & 7, z = (d + n + 7) >> 3; uint32_t r = 0; for (int k = 0; k < z; k++) r |= (uint32_t)f[o + k] << (24 - 8 * k); return (r << d) & (0xFFFFFFFFu << (32 - n));
}
static bool pairHit(Inst* p, Inst* q) {
    const float *A = G.bbox(p), *B = G.bbox(q); if (!(A[0] < B[2] && A[2] > B[0] && A[1] < B[3] && A[3] > B[1])) return false;
    Mask m = maskFor(p), w = maskFor(q); if (!m.s || !w.s) return false; if (m.simple && w.simple) return true;
    int x0 = (int)std::max(A[0], B[0]), x1 = (int)std::min(A[2], B[2]), y0 = (int)std::max(A[1], B[1]), y1 = (int)std::min(A[3], B[3]);
    if ((m.simple || m.n == 0 && m.c == 1) && (w.simple || w.n == 0 && w.c == 1)) {
        // Sin giro la columna solo depende de x y la fila solo de y: se calculan una vez (mismas cuentas que hit). Recorrer pixel a pixel con hit
        // costaba unos 5 ms por fotograma en la Vita.
        if (x1 <= x0 || y1 <= y0) return false; const int n = x1 - x0; static std::vector<int> cm, cw; if ((int)cm.size() < n) { cm.resize(n); cw.resize(n); }
        auto cols = [&](const Mask& q, std::vector<int>& c, int& a, int& b) { a = n; b = 0; for (int k = 0; k < n; k++) { if (q.simple) { c[k] = 0; continue; } int u = suelo((x0 + k + 0.5 - q.x) * q.ix + q.s->ox); bool ok = u >= q.s->l && u <= q.s->r && u >= 0 && u < q.s->w; c[k] = ok ? u : -1; if (ok) { a = std::min(a, k); b = k + 1; } } if (q.simple) { a = 0; b = n; } };
        int a0, b0, a1, b1; cols(m, cm, a0, b0); cols(w, cw, a1, b1); const int a = std::max(a0, a1), b = std::min(b0, b1); if (a >= b) return false;
        auto fila = [](const Mask& q, int y, const uint8_t*& f) { f = nullptr; if (q.simple) return true; int v = suelo((y + 0.5 - q.y) * q.iy + q.s->oy); if (v < q.s->t || v > q.s->b || v < 0 || v >= q.s->h) return false; if (q.bits) f = q.bits + v * q.stride; return true; };
        const bool mm = maciza(m), mw = maciza(w);
        auto pasoDe = [&](const Mask& q, bool lleno, const std::vector<int>& c) { if (q.simple || lleno || !q.bits || b - a < 2) return 1; const int d = c[a + 1] - c[a]; if (d != 1 && d != -1) return 0; for (int k = a + 2; k < b; k++) if (c[k] - c[k - 1] != d) return 0; return d; };
        const int pm = pasoDe(m, mm, cm), pw = pasoDe(w, mw, cw);
        for (int y = y0; y < y1; y++) {
            const uint8_t *f, *g; if (!fila(m, y, f) || !fila(w, y, g)) continue;
            if (mm) f = nullptr; if (mw) g = nullptr; if (!f && !g) return true;
            const int *u = cm.data(), *v = cw.data();
            if (pm && pw) { for (int k = a; k < b; k += 24) { const int c = std::min(24, b - k); uint32_t r = f ? tramo(f, u[k], c, pm) : 0xFFFFFFFFu; if (r && g) r &= tramo(g, v[k], c, pw); if (r) return true; } continue; }
            for (int k = a; k < b; k++) { if (u[k] < 0 || v[k] < 0) continue; if ((!f || (f[u[k] >> 3] & (0x80 >> (u[k] & 7)))) && (!g || (g[v[k] >> 3] & (0x80 >> (v[k] & 7))))) return true; }
        }
        return false;
    }
    // Alguno esta girado. Se mira antes el lado sin girar (columna y fila ya calculadas) y el girado solo donde el otro tiene pixel, con las mismas
    // cuentas que hit pero con los productos por columna y por fila hechos una vez.
    if (x1 <= x0 || y1 <= y0) return false; const int n = x1 - x0; static std::vector<double> T; if ((int)T.size() < 4 * n) T.resize(4 * n);
    const Mask* L[2] = {&m, &w}; bool gir[2]; static std::vector<int> col; if ((int)col.size() < 2 * n) col.resize(2 * n);
    for (int j = 0; j < 2; j++) { const Mask& q = *L[j]; gir[j] = !q.simple && !(q.n == 0 && q.c == 1); if (q.simple) continue;
        for (int k = 0; k < n; k++) { const double dx = x0 + k + 0.5 - q.x; if (gir[j]) { T[2 * n * j + k] = dx * q.c; T[2 * n * j + n + k] = dx * q.n; } else { const int u = suelo(dx * q.ix + q.s->ox); col[n * j + k] = u >= q.s->l && u <= q.s->r && u >= 0 && u < q.s->w ? u : -1; } } }
    const int o0 = gir[0] ? 1 : 0, ord[2] = {o0, 1 - o0};   // primero el que no gira
    for (int y = y0; y < y1; y++) {
        const uint8_t* f[2] = {nullptr, nullptr}; double yn[2] = {}, yc[2] = {}; bool fuera = false;
        for (int j = 0; j < 2 && !fuera; j++) { const Mask& q = *L[j]; if (q.simple) continue; const double dy = y + 0.5 - q.y; if (gir[j]) { yn[j] = dy * q.n; yc[j] = dy * q.c; continue; }
            const int v = suelo(dy * q.iy + q.s->oy); if (v < q.s->t || v > q.s->b || v < 0 || v >= q.s->h) fuera = true; else if (q.bits) f[j] = q.bits + v * q.stride; }
        if (fuera) continue;
        for (int k = 0; k < n; k++) { bool ok = true;
            for (int i = 0; i < 2 && ok; i++) { const int j = ord[i]; const Mask& q = *L[j]; if (q.simple) continue;
                if (!gir[j]) { const int u = col[n * j + k]; ok = u >= 0 && (!f[j] || (f[j][u >> 3] & (0x80 >> (u & 7)))); continue; }
                const int u = suelo((T[2 * n * j + k] - yn[j]) * q.ix + q.s->ox); if (u < q.s->l || u > q.s->r || u < 0 || u >= q.s->w) { ok = false; continue; }
                const int v = suelo((T[2 * n * j + n + k] + yc[j]) * q.iy + q.s->oy); if (v < q.s->t || v > q.s->b || v < 0 || v >= q.s->h) { ok = false; continue; }
                ok = !q.bits || (q.bits[v * q.stride + (u >> 3)] & (0x80 >> (u & 7))); }
            if (ok) return true; }
    }
    return false;
}
struct Moved { Inst* i; float x, y; bool ok; float bb[4]; Moved(Inst* q, double nx, double ny) : i(q), x(q->x), y(q->y), ok(q->bbOk) { std::memcpy(bb, q->bb, sizeof bb); if ((float)nx != x || (float)ny != y) { q->x = (float)nx; q->y = (float)ny; q->bbOk = false; } } ~Moved() { i->x = x; i->y = y; i->bbOk = ok; std::memcpy(i->bb, bb, sizeof bb); } };
template <class F> static void meet(Ctx& c, const Value& t, double x, double y, F f) { Inst* s = self(c); if (!s || !hasMask(s)) return; Moved mv(s, x, y); G.bbox(s); each(t, c, [&](Inst* i) { return i != s && pairHit(s, i) && f(i); }); }
FN(place_meeting) { bool r = false; meet(c, a[2], N(0), N(1), [&](Inst*) { return r = true; }); return Value(r); }
FN(instance_place) { Inst* r = nullptr; meet(c, a[2], N(0), N(1), [&](Inst* i) { r = i; return true; }); return idOf(r); }
static Value toList(std::vector<Inst*>& l, const Value& list, bool ord, double x, double y) { if (ord) std::stable_sort(l.begin(), l.end(), [&](Inst* p, Inst* q) { return std::hypot(p->x - x, p->y - y) < std::hypot(q->x - x, q->y - y); }); if (auto* d = G.lists.get(list)) for (Inst* i : l) d->push_back(Value(i->id)); return Value((int)l.size()); }
FN(instance_place_list) { std::vector<Inst*> l; meet(c, a[2], N(0), N(1), [&](Inst* i) { l.push_back(i); return false; }); return toList(l, a[3], n > 4 && a[4].truthy(), N(0), N(1)); }
// formas: 0 rectangulo, 1 elipse, 2 linea
struct Shape { int k; double x0, y0, x1, y1; };
static bool inShape(const Shape& s, double x, double y) { if (s.k == 0) return x >= s.x0 && x <= s.x1 && y >= s.y0 && y <= s.y1; double rx = (s.x1 - s.x0) / 2, ry = (s.y1 - s.y0) / 2, dx = rx ? (x - (s.x0 + s.x1) / 2) / rx : 0, dy = ry ? (y - (s.y0 + s.y1) / 2) / ry : 0; return dx * dx + dy * dy <= 1; }
static bool shapeHit(const Shape& s, Inst* i, bool prec) {
    if (!hasMask(i)) return false; const float* b = G.bbox(i); double X0 = std::min(s.x0, s.x1), X1 = std::max(s.x0, s.x1), Y0 = std::min(s.y0, s.y1), Y1 = std::max(s.y0, s.y1);
    if (!(X0 < b[2] && X1 >= b[0] && Y0 < b[3] && Y1 >= b[1])) return false;
    Mask m = maskFor(i); bool px = !m.simple && (prec || m.s->sep == 2);
    if (s.k == 2) { double dx = s.x1 - s.x0, dy = s.y1 - s.y0, t0 = 0, t1 = 1; double p[4] = {-dx, dx, -dy, dy}, q[4] = {s.x0 - b[0], b[2] - s.x0, s.y0 - b[1], b[3] - s.y0}; for (int k = 0; k < 4; k++) { if (p[k] == 0) { if (q[k] < 0) return false; } else { double r = q[k] / p[k]; if (p[k] < 0) t0 = std::max(t0, r); else t1 = std::min(t1, r); } } if (t0 > t1) return false; if (!px) return true; int st = (int)std::ceil(std::max(std::fabs(dx), std::fabs(dy)) * (t1 - t0)) + 1; const uint8_t* lj = st > 16 ? lejania(m) : nullptr;
        for (int k = 0; k <= st; k++) { double t = t0 + (t1 - t0) * k / st; const double px = s.x0 + dx * t, py = s.y0 + dy * t; if (hit(m, px, py)) return true;
            if (lj) { const int x = suelo((px - m.x) * m.ix + m.s->ox), y = suelo((py - m.y) * m.iy + m.s->oy); if (x >= 0 && y >= 0 && x < m.s->w && y < m.s->h) { const int q = lj[(size_t)y * m.s->w + x]; if (q > 2) k += q - 2; } } }
        return false; }
    if (s.k == 1 && !px) { double cx = (X0 + X1) / 2, cy = (Y0 + Y1) / 2; return inShape(s, std::min(std::max(cx, (double)b[0]), (double)b[2]), std::min(std::max(cy, (double)b[1]), (double)b[3])); }
    if (!px) return true;
    if (X0 == X1 && Y0 == Y1) return hit(m, X0, Y0);
    for (int y = (int)std::max(std::floor(Y0), (double)b[1]); y <= std::min(Y1, (double)b[3] - 1); y++) for (int x = (int)std::max(std::floor(X0), (double)b[0]); x <= std::min(X1, (double)b[2] - 1); x++) if ((s.k == 0 || inShape(s, x + 0.5, y + 0.5)) && hit(m, x + 0.5, y + 0.5)) return true;
    return false;
}
static Value colOne(Ctx& c, Shape s, const Value& t, bool prec, bool notme) { Inst *r = nullptr, *me = self(c); each(t, c, [&](Inst* i) { if (notme && i == me) return false; if (shapeHit(s, i, prec)) { r = i; return true; } return false; }); return idOf(r); }
static Value colList(Ctx& c, Shape s, const Value& t, bool prec, bool notme, const Value& list, bool ord) { std::vector<Inst*> l; Inst* me = self(c); each(t, c, [&](Inst* i) { if (!(notme && i == me) && shapeHit(s, i, prec)) l.push_back(i); return false; }); return toList(l, list, ord, (s.x0 + s.x1) / 2, (s.y0 + s.y1) / 2); }
static Shape norm(int k, double x0, double y0, double x1, double y1) { if (k != 2) { if (x0 > x1) std::swap(x0, x1); if (y0 > y1) std::swap(y0, y1); } return Shape{k, x0, y0, x1, y1}; }
FN(collision_rectangle) { return colOne(c, norm(0, N(0), N(1), N(2), N(3)), a[4], a[5].truthy(), a[6].truthy()); }
FN(collision_ellipse) { return colOne(c, norm(1, N(0), N(1), N(2), N(3)), a[4], a[5].truthy(), a[6].truthy()); }
FN(collision_line) { return colOne(c, norm(2, N(0), N(1), N(2), N(3)), a[4], a[5].truthy(), a[6].truthy()); }
FN(collision_circle) { double r = N(2); return colOne(c, norm(1, N(0) - r, N(1) - r, N(0) + r, N(1) + r), a[3], a[4].truthy(), a[5].truthy()); }
FN(collision_point) { return colOne(c, Shape{0, N(0), N(1), N(0), N(1)}, a[2], a[3].truthy(), a[4].truthy()); }
FN(collision_rectangle_list) { return colList(c, norm(0, N(0), N(1), N(2), N(3)), a[4], a[5].truthy(), a[6].truthy(), a[7], a[8].truthy()); }
FN(collision_ellipse_list) { return colList(c, norm(1, N(0), N(1), N(2), N(3)), a[4], a[5].truthy(), a[6].truthy(), a[7], a[8].truthy()); }
FN(collision_line_list) { return colList(c, norm(2, N(0), N(1), N(2), N(3)), a[4], a[5].truthy(), a[6].truthy(), a[7], a[8].truthy()); }
FN(collision_circle_list) { double r = N(2); return colList(c, norm(1, N(0) - r, N(1) - r, N(0) + r, N(1) + r), a[3], a[4].truthy(), a[5].truthy(), a[6], a[7].truthy()); }
FN(position_meeting) { return Value(colOne(c, Shape{0, N(0), N(1), N(0), N(1)}, a[2], true, false).num() != -4); }
FN(instance_position) { return colOne(c, Shape{0, N(0), N(1), N(0), N(1)}, a[2], true, false); }
static double boxDist(const float* b, double x0, double y0, double x1, double y1) { double dx = std::max({0.0, b[0] - x1, x0 - (b[2] - 1)}), dy = std::max({0.0, b[1] - y1, y0 - (b[3] - 1)}); return std::hypot(dx, dy); }
// como el original: parte de 1000000, no cuenta a la propia instancia y nunca da -1 (Diavola busca sitio a sus estrellas mientras sea < 96: con -1 no acababa)
FN(distance_to_object) { Inst* s = self(c); double m = 1e6; if (!s) return Value(m); const float* q = G.bbox(s); each(a[0], c, [&](Inst* i) { if (i != s) m = std::min(m, boxDist(G.bbox(i), q[0], q[1], q[2] - 1, q[3] - 1)); return false; }); return Value(m); }
FN(distance_to_point) { Inst* s = self(c); return Value(s ? boxDist(G.bbox(s), N(0), N(1), N(0), N(1)) : 0); }

// ---- capas
FN(layer_get_id) { LayerRt* l = G.layer(a[0]); return Value(l ? l->id : -1); }
FN(layer_exists) { return Value(G.layer(a[0]) != nullptr); }
FN(layer_get_depth) { LayerRt* l = G.layer(a[0]); return Value(l ? l->depth : 0); }
FN(layer_depth) { if (LayerRt* l = G.layer(a[0])) { l->depth = N(1); for (Inst* i : G.insts) if (i->layer == l->id) i->depth = l->depth; G.orderDirty = true; } return Value(); }
FN(layer_get_x) { LayerRt* l = G.layer(a[0]); return Value(l ? (double)l->x : 0); }
FN(layer_get_y) { LayerRt* l = G.layer(a[0]); return Value(l ? (double)l->y : 0); }
FN(layer_x) { if (LayerRt* l = G.layer(a[0])) l->x = (float)N(1); return Value(); }
FN(layer_y) { if (LayerRt* l = G.layer(a[0])) l->y = (float)N(1); return Value(); }
FN(layer_hspeed) { if (LayerRt* l = G.layer(a[0])) l->hs = (float)N(1); return Value(); }
FN(layer_vspeed) { if (LayerRt* l = G.layer(a[0])) l->vs = (float)N(1); return Value(); }
FN(layer_set_visible) { if (LayerRt* l = G.layer(a[0])) l->visible = a[1].truthy(); return Value(); }
FN(layer_create) { auto l = std::make_unique<LayerRt>(); l->id = G.nextLayer++; l->depth = N(0); l->type = 2; l->name = n > 1 ? S(1) : "_layer_" + std::to_string(l->id); int id = l->id; G.layers.push_back(std::move(l)); G.orderDirty = true; return Value(id); }
FN(layer_background_get_id) { LayerRt* l = G.layer(a[0]); return Value(l && l->type == 1 ? l->bg.id : -1); }
static BgEl* bg(const Value& v) { if (v.isNum()) for (auto& l : G.layers) if (l->type == 1 && l->bg.id == v.ival()) return &l->bg; return nullptr; }
FN(layer_background_get_sprite) { BgEl* b = bg(a[0]); return Value(b ? b->sprite : -1); }
FN(layer_background_get_index) { BgEl* b = bg(a[0]); return Value(b ? (double)b->frame : 0); }
FN(layer_background_sprite) { if (BgEl* b = bg(a[0])) b->sprite = I(1); return Value(); }
FN(layer_background_index) { if (BgEl* b = bg(a[0])) b->frame = (float)N(1); return Value(); }
FN(layer_background_speed) { if (BgEl* b = bg(a[0])) b->spd = (float)N(1); return Value(); }
FN(layer_background_visible) { if (BgEl* b = bg(a[0])) b->visible = a[1].truthy(); return Value(); }
// Secuencias: sin reproductor todavia; se dan por terminadas para que el juego siga
FN(layer_sequence_create) { logf("[secuencia] %d omitida\n", I(3)); return Value(900000); }
FN(layer_sequence_destroy) { return Value(); }
FN(layer_sequence_is_finished) { return Value(true); }

// ---- camaras y vistas
FN(camera_create_view) { auto* m = new Camera(); m->x = N(0); m->y = N(1); m->w = N(2); m->h = N(3); m->ang = N(4); int k = G.cams.add(m); if ((int)G.cams.v.size() > 64) for (int q = 0; q < (int)G.cams.v.size(); q++) { bool use = q == k; for (int z : G.viewCam) use |= z == q; if (!use) G.cams.del(q); } return Value(k); }
#define CAMG(f, m) FN(f) { Camera* k = G.cams.get(a[0]); return Value(k ? k->m : 0.0); }
CAMG(camera_get_view_x, x) CAMG(camera_get_view_y, y) CAMG(camera_get_view_width, w) CAMG(camera_get_view_height, h)
FN(camera_set_view_pos) { if (Camera* k = G.cams.get(a[0])) { k->x = N(1); k->y = N(2); } return Value(); }
FN(camera_set_view_size) { if (Camera* k = G.cams.get(a[0])) { k->w = N(1); k->h = N(2); } return Value(); }
FN(view_set_camera) { if (I(0) >= 0 && I(0) < 8) G.viewCam[I(0)] = I(1); return Value(); }
FN(view_set_visible) { if (I(0) >= 0 && I(0) < 8) G.viewVis[I(0)] = a[1].truthy(); return Value(); }
FN(view_set_wport) { return Value(); }
FN(view_set_hport) { return Value(); }

// ---- salas y juego
FN(room_goto) { G.gotoRoom(I(0)); return Value(); }
FN(room_goto_next) { G.gotoRoom(G.room + 1); return Value(); }
FN(room_restart) { G.gotoRoom(G.room); return Value(); }
FN(room_exists) { return Value(a[0].isNum() && I(0) >= 0 && I(0) < (int)G.rooms.size()); }
FN(room_get_name) { return Value(I(0) >= 0 && I(0) < (int)G.rooms.size() ? G.rooms[I(0)].name : std::string("<undefined>")); }
FN(room_set_persistent) { G.roomPersist[I(0)] = a[1].truthy(); if (!a[1].truthy()) { auto it = G.saved.find(I(0)); if (it != G.saved.end()) { for (Inst* i : it->second.insts) Value::drop(V_OBJ, i); G.saved.erase(it); } } return Value(); }
// Cada piso duplica 600-800 salas y casi ninguna se visita: la copia apunta su base y se rellena al entrar (parseRoom). Copiarlas enteras gastaba
// megas de RAM por piso que no volvian nunca.
FN(room_duplicate) {
    int k = I(0); if (k < 0 || k >= (int)G.rooms.size()) return Value(-1); RoomDef& b = G.rooms[k]; G.parseRoom(b); RoomDef r;
    r.name = "_duplicada_" + std::to_string(G.rooms.size()); r.w = b.w; r.h = b.h; r.persistent = b.persistent; r.cc = b.cc; r.off = b.off;
    if (b.base < 0) { r.base = k; r.vacia = b.insts.empty(); r.id0 = G.nextId; G.nextId += (int)b.insts.size(); b.copiada = true; }
    else { r.parsed = true; r.insts = b.insts; r.layers = b.layers; r.order = b.order; for (auto& i : r.insts) { int o = i.id; i.id = G.nextId++; for (auto& l : r.layers) for (int& q : l.insts) if (q == o) q = i.id; } }
    G.assetIdx[r.name] = (int)G.rooms.size(); G.rooms.push_back(std::move(r)); return Value((int)G.rooms.size() - 1);
}
FN(room_instance_clear) {
    int k = I(0); if (k < 0 || k >= (int)G.rooms.size()) return Value(); RoomDef& r = G.rooms[k];
    if (r.base >= 0) { std::vector<RoomInst>().swap(r.insts); std::vector<LayerDef>().swap(r.layers); r.parsed = false; r.vacia = true; return Value(); }
    if (r.copiada) for (auto& q : G.rooms) if (q.base == k) G.parseRoom(q);   // sus copias se quedan con lo que habia
    G.parseRoom(r); r.insts.clear(); return Value();
}
FN(game_end) { G.ended = true; return Value(); }
FN(game_restart) { G.restart = true; return Value(); }
FN(game_get_speed) { return Value(I(0) == 0 ? G.gameSpeed : 1000000 / G.gameSpeed); }
FN(game_set_speed) { G.gameSpeed = I(1) == 0 ? N(0) : 1000000 / N(0); return Value(); }

// ---- caminos
struct Path { std::vector<std::pair<double, double>> p; double len() const { double l = 0; for (size_t k = 1; k < p.size(); k++) l += std::hypot(p[k].first - p[k - 1].first, p[k].second - p[k - 1].second); return l; } };
static Pool<Path> gPaths; struct Follow { int path; double pos, spd; }; static std::unordered_map<int, Follow> gFollow;
FN(path_add) { return Value(gPaths.add(new Path())); }
FN(path_exists) { return Value(gPaths.get(a[0]) != nullptr); }
FN(path_delete) { gPaths.del(I(0)); return Value(); }
FN(path_get_length) { Path* p = gPaths.get(a[0]); return Value(p ? p->len() : 0); }
FN(path_get_number) { Path* p = gPaths.get(a[0]); return Value(p ? (int)p->p.size() : 0); }
FN(path_start) { if (Inst* i = self(c)) gFollow[i->id] = Follow{I(0), 0, N(1)}; return Value(); }
FN(path_end) { if (Inst* i = self(c)) gFollow.erase(i->id); return Value(); }
void stepPaths() { for (auto it = gFollow.begin(); it != gFollow.end();) { auto f = G.byId.find(it->first); Path* p = gPaths.get(it->second.path); if (f == G.byId.end() || !p || p->p.size() < 2) { it = gFollow.erase(it); continue; } Inst* i = f->second; if (!i->active) { ++it; continue; } Follow& w = it->second; w.pos += w.spd; double r = w.pos; size_t k = 1; for (; k < p->p.size(); k++) { double l = std::hypot(p->p[k].first - p->p[k - 1].first, p->p[k].second - p->p[k - 1].second); if (r <= l || k + 1 == p->p.size()) { double t = l > 0 ? std::min(1.0, r / l) : 1; i->x = (float)(p->p[k - 1].first + (p->p[k].first - p->p[k - 1].first) * t); i->y = (float)(p->p[k - 1].second + (p->p[k].second - p->p[k - 1].second) * t); i->bbOk = false; break; } r -= l; } if (w.pos >= p->len()) it = gFollow.erase(it); else ++it; } }
std::vector<std::pair<double, double>> pathPoints(int k) { Path* p = gPaths.get(k); return p ? p->p : std::vector<std::pair<double, double>>(); }
struct MpGrid { double l, t, cw, ch; int w, h; std::vector<uint8_t> b; }; static Pool<MpGrid> gMp;
FN(mp_grid_create) { auto* g = new MpGrid{N(0), N(1), N(4), N(5), std::max(1, I(2)), std::max(1, I(3)), {}}; g->b.resize((size_t)g->w * g->h); return Value(gMp.add(g)); }
FN(mp_grid_destroy) { gMp.del(I(0)); return Value(); }
FN(mp_grid_clear_all) { if (auto* g = gMp.get(a[0])) std::fill(g->b.begin(), g->b.end(), 0); return Value(); }
static void mpRect(MpGrid* g, double x0, double y0, double x1, double y1, uint8_t v) { if (x0 > x1) std::swap(x0, x1); if (y0 > y1) std::swap(y0, y1); int a = std::max(0, (int)std::floor((x0 - g->l) / g->cw)), b = std::min(g->w - 1, (int)std::floor((x1 - g->l) / g->cw)), c = std::max(0, (int)std::floor((y0 - g->t) / g->ch)), d = std::min(g->h - 1, (int)std::floor((y1 - g->t) / g->ch)); for (int y = c; y <= d; y++) for (int x = a; x <= b; x++) g->b[(size_t)y * g->w + x] = v; }
FN(mp_grid_clear_rectangle) { if (auto* g = gMp.get(a[0])) mpRect(g, N(1), N(2), N(3), N(4), 0); return Value(); }
FN(mp_grid_add_rectangle) { if (auto* g = gMp.get(a[0])) mpRect(g, N(1), N(2), N(3), N(4), 1); return Value(); }
FN(mp_grid_add_instances) { if (auto* g = gMp.get(a[0])) each(a[1], c, [&](Inst* i) { const float* b = G.bbox(i); mpRect(g, b[0], b[1], b[2] - 1, b[3] - 1, 1); return false; }); return Value(); }
FN(mp_grid_draw) { return Value(); }
FN(mp_grid_path) {   // anchura primero con diagonales, como GameMaker
    auto* g = gMp.get(a[0]); Path* p = gPaths.get(a[1]); if (!g || !p) return Value(false); auto cx = [&](double x) { return (int)std::floor((x - g->l) / g->cw); }; auto cy = [&](double y) { return (int)std::floor((y - g->t) / g->ch); };
    int x0 = cx(N(2)), y0 = cy(N(3)), x1 = cx(N(4)), y1 = cy(N(5)); bool diag = a[6].truthy(); auto in = [&](int x, int y) { return x >= 0 && y >= 0 && x < g->w && y < g->h && !g->b[(size_t)y * g->w + x]; }; if (!in(x0, y0) || !in(x1, y1)) return Value(false);
    // rutas ya calculadas, por casilla de salida y de llegada; se tiran si la rejilla cambia
    static std::vector<uint8_t> foto; static int fw = 0; static std::unordered_map<uint64_t, std::vector<int>> R; if (fw != g->w || foto != g->b || R.size() > 512) { foto = g->b; fw = g->w; R.clear(); }
    const uint64_t cl = ((uint64_t)(uint32_t)(y0 * g->w + x0) << 32 | (uint32_t)(y1 * g->w + x1)) << 1 | (diag ? 1u : 0u);
    auto pon = [&](const std::vector<int>& r) { if (r.empty()) return Value(false); p->p.clear(); p->p.push_back({N(2), N(3)}); for (size_t k = r.size() - 1; k-- > 1;) p->p.push_back({g->l + (r[k] % g->w + 0.5) * g->cw, g->t + (r[k] / g->w + 0.5) * g->ch}); p->p.push_back({N(4), N(5)}); return Value(true); };
    if (auto it = R.find(cl); it != R.end()) return pon(it->second);
    static std::vector<int> d, pr; d.assign(g->b.size(), INT32_MAX); pr.assign(g->b.size(), -1); typedef std::pair<int, int> P; std::priority_queue<P, std::vector<P>, std::greater<P>> q; int s = y0 * g->w + x0, e = y1 * g->w + x1; d[s] = 0; q.push({0, s}); static const int dx[] = {1, -1, 0, 0, 1, 1, -1, -1}, dy[] = {0, 0, 1, -1, 1, -1, 1, -1};
    while (!q.empty()) { auto [w, k] = q.top(); q.pop(); if (w > d[k]) continue; if (k == e) break; int x = k % g->w, y = k / g->w; for (int z = 0; z < (diag ? 8 : 4); z++) { int nx = x + dx[z], ny = y + dy[z]; if (!in(nx, ny) || (z > 3 && (!in(nx, y) || !in(x, ny)))) continue; int nw = w + (z > 3 ? 14 : 10), nk = ny * g->w + nx; if (nw < d[nk]) { d[nk] = nw; pr[nk] = k; q.push({nw, nk}); } } }
    std::vector<int>& r = R[cl]; if (d[e] != INT32_MAX) for (int k = e; k >= 0; k = pr[k]) r.push_back(k); return pon(r);
}

// ---- entrada
static bool anyK(const bool* k) { for (int q = 8; q < 256; q++) if (k[q]) return true; return false; }
static bool kb(const bool* k, int q) { if (q == 1) return anyK(k); if (q == 0) return !anyK(k); return q > 0 && q < 256 && k[q]; }
FN(keyboard_check) { return Value(kb(G.in.key, I(0))); }
FN(keyboard_check_pressed) { return Value(kb(G.in.keyP, I(0))); }
FN(keyboard_check_released) { return Value(kb(G.in.keyR, I(0))); }
static bool mb(const bool* k, int q) { if (q == -1) return k[1] || k[2] || k[3]; return q >= 1 && q <= 3 && k[q]; }
FN(mouse_check_button) { return Value(mb(G.in.mb, I(0))); }
FN(mouse_check_button_pressed) { return Value(mb(G.in.mbP, I(0))); }
FN(mouse_check_button_released) { return Value(mb(G.in.mbR, I(0))); }
FN(mouse_wheel_up) { return Value(G.in.wheel > 0); }
FN(mouse_wheel_down) { return Value(G.in.wheel < 0); }
FN(window_mouse_get_x) { return Value(std::floor(G.in.mx)); }
FN(window_mouse_get_y) { return Value(std::floor(G.in.my)); }
FN(window_mouse_set) { return Value(); }
static int gp(const Value* a, int n) { int b = I(1) - 32769; return I(0) == 0 && G.in.pad && b >= 0 && b < 16 ? b : -1; }
FN(gamepad_is_supported) { return Value(true); }
FN(gamepad_get_device_count) { return Value(4); }
FN(gamepad_is_connected) { return Value(I(0) == 0 && G.in.pad); }
FN(gamepad_get_description) { return Value(I(0) == 0 && G.in.pad ? "PS Vita" : ""); }
FN(gamepad_get_mapping) { return Value(""); }
FN(gamepad_set_axis_deadzone) { if (I(0) == 0) { float m = (float)std::max(0.0, std::min(1.0, N(1))); if (m != G.in.margen) logf("[mando] margen de las palancas: %.2f\n", m); G.in.margen = m; } return Value(); }
FN(gamepad_set_vibration) { return Value(); }
FN(gamepad_set_color) { return Value(); }
FN(gamepad_button_check) { int b = gp(a, n); return Value(b >= 0 && G.in.gp[b]); }
FN(gamepad_button_check_pressed) { int b = gp(a, n); return Value(b >= 0 && G.in.gpP[b]); }
FN(gamepad_button_check_released) { int b = gp(a, n); return Value(b >= 0 && G.in.gpR[b]); }
FN(gamepad_button_value) { int b = gp(a, n); return Value(b >= 0 && G.in.gp[b] ? 1 : 0); }
FN(gamepad_axis_value) { int k = I(1) - 32785; return Value(I(0) == 0 && G.in.pad && k >= 0 && k < 4 ? (double)G.in.eje(k) : 0.0); }

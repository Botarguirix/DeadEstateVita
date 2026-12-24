// Particulas de GameMaker: tipos, sistemas y emisores. Con su propio azar, para no alterar el del juego.
#include "rt.h"
#include "gfx.h"
#define N(k) (k < n ? a[k].num() : 0.0)
#define NF(k) ((float)N(k))
#define I(k) (k < n ? a[k].ival() : 0)
void sprDrawId(int id, double img, float x, float y, float xs, float ys, float ang, uint32_t col, float al); uint32_t mixCol(uint32_t p, uint32_t q, double t);
static uint32_t gR = 0x2545F491u; static float rf() { gR ^= gR << 13; gR ^= gR >> 17; gR ^= gR << 5; return (gR & 0xFFFFFF) / 16777216.f; } static float rr(float p, float q) { return p + (q - p) * rf(); }
struct R4 { float lo = 0, hi = 0, inc = 0, wig = 0; };
struct PType { int spr = -1, shape = 0; bool anim = false, stretch = false, rnd = false; R4 sx{1, 1}, sy{1, 1}; bool split = false; float xs = 1, ys = 1; R4 ang; bool rel = false; R4 spd, dir; float grav = 0, gdir = 270; int l0 = 100, l1 = 100; int cmode = 0; uint32_t c[3] = {0xFFFFFF, 0xFFFFFF, 0xFFFFFF}; float cr[6] = {}; float al[3] = {1, 1, 1}; bool add = false; int stepN = 0, stepT = -1, deathN = 0, deathT = -1; };
struct Part { int type; float x, y, spd, dir, ang, sx, sy; int life, age; uint32_t col; float img, wob; };
struct Emit { bool on = true; float x0 = 0, x1 = 0, y0 = 0, y1 = 0; int shape = 0, dist = 0, type = -1, num = 0; };
struct PSys { std::vector<Part> p; std::vector<std::unique_ptr<Emit>> e; double depth = 0; float x = 0, y = 0; bool upd = true, drw = true, oldNew = true; };
static Pool<PType> T; static Pool<PSys> P;
extern bool gCompleto; static uint32_t gSalta = 0;   // recorte: con mas de 32 particulas en un sistema nace una de cada dos, con mas de 64 una de cada cuatro, y nunca pasan de 96
static void spawn(PSys& s, float x, float y, int t, int num, uint32_t col, bool hasCol) { PType* p = T.get(t); if (!p) return; if (s.p.size() > 4000) return; for (int k = 0; k < num; k++) { if (!gCompleto) { const size_t v = s.p.size(); if (v >= 96) return; if (v > 32 && (++gSalta & (v > 64 ? 3 : 1))) continue; } Part q; q.type = t; q.x = x; q.y = y; q.spd = rr(p->spd.lo, p->spd.hi); q.dir = rr(p->dir.lo, p->dir.hi); q.ang = rr(p->ang.lo, p->ang.hi); q.sx = rr(p->sx.lo, p->sx.hi); q.sy = p->split ? rr(p->sy.lo, p->sy.hi) : q.sx; q.life = std::max(1, (int)rr((float)p->l0, (float)p->l1 + 0.999f)); q.age = 0; q.wob = rf();
        q.col = p->c[0]; if (p->cmode == 4) { float r[3]; for (int z = 0; z < 3; z++) r[z] = rr(p->cr[z * 2], p->cr[z * 2 + 1]); Value v[3] = {Value(r[0]), Value(r[1]), Value(r[2])}; static Fn f = findFn("make_color_hsv"); Ctx c{nullptr, nullptr}; q.col = (uint32_t)f(c, v, 3).toI64(); } else if (p->cmode == 5) { q.col = 0; for (int z = 0; z < 3; z++) q.col |= (uint32_t)rr(p->cr[z * 2], p->cr[z * 2 + 1]) << (8 * z); } else if (p->cmode == 6) q.col = mixCol(p->c[0], p->c[1], rf()); if (hasCol) q.col = col;
        q.img = 0; if (p->rnd && p->spr >= 0 && p->spr < (int)G.sprites.size()) q.img = std::floor(rf() * std::max<size_t>(1, G.sprites[p->spr].frames.size())); s.p.push_back(q); } }
static float dist(int d) { float r = rf(); if (d == 1) { r = (rf() + rf() + rf()) / 3; } else if (d == 2) { r = (rf() + rf() + rf()) / 3; r = r < .5f ? r + .5f : r - .5f; } return r; }
static void burst(PSys& s, Emit& e, int t, int num) { if (num < 0) { if (rf() * -num >= 1) return; num = 1; } for (int k = 0; k < num; k++) { float u = dist(e.dist), v = dist(e.dist); if (e.shape == 1) { for (int z = 0; z < 20 && (u - .5f) * (u - .5f) + (v - .5f) * (v - .5f) > .25f; z++) { u = dist(e.dist); v = dist(e.dist); } } else if (e.shape == 2) { for (int z = 0; z < 20 && std::fabs(u - .5f) + std::fabs(v - .5f) > .5f; z++) { u = dist(e.dist); v = dist(e.dist); } } else if (e.shape == 3) v = u; spawn(s, e.x0 + (e.x1 - e.x0) * u, e.y0 + (e.y1 - e.y0) * v, t, 1, 0, false); } }
static float wig(const Part& q, float w) { if (w == 0) return 0; float t = std::fmod(q.age * 0.25f + q.wob * 4, 4.f); return w * (t < 1 ? t : t < 3 ? 2 - t : t - 4); }
static void update(PSys& s) {
    for (size_t k = 0; k < s.p.size(); k++) { PType* t = T.get(s.p[k].type); if (!t) { s.p[k].age = s.p[k].life + 1; continue; } Part q = s.p[k]; q.age++; if (q.age >= q.life) { s.p[k].age = q.life + 1; if (t->deathN && t->deathT >= 0) { int m = t->deathN; if (m < 0) m = rf() * -m < 1 ? 1 : 0; spawn(s, q.x, q.y, t->deathT, m, 0, false); } continue; }
        if (t->stepN && t->stepT >= 0) { int m = t->stepN; if (m < 0) m = rf() * -m < 1 ? 1 : 0; spawn(s, q.x, q.y, t->stepT, m, 0, false); }
        q.spd = std::max(0.f, q.spd + t->spd.inc); q.dir += t->dir.inc; q.ang += t->ang.inc; q.sx = std::max(0.f, q.sx + t->sx.inc); q.sy = t->split ? std::max(0.f, q.sy + t->sy.inc) : q.sx;
        if (t->grav != 0) { float r = q.dir * (float)M_PI / 180, g = t->gdir * (float)M_PI / 180, vx = q.spd * std::cos(r) + t->grav * std::cos(g), vy = -q.spd * std::sin(r) - t->grav * std::sin(g); q.spd = std::hypot(vx, vy); if (q.spd > 0) q.dir = std::atan2(-vy, vx) * 180 / (float)M_PI; }
        float sp = q.spd + wig(q, t->spd.wig), d = (q.dir + wig(q, t->dir.wig)) * (float)M_PI / 180; q.x += sp * std::cos(d); q.y -= sp * std::sin(d); s.p[k] = q; }
    s.p.erase(std::remove_if(s.p.begin(), s.p.end(), [](const Part& q) { return q.age > q.life; }), s.p.end());
    for (auto& e : s.e) if (e && e->num && e->type >= 0) burst(s, *e, e->type, e->num);
}
#include "mods.h"
void pintaDiferido(); int sprPagina(int id, double img);
static void drawSys(PSys& s) { if (!mods::particulas()) return; if (!gfx::surfaceTarget()) pintaDiferido();
    // recorte: se pintan seguidas las que comparten mezcla y pagina de textura (el humo y el fuego estan repartidos en dos y alternarlas costaba ~150 lotes)
    static std::vector<std::pair<int, int>> ord; bool add = false; int m = (int)s.p.size(); const bool grupo = !gCompleto && m > 1; if (grupo) { ord.clear(); for (int j = 0; j < m; j++) { const Part& q = s.p[s.oldNew ? j : m - 1 - j]; const PType* t = T.get(q.type); int k = -2; if (t && t->spr >= 0 && t->spr < (int)G.sprites.size()) { double im = q.img; const int nf = (int)std::max(G.sprites[t->spr].frames.size(), G.sprites[t->spr].dyn.size()); if (t->anim && nf) im += t->stretch ? std::floor((float)q.age / q.life * nf) : q.age; k = sprPagina(t->spr, im); } ord.push_back({t && t->add ? k + (1 << 20) : k, j}); } std::sort(ord.begin(), ord.end()); }
    for (int w0 = 0; w0 < m; w0++) { const int j = grupo ? ord[w0].second : w0; const Part& q = s.p[s.oldNew ? j : m - 1 - j]; PType* t = T.get(q.type); if (!t) continue; float f = (float)q.age / q.life; float al = f < .5f ? t->al[0] + (t->al[1] - t->al[0]) * f * 2 : t->al[1] + (t->al[2] - t->al[1]) * (f - .5f) * 2; uint32_t c = q.col; if (t->cmode == 2) c = mixCol(t->c[0], t->c[1], f); else if (t->cmode == 3) c = f < .5f ? mixCol(t->c[0], t->c[1], f * 2) : mixCol(t->c[1], t->c[2], (f - .5f) * 2);
        if (al <= 0) continue; if (t->add != add) { add = t->add; gfx::setBlend(add ? 1 : 0); }
        float sc = wig(q, t->sx.wig), xs = (q.sx + sc) * t->xs, ys = (q.sy + (t->split ? wig(q, t->sy.wig) : sc)) * t->ys, an = q.ang + wig(q, t->ang.wig) + (t->rel ? q.dir : 0);
        if (t->spr >= 0 && t->spr < (int)G.sprites.size()) { double im = q.img; int nf = (int)std::max(G.sprites[t->spr].frames.size(), G.sprites[t->spr].dyn.size()); if (t->anim && nf) im += t->stretch ? std::floor(f * nf) : q.age; sprDrawId(t->spr, im, q.x + s.x, q.y + s.y, xs, ys, an, c, std::min(1.f, al)); }
        else { float w = t->shape == 0 ? .5f : 32, h = t->shape == 0 ? .5f : t->shape == 3 ? 2.f : 16; float cs = std::cos(an * (float)M_PI / 180), sn = std::sin(an * (float)M_PI / 180), px[4] = {-w * xs, w * xs, w * xs, -w * xs}, py[4] = {-h * ys, -h * ys, h * ys, h * ys}, xy[8], uv[8] = {}; for (int k = 0; k < 4; k++) { xy[k * 2] = q.x + s.x + px[k] * cs + py[k] * sn; xy[k * 2 + 1] = q.y + s.y - px[k] * sn + py[k] * cs; } uint32_t cc[4] = {c, c, c, c}; gfx::quad(-1, xy, uv, cc, std::min(1.f, al)); } }
    if (add) gfx::setBlend(0);
}
void updateParticles() { for (auto& s : P.v) if (s && s->upd) update(*s); }
// sistemas con hi > profundidad >= lo (de mas lejos a mas cerca)
void drawPartSystems(double hi, double lo) { static std::vector<PSys*> l; l.clear(); for (auto& s : P.v) if (s && s->drw && !s->p.empty() && s->depth < hi && s->depth >= lo) l.push_back(s.get()); std::stable_sort(l.begin(), l.end(), [](PSys* p, PSys* q) { return p->depth > q->depth; }); for (PSys* s : l) drawSys(*s); }
#define TY PType* t = T.get(a[0]); if (!t) return Value()
FN(part_type_create) { return Value(T.add(new PType())); }
FN(part_type_exists) { return Value(T.get(a[0]) != nullptr); }
FN(part_type_destroy) { T.del(I(0)); return Value(); }
FN(part_type_clear) { TY; *t = PType(); return Value(); }
FN(part_type_sprite) { TY; t->spr = I(1); t->anim = a[2].truthy(); t->stretch = a[3].truthy(); t->rnd = a[4].truthy(); return Value(); }
FN(part_type_shape) { TY; t->shape = I(1); t->spr = -1; return Value(); }
FN(part_type_size) { TY; t->sx = R4{NF(1), NF(2), NF(3), NF(4)}; t->split = false; return Value(); }
FN(part_type_size_x) { TY; if (!t->split) t->sy = t->sx; t->split = true; t->sx = R4{NF(1), NF(2), NF(3), NF(4)}; return Value(); }
FN(part_type_size_y) { TY; t->split = true; t->sy = R4{NF(1), NF(2), NF(3), NF(4)}; return Value(); }
FN(part_type_scale) { TY; t->xs = NF(1); t->ys = NF(2); return Value(); }
FN(part_type_orientation) { TY; t->ang = R4{NF(1), NF(2), NF(3), NF(4)}; t->rel = a[5].truthy(); return Value(); }
FN(part_type_speed) { TY; t->spd = R4{NF(1), NF(2), NF(3), NF(4)}; return Value(); }
FN(part_type_direction) { TY; t->dir = R4{NF(1), NF(2), NF(3), NF(4)}; return Value(); }
FN(part_type_gravity) { TY; t->grav = NF(1); t->gdir = NF(2); return Value(); }
FN(part_type_life) { TY; t->l0 = I(1); t->l1 = I(2); return Value(); }
static Value cset(Value* a, int m, int mode) { TY; t->cmode = mode; for (int k = 0; k < m; k++) t->c[k] = (uint32_t)a[k + 1].toI64() & 0xFFFFFF; return Value(); }
FN(part_type_color1) { return cset(a, 1, 1); }
FN(part_type_color2) { return cset(a, 2, 2); }
FN(part_type_color3) { return cset(a, 3, 3); }
FN(part_type_color_mix) { return cset(a, 2, 6); }
FN(part_type_color_hsv) { TY; t->cmode = 4; for (int k = 0; k < 6; k++) t->cr[k] = NF(k + 1); return Value(); }
FN(part_type_color_rgb) { TY; t->cmode = 5; for (int k = 0; k < 6; k++) t->cr[k] = NF(k + 1); return Value(); }
ALIAS(part_type_colour1, part_type_color1); ALIAS(part_type_colour2, part_type_color2); ALIAS(part_type_colour3, part_type_color3); ALIAS(part_type_colour_hsv, part_type_color_hsv);
FN(part_type_alpha1) { TY; t->al[0] = t->al[1] = t->al[2] = NF(1); return Value(); }
FN(part_type_alpha2) { TY; t->al[0] = NF(1); t->al[2] = NF(2); t->al[1] = (t->al[0] + t->al[2]) / 2; return Value(); }
FN(part_type_alpha3) { TY; for (int k = 0; k < 3; k++) t->al[k] = NF(k + 1); return Value(); }
FN(part_type_blend) { TY; t->add = a[1].truthy(); return Value(); }
FN(part_type_step) { TY; t->stepN = I(1); t->stepT = I(2); return Value(); }
FN(part_type_death) { TY; t->deathN = I(1); t->deathT = I(2); return Value(); }
#define PS PSys* s = P.get(a[0]); if (!s) return Value()
FN(part_system_create) { return Value(P.add(new PSys())); }
FN(part_system_exists) { return Value(P.get(a[0]) != nullptr); }
FN(part_system_destroy) { P.del(I(0)); return Value(); }
FN(part_system_clear) { PS; s->p.clear(); return Value(); }
FN(part_system_depth) { PS; s->depth = N(1); return Value(); }
FN(part_system_position) { PS; s->x = NF(1); s->y = NF(2); return Value(); }
FN(part_system_automatic_draw) { PS; s->drw = a[1].truthy(); return Value(); }
FN(part_system_automatic_update) { PS; s->upd = a[1].truthy(); return Value(); }
FN(part_system_draw_order) { PS; s->oldNew = a[1].truthy(); return Value(); }
bool sinFrasco();
FN(part_system_drawit) { if (sinFrasco()) return Value(); PS; drawSys(*s); return Value(); }
FN(part_system_update) { PS; update(*s); return Value(); }
FN(part_particles_create) { PS; spawn(*s, NF(1), NF(2), I(3), I(4), 0, false); return Value(); }
FN(part_particles_create_color) { PS; spawn(*s, NF(1), NF(2), I(3), I(5), I(4) & 0xFFFFFF, true); return Value(); }
FN(part_particles_clear) { PS; s->p.clear(); return Value(); }
FN(part_particles_count) { PSys* s = P.get(a[0]); return Value(s ? (int)s->p.size() : 0); }
static Emit* em(PSys* s, int k) { return k >= 0 && k < (int)s->e.size() ? s->e[k].get() : nullptr; }
FN(part_emitter_create) { PSys* s = P.get(a[0]); if (!s) return Value(-1); s->e.emplace_back(new Emit()); return Value((int)s->e.size() - 1); }
FN(part_emitter_exists) { PSys* s = P.get(a[0]); return Value(s && em(s, I(1))); }
FN(part_emitter_destroy) { PS; if (em(s, I(1))) s->e[I(1)].reset(); return Value(); }
FN(part_emitter_region) { PS; if (Emit* e = em(s, I(1))) { e->x0 = NF(2); e->x1 = NF(3); e->y0 = NF(4); e->y1 = NF(5); e->shape = I(6); e->dist = I(7); } return Value(); }
FN(part_emitter_stream) { PS; if (Emit* e = em(s, I(1))) { e->type = I(2); e->num = I(3); } return Value(); }
FN(part_emitter_burst) { PS; if (Emit* e = em(s, I(1))) burst(*s, *e, I(2), I(3)); return Value(); }
FN(part_emitter_clear) { PS; if (Emit* e = em(s, I(1))) *e = Emit(); return Value(); }

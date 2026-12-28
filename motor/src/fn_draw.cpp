// Dibujo: sprites, texto, primitivas, superficies, shaders, estado de la GPU y el frame completo (Game::draw).
#include "rt.h"
#include "video.h"
#include "gfx.h"
#include "mods.h"
#define N(k) (k < n ? a[k].num() : 0.0)
#define NF(k) ((float)N(k))
#define I(k) (k < n ? a[k].ival() : 0)
#define S(k) cadRef(a[k])
static uint32_t gCol = 0xFFFFFF, gFogCol = 0; static float gAlpha = 1; int gFont = -1; static int gHal = 0, gVal = 0; static bool gFog = false; static int gUser = -1, gFogSh = -1; static float gFogLast[3] = {-1, -1, -1};
static bool gMaskC[4] = {true, true, true, true}, gFilter = false; static int gPrec = 24;
static std::vector<int> gShader;   // indice del juego -> programa (-2: sin compilar)
extern int gShaderEsPc;
#define SHD(...) #__VA_ARGS__
// La imagen de la app no se pinta en la pantalla hasta que alguien mas dibuje en ella (el HUD) o acabe el fotograma: asi la pantalla se abre
// una sola vez, en vez de abrirla, saltar a las superficies del HUD y volver a cargarla.
static struct { bool on = false; int src = 0; float w, h, x, y, xs, ys; gfx::Estado e; } gDif; void pintaDiferido();
static inline void antes() { if (gDif.on && !gfx::surfaceTarget()) pintaDiferido(); }
static void st() { antes();   // estado pendiente antes de dibujar: la niebla del juego es un tinte plano (silueta)
    if (gUser >= 0) return;
    if (!gFog) { if (gfx::shaderCurrent() != -1) gfx::shaderSet(-1); return; }
    if (gFogSh == -1) { std::string log; gFogSh = gfx::shaderCreate(SHD(attribute vec3 in_Position; attribute vec4 in_Colour; attribute vec2 in_TextureCoord; varying vec2 v_vTexcoord; varying vec4 v_vColour; uniform mat4 gm_Matrices[5]; void main() { gl_Position = gm_Matrices[4] * vec4(in_Position.x, in_Position.y, in_Position.z, 1.0); v_vColour = in_Colour; v_vTexcoord = in_TextureCoord; }),
#ifdef __vita__
        "precision mediump float; "
#endif
        SHD(varying vec2 v_vTexcoord; varying vec4 v_vColour; uniform sampler2D gm_BaseTexture; uniform vec3 fogc; void main() { gl_FragColor = vec4(fogc, texture2D(gm_BaseTexture, v_vTexcoord).a * v_vColour.a); }), log); if (gFogSh < 0) { logf("[shader] silueta: %s\n", log.c_str()); gFogSh = -2; } }
    if (gFogSh < 0) return;
    gfx::shaderSet(gFogSh); float c[3] = {(gFogCol & 255) / 255.f, (gFogCol >> 8 & 255) / 255.f, (gFogCol >> 16 & 255) / 255.f}; gfx::shaderUniformF(gfx::shaderUniform(gFogSh, "fogc"), c, 3);
}
// ---- superficies: el juego ve numeros positivos; gfx usa manejadores <= -1000
static int sh(const Value& v) { int k = v.isNum() ? v.ival() : -1; return k > 0 ? 1 - k - 1000 : 0; }
static int sid(int h) { return h <= -1000 ? 1 - (h + 1000) : -1; }

// ---- sprites
static Sprite* spr(const Value& v) { int k = v.isNum() ? v.ival() : -1; return k >= 0 && k < (int)G.sprites.size() && G.sprites[k].alive ? &G.sprites[k] : nullptr; }
static int nfr(const Sprite& s) { return (int)std::max(s.frames.size(), s.dyn.size()); }
struct Fr { int tex; float u, v, sw, sh, tx, ty, tw, th; };
static bool frameOf(const Sprite& s, double img, Fr& f) { int c = nfr(s); if (!c) return false; int k = (int)std::floor(img); if (k < 0 || k >= c) { k %= c; if (k < 0) k += c; }
    if (!s.dyn.empty()) { f = Fr{s.dyn[k], 0, 0, (float)s.w, (float)s.h, 0, 0, (float)s.w, (float)s.h}; return true; }
    int t = s.frames[k]; if (t < 0 || t >= (int)G.tpag.size()) return false; const TPag& p = G.tpag[t]; f = Fr{p.page, (float)p.sx, (float)p.sy, (float)p.sw, (float)p.sh, (float)p.tx, (float)p.ty, (float)p.tw, (float)p.th}; return true; }
static void put(const Fr& f, float x, float y, float l, float t, float r, float b, float u0, float v0, float u1, float v1, float ang, const uint32_t c[4], float al) {   // l..b: rectangulo local ya escalado
    if (al <= 0 && gUser < 0) return; st(); float xy[8];
    if (ang == 0) { xy[0] = x + l; xy[1] = y + t; xy[2] = x + r; xy[3] = y + t; xy[4] = x + r; xy[5] = y + b; xy[6] = x + l; xy[7] = y + b; }
    else { static float ua = 0, cs = 1, sn = 0; if (ang != ua) { ua = ang; cs = (float)std::cos(ang * M_PI / 180); sn = (float)std::sin(ang * M_PI / 180); } float px[4] = {l, r, r, l}, py[4] = {t, t, b, b}; for (int k = 0; k < 4; k++) { xy[k * 2] = x + px[k] * cs + py[k] * sn; xy[k * 2 + 1] = y - px[k] * sn + py[k] * cs; } }
    float uv[8] = {u0, v0, u1, v0, u1, v1, u0, v1}; gfx::quad(f.tex, xy, uv, c, al);
}
static void sprDraw(const Sprite& s, double img, float x, float y, float xs, float ys, float ang, uint32_t col, float al) { Fr f; if (!frameOf(s, img, f)) return; uint32_t c[4] = {col, col, col, col}; put(f, x, y, (f.tx - s.ox) * xs, (f.ty - s.oy) * ys, (f.tx - s.ox + f.tw) * xs, (f.ty - s.oy + f.th) * ys, f.u, f.v, f.u + f.sw, f.v + f.sh, ang, c, al); }
int sprPagina(int id, double img) { Fr f; return id >= 0 && id < (int)G.sprites.size() && G.sprites[id].alive && frameOf(G.sprites[id], img, f) ? f.tex : -1; }
void sprDrawId(int id, double img, float x, float y, float xs, float ys, float ang, uint32_t col, float al) { if (id >= 0 && id < (int)G.sprites.size() && G.sprites[id].alive) sprDraw(G.sprites[id], img, x, y, xs, ys, ang, col, al); }
static void sprPart(const Sprite& s, double img, float l, float t, float w, float h, float x, float y, float xs, float ys, uint32_t col, float al) { Fr f; if (!frameOf(s, img, f)) return; float L = std::max(l, f.tx), T = std::max(t, f.ty), R = std::min(l + w, f.tx + f.tw), B = std::min(t + h, f.ty + f.th); if (L >= R || T >= B) return; float qx = f.sw / f.tw, qy = f.sh / f.th; uint32_t c[4] = {col, col, col, col}; put(f, x, y, (L - l) * xs, (T - t) * ys, (R - l) * xs, (B - t) * ys, f.u + (L - f.tx) * qx, f.v + (T - f.ty) * qy, f.u + (R - f.tx) * qx, f.v + (B - f.ty) * qy, 0, c, al); }
void drawInst(Inst* i) { if (i->sprite >= 0 && i->sprite < (int)G.sprites.size()) sprDraw(G.sprites[i->sprite], i->img, i->x, i->y, i->xs, i->ys, i->ang, i->blend, i->alpha); }
static double self_img(Ctx& c, double v) { return v < 0 && c.self && c.self->kind == O_INST ? ((Inst*)c.self)->img : v; }
FN(draw_self) { if (c.self && c.self->kind == O_INST) drawInst((Inst*)c.self); return Value(); }
FN(draw_sprite) { if (Sprite* s = spr(a[0])) sprDraw(*s, self_img(c, N(1)), NF(2), NF(3), 1, 1, 0, 0xFFFFFF, gAlpha); return Value(); }
FN(draw_sprite_ext) { if (Sprite* s = spr(a[0])) sprDraw(*s, self_img(c, N(1)), NF(2), NF(3), NF(4), NF(5), NF(6), I(7) & 0xFFFFFF, NF(8)); return Value(); }
static void stretched(Sprite* s, double img, float x, float y, float w, float h, uint32_t col, float al) { if (!s || !s->w || !s->h) return; float xs = w / s->w, ys = h / s->h; sprDraw(*s, img, x + s->ox * xs, y + s->oy * ys, xs, ys, 0, col, al); }
FN(draw_sprite_stretched) { stretched(spr(a[0]), self_img(c, N(1)), NF(2), NF(3), NF(4), NF(5), 0xFFFFFF, gAlpha); return Value(); }
FN(draw_sprite_stretched_ext) { stretched(spr(a[0]), self_img(c, N(1)), NF(2), NF(3), NF(4), NF(5), I(6) & 0xFFFFFF, NF(7)); return Value(); }
FN(draw_sprite_pos) { Sprite* s = spr(a[0]); Fr f; if (s && frameOf(*s, self_img(c, N(1)), f)) { st(); float xy[8]; for (int k = 0; k < 8; k++) xy[k] = NF(2 + k); float uv[8] = {f.u, f.v, f.u + f.sw, f.v, f.u + f.sw, f.v + f.sh, f.u, f.v + f.sh}; uint32_t q[4] = {0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF}; gfx::quad(f.tex, xy, uv, q, NF(10)); } return Value(); }
FN(draw_sprite_part) { if (Sprite* s = spr(a[0])) sprPart(*s, self_img(c, N(1)), NF(2), NF(3), NF(4), NF(5), NF(6), NF(7), 1, 1, 0xFFFFFF, gAlpha); return Value(); }
FN(draw_sprite_part_ext) { if (Sprite* s = spr(a[0])) sprPart(*s, self_img(c, N(1)), NF(2), NF(3), NF(4), NF(5), NF(6), NF(7), NF(8), NF(9), I(10) & 0xFFFFFF, NF(11)); return Value(); }
static void tiled(const Sprite& s, double img, float x, float y, float xs, float ys, uint32_t col, float al, bool h = true, bool v = true) {
    double r[4]; if (!gfx::cameraRect(r)) { r[0] = r[1] = 0; r[2] = G.guiW; r[3] = G.guiH; } float w = std::fabs(s.w * xs), ht = std::fabs(s.h * ys); if (w < 1 || ht < 1) return; x -= s.ox * xs; y -= s.oy * ys;
    float x0 = h ? x + std::floor((float)(r[0] - x) / w) * w : x, y0 = v ? y + std::floor((float)(r[1] - y) / ht) * ht : y;
    for (float yy = y0; yy < r[3]; yy += ht) { for (float xx = x0; xx < r[2]; xx += w) { sprDraw(s, img, xx + s.ox * xs, yy + s.oy * ys, xs, ys, 0, col, al); if (!h) break; } if (!v) break; }
}
FN(draw_sprite_tiled) { if (Sprite* s = spr(a[0])) tiled(*s, self_img(c, N(1)), NF(2), NF(3), 1, 1, 0xFFFFFF, gAlpha); return Value(); }
FN(draw_sprite_tiled_ext) { if (Sprite* s = spr(a[0])) tiled(*s, self_img(c, N(1)), NF(2), NF(3), NF(4), NF(5), I(6) & 0xFFFFFF, NF(7)); return Value(); }
FN(sprite_exists) { return Value(spr(a[0]) != nullptr); }
FN(sprite_get_name) { Sprite* s = spr(a[0]); return Value(s ? s->name : std::string("<undefined>")); }
#define SPG(f, e) FN(f) { Sprite* s = spr(a[0]); return Value(s ? (double)(e) : 0.0); }
SPG(sprite_get_width, s->w) SPG(sprite_get_height, s->h) SPG(sprite_get_xoffset, s->ox) SPG(sprite_get_yoffset, s->oy) SPG(sprite_get_number, nfr(*s)) SPG(sprite_get_speed, s->speed) SPG(sprite_get_speed_type, s->speedType)
SPG(sprite_get_bbox_left, s->l) SPG(sprite_get_bbox_right, s->r) SPG(sprite_get_bbox_top, s->t) SPG(sprite_get_bbox_bottom, s->b)
FN(sprite_set_offset) { if (Sprite* s = spr(a[0])) { s->ox = I(1); s->oy = I(2); for (Inst* i : G.insts) i->bbOk = false; } return Value(); }
FN(sprite_set_speed) { if (Sprite* s = spr(a[0])) { s->speed = NF(1); s->speedType = I(2); } return Value(); }
FN(sprite_set_live) { return Value(); }
FN(sprite_collision_mask) { if (Sprite* s = spr(a[0])) { s->bboxMode = I(2); s->ownMask.clear(); if (I(2) == 1) { s->l = s->t = 0; s->r = s->w - 1; s->b = s->h - 1; } else if (I(2) == 2 || I(2) == 0) { s->l = I(3); s->t = I(4); s->r = std::min(s->w - 1, I(5)); s->b = std::min(s->h - 1, I(6)); } s->sep = 2 ; for (Inst* i : G.insts) i->bbOk = false; } return Value(); }
FN(sprite_duplicate) { Sprite* s = spr(a[0]); if (!s) return Value(-1); Sprite q = *s; q.name += "_copia"; G.sprites.push_back(std::move(q)); return Value((int)G.sprites.size() - 1); }
FN(sprite_delete) { Sprite* s = spr(a[0]); if (!s) return Value(false); for (int t : s->dyn) { bool used = false; for (auto& q : G.sprites) if (&q != s && q.alive && std::find(q.dyn.begin(), q.dyn.end(), t) != q.dyn.end()) used = true; if (!used) gfx::freeDynamic(t); } s->dyn.clear(); s->alive = false; return Value(true); }
static int snap(const Value* a, int n) { int h = sh(a[0]), w = I(3), ht = I(4), sw, shh; if (!gfx::surfaceSize(h, sw, shh) || w < 1 || ht < 1) return -1; std::vector<unsigned char> px; if (!gfx::surfaceRead(h, I(1), I(2), w, ht, px)) return -1; return gfx::createDynamic(px.data(), w, ht, false); }
FN(sprite_create_from_surface) { int t = snap(a, n); if (t > -1000) return Value(-1); Sprite s; s.name = "_superficie_" + std::to_string(G.sprites.size()); s.w = I(3); s.h = I(4); s.l = s.t = 0; s.r = s.w - 1; s.b = s.h - 1; s.bboxMode = 1; s.sep = 0; s.ox = I(7); s.oy = I(8); s.speed = 1; s.speedType = 1; s.dyn.push_back(t); for (size_t k = 0; k < G.sprites.size(); k++) if (!G.sprites[k].alive) { G.sprites[k] = std::move(s); return Value((int)k); } G.sprites.push_back(std::move(s)); return Value((int)G.sprites.size() - 1); }
// El juego de PC pinta siempre los botones de Xbox. Aqui cada icono pasa a ser el de la Vita, con los dibujos que ya trae el juego: los de PlayStation
// y, para L y R, los de Switch. Lo que el juego llama LB y RB son las mitades izquierda y derecha del tactil: esos dos los dibuja el motor.
void iconosVita() {
    static const char* par[][2] = {{"sprGPXboxA", "sprDualShockCross"}, {"sprGPXboxB", "sprDualShockCircle"}, {"sprGPXboxX", "sprDualShockSquare"}, {"sprGPXboxY", "sprDualShockTriangle"}, {"sprGPXboxLT", "sprGPSwitchLB"}, {"sprGPXboxRT", "sprGPSwitchRB"}};
    auto de = [](const char* n) -> Sprite* { auto it = G.assetIdx.find(n); return it != G.assetIdx.end() && it->second >= 0 && it->second < (int)G.sprites.size() && G.sprites[it->second].name == n ? &G.sprites[it->second] : nullptr; };
    int hechos = 0; for (auto& p : par) { Sprite *a = de(p[0]), *b = de(p[1]); if (!a || !b) continue; Sprite c = *b; c.name = p[0]; *a = std::move(c); hechos++; if (Fr f; frameOf(*a, 0, f) && f.tex >= 0) gfx::preload(f.tex); }
    const int w = 19, h = 12; for (int lado = 0; lado < 2; lado++) {
        Sprite* s = de(lado ? "sprGPXboxRB" : "sprGPXboxLB"); if (!s) continue; std::vector<unsigned char> px((size_t)w * h * 4, 0);
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            const bool ex = x == 0 || x == w - 1, ey = y == 0 || y == h - 1; if (ex && ey) continue; const bool lleno = lado ? x > w / 2 : x < w / 2; unsigned char* q = &px[((size_t)y * w + x) * 4];
            if (ex || ey || lleno) q[0] = q[1] = q[2] = 255; else { q[0] = 13; q[1] = 11; q[2] = 45; } q[3] = 255; }
        const int t = gfx::createDynamic(px.data(), w, h, false); if (t > -1000) continue;
        Sprite c; c.name = s->name; c.w = w; c.h = h; c.l = c.t = 0; c.r = w - 1; c.b = h - 1; c.bboxMode = 1; c.sep = 0; c.ox = w / 2; c.oy = h / 2; c.speed = 1; c.speedType = 1; c.dyn.push_back(t); *s = std::move(c); hechos++;
    }
    logf("[iconos] %d de 8 botones con el dibujo de la Vita\n", hechos);
}
FN(sprite_add_from_surface) { if (Sprite* s = spr(a[0])) if (!s->dyn.empty()) { int t = snap(a + 1, n - 1); if (t <= -1000) s->dyn.push_back(t); } return Value(); }
FN(sprite_add) { logf("[sprite_add] %s\n", S(0).c_str()); return Value(-1); }
static void texDim(int t, float& w, float& h) { int x = 1, y = 1; if (t <= -1000) { if (!gfx::surfaceSize(t, x, y)) gfx::texSize(t, x, y); } else if (t >= 0 && t < (int)G.pageSize.size()) { x = G.pageSize[t].first; y = G.pageSize[t].second; } w = (float)std::max(1, x); h = (float)std::max(1, y); }
FN(sprite_get_texture) { Sprite* s = spr(a[0]); Fr f; return Value(s && frameOf(*s, N(1), f) ? f.tex : -1); }
FN(sprite_get_uvs) { ArrObj* r = newArr(8); for (auto& v : r->v) v = Value(0); Sprite* s = spr(a[0]); Fr f; if (s && frameOf(*s, N(1), f)) { float w, h; texDim(f.tex, w, h); double q[8] = {f.u / w, f.v / h, (f.u + f.sw) / w, (f.v + f.sh) / h, f.tx, f.ty, f.tw / s->w, f.th / s->h}; for (int k = 0; k < 8; k++) r->v[k] = Value(q[k]); } return Value(r); }
FN(texture_get_texel_width) { float w, h; texDim(I(0), w, h); return Value(1.0 / w); }
FN(texture_get_texel_height) { float w, h; texDim(I(0), w, h); return Value(1.0 / h); }
FN(texture_prefetch) { return Value(0); }
FN(texture_flush) { return Value(0); }
FN(texture_is_ready) { return Value(true); }
FN(texturegroup_get_status) { return Value(3); }

// ---- color y estado
FN(draw_set_color) { gCol = (uint32_t)a[0].toI64() & 0xFFFFFF; return Value(); }
ALIAS(draw_set_colour, draw_set_color);
FN(draw_get_color) { return Value(gCol); }
ALIAS(draw_get_colour, draw_get_color);
FN(draw_set_alpha) { gAlpha = std::min(1.f, std::max(0.f, NF(0))); return Value(); }
FN(draw_get_alpha) { return Value((double)gAlpha); }
FN(draw_set_font) { gFont = I(0); return Value(); }
FN(draw_get_font) { return Value(gFont); }
FN(draw_set_halign) { gHal = I(0); return Value(); }
FN(draw_set_valign) { gVal = I(0); return Value(); }
FN(draw_get_halign) { return Value(gHal); }
FN(draw_get_valign) { return Value(gVal); }
FN(draw_set_circle_precision) { gPrec = std::min(64, std::max(4, I(0))); return Value(); }
FN(draw_clear) { antes(); gfx::clearAlpha(I(0) & 0xFFFFFF, 1); return Value(); }
FN(draw_clear_alpha) { antes(); gfx::clearAlpha((uint32_t)a[0].toI64() & 0xFFFFFF, NF(1)); return Value(); }
static Value rgb(double r, double g, double b) { auto q = [](double v) { return (uint32_t)std::min(255.0, std::max(0.0, v)); }; return Value(q(r) | q(g) << 8 | q(b) << 16); }
FN(make_color_rgb) { return rgb(N(0), N(1), N(2)); }
ALIAS(make_colour_rgb, make_color_rgb);
FN(make_color_hsv) { double h = std::fmod(N(0), 256) / 255 * 6, s = std::min(255.0, std::max(0.0, N(1))) / 255, v = std::min(255.0, std::max(0.0, N(2))); if (h < 0) h += 6; int i = (int)h; double f = h - i, p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f)); switch (i % 6) { case 0: return rgb(v, t, p); case 1: return rgb(q, v, p); case 2: return rgb(p, v, t); case 3: return rgb(p, q, v); case 4: return rgb(t, p, v); } return rgb(v, p, q); }
ALIAS(make_colour_hsv, make_color_hsv);
static void hsv(uint32_t c, double& h, double& s, double& v) { double r = c & 255, g = c >> 8 & 255, b = c >> 16 & 255, m = std::min({r, g, b}); v = std::max({r, g, b}); double d = v - m; s = v > 0 ? d / v * 255 : 0; if (d == 0) h = 0; else if (v == r) h = (g - b) / d; else if (v == g) h = 2 + (b - r) / d; else h = 4 + (r - g) / d; if (h < 0) h += 6; h = h / 6 * 255; }
FN(color_get_red) { return Value((int)(a[0].toI64() & 255)); }
FN(color_get_green) { return Value((int)(a[0].toI64() >> 8 & 255)); }
FN(color_get_blue) { return Value((int)(a[0].toI64() >> 16 & 255)); }
ALIAS(colour_get_red, color_get_red); ALIAS(colour_get_green, color_get_green); ALIAS(colour_get_blue, color_get_blue);
FN(color_get_hue) { double h, s, v; hsv((uint32_t)a[0].toI64(), h, s, v); return Value(std::floor(h)); }
FN(color_get_saturation) { double h, s, v; hsv((uint32_t)a[0].toI64(), h, s, v); return Value(std::floor(s)); }
FN(color_get_value) { double h, s, v; hsv((uint32_t)a[0].toI64(), h, s, v); return Value(std::floor(v)); }
uint32_t mixCol(uint32_t p, uint32_t q, double t) { uint32_t r = 0; for (int k = 0; k < 24; k += 8) { double v = (p >> k & 255) * (1 - t) + (q >> k & 255) * t; r |= (uint32_t)std::min(255.0, std::max(0.0, v)) << k; } return r; }
FN(merge_color) { return Value(mixCol((uint32_t)a[0].toI64(), (uint32_t)a[1].toI64(), N(2))); }
ALIAS(merge_colour, merge_color);
FN(gpu_set_blendmode) { gfx::setBlend(I(0)); return Value(); }
FN(gpu_set_blendmode_ext) { gfx::setBlendExt(I(0), I(1)); return Value(); }
FN(gpu_set_blendmode_ext_sepalpha) { gfx::setBlendExt(I(0), I(1)); return Value(); }
FN(gpu_set_blendenable) { return Value(); }
FN(gpu_set_alphatestenable) { return Value(); }
FN(gpu_set_colorwriteenable) { if (a[0].isArr()) { for (int k = 0; k < 4 && k < (int)a[0].a->v.size(); k++) gMaskC[k] = a[0].a->v[k].truthy(); } else for (int k = 0; k < 4; k++) gMaskC[k] = a[k].truthy(); gfx::colorMask(gMaskC[0], gMaskC[1], gMaskC[2], gMaskC[3]); return Value(); }
FN(gpu_get_colorwriteenable) { ArrObj* r = newArr(4); for (int k = 0; k < 4; k++) r->v[k] = Value(gMaskC[k]); return Value(r); }
FN(gpu_set_texfilter) { gFilter = a[0].truthy(); gfx::setFilter(gFilter); return Value(); }
FN(gpu_get_texfilter) { return Value(gFilter); }
FN(gpu_set_texrepeat) { gfx::setRepeat(a[0].truthy()); return Value(); }
FN(gpu_set_fog) { if (n == 1 && a[0].isArr()) { gFog = a[0].a->v[0].truthy(); gFogCol = (uint32_t)a[0].a->v[1].toI64() & 0xFFFFFF; } else { gFog = a[0].truthy(); gFogCol = (uint32_t)a[1].toI64() & 0xFFFFFF; } return Value(); }
FN(gpu_get_fog) { ArrObj* r = newArr(4); r->v[0] = Value(gFog); r->v[1] = Value(gFogCol); r->v[2] = Value(0); r->v[3] = Value(1); return Value(r); }

// ---- primitivas
static void solid(int cnt, const float* xy, const uint32_t* col, float al) { if (al <= 0) return; st(); static std::vector<float> A; A.assign(cnt, al); gfx::tris(-1, cnt, xy, nullptr, col, A.data()); }
static void rect(float x0, float y0, float x1, float y1, const uint32_t c[4], float al) { if (al <= 0) return; st(); float xy[8] = {x0, y0, x1, y0, x1, y1, x0, y1}, uv[8] = {}; gfx::quad(-1, xy, uv, c, al); }
static void ln(float x0, float y0, float x1, float y1, uint32_t c0, uint32_t c1, float w) { if (gAlpha <= 0) return; st(); float dx = x1 - x0, dy = y1 - y0, l = std::hypot(dx, dy); if (w <= 1) { if (dy == 0) { if (x1 < x0) { std::swap(x0, x1); std::swap(c0, c1); } uint32_t c[4] = {c0, c1, c1, c0}; rect(x0, y0, x1 + 1, y0 + 1, c, gAlpha); return; } if (dx == 0) { if (y1 < y0) { std::swap(y0, y1); std::swap(c0, c1); } uint32_t c[4] = {c0, c0, c1, c1}; rect(x0, y0, x0 + 1, y1 + 1, c, gAlpha); return; } x0 += .5f; y0 += .5f; x1 += .5f; y1 += .5f; w = 1; }
    if (l == 0) return; float nx = -dy / l * w / 2, ny = dx / l * w / 2; float xy[8] = {x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny}, uv[8] = {}; uint32_t c[4] = {c0, c1, c1, c0}; gfx::quad(-1, xy, uv, c, gAlpha); }
FN(draw_line) { ln(NF(0), NF(1), NF(2), NF(3), gCol, gCol, 1); return Value(); }
FN(draw_line_color) { ln(NF(0), NF(1), NF(2), NF(3), I(4) & 0xFFFFFF, I(5) & 0xFFFFFF, 1); return Value(); }
FN(draw_line_width) { ln(NF(0), NF(1), NF(2), NF(3), gCol, gCol, NF(4)); return Value(); }
FN(draw_line_width_color) { ln(NF(0), NF(1), NF(2), NF(3), I(5) & 0xFFFFFF, I(6) & 0xFFFFFF, NF(4)); return Value(); }
static void rectangle(float x0, float y0, float x1, float y1, const uint32_t c[4], bool out) { if (x0 > x1) std::swap(x0, x1); if (y0 > y1) std::swap(y0, y1); if (!out) { rect(x0, y0, x1 + 1, y1 + 1, c, gAlpha); return; } ln(x0, y0, x1, y0, c[0], c[1], 1); if (y1 > y0) ln(x0, y1, x1, y1, c[3], c[2], 1); if (y1 - y0 > 1) { ln(x0, y0 + 1, x0, y1 - 1, c[0], c[3], 1); if (x1 > x0) ln(x1, y0 + 1, x1, y1 - 1, c[1], c[2], 1); } }
FN(draw_rectangle) { uint32_t q[4] = {gCol, gCol, gCol, gCol}; rectangle(NF(0), NF(1), NF(2), NF(3), q, a[4].truthy()); return Value(); }
FN(draw_rectangle_color) { uint32_t q[4]; for (int k = 0; k < 4; k++) q[k] = I(4 + k) & 0xFFFFFF; rectangle(NF(0), NF(1), NF(2), NF(3), q, a[8].truthy()); return Value(); }
ALIAS(draw_rectangle_colour, draw_rectangle_color);
static void ellipse(float cx, float cy, float rx, float ry, uint32_t c0, uint32_t c1, bool out) { int P = gPrec; if (out) { for (int k = 0; k < P; k++) { double p = 2 * M_PI * k / P, q = 2 * M_PI * (k + 1) / P; ln(cx + rx * (float)std::cos(p), cy + ry * (float)std::sin(p), cx + rx * (float)std::cos(q), cy + ry * (float)std::sin(q), c1, c1, 1.01f); } return; } static std::vector<float> xy; static std::vector<uint32_t> c; xy.clear(); c.clear(); for (int k = 0; k < P; k++) { double p = 2 * M_PI * k / P, q = 2 * M_PI * (k + 1) / P; float v[6] = {cx, cy, cx + rx * (float)std::cos(p), cy + ry * (float)std::sin(p), cx + rx * (float)std::cos(q), cy + ry * (float)std::sin(q)}; xy.insert(xy.end(), v, v + 6); c.push_back(c0); c.push_back(c1); c.push_back(c1); } solid(P * 3, xy.data(), c.data(), gAlpha); }
FN(draw_circle) { ellipse(NF(0), NF(1), NF(2), NF(2), gCol, gCol, a[3].truthy()); return Value(); }
FN(draw_circle_color) { ellipse(NF(0), NF(1), NF(2), NF(2), I(3) & 0xFFFFFF, I(4) & 0xFFFFFF, a[5].truthy()); return Value(); }
ALIAS(draw_circle_colour, draw_circle_color);
FN(draw_ellipse) { ellipse((NF(0) + NF(2)) / 2, (NF(1) + NF(3)) / 2, std::fabs(NF(2) - NF(0)) / 2, std::fabs(NF(3) - NF(1)) / 2, gCol, gCol, a[4].truthy()); return Value(); }
FN(draw_ellipse_color) { ellipse((NF(0) + NF(2)) / 2, (NF(1) + NF(3)) / 2, std::fabs(NF(2) - NF(0)) / 2, std::fabs(NF(3) - NF(1)) / 2, I(4) & 0xFFFFFF, I(5) & 0xFFFFFF, a[6].truthy()); return Value(); }
static void roundr(float x0, float y0, float x1, float y1, float rx, float ry, bool out) { if (x0 > x1) std::swap(x0, x1); if (y0 > y1) std::swap(y0, y1); x1++; y1++; rx = std::min(rx / 2, (x1 - x0) / 2); ry = std::min(ry / 2, (y1 - y0) / 2); static std::vector<float> p; p.clear(); const float cx[4] = {x1 - rx, x0 + rx, x0 + rx, x1 - rx}, cy[4] = {y1 - ry, y1 - ry, y0 + ry, y0 + ry}; for (int q = 0; q < 4; q++) for (int k = 0; k <= 6; k++) { double t = (q + k / 6.0) * M_PI / 2; p.push_back(cx[q] + rx * (float)std::cos(t)); p.push_back(cy[q] + ry * (float)std::sin(t)); } int m = (int)p.size() / 2; if (out) { for (int k = 0; k < m; k++) { int j = (k + 1) % m; ln(p[k * 2], p[k * 2 + 1], p[j * 2], p[j * 2 + 1], gCol, gCol, 1.01f); } return; } static std::vector<float> xy; xy.clear(); float mx = (x0 + x1) / 2, my = (y0 + y1) / 2; for (int k = 0; k < m; k++) { int j = (k + 1) % m; float v[6] = {mx, my, p[k * 2], p[k * 2 + 1], p[j * 2], p[j * 2 + 1]}; xy.insert(xy.end(), v, v + 6); } std::vector<uint32_t> c(m * 3, gCol); solid(m * 3, xy.data(), c.data(), gAlpha); }
FN(draw_roundrect) { roundr(NF(0), NF(1), NF(2), NF(3), 10, 10, a[4].truthy()); return Value(); }
FN(draw_roundrect_ext) { roundr(NF(0), NF(1), NF(2), NF(3), NF(4), NF(5), a[6].truthy()); return Value(); }
FN(draw_roundrect_color) { uint32_t g = gCol; gCol = I(4) & 0xFFFFFF; roundr(NF(0), NF(1), NF(2), NF(3), 10, 10, a[6].truthy()); gCol = g; return Value(); }
static void tri(const float* p, const uint32_t* c, bool out) { if (out) { for (int k = 0; k < 3; k++) { int j = (k + 1) % 3; ln(p[k * 2], p[k * 2 + 1], p[j * 2], p[j * 2 + 1], c[k], c[j], 1.01f); } } else solid(3, p, c, gAlpha); }
FN(draw_triangle) { float p[6]; for (int k = 0; k < 6; k++) p[k] = NF(k); uint32_t q[3] = {gCol, gCol, gCol}; tri(p, q, a[6].truthy()); return Value(); }
FN(draw_triangle_color) { float p[6]; for (int k = 0; k < 6; k++) p[k] = NF(k); uint32_t q[3]; for (int k = 0; k < 3; k++) q[k] = I(6 + k) & 0xFFFFFF; tri(p, q, a[9].truthy()); return Value(); }
FN(draw_point) { uint32_t q[4] = {gCol, gCol, gCol, gCol}; rect(NF(0), NF(1), NF(0) + 1, NF(1) + 1, q, gAlpha); return Value(); }
FN(draw_point_color) { uint32_t k = I(2) & 0xFFFFFF, q[4] = {k, k, k, k}; rect(NF(0), NF(1), NF(0) + 1, NF(1) + 1, q, gAlpha); return Value(); }
FN(draw_path) { return Value(); }
FN(draw_healthbar) { return Value(); }
struct PV { float x, y, u, v; uint32_t c; float a; }; static std::vector<PV> gPrim; static int gPKind = 5, gPTex = -1;
static void submit(const std::vector<PV>& p, int kind, int tex) {   // 1 puntos 2 lineas 3 tira 4 triangulos 5 tira 6 abanico
    int m = (int)p.size(); if (kind == 2) { for (int k = 0; k + 1 < m; k += 2) ln(p[k].x, p[k].y, p[k + 1].x, p[k + 1].y, p[k].c, p[k + 1].c, 1.01f); return; } if (kind == 3) { for (int k = 0; k + 1 < m; k++) ln(p[k].x, p[k].y, p[k + 1].x, p[k + 1].y, p[k].c, p[k + 1].c, 1.01f); return; }
    st(); float w = 1, h = 1; if (tex != -1) texDim(tex, w, h); std::vector<float> xy, uv, al; std::vector<uint32_t> c; auto add = [&](int k) { xy.push_back(p[k].x); xy.push_back(p[k].y); uv.push_back(p[k].u * w); uv.push_back((tex <= -1000 && gfx::surfaceExists(tex) ? 1 - p[k].v : p[k].v) * h); c.push_back(p[k].c); al.push_back(p[k].a); };
    if (kind == 4) for (int k = 0; k + 2 < m; k += 3) { add(k); add(k + 1); add(k + 2); } else if (kind == 5) for (int k = 0; k + 2 < m; k++) { add(k); add(k + 1); add(k + 2); } else if (kind == 6) for (int k = 1; k + 1 < m; k++) { add(0); add(k); add(k + 1); }
    if (!c.empty()) gfx::tris(tex, (int)c.size(), xy.data(), uv.data(), c.data(), al.data());
}
FN(draw_primitive_begin) { gPrim.clear(); gPKind = I(0); gPTex = -1; return Value(); }
FN(draw_primitive_begin_texture) { gPrim.clear(); gPKind = I(0); gPTex = I(1); return Value(); }
FN(draw_vertex) { gPrim.push_back({NF(0), NF(1), 0, 0, gCol, gAlpha}); return Value(); }
FN(draw_vertex_color) { gPrim.push_back({NF(0), NF(1), 0, 0, (uint32_t)I(2) & 0xFFFFFF, NF(3)}); return Value(); }
FN(draw_vertex_texture) { gPrim.push_back({NF(0), NF(1), NF(2), NF(3), gCol, gAlpha}); return Value(); }
FN(draw_vertex_texture_color) { gPrim.push_back({NF(0), NF(1), NF(2), NF(3), (uint32_t)I(4) & 0xFFFFFF, NF(5)}); return Value(); }
FN(draw_primitive_end) { submit(gPrim, gPKind, gPTex); gPrim.clear(); return Value(); }
// Vertices: el juego solo los usa para sprites en perspectiva (uv·q, q en la normal). Se recupera el uv dividiendo: afin por triangulo.
static Pool<std::vector<PV>> gVb;
FN(vertex_format_begin) { return Value(); }
FN(vertex_format_add_position) { return Value(); }
FN(vertex_format_add_normal) { return Value(); }
FN(vertex_format_add_colour) { return Value(); }
FN(vertex_format_add_color) { return Value(); }
FN(vertex_format_add_texcoord) { return Value(); }
FN(vertex_format_end) { return Value(1); }
FN(vertex_create_buffer) { return Value(gVb.add(new std::vector<PV>())); }
FN(vertex_delete_buffer) { gVb.del(I(0)); return Value(); }
FN(vertex_begin) { if (auto* b = gVb.get(a[0])) b->clear(); return Value(); }
FN(vertex_end) { return Value(); }
FN(vertex_freeze) { return Value(); }
FN(vertex_position) { if (auto* b = gVb.get(a[0])) b->push_back({NF(1), NF(2), 0, 0, 0xFFFFFF, 1}); return Value(); }
FN(vertex_normal) { auto* b = gVb.get(a[0]); if (b && !b->empty()) { float q = NF(3); if (q == 0) q = 1; b->back().u = NF(1) / q; b->back().v = NF(2) / q; } return Value(); }
FN(vertex_texcoord) { auto* b = gVb.get(a[0]); if (b && !b->empty()) { b->back().u = NF(1); b->back().v = NF(2); } return Value(); }
FN(vertex_colour) { auto* b = gVb.get(a[0]); if (b && !b->empty()) { b->back().c = (uint32_t)a[1].toI64() & 0xFFFFFF; b->back().a = NF(2); } return Value(); }
ALIAS(vertex_color, vertex_colour);
FN(vertex_submit) { if (auto* b = gVb.get(a[0])) { int u = gUser; if (u >= 0) { gUser = -1; } submit(*b, I(1), I(2)); gUser = u; if (u >= 0) gfx::shaderSet(gShader[u]); } return Value(); }

// ---- texto
static Font* fnt(int k) { if (k >= 0 && k < (int)G.fonts.size()) return &G.fonts[k]; return G.fonts.empty() ? nullptr : &G.fonts[0]; }
static uint32_t nextCp(const std::string& s, size_t& p) { uint8_t c = s[p++]; if (c < 0x80) return c; int m = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1; uint32_t v = c & (0x3F >> m); while (m-- > 0 && p < s.size()) v = v << 6 | (s[p++] & 0x3F); return v; }
static float lineH(Font* f) { if (f->spr >= 0) return (float)G.sprites[f->spr].h; return f->lineH * f->sy; }
static float advance(Font* f, uint32_t c) { if (f->spr >= 0) { const Sprite& s = G.sprites[f->spr]; auto it = f->sprMap.find(c); if (it == f->sprMap.end()) return (float)s.w * (f->prop ? 0.5f : 1.f) + f->sep; Fr q; return (f->prop && frameOf(s, it->second, q) ? q.tw : s.w) + f->sep; } const Glyph* g = f->glifo(c); return g ? g->shift * f->sx : 0; }
static float widthOf(Font* f, const std::string& s) { float w = 0; for (size_t p = 0; p < s.size();) w += advance(f, nextCp(s, p)); return w; }
static void parte(Font* f, const std::string& s, float w, std::vector<std::string>& out) {
    if (w <= 0 && s.find_first_of("\r\n") == std::string::npos) { out.resize(1); out[0].assign(s); return; }   // lo normal: una linea, sin reservar memoria
    out.clear(); std::string cur; size_t p = 0; float cw = 0;
    auto nl = [&]() { out.push_back(cur); cur.clear(); cw = 0; };
    if (w <= 0) { for (char c : s) { if (c == '\n') nl(); else if (c != '\r') cur += c; } nl(); return; }
    while (p < s.size()) { if (s[p] == '\n') { nl(); p++; continue; } if (s[p] == '\r') { p++; continue; } size_t e = p; while (e < s.size() && s[e] != ' ' && s[e] != '\n') e++; std::string word = s.substr(p, e - p); float ww = widthOf(f, word); if (cw > 0 && cw + ww > w) { while (!cur.empty() && cur.back() == ' ') cur.pop_back(); nl(); } cur += word; cw += ww; p = e; while (p < s.size() && s[p] == ' ') { cur += ' '; cw += advance(f, ' '); p++; } } nl(); }
// Como GameMaker, un salto de linea al final no abre otra linea: el juego mide el alto de cada opcion de menu con string_height("\n") y salia el doble.
static void lines(Font* f, const std::string& s, float w, std::vector<std::string>& out) {
    parte(f, s, w, out); if (out.size() > 1 && !s.empty() && s.back() == '\n' && out.back().empty()) out.pop_back(); }
// Fuente de MODS: se conservan avances y medidas de la original; la letra nueva se ajusta a la altura de su H y a su hueco.
static std::unordered_map<int, std::pair<float, float>> gHache;   // fuente del juego -> alto y linea base de su H (unidades de la fuente)
static bool hache(int k, float& alto, float& base) {
    auto it = gHache.find(k); if (it == gHache.end()) return false; alto = it->second.first; base = it->second.second; return alto > 0;
}
static void mideHaches() {   // una vez por fuente del juego, antes de empezar el fotograma
    for (int k = 0; k < (int)G.fonts.size(); k++) {
        if (gHache.count(k)) continue; Font& f = G.fonts[(size_t)k]; auto& r = gHache[k]; r = {0, 0};
        if (f.spr >= 0) { auto it = f.sprMap.find('H'); if (it == f.sprMap.end()) it = f.sprMap.find('A'); Fr q; if (it != f.sprMap.end() && f.spr < (int)G.sprites.size() && frameOf(G.sprites[f.spr], it->second, q)) r = {q.th, q.ty + q.th}; continue; }
        const Glyph* g = f.glifo('H'); if (!g || f.tpag < 0 || !g->w || !g->h) continue; const TPag& tp = G.tpag[(size_t)f.tpag];
        const int W = 128, H = 128; const int s = gfx::surfaceCreate(W, H); if (s > -1000) continue;
        gfx::surfaceSetTarget(s); gfx::setCamera(0, 0, W, H, 0, 0, W, H, 0); gfx::clearAlpha(0, 0); gfx::setBlend(0); gfx::shaderSet(-1);
        const float gw = g->w, gh = g->h, u = (float)tp.sx + g->x, v = (float)tp.sy + g->y, xy[8] = {8, 8, 8 + gw, 8, 8 + gw, 8 + gh, 8, 8 + gh}, uv[8] = {u, v, u + gw, v, u + gw, v + gh, u, v + gh}; const uint32_t c[4] = {0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF};
        gfx::preload(tp.page); gfx::quad(tp.page, xy, uv, c, 1); std::vector<unsigned char> px;
        int y0 = H, y1 = -1; if (gfx::surfaceRead(s, 0, 0, W, H, px)) for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (px[(size_t)(y * W + x) * 4 + 3] > 127) { y0 = std::min(y0, y); y1 = std::max(y1, y); }
        gfx::surfaceResetTarget(); gfx::surfaceFree(s);
        if (y1 >= y0) r = {(y1 - y0 + 1) * f.sy, (f.asc + y1 + 1 - 8) * f.sy}; else gHache.erase(k);
    }
}
static void text(float x, float y, const std::string& s, float sep, float w, float xs, float ys, float ang, const uint32_t col[4], float al) {
    Font* f = fnt(gFont); if (!f || al <= 0 || s.empty()) return; static std::vector<std::string> L; lines(f, s, w, L); float lh = sep < 0 ? lineH(f) : sep; float cs = 1, sn = 0; if (ang != 0) { cs = (float)std::cos(ang * M_PI / 180); sn = (float)std::sin(ang * M_PI / 180); }
    float oy = gVal == 1 ? -(float)L.size() * lh / 2 : gVal == 2 ? -(float)L.size() * lh : 0; const TPag* tp = f->spr < 0 && f->tpag >= 0 ? &G.tpag[f->tpag] : nullptr; if (f->spr < 0 && !tp) return; if (gVal == 1) oy = std::floor(oy);
    auto glyph = [&](int tex, float gx, float gy, float gw, float gh, float u, float v, float uw, float vh) { float px[4] = {gx, gx + gw, gx + gw, gx}, py[4] = {gy, gy, gy + gh, gy + gh}, xy[8]; for (int k = 0; k < 4; k++) { float X = px[k] * xs, Y = py[k] * ys; xy[k * 2] = x + X * cs + Y * sn; xy[k * 2 + 1] = y - X * sn + Y * cs; } float uv[8] = {u, v, u + uw, v, u + uw, v + vh, u, v + vh}; gfx::quad(tex, xy, uv, col, al); };
    st();
    float hAlto = 0, hBase = 0; const bool otra = mods::fuente() > 0 && hache(gFont >= 0 && gFont < (int)G.fonts.size() ? gFont : 0, hAlto, hBase);
    auto nueva = [&](uint32_t c, float ox) {   // true = dibujada con la fuente de MODS
        mods::Letra m; const int px = (int)std::lround(hAlto * 2); if (!otra || c == ' ' || !mods::letra(c, px, m)) return false;
        const float k = hAlto / (float)std::min(px, 48); float hueco = advance(f, c) - (f->spr >= 0 ? f->sep : 0), gw = m.w * k, gx = ox + m.x * k;
        if (gw > hueco && hueco > 0) { gw = hueco; gx = ox; } else gx = ox + (hueco - gw) / 2;
        if (gw > 0 && m.h > 0) glyph(m.tex, gx, oy + hBase + m.y * k, gw, m.h * k, m.u, m.v, m.w, m.h);
        return true;
    };
    for (auto& l : L) { float ox = 0; if (gHal) { float lw = widthOf(f, l); ox = gHal == 1 ? -std::floor(lw / 2) : -lw; } uint32_t prev = 0;
        for (size_t p = 0; p < l.size();) { uint32_t c = nextCp(l, p); if (f->spr >= 0 && nueva(c, ox)) {} else if (f->spr >= 0) { const Sprite& sp = G.sprites[f->spr]; auto it = f->sprMap.find(c); Fr q; if (it != f->sprMap.end() && frameOf(sp, it->second, q)) glyph(q.tex, ox + (f->prop ? 0 : q.tx), oy + q.ty, q.tw, q.th, q.u, q.v, q.sw, q.sh); }
            else { const Glyph* pg = f->glifo(c); if (!pg) continue; const Glyph& g = *pg; for (auto& k : g.kern) if (k.first == prev) { ox += k.second * f->sx; break; } if (g.w && g.h && !nueva(c, ox)) glyph(tp->page, ox + g.off * f->sx, oy + f->asc * f->sy, g.w * f->sx, g.h * f->sy, (float)tp->sx + g.x, (float)tp->sy + g.y, g.w, g.h); prev = c; }
            ox += advance(f, c); }
        oy += lh; }
}
static const uint32_t* cc4(uint32_t c) { static uint32_t q[4]; q[0] = q[1] = q[2] = q[3] = c; return q; }
static const uint32_t* cols(const Value* a) { static uint32_t q[4]; for (int k = 0; k < 4; k++) q[k] = (uint32_t)a[k].toI64() & 0xFFFFFF; return q; }
FN(draw_text) { text(NF(0), NF(1), S(2), -1, 0, 1, 1, 0, cc4(gCol), gAlpha); return Value(); }
FN(draw_text_color) { text(NF(0), NF(1), S(2), -1, 0, 1, 1, 0, cols(a + 3), NF(7)); return Value(); }
ALIAS(draw_text_colour, draw_text_color);
FN(draw_text_ext) { text(NF(0), NF(1), S(2), NF(3), NF(4), 1, 1, 0, cc4(gCol), gAlpha); return Value(); }
FN(draw_text_ext_color) { text(NF(0), NF(1), S(2), NF(3), NF(4), 1, 1, 0, cols(a + 5), NF(9)); return Value(); }
FN(draw_text_transformed) { text(NF(0), NF(1), S(2), -1, 0, NF(3), NF(4), NF(5), cc4(gCol), gAlpha); return Value(); }
FN(draw_text_transformed_color) { text(NF(0), NF(1), S(2), -1, 0, NF(3), NF(4), NF(5), cols(a + 6), NF(10)); return Value(); }
FN(draw_text_ext_transformed) { text(NF(0), NF(1), S(2), NF(3), NF(4), NF(5), NF(6), NF(7), cc4(gCol), gAlpha); return Value(); }
FN(draw_text_ext_transformed_color) { text(NF(0), NF(1), S(2), NF(3), NF(4), NF(5), NF(6), NF(7), cols(a + 8), NF(12)); return Value(); }
static Value measure(const std::string& s, float sep, float w, bool h) { Font* f = fnt(gFont); if (!f) return Value(0); static std::vector<std::string> L; lines(f, s, w, L); if (h) return Value(s.empty() ? 0.0 : (double)L.size() * (sep < 0 ? lineH(f) : sep)); float m = 0; for (auto& l : L) m = std::max(m, widthOf(f, l)); return Value((double)m); }
FN(string_width) { return measure(S(0), -1, 0, false); }
FN(string_height) { return measure(S(0), -1, 0, true); }
FN(string_width_ext) { return measure(S(0), NF(1), NF(2), false); }
FN(string_height_ext) { return measure(S(0), NF(1), NF(2), true); }
FN(font_exists) { return Value(a[0].isNum() && I(0) >= 0 && I(0) < (int)G.fonts.size()); }
FN(font_get_name) { return Value(a[0].isNum() && I(0) >= 0 && I(0) < (int)G.fonts.size() ? G.fonts[I(0)].name + (mods::fuente() ? "#" + std::to_string(mods::fuente()) : std::string())   /* los textos guardados en superficies se rehacen */ : std::string("<undefined>")); }
FN(font_get_size) { return Value(I(0) >= 0 && I(0) < (int)G.fonts.size() ? (double)G.fonts[I(0)].size : 0.0); }
FN(font_add_sprite_ext) { Font f; f.name = "_sprite_" + std::to_string(G.fonts.size()); f.size = 0; f.sx = f.sy = 1; f.tpag = -1; f.asc = 0; f.spr = I(0); f.prop = a[2].truthy(); f.sep = I(3); std::string s = S(1); int k = 0; for (size_t p = 0; p < s.size();) f.sprMap[nextCp(s, p)] = k++; G.fonts.push_back(std::move(f)); return Value((int)G.fonts.size() - 1); }

// ---- superficies
// Muchos objetos del juego no liberan sus superficies al desaparecer. En PC solo gastan memoria; en la Vita no caben mas de 48 a la vez. Al cambiar
// de sala se liberan las de objetos que ya no existen, salvo que otro objeto vivo o una global las guarde.
static std::unordered_map<int, int> gDueno;   // superficie -> id del objeto que la creo
static int gFondoLev = -1;
// El menu de video del juego, sin las opciones de PC: pantalla completa, escala de la ventana y v-sync no tienen sentido en la Vita (la escala
// descolocaba toda la interfaz).
void quitaOpcionesPC(Obj* menu) {
    static const int set = G.nid("setting"), raw = G.nid("rawString"); Value v = getVar(menu, set); if (v.t != V_ARR) return;
    auto& l = v.a->v; size_t k = 0;
    for (size_t i = 0; i < l.size(); i++) {
        std::string n; if (l[i].t == V_ARR && !l[i].a->v.empty()) { const Value& e = l[i].a->v[0]; if (e.t == V_STR) n = e.str(); else if (e.t == V_OBJ) n = getVar(e.o, raw).str(); }
        if (n != "Fullscreen" && n != "Window scale" && n != "Enable v-sync") l[k++] = l[i];
    }
    l.erase(l.begin() + k, l.end());
}
// Fallo del juego: drawTextBasicOutlineThickness guarda cada texto con contorno en una superficie y la repinta si el color no es el de su creacion, pero
// no apunta lo pintado: tras el primer cambio (el destello blanco de los textos flotantes) repintaba en cada fotograma, partiendo la escena (~1,4 ms
// por texto en la Vita). Si la superficie ya tiene ese color se le hace creer al juego que no hay cambio; el dato del juego se restaura despues.
static Obj* textoGuardado(const std::string& clave) {
    static const int mapa = G.nid("otTextSurfs"); auto* m = G.maps.get(getVar(G.global, mapa)); if (!m) return nullptr;
    auto it = m->m.find(mapKey(Value(clave))); return it == m->m.end() || it->second.second.t != V_OBJ ? nullptr : it->second.second.o;
}
bool contornoAntes(const Value* a, int n, Contorno& k) {
    extern bool gCompleto; static const int color = G.nid("color"), pintado = G.nid("__pintado"), sup = G.nid("surface");
    if (gCompleto || n < 3 || a[2].t != V_STR || gFont < 0 || gFont >= (int)G.fonts.size()) return false;
    k.clave = a[2].str() + " " + G.fonts[gFont].name + (mods::fuente() ? "#" + std::to_string(mods::fuente()) : std::string()); k.col = gCol;
    Obj* o = textoGuardado(k.clave); if (!o) return true;
    k.habia = true; k.ini = getVar(o, color); k.viva = gfx::surfaceExists(sh(getVar(o, sup)));
    bool hay = false; const Value p = getVar(o, pintado, &hay);
    if (k.viva && (uint32_t)k.ini.toI64() != k.col && hay && (uint32_t)p.toI64() == k.col) { setVar(o, color, Value(k.col)); k.saltado = true; }
    return true;
}
void contornoDespues(const Contorno& k) {
    static const int color = G.nid("color"), pintado = G.nid("__pintado"); Obj* o = textoGuardado(k.clave); if (!o) return;
    if (k.saltado) { setVar(o, color, k.ini); gCol = 0xFFFFFF; }   // al repintar, el juego dejaba el color de dibujo en blanco
    else if (!k.habia || !k.viva || (uint32_t)k.ini.toI64() != k.col) setVar(o, pintado, Value(k.col));
}
// Recorte: el fondo animado del jefe Leviathan usa dos superficies de 960x960 y las desenfoca enteras: 6 fps en la Vita.
// Aqui se dibujan a media resolucion y sin desenfoque. DE_COMPLETO=1 lo deja como el original.
static bool fondoCaro(Ctx& c) {
    extern bool gCompleto; static int obj = -2; if (obj == -2) { auto z = G.assetIdx.find("oLeviathanBackground"); obj = z != G.assetIdx.end() ? z->second : -1; }
    return !gCompleto && obj >= 0 && c.self && c.self->kind == O_INST && ((Inst*)c.self)->object == obj;
}
FN(surface_create) { const int antes = gfx::gSurfDiv; if (I(0) >= 900 && fondoCaro(c)) gfx::gSurfDiv = 2; const int h = gfx::surfaceCreate(std::max(1, I(0)), std::max(1, I(1))); gfx::gSurfDiv = antes; if (h <= -1000 && c.self && c.self->kind == O_INST) gDueno[h] = ((Inst*)c.self)->id; return Value(sid(h)); }
int limpiaSup() {
    std::vector<int> v; for (auto it = gDueno.begin(); it != gDueno.end();) { if (!gfx::surfaceExists(it->first)) { it = gDueno.erase(it); continue; } if (!G.byId.count(it->second) && it->first != sh(Value(G.appSurf))) v.push_back(it->first); ++it; }
    for (auto& s : G.saved) for (Inst* i : s.second.insts) for (size_t k = 0; k < v.size();) if (gDueno[v[k]] == i->id) v.erase(v.begin() + k); else k++;
    if (v.empty()) return 0; static std::vector<int8_t> esSup; auto sup = [&](int id) { if ((int)esSup.size() <= id) esSup.resize(G.names.size() + 1, -1); int8_t& q = esSup[id]; if (q < 0) { std::string s = G.names[id]; for (char& ch : s) ch = (char)std::tolower((unsigned char)ch); q = s.find("surf") != std::string::npos; } return q == 1; };
    auto mira = [&](Obj* o) { if (!o || !o->lay) return; for (size_t k = 0; k < o->f.size() && k < o->lay->ids.size(); k++) { const Value& x = o->f[k]; if (!x.isNum() || !sup(o->lay->ids[k])) continue; const int h = sh(x); for (size_t j = 0; j < v.size(); j++) if (v[j] == h) { v.erase(v.begin() + j); break; } } };
    mira(G.global); for (Inst* i : G.insts) if (!i->dead) mira(i);
    for (int h : v) { if (gDif.on && h == gDif.src) antes(); gfx::surfaceFree(h); gDueno.erase(h); } return (int)v.size();
}
FN(surface_exists) { int h = sh(a[0]); return Value(h && gfx::surfaceExists(h)); }
FN(surface_free) { int h = sh(a[0]); if (gDif.on && h == gDif.src) antes(); if (h && I(0) != G.appSurf && gfx::surfaceExists(h)) gfx::surfaceFree(h); return Value(); }
// Cadena final del juego: imagen -> 1 (limite de color) -> 2 (copia) -> 3 (cambio de color, casi siempre a cero) -> 4 (del tamano de la pantalla)
// -> pantalla. Cada paso es una pasada a pantalla completa. Aqui se apunta en vez de dibujar y, si nada mas cambia la imagen, se hace todo en una:
// la imagen a la pantalla con el shader del limite. Nadie mas lee la 1, la 2 ni la 4; la 3 la lee staticMovieEffect: con el, se dibuja como siempre.
static void surfDraw(int h, float l, float t, float w, float ht, float x, float y, float xs, float ys, float ang, uint32_t col, float al); static int prog(int k);
static int shId(const char* n) { for (int k = 0; k < (int)G.shaderNames.size(); k++) if (G.shaderNames[k] == n) return k; return -2; }
static struct { bool on = false, directo = false, lim = false; int pide = 0, s[5] = {}, alias2 = 0, alias3 = 0, src = 0; double cambio = 1; } gCad; bool gSinCadena = false;
static int gShLim = -3, gShCam = -3;
void cadenaEntra(Obj* self) {
    gCad = {}; if (gSinCadena || !self) return; static const int id[5] = {0, G.nid("passSurface1"), G.nid("passSurface2"), G.nid("passSurface3"), G.nid("passSurface4")}, nc = G.nid("crtFilter");
    if (gShLim == -3) { gShLim = shId("shLimitColor"); gShCam = shId("shSwapAmount"); }
    gCad.on = true; for (int k = 1; k < 5; k++) gCad.s[k] = sh(getVar(self, id[k])); if (getVar(G.global, nc).truthy()) gCad.s[4] = 0;
    static const int peli = [] { auto it = G.assetIdx.find("staticMovieEffect"); return it == G.assetIdx.end() ? -1 : it->second; }(); if (peli >= 0) for (int o : G.vivos(peli)) for (Inst* i : G.byObj[o]) if (!i->dead) gCad.s[3] = 0;
}
void cadenaSale() { gCad = {}; }
static void cadPinta1() {   // hace falta la 1 de verdad
    if (!gCad.lim) return; gCad.lim = false; float w, h; { int x, y; if (!gfx::surfaceSize(gCad.src, x, y)) return; w = (float)x; h = (float)y; }
    if (!gfx::surfaceSetTarget(gCad.s[1])) return; const int u = gUser; gUser = gShLim; gfx::shaderSet(prog(gShLim)); surfDraw(gCad.src, 0, 0, w, h, 0, 0, 1, 1, 0, 0xFFFFFF, 1); gfx::surfaceResetTarget(); gUser = u; gfx::shaderSet(u >= 0 ? prog(u) : -1);
}
static int cadReal(int s) { if (!gCad.on) return s; if (s && s == gCad.s[3] && gCad.alias3) s = gCad.alias3; if (s && s == gCad.s[2] && gCad.alias2) s = gCad.alias2; return s; }
// draw_surface dentro de la cadena. Devuelve verdadero si no hay que dibujar nada.
static bool cadCopia(int& s, bool entera) {
    s = cadReal(s); const int p = gCad.pide;
    if (p == 1 && entera && gUser == gShLim && s != gCad.s[1]) { gCad.lim = true; gCad.src = s; return true; }
    if (p == 2 && entera && gUser < 0) { gCad.alias2 = s; return true; }
    if (p == 3 && entera && (gUser < 0 || (gUser == gShCam && gCad.cambio == 0))) { gCad.alias3 = s; return true; }
    if (s == gCad.s[1]) cadPinta1();
    if (p) { gCad.pide = 0; gfx::surfaceSetTarget(gCad.s[p]); }   // no es una copia: como siempre
    return false;
}
// Superficie del HUD que este fotograma no se vuelve a pintar. Dentro puede haber otras (la cache del texto de la vida) que si se pintan: la pila
// recuerda cuales son mudas.
static int gMudo = 0; static std::vector<char> gMudoPila; bool hudMudo(Ctx& c, int h);
FN(surface_set_target) { if (gfx::gTraza) { extern std::string vmStack(); std::printf("[traza] salta a %d desde %s\n", I(0), vmStack().c_str()); }
    if (gMudo) { const bool m = I(0) == gMudo; int q = sh(a[0]); gfx::vacia(); gfx::setDiscard(false); if (!m && !(q && gfx::surfaceSetTarget(q))) { gfx::setDiscard(gMudoPila.back()); return Value(false); } gMudoPila.push_back(m); if (m) gfx::setDiscard(true); return Value(true); }
    if (!gfx::discarding() && hudMudo(c, I(0))) { gfx::vacia(); gMudo = I(0); gMudoPila.assign(1, 1); gfx::setDiscard(true); return Value(true); }
    int h = sh(a[0]); if (gDif.on && h == gDif.src) antes();
    if (gCad.on && h && gfx::surfaceExists(h) && !gfx::surfaceTarget()) for (int k = 1; k < 5; k++) if (h == gCad.s[k]) {
        int w = 0, q = 0; if (k == 4 && !(gfx::surfaceSize(h, w, q) && w == G.cfg.w && q == G.cfg.h)) break;
        gCad.pide = k; return Value(true);
    }
    return Value(h && gfx::surfaceSetTarget(h));
}
FN(surface_reset_target) { if (gMudo) { gfx::vacia(); gfx::setDiscard(false); if (!gMudoPila.back()) gfx::surfaceResetTarget(); gMudoPila.pop_back(); if (gMudoPila.empty()) gMudo = 0; else if (gMudoPila.back()) gfx::setDiscard(true); return Value(true); } if (gCad.pide) { gCad.pide = 0; return Value(true); } gfx::surfaceResetTarget(); return Value(true); }
FN(surface_get_target) { if (gMudo && gMudoPila.back()) return Value(gMudo); int t = gfx::surfaceTarget(); return Value(t ? sid(t) : -1); }
FN(surface_get_width) { int w = 0, h = 0; gfx::surfaceSize(sh(a[0]), w, h); return Value(w); }
FN(surface_get_height) { int w = 0, h = 0; gfx::surfaceSize(sh(a[0]), w, h); return Value(h); }
FN(surface_get_texture) { return Value(sh(a[0])); }
FN(surface_getpixel) { return Value(gfx::surfaceGetPixel(sh(a[0]), I(1), I(2))); }
FN(surface_resize) { int w = std::max(1, I(1)), h = std::max(1, I(2)), k = sh(a[0]), ow, oh; if (I(0) == G.appSurf) { G.appW = w; G.appH = h; return Value(); } if (!gfx::surfaceSize(k, ow, oh)) return Value(); if (ow != w || oh != h) gfx::surfaceReplace(k, w, h); return Value(); }
static void surfDraw(int h, float l, float t, float w, float ht, float x, float y, float xs, float ys, float ang, uint32_t col, float al) { if (!h || !gfx::surfaceExists(h)) return; Fr f{h, 0, 0, 0, 0, 0, 0, 0, 0}; uint32_t c[4] = {col, col, col, col}; put(f, x, y, 0, 0, w * xs, ht * ys, l, t, l + w, t + ht, ang, c, al); }
static bool ssz(const Value& v, float& w, float& h) { int x, y; if (!gfx::surfaceSize(sh(v), x, y)) return false; w = (float)x; h = (float)y; return true; }
// Sombra y luz: el juego copia la capa a otra superficie (con o sin color minimo) y esa la pinta con el tramado. Aqui las dos cosas en una pasada, con
// las mismas cuentas: copiar sobre vacio con mezcla normal deja el color por su alfa y el alfa al cuadrado.
static int gCapaSh = -1;
void pintaCapa(int id, float x, float y, float al, float tw, float th, float p1, float p2, float set, const float* lim) {
    const int h = sh(Value(id)); int w = 0, q = 0; if (!gfx::surfaceSize(h, w, q)) return;
    if (gCapaSh == -1) { std::string log; gCapaSh = gfx::shaderCreate(SHD(attribute vec3 in_Position; attribute vec4 in_Colour; attribute vec2 in_TextureCoord; varying vec2 v_vTexcoord; varying vec4 v_vColour; uniform mat4 gm_Matrices[5]; void main() { gl_Position = gm_Matrices[4] * vec4(in_Position.x, in_Position.y, in_Position.z, 1.0); v_vColour = in_Colour; v_vTexcoord = in_TextureCoord; }),
        std::string("precision highp float; ") + SHD(varying vec2 v_vTexcoord; varying vec4 v_vColour; uniform sampler2D gm_BaseTexture; uniform vec2 texSize; uniform float pass1; uniform float pass2; uniform float set; uniform vec4 lim; void main() { vec4 t = max(texture2D(gm_BaseTexture, v_vTexcoord), vec4(lim.rgb, 0.0)); t.a = min(t.a, lim.a); vec4 c = v_vColour * vec4(t.rgb * t.a, t.a * t.a); vec2 o = step(0.5, fract(v_vTexcoord * texSize * 0.5)); float k = c.a <= pass2 ? 1.0 - abs(o.x - o.y) : (c.a < pass1 ? (1.0 - o.x) * (1.0 - o.y) : 0.0); if (k > 0.5) c.a *= set; gl_FragColor = c; }), log);
        if (gCapaSh < 0) { logf("[shader] capa: %s\n", log.c_str()); gCapaSh = -2; } else gfx::shaderAlfaSimple(gCapaSh); }
    if (gCapaSh < 0) return;
    gfx::shaderSet(gCapaSh); auto u = [&](const char* n, const float* v, int k) { gfx::shaderUniformF(gfx::shaderUniform(gCapaSh, n), v, k); }; const float ts[2] = {tw, th}; u("texSize", ts, 2); u("pass1", &p1, 1); u("pass2", &p2, 1); u("set", &set, 1); u("lim", lim, 4);
    const int g = gUser; gUser = 0; surfDraw(h, 0, 0, (float)w, (float)q, x, y, 1, 1, 0, 0xFFFFFF, al); gUser = g; gfx::shaderSet(g >= 0 ? prog(g) : -1);
}
bool hayCapa() { if (gCapaSh == -1) { static const float l[4] = {0, 0, 0, 1}; const int s = gfx::surfaceCreate(4, 4); pintaCapa(sid(s), 0, 0, 0, 4, 4, 0, 0, 0, l); gfx::surfaceFree(s); } return gCapaSh >= 0; }
void (*gPrevio)() = nullptr;   // capas que se componen antes de abrir la escena principal
void pintaDiferido() {
    if (!gDif.on) return;
    if (gMudo && gfx::discarding()) { gfx::vacia(); gfx::setDiscard(false); static long nv = 0; if (!nv++) logf("[difer] imagen final pedida con el HUD mudo\n"); pintaDiferido(); gfx::vacia(); gfx::setDiscard(true); return; }   // con el HUD mudo se perdia: escenario en negro
    gDif.on = false; const int u = gUser, p = gfx::shaderCurrent(); const gfx::Estado e = gfx::estado(); bool m = true; for (bool q : gMaskC) m = m && q; if (!m) gfx::colorMask(true, true, true, true);
    gfx::estado(gDif.e); gUser = gShLim; gfx::shaderSet(prog(gShLim)); surfDraw(gDif.src, 0, 0, gDif.w, gDif.h, gDif.x, gDif.y, gDif.xs, gDif.ys, 0, 0xFFFFFF, 1);
    gfx::estado(e); gUser = u; gfx::shaderSet(p); if (!m) gfx::colorMask(gMaskC[0], gMaskC[1], gMaskC[2], gMaskC[3]);
}
FN(draw_surface) { float w, h; if (!ssz(a[0], w, h)) return Value(); int s = sh(a[0]);
    if (gCad.on) { int tw = 0, th = 0; const bool en = gCad.pide && gfx::surfaceSize(gCad.s[gCad.pide], tw, th) && tw == (int)w && th == (int)h && NF(1) == 0 && NF(2) == 0 && gAlpha == 1; if (cadCopia(s, en)) return Value(); }
    surfDraw(s, 0, 0, w, h, NF(1), NF(2), 1, 1, 0, 0xFFFFFF, gAlpha); return Value(); }
FN(draw_surface_ext) { float w, h; if (gCad.directo && sh(a[0]) == gCad.s[4]) return Value(); if (ssz(a[0], w, h)) surfDraw(sh(a[0]), 0, 0, w, h, NF(1), NF(2), NF(3), NF(4), NF(5), I(6) & 0xFFFFFF, NF(7)); return Value(); }
FN(draw_surface_stretched) { float w, h; if (ssz(a[0], w, h)) surfDraw(sh(a[0]), 0, 0, w, h, NF(1), NF(2), NF(3) / w, NF(4) / h, 0, 0xFFFFFF, gAlpha); return Value(); }
FN(draw_surface_stretched_ext) { float w, h; int s = sh(a[0]);
    if (gCad.on) { s = cadReal(s); if (gCad.pide == 4) gCad.directo = true;
        if (s == gCad.s[1] && gCad.lim) { if (gCad.directo && gUser < 0) { s = gCad.src; if (ssz(a[0], w, h)) { gDif = {true, s, w, h, NF(1), NF(2), NF(3) / w, NF(4) / h, gfx::estado()}; static const bool ya = std::getenv("DE_SINDIFERIR") != nullptr; if (ya) antes(); } return Value(); } cadPinta1(); } }
    if (ssz(a[0], w, h)) surfDraw(s, 0, 0, w, h, NF(1), NF(2), NF(3) / w, NF(4) / h, 0, I(5) & 0xFFFFFF, NF(6)); return Value(); }
FN(draw_surface_part) { surfDraw(sh(a[0]), NF(1), NF(2), NF(3), NF(4), NF(5), NF(6), 1, 1, 0, 0xFFFFFF, gAlpha); return Value(); }
FN(draw_surface_part_ext) { surfDraw(sh(a[0]), NF(1), NF(2), NF(3), NF(4), NF(5), NF(6), NF(7), NF(8), 0, I(9) & 0xFFFFFF, NF(10)); return Value(); }
FN(surface_copy) { float w, h; int d = sh(a[0]); if (d && ssz(a[3], w, h) && gfx::surfaceSetTarget(d)) { int u = gUser; bool fg = gFog; gUser = -1; gFog = false; gfx::setBlendExt(2, 1); surfDraw(sh(a[3]), 0, 0, w, h, NF(1), NF(2), 1, 1, 0, 0xFFFFFF, 1); gfx::setBlend(0); gFog = fg; gUser = u; if (u >= 0) gfx::shaderSet(gShader[u]); gfx::surfaceResetTarget(); } return Value(); }

// ---- shaders
// Contorno del HUD (sh_outline) sin bucles: el original recorre grosor x direcciones con limites variables (el compilador de la Vita lo deja
// todo en blanco). Con lectura al texel mas cercano, 16 direcciones y grosor 2 son los 20 vecinos de 5x5 sin esquinas; 4 y grosor 1, los 4 lados.
// Cada lectura cae en la esquina entre 4 pixeles con filtro lineal: "alguno tiene alfa" equivale a "la media no es 0". Con 8 lecturas se cubren los
// 20 vecinos del contorno de 2 px (5x5 sin esquinas) y con 4 los del de 1 px. Limitar q al recorte deja fuera los de otro sprite.
static std::string outlineFs() {
    return std::string(
#ifdef __vita__
        "precision highp float; "
#endif
        "varying vec2 v_vTexcoord; varying vec4 v_vColour; uniform sampler2D gm_BaseTexture; uniform vec2 size; uniform float thick; uniform vec3 oColor; uniform float tol; uniform vec4 uvs;\n"
        "float en(vec2 q) { return texture2D(gm_BaseTexture, clamp(q, uvs.xy + 0.5 * size, uvs.zw - 0.5 * size)).a; }\n"
        "void main() { vec2 p = (floor(v_vTexcoord / size) + 0.5) * size; vec4 c = v_vColour * texture2D(gm_BaseTexture, p); if (c.a <= tol) { float n; vec2 a = 0.5 * size, b = 1.5 * size;\n"
        "if (thick > 1.5) n = en(p + vec2(-a.x, -b.y)) + en(p + vec2(a.x, -b.y)) + en(p + vec2(-a.x, b.y)) + en(p + vec2(a.x, b.y)) + en(p + vec2(-b.x, -a.y)) + en(p + vec2(-b.x, a.y)) + en(p + vec2(b.x, -a.y)) + en(p + vec2(b.x, a.y));\n"
        "else n = en(p + vec2(size.x, 0.0)) + en(p - vec2(size.x, 0.0)) + en(p + vec2(0.0, size.y)) + en(p - vec2(0.0, size.y));\n"
        "if (n * v_vColour.a > max(tol, 0.0005)) c = vec4(oColor, 1.0); } gl_FragColor = c; }");
}
// Tramado de las sombras, equivalente al original con menos cuentas: solo importa si la columna y la fila son pares, y eso es la mitad
// fraccionaria de la posicion entre dos. El original costaba unos 2 ms por pasada en la Vita.
static std::string tramaFs() {
    return std::string("precision highp float; varying vec2 v_vTexcoord; varying vec4 v_vColour; uniform vec2 texSize; uniform float pass1; uniform float pass2; uniform float set;\n"
        "void main() { vec4 c = v_vColour * texture2D(gm_BaseTexture, v_vTexcoord); vec2 o = step(0.5, fract(v_vTexcoord * texSize * 0.5));\n"
        "float k = c.a <= pass2 ? 1.0 - abs(o.x - o.y) : (c.a < pass1 ? (1.0 - o.x) * (1.0 - o.y) : 0.0); if (k > 0.5) c.a *= set; gl_FragColor = c; }").insert(0, 
#ifdef __vita__
        "uniform sampler2D gm_BaseTexture; ");
#else
        "uniform sampler2D gm_BaseTexture;\n");
#endif
}
static int prog(int k) {
    if (gShader.empty()) gShader.assign(G.shaderNames.size(), -2); if (k < 0 || k >= (int)gShader.size()) return -1; if (gShader[k] != -2) return gShader[k];
    uint32_t p = G.d.at("SHDR", k); 
#ifdef __vita__
    std::string v = G.d.s(G.d.u(p + 8)), f = G.d.s(G.d.u(p + 12));
#else
    std::string v = G.d.s(G.d.u(p + 16)), f = G.d.s(G.d.u(p + 20));
#endif
    if (G.shaderNames[k] == "sh_outline" && !std::getenv("DE_ORIG")) f = outlineFs();
    if (G.shaderNames[k] == "shShadowDither" && !std::getenv("DE_ORIG")) f = tramaFs();
    std::string log; double t = nowMs(); gShader[k] = gfx::shaderCreate(v, f, log); if (G.shaderNames[k] == "sh_outline" && !std::getenv("DE_ORIG")) gfx::gProgLineal = gShader[k]; for (const char* z : {"shSwap", "shSwapAmount", "shSwapColors", "shShadowDither", "shLightLimit"}) if (G.shaderNames[k] == z) gfx::shaderAlfaSimple(gShader[k]); logf("[shader] %s: %s (%.0f ms) %s\n", G.shaderNames[k].c_str(), gShader[k] >= 0 ? "ok" : "FALLO", nowMs() - t, gShader[k] < 0 ? log.c_str() : ""); return gShader[k];
}
void warmShaders() { for (int k = 0; k < (int)G.shaderNames.size(); k++) if (G.shaderNames[k].find("yuv") == std::string::npos && G.shaderNames[k].find("YUV") == std::string::npos) prog(k); }   // los de video no compilan y los videos se omiten
std::unordered_map<int, bool> gShOff;   // pruebas: shaders desactivados (guion)
FN(shader_set) { static const char* sinSh = std::getenv("DE_SINSH"); if (sinSh && I(0) >= 0 && I(0) < (int)G.shaderNames.size() && G.shaderNames[I(0)] == sinSh) return Value(); if (!gShOff.empty() && gShOff.count(I(0))) return Value(); const std::string* nom = I(0) >= 0 && I(0) < (int)G.shaderNames.size() ? &G.shaderNames[I(0)] : nullptr; if (nom && *nom == "shGaussianBlur" && fondoCaro(c)) return Value(); int p = prog(I(0)); if (p >= 0) { gUser = I(0); gfx::shaderSet(p); if (nom && *nom == "shWave") gfx::gProgOnda = p; } return Value(); }
FN(shader_reset) { gUser = -1; gfx::shaderSet(-1); return Value(); }
FN(shader_current) { return Value(gUser); }
FN(shaders_are_supported) { return Value(true); }
FN(shader_is_compiled) { return Value(prog(I(0)) >= 0); }
FN(shader_get_name) { return Value(I(0) >= 0 && I(0) < (int)G.shaderNames.size() ? G.shaderNames[I(0)] : std::string("<undefined>")); }
FN(shader_get_uniform) { int p = prog(I(0)); return Value(p >= 0 ? gfx::shaderUniform(p, S(1)) : -1); }
FN(shader_get_sampler_index) { int p = prog(I(0)); return Value(p >= 0 ? gfx::shaderUniform(p, S(1)) : -1); }
FN(shader_set_uniform_f) { if (gUser < 0) return Value(); if (gCad.on && gUser == gShCam && n > 1 && I(0) == gfx::shaderUniform(prog(gShCam), "swapAmount")) gCad.cambio = NF(1); if (gfx::gTraza) { logf("[uni] %s loc %d:", G.shaderNames[gUser].c_str(), I(0)); for (int k = 1; k < n; k++) logf(" %g", NF(k)); logf("\n"); } float v[4]; int m = std::min(4, n - 1); for (int k = 0; k < m; k++) v[k] = NF(k + 1); gfx::shaderUniformF(I(0), v, m); return Value(); }
FN(shader_set_uniform_i) { if (gUser < 0) return Value(); float v[4]; int m = std::min(4, n - 1); for (int k = 0; k < m; k++) v[k] = NF(k + 1); gfx::shaderUniformF(I(0), v, m); return Value(); }
FN(shader_set_uniform_f_array) { if (gUser < 0 || !a[1].isArr()) return Value(); std::vector<float> v; for (auto& q : a[1].a->v) v.push_back((float)q.num()); gfx::shaderUniformArr(I(0), v.data(), (int)v.size()); return Value(); }
FN(texture_set_stage) { gfx::texStage(I(0), I(1)); return Value(); }

// ---- ventana y GUI
FN(window_get_width) { return Value(G.cfg.w); }
FN(window_get_height) { return Value(G.cfg.h); }
FN(display_get_width) { return Value(G.cfg.w); }
FN(display_get_height) { return Value(G.cfg.h); }
FN(window_get_x) { return Value(0); }
FN(window_get_y) { return Value(0); }
// El juego compara esto con su ajuste en cada fotograma: si no coincide, vacia la cache de textos y los rehace todos.
static bool gPantCompleta = false; FN(window_get_fullscreen) { return Value(gPantCompleta); }
FN(window_set_fullscreen) { gPantCompleta = a[0].truthy(); return Value(); }
FN(window_has_focus) { return Value(true); }
FN(display_get_gui_width) { return Value(G.guiW); }
FN(display_get_gui_height) { return Value(G.guiH); }
static void guiCam() { gfx::setCamera(0, 0, G.guiW, G.guiH, 0, 0, G.cfg.w, G.cfg.h, 0); }
static bool gInGui = false;
FN(display_set_gui_size) { antes(); G.guiW = N(0) > 0 ? N(0) : G.cfg.w; G.guiH = N(1) > 0 ? N(1) : G.cfg.h; if (N(0) > 0 && std::fmod(N(0), 480.0) == 0 && N(1) == N(0) * 9 / 16) { G.guiW = 960; G.guiH = 540; }   /* la pantalla de la Vita: escala 2 fija */ if (gInGui && !gfx::surfaceTarget()) guiCam(); return Value(); }
FN(display_set_gui_maximise) { return Value(); }
FN(application_surface_draw_enable) { G.appDraw = a[0].truthy(); return Value(); }
FN(application_get_position) { ArrObj* r = newArr(4); r->v[0] = r->v[1] = Value(0); r->v[2] = Value(G.cfg.w); r->v[3] = Value(G.cfg.h); return Value(r); }

// ---- frame completo
struct Item { double depth; int kind; uint32_t seq; void* p; };
static std::vector<Item> gItems;
static void resetState() { gfx::setBlend(0); gfx::colorMask(true, true, true, true); for (bool& b : gMaskC) b = true; gUser = -1; gfx::shaderSet(-1); gFog = false; }
static void drawBg(LayerRt* l) { BgEl& b = l->bg; if (!b.visible) return; float al = (b.col >> 24) / 255.f; uint32_t col = b.col & 0xFFFFFF; if (b.sprite < 0) { double r[4]; if (!gfx::cameraRect(r)) return; uint32_t c[4] = {col, col, col, col}; rect((float)r[0], (float)r[1], (float)r[2], (float)r[3], c, al); return; } if (b.sprite >= (int)G.sprites.size()) return; const Sprite& s = G.sprites[b.sprite]; if (b.stretch) { stretched(&G.sprites[b.sprite], b.frame, 0, 0, (float)G.roomW, (float)G.roomH, col, al); return; } if (b.htile || b.vtile) tiled(s, b.frame, l->x + s.ox, l->y + s.oy, b.xs, b.ys, col, al, b.htile, b.vtile); else sprDraw(s, b.frame, l->x + s.ox * b.xs, l->y + s.oy * b.ys, b.xs, b.ys, 0, col, al); }
void Game::draw() {
    int h = sh(Value(appSurf)), ow = 0, oh = 0; if (!gfx::surfaceSize(h, ow, oh)) { gfx::gEscenas = 8; appSurf = sid(gfx::surfaceCreate(appW, appH)); gfx::gEscenas = 0; h = sh(Value(appSurf)); } else if (ow != appW || oh != appH) gfx::surfaceReplace(h, appW, appH);
    if (gPrevio) { resetState(); gfx::setFilter(false); gPrevio(); while (gfx::surfaceTarget()) gfx::surfaceResetTarget(); }
    if (mods::fuente() > 0 && gHache.size() < fonts.size()) { resetState(); mideHaches(); }
    resetState(); gfx::setFilter(false); gfx::surfaceSetTarget(h); gfx::clearAlpha(0, 1);
    Camera* cm = viewOn && viewVis[0] ? cams.get(viewCam[0]) : nullptr; if (cm && cm->w > 0 && cm->h > 0) gfx::setCamera(cm->x, cm->y, cm->w, cm->h, 0, 0, appW, appH, cm->ang); else gfx::setCamera(0, 0, roomW, roomH, 0, 0, appW, appH, 0);
    std::unordered_map<int, bool> hid; for (auto& l : layers) if (!l->visible) hid[l->id] = true;
    auto collect = [&](bool world) { gItems.clear(); if (world) { uint32_t k = 0; for (auto& l : layers) { if (!l->visible) continue; if (l->type == 1) gItems.push_back({l->depth, 1, k++, l.get()}); else if (!l->spr.empty()) gItems.push_back({l->depth, 2, k++, l.get()}); } } for (Inst* i : insts) if (i->active && !i->dead && i->visible && !(i->layer >= 0 && !hid.empty() && hid.count(i->layer))) gItems.push_back({i->depth, 3, i->seq, i}); std::sort(gItems.begin(), gItems.end(), [](const Item& p, const Item& q) { if (p.depth != q.depth) return p.depth > q.depth; if (p.kind != q.kind) return p.kind < q.kind; return p.seq < q.seq; }); for (auto& q : gItems) if (q.kind == 3) ++((Inst*)q.p)->rc; };
    collect(true); std::vector<Item> it; it.swap(gItems); double last = 1e18;
    for (auto& q : it) { if (q.depth < last) { drawPartSystems(last, q.depth); last = q.depth; } if (q.kind == 1) drawBg((LayerRt*)q.p); else if (q.kind == 2) { LayerRt* l = (LayerRt*)q.p; for (auto& s : l->spr) if (s.sprite >= 0) sprDraw(sprites[s.sprite], s.frame, s.x + l->x, s.y + l->y, s.xs, s.ys, s.rot, s.col & 0xFFFFFF, (s.col >> 24) / 255.f); }
        else { Inst* i = (Inst*)q.p; if (i->dead || !i->active) continue;
            // La entrada del jefe se sigue calculando todo el combate con un recorte que ya borra la superficie entera (radio 1200 en una de 480x270):
            // no se ve nada, asi que se salta (misma imagen; evita un cambio de superficie, redibujar los objetos y una pasada a pantalla completa).
            { static int intro = -2; if (intro == -2) { intro = -1; auto z = G.assetIdx.find("bossIntroEffect"); if (z != G.assetIdx.end()) intro = z->second; }
              if (i->object == intro) { static const int rc = nid("cutOutCircleRadius"); if (getVar(i, rc).num() >= 1200) continue; } }
            { static int fondo = -2; if (fondo == -2) { auto z = G.assetIdx.find("oLeviathanBackground"); fondo = z != G.assetIdx.end() ? z->second : -1; }   // con opacidad 0 no se ve y calculaba dos superficies de 960x960
              gFondoLev = fondo; if (i->object == fondo) { static const int al = nid("alphaLerp"); if (getVar(i, al).num() < 1.0 / 255) continue; } }
            if (mods::oculto(i->object)) { if (mods::sinSangre()) { static const int ba = nid("bloodArray"), sa = nid("storeArray"); for (int v : {ba, sa}) { Value A = getVar(i, v); if (A.isArr()) A.a->v.clear(); } } continue; } { extern bool gCompleto; const bool suave = !gCompleto && i->object == gFondoLev; if (suave) gfx::setFilter(true);   // el fondo a media resolucion: promediar el tramado en vez de saltarse pixeles (deja franjas)
              if (eventCode(i->object, 8, 0) >= 0) runEvent(i, 8, 0); else drawInst(i); if (suave) gfx::setFilter(gFilter); } } }
    drawPartSystems(last, -1e18); for (auto& q : it) if (q.kind == 3) Value::drop(V_OBJ, (Inst*)q.p); it.clear();
    while (gfx::surfaceTarget()) gfx::surfaceResetTarget();
    resetState(); gfx::setCamera(0, 0, cfg.w, cfg.h, 0, 0, cfg.w, cfg.h, 0); if (appDraw) { gfx::setBlendExt(2, 1); surfDraw(h, 0, 0, (float)appW, (float)appH, 0, 0, (float)cfg.w / appW, (float)cfg.h / appH, 0, 0xFFFFFF, 1); gfx::setBlend(0); }
    gInGui = true; guiCam(); collect(false); it.swap(gItems); for (int sub : {74, 64, 75}) if (sub < (int)evObjs[8].size() && !evObjs[8][sub].empty()) for (auto& q : it) { Inst* i = (Inst*)q.p; if (!i->dead && i->active) runEvent(i, 8, sub); } for (auto& q : it) Value::drop(V_OBJ, (Inst*)q.p); gInGui = false;
    while (gfx::surfaceTarget()) gfx::surfaceResetTarget(); pintaDiferido(); resetState(); sweep();
}

// ---- videos: el juego pide cada fotograma como una superficie (formato 0, RGBA) y la dibuja estirada
namespace video { const Api* api = nullptr; }
static int gVideoSup = 0;
FN(video_open) { if (video::api && video::api->abre(S(0))) return Value(); logf("[video] %s: sin reproducir\n", S(0).c_str()); G.asyncEvent(70, {{"type", Value("video_end")}}); return Value(); }
FN(video_close) { if (video::api) video::api->cierra(); return Value(); }
FN(video_get_status) { return Value(video::api ? video::api->estado() : 0); }
FN(video_get_format) { return Value(0); }
FN(video_get_position) { return Value(video::api ? video::api->posicion() : 0.0); }
FN(video_get_duration) { return Value(video::api ? video::api->duracion() : 0.0); }
FN(video_set_volume) { if (video::api) video::api->volumen((float)N(0)); return Value(); }
FN(video_seek_to) { return Value(); }   // el juego solo rebobina al principio, antes de empezar o al cerrar
FN(video_draw) {
    ArrObj* r = newArr(3); r->v[0] = Value(-1); r->v[1] = Value(-1); r->v[2] = Value(-1);
    if (!video::api || !video::api->estado()) return Value(r);
    const uint8_t* px = nullptr; int w = 0, h = 0; if (video::api->cuadro(px, w, h)) gVideoSup = gfx::imagenViva(gVideoSup, px, w, h);
    if (gVideoSup) { r->v[0] = Value(0); r->v[1] = Value(sid(gVideoSup)); }
    return Value(r);
}

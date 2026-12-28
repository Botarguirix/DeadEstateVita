// Runtime: valores, instancias, eventos, salas, paso y recolector de ciclos.
#include "rt.h"
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <ctime>

double nowMs() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
// ---- registro: en la Vita se guarda en memoria y lo escribe un hilo aparte (escribir linea a linea bloquea el frame)
#ifdef __vita__
#include "sysmutex.h"
#include <psp2/io/fcntl.h>
#include <psp2/kernel/threadmgr.h>
static vs::SysMutex& logMx() { static vs::SysMutex m; return m; } static std::string gLogB; static size_t gLogN = 0; static bool gLogNew = true;
void logFlush() { std::string t; { vs::SysLock lk(logMx()); t.swap(gLogB); } if (t.empty() || G.cfg.save.empty()) return; SceUID f = sceIoOpen((G.cfg.save + "/dead.log").c_str(), SCE_O_WRONLY | SCE_O_CREAT | (gLogNew ? SCE_O_TRUNC : SCE_O_APPEND), 0666); gLogNew = false; if (f >= 0) { sceIoWrite(f, t.data(), t.size()); sceIoClose(f); } }
void logf(const char* f, ...) { char b[1024]; va_list ap; va_start(ap, f); int n = std::vsnprintf(b, sizeof b, f, ap); va_end(ap); if (n <= 0) return; vs::SysLock lk(logMx()); if (gLogN < 4u << 20) { gLogN += n; gLogB += b; } }
#else
static FILE* gLogF = nullptr; static size_t gLogN = 0;
void logf(const char* f, ...) { char b[1024]; va_list ap; va_start(ap, f); int n = std::vsnprintf(b, sizeof b, f, ap); va_end(ap); if (n <= 0) return;
    if (!gLogF && !G.cfg.save.empty()) gLogF = std::fopen((G.cfg.save + "/dead.log").c_str(), "w");
    if (gLogF && gLogN < 4u << 20) { gLogN += n; std::fputs(b, gLogF); }
    std::fputs(b, stdout);
}
void logFlush() { if (gLogF) std::fflush(gLogF); std::fflush(stdout); }
#endif

// ---- valores
std::string realStr(double d) { char b[64]; if (std::isnan(d)) return "NaN"; if (std::isinf(d)) return d > 0 ? "inf" : "-inf"; if (d == std::floor(d) && std::fabs(d) < 1e18) std::snprintf(b, sizeof b, "%lld", (long long)d); else std::snprintf(b, sizeof b, "%.2f", d); return b; }
double Value::numSlow() const { if (t == V_I64) return (double)i; if (t == V_STR) return std::strtod(s->s.c_str(), nullptr); return 0; }
std::string Value::str() const { switch (t) { case V_REAL: case V_BOOL: return realStr(r); case V_I64: return std::to_string(i); case V_STR: return s->s; case V_ARR: { std::string o = "[ "; for (size_t k = 0; k < a->v.size(); k++) { if (k) o += ","; o += a->v[k].isStr() ? "\"" + a->v[k].s->s + "\"" : a->v[k].str(); } return o + " ]"; }
    case V_OBJ: if (o->kind == O_METHOD) return "function"; return jsonStr(*this).s->s; default: return "undefined"; } }
bool valEq(const Value& a, const Value& b) { if (a.isNum() && b.isNum()) { if (a.t == V_I64 && b.t == V_I64) return a.i == b.i; double p = a.num(), q = b.num(); return p == q || std::fabs(p - q) <= 1e-5; } if (a.t == V_STR && b.t == V_STR) return a.s->s == b.s->s; if (a.isUndef() && b.isUndef()) return true;
    if (a.t != b.t) return false; if (a.t == V_ARR) return a.a == b.a; if (a.t == V_OBJ) { if (a.o == b.o) return true; if (a.o->kind == O_METHOD && b.o->kind == O_METHOD) return ((Method*)a.o)->func == ((Method*)b.o)->func && valEq(((Method*)a.o)->self, ((Method*)b.o)->self); } return false; }
int valCmp(const Value& a, const Value& b) { if (a.t == V_STR && b.t == V_STR) { int k = a.s->s.compare(b.s->s); return k < 0 ? -1 : k > 0; } if (!(a.isNum() || a.isStr()) || !(b.isNum() || b.isStr())) return 2; double p = a.num(), q = b.num(); return std::fabs(p - q) <= 1e-5 ? 0 : p < q ? -1 : p > q ? 1 : 2; }

// ---- objetos y recolector
static Obj gHead; static size_t gLive = 0, gGcAt = 20000;
void trackObj(Obj* o) { if (!gHead.next) gHead.next = gHead.prev = &gHead; o->next = gHead.next; o->prev = &gHead; gHead.next->prev = o; gHead.next = o; gLive++; }
Obj::~Obj() { if (prev && next && this != &gHead) { prev->next = next; next->prev = prev; gLive--; } if (lay && !lay->shared) delete lay; }
static std::vector<ArrObj*> gArrSeen; static std::vector<const Value*> gWork;
static std::unordered_map<ArrObj*, bool> gArrMark;
static void markV(const Value& v) { if (v.t == V_ARR) { if (gArrMark.emplace(v.a, true).second) for (auto& x : v.a->v) if (x.t >= V_ARR) gWork.push_back(&x); } else if (v.t == V_OBJ && !v.o->mark) { v.o->mark = true; for (auto& x : v.o->f) if (x.t >= V_ARR) gWork.push_back(&x); if (v.o->kind == O_METHOD) gWork.push_back(&((Method*)v.o)->self); } }
static void markO(Obj* o) { if (!o) return; for (auto& x : o->f) if (x.t >= V_ARR) markV(x); }
void Game::gc() {
    // El juego apunta aqui cada pantalla de cada piso y no lo lee ni lo vacia nunca: sin esto la memoria crece en cada piso
    { static const int as = nid("allScreens"); Value v = getVar(global, as); if (v.isNum()) if (auto* l = lists.get(v)) l->clear(); }
    double t = nowMs(); size_t antes = gLive; gArrMark.clear(); for (Obj* o = gHead.next; o && o != &gHead; o = o->next) o->mark = false;
    global->mark = true; markO(global); for (auto& c : code) if (c.statics) { c.statics->mark = true; markO(c.statics); }
    for (Inst* i : insts) markO(i);
    for (Inst* i : graveyard) markO(i);
    for (auto& s : saved) for (Inst* i : s.second.insts) markO(i);
    for (auto& m : maps.v) if (m) for (auto& e : m->m) { markV(e.second.first); markV(e.second.second); }
    for (auto& l : lists.v) if (l) for (auto& e : *l) markV(e);
    for (auto& g : grids.v) if (g) for (auto& e : g->v) markV(e);
    for (auto& p : prios.v) if (p) for (auto& e : p->v) markV(e.second);
    while (!gWork.empty()) { const Value* v = gWork.back(); gWork.pop_back(); markV(*v); }
    std::vector<Obj*> dead; for (Obj* o = gHead.next; o && o != &gHead; o = o->next) if (!o->mark) { ++o->rc; dead.push_back(o); }
    for (Obj* o : dead) { ValVec f; f.swap(o->f); if (o->kind == O_METHOD) { Value s = std::move(((Method*)o)->self); } }
    for (Obj* o : dead) Value::drop(V_OBJ, o);
    gGcAt = std::max<size_t>(20000, gLive * 2); if (cfg.verbose || nowMs() - t > 4) logf("[gc] %d -> %d objetos, %.1f ms\n", (int)antes, (int)gLive, nowMs() - t);
}

// DE_MEMORIA=1 (PC): lo que ocupan las salas y los objetos al salir
void censoMemoria() {
    size_t b = 0, llenas = 0, ob = 0; for (auto& r : G.rooms) { b += sizeof r + r.name.capacity() + r.insts.capacity() * sizeof(RoomInst); llenas += r.parsed; for (auto& l : r.layers) b += sizeof l + l.name.capacity() + l.insts.capacity() * 4 + l.spr.capacity() * sizeof(AssetSpr); }
    for (Obj* o = gHead.next; o && o != &gHead; o = o->next) ob += sizeof(Obj) + o->f.size() * sizeof(Value);
    logf("[memoria] %d salas (%d llenas): %d KB | %d objetos: %d KB\n", (int)G.rooms.size(), (int)llenas, (int)(b >> 10), (int)gLive, (int)(ob >> 10));
}
void gcCenso() { G.gc(); int sm = 0; std::map<int, int> rcs; for (Obj* o = gHead.next; o && o != &gHead; o = o->next) if (!o->mark) { sm++; rcs[o->rc]++; if (sm % 4000 == 1) logf("   rc %d %s campos %d\n", o->rc, o->kind == O_METHOD ? (((Method*)o)->func >= kCodeBase ? G.code[((Method*)o)->func - kCodeBase].name : "int") : o->ctor >= 0 ? G.code[o->ctor].name : "suelto", (int)o->f.size()); } logf("[censo] sin marcar tras recoger: %d\n", sm); for (auto& e : rcs) logf("   rc %d: %d\n", e.first, e.second); std::map<std::string, int> m; for (Obj* o = gHead.next; o && o != &gHead; o = o->next) { std::string k = o->kind == O_METHOD ? "metodo " + std::string(((Method*)o)->func >= kCodeBase ? G.code[((Method*)o)->func - kCodeBase].name : "int") : o->ctor >= 0 ? std::string("struct ") + G.code[o->ctor].name : "struct suelto"; m[k]++; } std::vector<std::pair<int, std::string>> v; for (auto& e : m) v.push_back({e.second, e.first}); std::sort(v.rbegin(), v.rend()); logf("[censo] %d objetos, %d instancias, mapas %d listas %d rejillas %d bufs %d\n", (int)gLive, (int)G.insts.size(), (int)G.maps.v.size(), (int)G.lists.v.size(), (int)G.grids.v.size(), (int)G.bufs.v.size()); for (size_t k = 0; k < v.size() && k < 25; k++) logf("  %7d %s\n", v[k].first, v[k].second.c_str()); }
// ---- azar: WELL512, el generador de GameMaker
void Game::seed(uint32_t s) { for (int k = 0; k < 16; k++) { s = (s * 214013u + 2531011u) >> 16 & 0x7fffffff; rs[k] = s; } ri = 0; }
uint32_t Game::rnd() { uint32_t a = rs[ri], c = rs[(ri + 13) & 15], b = a ^ c ^ (a << 16) ^ (c << 15); c = rs[(ri + 9) & 15]; c ^= c >> 11; a = rs[ri] = b ^ c; uint32_t e = a ^ ((a << 5) & 0xDA442D24u); ri = (ri + 15) & 15; a = rs[ri]; rs[ri] = a ^ b ^ e ^ (a << 2) ^ (b << 18) ^ (c << 28); return rs[ri]; }
double Game::random(double n) { return rnd() * 2.3283064365386963e-10 * n; }

// ---- caja de colision (el juego usa el modo compatible: bordes enteros; aqui derecha y abajo son exclusivos)
void Game::spriteBox(const Inst* i, float bb[4]) {
    int m = maskOf(i); if (m < 0 || m >= (int)sprites.size()) { bb[0] = bb[2] = i->x; bb[1] = bb[3] = i->y; return; }
    const Sprite& s = sprites[m]; float l = (s.l - s.ox) * i->xs, r = (s.r + 1 - s.ox) * i->xs, t = (s.t - s.oy) * i->ys, b = (s.b + 1 - s.oy) * i->ys; if (l > r) std::swap(l, r); if (t > b) std::swap(t, b);
    if (i->ang != 0) { double a = i->ang * M_PI / 180, c = std::cos(a), n = std::sin(a); float X[4] = {l, r, l, r}, Y[4] = {t, t, b, b}; float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; for (int k = 0; k < 4; k++) { float x = (float)(X[k] * c + Y[k] * n), y = (float)(-X[k] * n + Y[k] * c); x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); } l = x0; r = x1; t = y0; b = y1; }
    bb[0] = std::floor(i->x + l + 0.5f); bb[1] = std::floor(i->y + t + 0.5f); bb[2] = std::floor(i->x + r + 0.5f); bb[3] = std::floor(i->y + b + 0.5f);
}
const float* Game::bbox(Inst* i) { if (!i->bbOk) { spriteBox(i, i->bb); i->bbOk = true; } return i->bb; }

// ---- integradas
static double fps_ = 60; void setFps(double f) { fps_ = f; }
Value getBuiltin(Inst* i, int b) {
    const Sprite* s = i->sprite >= 0 && i->sprite < (int)G.sprites.size() ? &G.sprites[i->sprite] : nullptr;
    switch (b) { case B_x: return Value((double)i->x); case B_y: return Value((double)i->y); case B_xprevious: return Value((double)i->xprev); case B_yprevious: return Value((double)i->yprev); case B_xstart: return Value((double)i->xstart); case B_ystart: return Value((double)i->ystart);
    case B_hspeed: return Value((double)i->hsp); case B_vspeed: return Value((double)i->vsp); case B_speed: return Value((double)i->spd); case B_direction: return Value((double)i->dir); case B_friction: return Value((double)i->fric); case B_gravity: return Value((double)i->grav); case B_gravity_direction: return Value((double)i->gravDir);
    case B_object_index: return Value(i->object); case B_id: return Value(i->id); case B_solid: return Value(i->solid); case B_persistent: return Value(i->persistent); case B_visible: return Value(i->visible); case B_depth: return Value(i->depth); case B_layer: return Value(i->layer);
    case B_sprite_index: return Value(i->sprite); case B_image_index: return Value((double)i->img); case B_image_number: return Value(s ? (int)std::max(s->frames.size(), s->dyn.size()) : 0); case B_image_speed: return Value((double)i->imgSpd); case B_image_xscale: return Value((double)i->xs); case B_image_yscale: return Value((double)i->ys);
    case B_image_angle: return Value((double)i->ang); case B_image_alpha: return Value((double)i->alpha); case B_image_blend: return Value(i->blend); case B_bbox_left: return Value((double)G.bbox(i)[0]); case B_bbox_top: return Value((double)G.bbox(i)[1]); case B_bbox_right: return Value((double)G.bbox(i)[2] - 1); case B_bbox_bottom: return Value((double)G.bbox(i)[3] - 1);
    case B_sprite_width: return Value(s ? s->w * (double)i->xs : 0.0); case B_sprite_height: return Value(s ? s->h * (double)i->ys : 0.0); case B_sprite_xoffset: return Value(s ? s->ox * (double)i->xs : 0.0); case B_sprite_yoffset: return Value(s ? s->oy * (double)i->ys : 0.0); case B_mask_index: return Value(i->maskIdx); case B_alarm: return Value(i->alarm[0]); }
    return Value();
}
static void fromVec(Inst* i) { i->spd = std::hypot(i->hsp, i->vsp); if (i->spd > 0) { double a = std::atan2(-i->vsp, i->hsp) * 180 / M_PI; i->dir = (float)(a < 0 ? a + 360 : a); } }
static void toVec(Inst* i) { i->hsp = (float)(i->spd * std::cos(i->dir * M_PI / 180)); i->vsp = (float)(-i->spd * std::sin(i->dir * M_PI / 180)); }
void setBuiltin(Inst* i, int b, const Value& v) {
    float f = (float)v.num();
    switch (b) { case B_x: if (i->x != f) { i->x = f; i->bbOk = false; } break; case B_y: if (i->y != f) { i->y = f; i->bbOk = false; } break; case B_xprevious: i->xprev = f; break; case B_yprevious: i->yprev = f; break; case B_xstart: i->xstart = f; break; case B_ystart: i->ystart = f; break;
    case B_hspeed: i->hsp = f; fromVec(i); break; case B_vspeed: i->vsp = f; fromVec(i); break; case B_speed: i->spd = f; toVec(i); break; case B_direction: i->dir = f; toVec(i); break; case B_friction: i->fric = f; break; case B_gravity: i->grav = f; break; case B_gravity_direction: i->gravDir = f; break;
    case B_solid: i->solid = v.truthy(); break; case B_persistent: i->persistent = v.truthy(); break; case B_visible: i->visible = v.truthy(); break; case B_depth: if (i->depth != v.num()) { i->depth = v.num(); G.orderDirty = true; } break;
    case B_layer: if (LayerRt* l = G.layer(v)) { i->layer = l->id; i->depth = l->depth; G.orderDirty = true; } break; case B_sprite_index: { int k = v.isUndef() ? -1 : v.ival(); if (k != i->sprite) { i->sprite = k; i->bbOk = false; int n = k >= 0 && k < (int)G.sprites.size() ? (int)G.sprites[k].frames.size() : 0; if (n && i->img >= n) i->img = std::fmod(i->img, (float)n); } break; }
    case B_image_index: i->img = f; break; case B_image_speed: i->imgSpd = f; break; case B_image_xscale: if (i->xs != f) { i->xs = f; i->bbOk = false; } break; case B_image_yscale: if (i->ys != f) { i->ys = f; i->bbOk = false; } break; case B_image_angle: if (i->ang != f) { i->ang = f; i->bbOk = false; } break;
    case B_image_alpha: i->alpha = f; break; case B_image_blend: i->blend = (uint32_t)v.toI64() & 0xFFFFFF; break; case B_mask_index: i->maskIdx = v.ival(); i->bbOk = false; break; }
}
extern int gCursorSprite; int gCursorSprite = -1;
Value getGlobalB(int b, int k, Ctx& c) {
    static const auto tmNow = []() -> std::tm { std::time_t t = std::time(nullptr); std::tm r = *std::localtime(&t); return r; };
    switch (b) { case B_room: return Value(G.room); case B_room_first: return Value(0); case B_room_last: return Value((int)G.rooms.size() - 1); case B_room_width: return Value(G.roomW); case B_room_height: return Value(G.roomH); case B_room_speed: return Value(G.gameSpeed);
    case B_current_time: return Value(std::floor(G.cfg.seed >= 0 ? G.frame * 1000.0 / 60 + (++G.detLect) * 0.01 : nowMs() - G.t0)); case B_current_year: return Value(tmNow().tm_year + 1900); case B_current_month: return Value(tmNow().tm_mon + 1); case B_current_day: return Value(tmNow().tm_mday); case B_current_hour: return Value(tmNow().tm_hour); case B_current_minute: return Value(tmNow().tm_min); case B_current_second: return Value(tmNow().tm_sec); case B_current_weekday: return Value(tmNow().tm_wday);
    case B_fps: case B_fps_real: return Value(fps_); case B_mouse_x: case B_mouse_y: { Camera* m = G.viewOn ? G.cams.get(G.viewCam[0]) : nullptr; double w = m ? m->w : G.appW, h = m ? m->h : G.appH; return b == B_mouse_x ? Value(std::floor((m ? m->x : 0) + G.in.mx * w / G.cfg.w)) : Value(std::floor((m ? m->y : 0) + G.in.my * h / G.cfg.h)); }
    case B_mouse_button: for (int q = 1; q < 4; q++) if (G.in.mb[q]) return Value(q); return Value(0); case B_keyboard_key: for (int q = 8; q < 256; q++) if (G.in.key[q]) return Value(q); return Value(0); case B_keyboard_lastkey: return Value(G.in.lastKey); case B_keyboard_lastchar: return Value(G.in.lastChar); case B_keyboard_string: return Value(G.in.text);
    case B_view_current: return Value(0); case B_view_camera: return Value(k >= 0 && k < 8 ? G.viewCam[k] : -1); case B_view_enabled: return Value(G.viewOn); case B_view_visible: return Value(k >= 0 && k < 8 && G.viewVis[k]); case B_application_surface: return Value(G.appSurf); case B_delta_time: return Value(G.deltaUs);
    case B_working_directory: case B_program_directory: case B_game_save_id: return Value(""); case B_os_type: return Value(0); case B_async_load: return Value(G.asyncMap); case B_instance_count: return Value((int)G.insts.size()); case B_undefined: return Value::undef(); case B_infinity: return Value((double)INFINITY); case B_cursor_sprite: return Value(gCursorSprite); case B_room_persistent: return Value(G.roomPersist[G.room]); }
    (void)c; return Value();
}
void setGlobalB(int b, int k, const Value& v) { switch (b) { case B_view_enabled: G.viewOn = v.truthy(); break; case B_view_camera: if (k >= 0 && k < 8) G.viewCam[k] = v.ival(); break; case B_view_visible: if (k >= 0 && k < 8) G.viewVis[k] = v.truthy(); break; case B_room_speed: G.gameSpeed = v.num(); break; case B_room: G.gotoRoom(v.ival()); break; case B_keyboard_string: G.in.text = v.str(); break; case B_keyboard_lastchar: G.in.lastChar = v.str(); break; case B_keyboard_lastkey: G.in.lastKey = v.ival(); break; case B_cursor_sprite: gCursorSprite = v.ival(); break; case B_room_persistent: G.roomPersist[G.room] = v.truthy(); break; } }

// ---- eventos
int Game::eventCode(int o, int type, int sub, int* own) { int k = type << 16 | sub; for (; o >= 0; o = objs[o].parent) { auto it = objs[o].ev.find(k); if (it != objs[o].ev.end()) { if (own) *own = o; return it->second; } } return -1; }
void Game::runOn(int cd, Obj* s, Obj* o) { if (cd >= 0) execCode(cd, s, o, nullptr, 0); }
bool gProf = false; std::unordered_map<int, std::pair<double, int>> gProfT;   // tiempo por codigo de evento
void Game::runEvent(Inst* i, int type, int sub) { int own = -1, cd = eventCode(i->object, type, sub, &own); if (cd < 0) return; int a = evObj, b = evType, c = evSub; evObj = own; evType = type; evSub = sub; ++i->rc; if (gProf) { double t = nowMs(); runOn(cd, i, i); auto& p = gProfT[cd]; t = nowMs() - t; p.first += t; p.second++; if (t > 8 && gProf > 0) logf("[lento] %.0f ms %s\n", t, G.code[cd].name); } else runOn(cd, i, i); evObj = a; evType = b; evSub = c; Value::drop(V_OBJ, i); }
void Game::eventAll(int type, int sub) {
    if (sub >= (int)evObjs[type].size()) return;
    static std::vector<std::vector<Inst*>> pool; static size_t lv = 0; if (pool.size() <= lv) pool.emplace_back(); size_t me = lv++; 
    for (int o : evObjs[type][sub]) { if (byObj[o].empty()) continue; std::vector<Inst*> l = std::move(pool[me]); l.assign(byObj[o].begin(), byObj[o].end()); for (Inst* i : l) ++i->rc; for (Inst* i : l) { if (!i->dead && i->active && !(nextRoom >= 0 && type != 7)) runEvent(i, type, sub); } for (Inst* i : l) Value::drop(V_OBJ, i); l.clear(); pool[me] = std::move(l); }
    lv--;
}
void Game::asyncEvent(int sub, std::vector<std::pair<const char*, Value>> kv) { Value m = newMap(); for (auto& p : kv) mapRef(*maps.get(m), Value(p.first)) = p.second; async.push_back({sub, m}); }

// ---- instancias
LayerRt* Game::layerById(int id) { for (auto& l : layers) if (l->id == id) return l.get(); return nullptr; }
LayerRt* Game::layer(const Value& v) { if (v.isStr()) { for (auto& l : layers) if (l->name == v.s->s) return l.get(); return nullptr; } return v.isNum() ? layerById(v.ival()) : nullptr; }
void Game::setActive(Inst* i, bool a) { if (i->active == a || i->dead) return; i->active = a; auto& l = byObj[i->object]; if (a) l.push_back(i); else l.erase(std::remove(l.begin(), l.end(), i), l.end()); if (l.size() < 2) objSello++; orderDirty = true; }
namespace gfx { void preload(int tex); int supVivas(); int limpiezas(); int destinos(); int cambiosDestino(); }
// pide en segundo plano las paginas de un sprite que va a verse; una vez por sala
static void pideSprite(int k) {
    static std::vector<int> hecho; if (k < 0 || k >= (int)G.sprites.size() || !G.sprites[k].alive) return; if ((int)hecho.size() <= k) hecho.resize(G.sprites.size(), -1);
    if (hecho[k] == G.room) return; hecho[k] = G.room; int u = -1; for (int t : G.sprites[k].frames) if (t >= 0 && t < (int)G.tpag.size() && G.tpag[t].page != u) gfx::preload(u = G.tpag[t].page);
}
static Inst* rawInst(int obj, double x, double y, int id) {
    pideSprite(G.objs[obj].sprite);
    ObjDef& o = G.objs[obj]; Inst* i = new Inst(); i->rc = 1; i->lay = &o.lay; i->id = id; i->object = obj; i->x = i->xprev = i->xstart = (float)x; i->y = i->yprev = i->ystart = (float)y; i->sprite = o.sprite; i->maskIdx = o.mask; i->visible = o.visible; i->solid = o.solid; i->persistent = o.persistent; i->depth = o.depth; i->seq = G.nextSeq++;
    i->f.reserve(o.lay.ids.size()); G.byId[id] = i; G.insts.push_back(i); G.byObj[obj].push_back(i); if (G.byObj[obj].size() < 2) G.objSello++; G.orderDirty = true; return i;
}
Obj* gIniciales = nullptr;   // struct del ultimo argumento de instance_create_*: entra despues de PreCreate y antes de Create, como en GameMaker
Inst* Game::create(double x, double y, int obj, int lay, double dep, bool withLayer, const RoomInst*, bool run) {
    Obj* ini = gIniciales; gIniciales = nullptr;
    if (obj < 0 || obj >= (int)objs.size()) { logf("[gml] crear objeto %d inexistente\n", obj); return nullptr; }
    Inst* i = rawInst(obj, x, y, nextId++); i->depth = dep; i->layer = lay; if (withLayer) if (LayerRt* l = layerById(lay)) i->depth = l->depth;
    if (run) { runEvent(i, 14, 0);
        if (ini && ini->lay) for (size_t k = 0; k < ini->lay->ids.size() && k < ini->f.size(); k++) if (ini->f[k].t != V_UNSET) setVar(i, ini->lay->ids[k], ini->f[k]);
        runEvent(i, 0, 0); i->created = true; } return i;
}
void Game::destroy(Inst* i, bool ev) { if (i->dead) return; if (ev) { static std::vector<Inst*> en; if (std::find(en.begin(), en.end(), i) != en.end()) return; en.push_back(i); runEvent(i, 1, 0); en.erase(std::remove(en.begin(), en.end(), i), en.end()); if (i->dead) return; } runEvent(i, 12, 0); if (i->dead) return; i->dead = true; auto& l = byObj[i->object]; l.erase(std::remove(l.begin(), l.end(), i), l.end()); objSello++; graveyard.push_back(i); }
void Game::sweep() { if (graveyard.empty()) return; insts.erase(std::remove_if(insts.begin(), insts.end(), [](Inst* i) { return i->dead; }), insts.end()); for (size_t k = 0; k < graveyard.size(); k++) { Inst* i = graveyard[k]; auto it = byId.find(i->id); if (it != byId.end() && it->second == i) byId.erase(it); } std::vector<Inst*> g; g.swap(graveyard); for (Inst* i : g) Value::drop(V_OBJ, i); orderDirty = true; }

// ---- salas
void Game::gotoRoom(int r) { if (r >= 0 && r < (int)rooms.size()) nextRoom = r; else logf("[gml] sala %d inexistente\n", r); }
void Game::enterRoom(int r) {
    double t = nowMs(); int prev = room; std::vector<Inst*> pers;
    if (room >= 0) {
        eventAll(7, 5); nextRoom = -1; sweep(); bool keep = roomPersist.count(room) ? roomPersist[room] : rooms[room].persistent; SavedRoom sr;
        std::vector<Inst*> all; all.swap(insts); for (auto& l : byObj) l.clear(); objSello++;
        for (Inst* i : all) { if (i->persistent) { pers.push_back(i); continue; } if (keep) { sr.insts.push_back(i); byId.erase(i->id); continue; } if (!i->dead) { runEvent(i, 12, 0); } i->dead = true; byId.erase(i->id); Value::drop(V_OBJ, i); }
        for (Inst* i : insts) { byId.erase(i->id); i->dead = true; Value::drop(V_OBJ, i); }
        insts.clear(); graveyard.clear(); if (keep) { sr.layers = std::move(layers); saved[room] = std::move(sr); }
    }
    nextRoom = -1; layers.clear(); room = r; RoomDef& R = rooms[r]; parseRoom(R);
    // R y sus listas no valen en cuanto se ejecute codigo del juego: room_duplicate/room_add mueven la lista de salas
    const int ccSala = R.cc; const std::string nombre = R.name; for (auto& l : R.layers) { if (l.type == 1) pideSprite(l.bg.sprite); for (auto& q : l.spr) pideSprite(q.sprite); } roomW = R.w; roomH = R.h; orderDirty = true; for (auto& l : byObj) l.clear(); objSello++;
    for (Inst* i : pers) { insts.push_back(i); if (i->active) byObj[i->object].push_back(i); } objSello++;
    std::vector<std::pair<Inst*, RoomInst>> fresh; auto sv = saved.find(r);
    if (sv != saved.end()) { layers = std::move(sv->second.layers); for (Inst* i : sv->second.insts) { insts.push_back(i); byId[i->id] = i; if (i->active) byObj[i->object].push_back(i); } objSello++; saved.erase(sv); }
    else {
        std::unordered_map<int, int> il; for (auto& l : R.layers) { auto q = std::make_unique<LayerRt>(); q->id = l.id; q->name = l.name; q->type = l.type; q->depth = l.depth; q->x = l.x; q->y = l.y; q->hs = l.hs; q->vs = l.vs; q->visible = l.visible; q->bg = l.bg; if (l.type == 1) q->bg.id = nextLayer++; q->spr = l.spr; for (int k : l.insts) il[k] = (int)layers.size(); layers.push_back(std::move(q)); }
        for (auto& ri : R.insts) { if (ri.obj < 0 || byId.count(ri.id)) continue; Inst* i = rawInst(ri.obj, ri.x, ri.y, ri.id); i->xs = ri.xs; i->ys = ri.ys; i->ang = ri.rot; i->imgSpd = ri.ispd; i->img = (float)ri.iidx; i->blend = ri.col & 0xFFFFFF; i->alpha = (ri.col >> 24) / 255.f; auto it = il.find(ri.id); if (it != il.end()) { i->layer = layers[it->second]->id; i->depth = layers[it->second]->depth; } fresh.push_back({i, ri}); }
        for (auto& p : fresh) { Inst* i = p.first; if (i->dead) continue; runEvent(i, 14, 0); if (p.second.pcc >= 0) runOn(p.second.pcc, i, i); runEvent(i, 0, 0); if (!i->dead && p.second.cc >= 0) runOn(p.second.cc, i, i); i->created = true; }
        if (!started) { started = true; eventAll(7, 2); }
        if (ccSala >= 0) { static Inst* dum = nullptr; if (!dum) { dum = new Inst(); dum->rc = 1; dum->lay = new Layout(); } runOn(ccSala, dum, dum); }
    }
    int nr = nextRoom; nextRoom = -1; eventAll(7, 4); if (nr >= 0 && nextRoom < 0) nextRoom = nr; sweep();
    extern int limpiaSup(); const int ls = limpiaSup(); logf("[sala] %d %s (antes %d): %d instancias, %.0f ms, %d superficies (%d liberadas), %d limpiezas, %d destinos (%d cambiados)\n", r, nombre.c_str(), prev, (int)insts.size(), nowMs() - t, gfx::supVivas(), ls, gfx::limpiezas(), gfx::destinos(), gfx::cambiosDestino());
}
void initGlobals();
void Game::start() {
    t0 = nowMs(); global = newStruct(); ++global->rc; seed(cfg.seed >= 0 ? (uint32_t)cfg.seed : 0); initGlobals();
    if (d.ch.count("GLOB")) for (uint32_t k = 0, c = d.cnt("GLOB"); k < c; k++) runOn(d.at("GLOB", (int)k), global, global);
    uint32_t g = d.ch["GEN8"].first; nextRoom = d.i(g + 132);
}
static bool overInst(Inst* i, double mx, double my) { const float* b = G.bbox(i); return mx >= b[0] && mx < b[2] && my >= b[1] && my < b[3]; }
bool Game::step() {
    if (global) { static const int ws = nid("windowSize"); bool hay = false; const Value v = getVar(global, ws, &hay); if (hay && v.toI64() != 2) setVar(global, ws, Value(2.0)); }   // escala 2 fija: 480x270 al doble llena la Vita
    if (ended) { eventAll(7, 3); return false; }
    if (nextRoom >= 0) { for (int g = 0; nextRoom >= 0 && g < 20; g++) enterRoom(nextRoom); }
    frame++; detLect = 0; { extern double gPasoT; gPasoT = nowMs(); }
    { std::vector<std::pair<int, Value>> q; q.swap(async); for (auto& a : q) { asyncMap = a.second.ival(); eventAll(7, a.first); maps.del(asyncMap); asyncMap = -1; } }
    for (size_t k = 0; k < insts.size(); k++) { Inst* i = insts[k]; if (!i->active || i->dead) continue; i->xprev = i->x; i->yprev = i->y;
        if (i->sprite >= 0 && i->sprite < (int)sprites.size() && i->imgSpd != 0) { const Sprite& s = sprites[i->sprite]; int n = (int)std::max(s.frames.size(), s.dyn.size()); if (n > 0) { i->img += i->imgSpd * (s.speedType ? s.speed : (float)(s.speed / gameSpeed)); if (i->img >= n) { i->img -= n * std::floor(i->img / n); runEvent(i, 7, 7); } else if (i->img < 0) { i->img += n; runEvent(i, 7, 7); } } } }
    eventAll(3, 1);
    for (int al = 0; al < 12; al++) if (al < (int)evObjs[2].size()) for (int o : evObjs[2][al]) { auto l = byObj[o]; for (Inst* i : l) if (!i->dead && i->alarm[al] > 0 && --i->alarm[al] == 0) { i->alarm[al] = -1; runEvent(i, 2, al); } }
    for (size_t k = 0; k < evObjs[9].size(); k++) if (!evObjs[9][k].empty() && k < 256 && in.keyP[k]) eventAll(9, (int)k);
    if (!evObjs[6].empty()) { Ctx c{global, global}; double mx = getGlobalB(B_mouse_x, 0, c).num(), my = getGlobalB(B_mouse_y, 0, c).num(); static const int sb[][3] = {{0, 1, 0}, {1, 2, 0}, {2, 3, 0}, {4, 1, 1}, {5, 2, 1}, {6, 3, 1}, {7, 1, 2}, {8, 2, 2}, {9, 3, 2}};
        for (auto& s : sb) { if (s[0] >= (int)evObjs[6].size() || !(s[2] == 0 ? in.mb[s[1]] : s[2] == 1 ? in.mbP[s[1]] : in.mbR[s[1]])) continue; for (int o : evObjs[6][s[0]]) { auto l = byObj[o]; for (Inst* i : l) if (!i->dead && i->active && overInst(i, mx, my)) runEvent(i, 6, s[0]); } } }
    eventAll(3, 0);
    for (Inst* i : insts) if (i->active && !i->dead && (i->spd != 0 || i->grav != 0)) { if (i->fric != 0) { float s = i->spd > 0 ? std::max(0.f, i->spd - i->fric) : std::min(0.f, i->spd + i->fric); i->spd = s; toVec(i); } if (i->grav != 0) { i->hsp += (float)(i->grav * std::cos(i->gravDir * M_PI / 180)); i->vsp -= (float)(i->grav * std::sin(i->gravDir * M_PI / 180)); fromVec(i); } i->x += i->hsp; i->y += i->vsp; i->bbOk = false; }
    { extern void stepPaths(); stepPaths(); }
    eventAll(3, 2); updateParticles();
    for (auto& l : layers) { l->x += l->hs; l->y += l->vs; if (l->type == 1 && l->bg.sprite >= 0 && l->bg.spd != 0) l->bg.frame += l->bg.spdType ? l->bg.spd : (float)(l->bg.spd / gameSpeed); for (auto& s : l->spr) s.frame += s.spdType ? s.spd : (float)(s.spd / gameSpeed); }
    sweep(); if (gLive > gGcAt) gc();
    if (frame % 300 == 0) logFlush();
    return true;
}
// solo pruebas de rendimiento: mete enemigos en el centro de la sala y mantiene vivo al jugador
#if defined(DE_PRUEBAS) || !defined(__vita__)
void pruebaCrea(const std::string& que, int n) { auto it = G.assetIdx.find(que); if (it == G.assetIdx.end()) { logf("[prueba] no existe %s\n", que.c_str()); return; } int hechos = 0; static const int z = G.nid("z");
    for (int k = 0; k < n; k++) if (Inst* i = G.create(G.roomW / 2 + 40 * std::cos(k * 2.4), G.roomH / 2 + 20 + 20 * std::sin(k * 2.4), it->second, -1, 0, false, nullptr, true)) { if (!i->dead) { setVar(i, z, Value(0)); hechos++; } } logf("[prueba] %d %s\n", hechos, que.c_str()); }
void pruebaPon(const std::string& t) {   // guion "pon FRAME objeto:variable:numero": la variable en todas las instancias vivas; con ? en vez del numero, solo la escribe en el registro (lanzar a los jefes finales, que esperan al jugador)
    const size_t a = t.find(':'), b = t.rfind(':'); auto it = a == b ? G.assetIdx.end() : G.assetIdx.find(t.substr(0, a)); int n = 0;
    if (it != G.assetIdx.end()) for (int o : G.vivos(it->second)) for (Inst* i : G.byObj[o]) if (!i->dead) { const int v = G.nid(t.substr(a + 1, b - a - 1)); n++; if (t[b + 1] == '?') logf("[prueba] %s = %s\n", t.substr(0, b).c_str(), getVar(i, v).str().c_str()); else setVar(i, v, Value(std::atof(t.c_str() + b + 1))); }
    logf("[prueba] %s: %d instancias\n", t.c_str(), n);
}
void pruebaVida() { static const int hp = G.nid("hp"), mx = G.nid("maximumHp"); auto it = G.assetIdx.find("player"); if (it != G.assetIdx.end()) for (int o : G.vivos(it->second)) for (Inst* i : G.byObj[o]) { Value m = getVar(i, mx); if (m.isNum()) setVar(i, hp, m); } }
#endif

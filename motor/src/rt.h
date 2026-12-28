// Runtime de GameMaker 2.3+ (bytecode 17) para Dead Estate: datos, instancias, salas y registro de funciones.
#pragma once
#include "value.h"
#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <unordered_map>

// ---- nombres de variables: los integrados primero (indices fijos)
#define BI_INST(X) X(x) X(y) X(xprevious) X(yprevious) X(xstart) X(ystart) X(hspeed) X(vspeed) X(speed) X(direction) X(friction) X(gravity) X(gravity_direction) \
    X(object_index) X(id) X(solid) X(persistent) X(visible) X(depth) X(layer) X(sprite_index) X(image_index) X(image_number) X(image_speed) X(image_xscale) X(image_yscale) \
    X(image_angle) X(image_alpha) X(image_blend) X(bbox_left) X(bbox_right) X(bbox_top) X(bbox_bottom) X(sprite_width) X(sprite_height) X(sprite_xoffset) X(sprite_yoffset) X(mask_index) X(alarm)
#define BI_GLOB(X) X(room) X(room_first) X(room_last) X(room_width) X(room_height) X(room_speed) X(room_persistent) X(current_time) X(current_year) X(current_month) X(current_day) \
    X(current_hour) X(current_minute) X(current_second) X(current_weekday) X(fps) X(fps_real) X(mouse_x) X(mouse_y) X(mouse_button) X(keyboard_key) X(keyboard_lastkey) X(keyboard_lastchar) \
    X(keyboard_string) X(view_current) X(view_camera) X(view_enabled) X(view_visible) X(application_surface) X(delta_time) X(working_directory) X(program_directory) X(game_save_id) \
    X(os_type) X(async_load) X(event_data) X(instance_count) X(debug_mode) X(cursor_sprite) X(undefined) X(argument_count) X(infinity) X(argument)
enum BI { 
#define X(n) B_##n,
    BI_INST(X) B_INST_END, B__g = B_INST_END - 1, BI_GLOB(X) B_END
#undef X
};

// ---- datos
struct Data {
    std::vector<uint8_t> b; std::unordered_map<std::string, std::pair<uint32_t, uint32_t>> ch;
    uint32_t u(uint32_t o) const { uint32_t v; std::memcpy(&v, &b[o], 4); return v; }
    int32_t i(uint32_t o) const { return (int32_t)u(o); }
    float f(uint32_t o) const { float v; std::memcpy(&v, &b[o], 4); return v; }
    uint16_t h(uint32_t o) const { uint16_t v; std::memcpy(&v, &b[o], 2); return v; }
    const char* s(uint32_t o) const { return o ? (const char*)&b[o] : ""; }
    uint32_t cnt(const char* c) const { auto it = ch.find(c); return it == ch.end() || it->second.second < 4 ? 0 : u(it->second.first); }
    uint32_t at(const char* c, int k) const { return u(ch.at(c).first + 4 + 4 * k); }
};
struct TPag { uint16_t sx, sy, sw, sh, tx, ty, tw, th, bw, bh; int16_t page; };
struct Sprite { std::string name; int w, h, l, r, b, t, bboxMode, sep; int ox, oy; float speed; int speedType; std::vector<int> frames; uint32_t masks = 0; int nmask = 0; std::vector<uint8_t> entera;
    std::vector<int> dyn; std::vector<uint8_t> ownMask; bool alive = true; };   // dyn: texturas creadas en marcha (sprite_create_from_surface)
struct Glyph { uint16_t x, y, w, h; int16_t shift, off; std::vector<std::pair<uint16_t, int16_t>> kern; };
struct Font { std::string name; float size, sx, sy; int tpag; int asc; int lineH = 0; std::unordered_map<uint32_t, Glyph> g; int spr = -1; std::unordered_map<uint32_t, int> sprMap; int sep = 0; bool prop = false;
    // tabla directa para las letras < 256 (la hash por letra pesaba en cada texto). propia: si la fuente se movio de sitio se rehace
    const Glyph* dir[256]; const Font* propia = nullptr;
    const Glyph* glifo(uint32_t c) { if (c >= 256) { auto it = g.find(c); return it == g.end() ? nullptr : &it->second; } if (propia != this) { for (uint32_t k = 0; k < 256; k++) { auto it = g.find(k); dir[k] = it == g.end() ? nullptr : &it->second; } propia = this; } return dir[c]; } };
struct ObjDef { std::string name; int sprite, parent, mask; double depth; bool visible, solid, persistent; std::unordered_map<int, int> ev; Layout lay;   // ev: tipo<<16|sub -> codigo (solo los propios)
    std::vector<int> kids; };   // el mismo y todos sus descendientes
struct Sound { std::string name; int group, audio; float vol, pitch, len; };
struct RoomInst { float x, y; int obj, id, cc; float xs, ys, ispd; int iidx; uint32_t col; float rot; int pcc; };
struct AssetSpr { int sprite; float x, y, xs, ys; uint32_t col; float spd; int spdType; float frame, rot; };
struct BgEl { int id = -1; bool visible = true; int sprite = -1; bool htile = false, vtile = false, stretch = false; uint32_t col = 0xFFFFFFFF; float frame = 0, spd = 0; int spdType = 0; float xs = 1, ys = 1; };
struct LayerDef { std::string name; int id, type; double depth; float x, y, hs, vs; bool visible; std::vector<int> insts; BgEl bg; std::vector<AssetSpr> spr; };
struct RoomDef { std::string name; int w, h; bool persistent; int cc; bool parsed = false; uint32_t off; std::vector<RoomInst> insts; std::vector<LayerDef> layers; std::vector<int> order;
    int base = -1, id0 = 0; bool vacia = false, copiada = false; };   // copia sin rellenar de la sala base: sus instancias empiezan en id0 (ver room_duplicate)
struct Ins { uint8_t op, k; uint16_t n; int32_t a; union { double d; StrObj* s; struct { Layout* lay; int32_t slot; } ic; Value (*fn)(struct Ctx&, Value*, int); }; };
struct Code { const char* name; uint32_t addr, len, off; int nargs; bool decoded = false; std::vector<Ins> ins; int nloc = 0, narg = 0; Obj* statics = nullptr; bool staticDone = false; bool ctor = false; int fail = 0; uint32_t calls = 0; };

// ---- ejecucion
struct Ctx { Obj* self; Obj* other; };
typedef Value (*Fn)(Ctx&, Value*, int);
struct Inst : Obj {
    int id = 0, object = 0; float x = 0, y = 0, xprev = 0, yprev = 0, xstart = 0, ystart = 0, hsp = 0, vsp = 0, dir = 0, spd = 0, fric = 0, grav = 0, gravDir = 270;
    int sprite = -1, maskIdx = -1; float img = 0, imgSpd = 1, xs = 1, ys = 1, ang = 0, alpha = 1; uint32_t blend = 0xFFFFFF; bool visible = true, solid = false, persistent = false, active = true, dead = false, created = false;
    int layer = -1; double depth = 0; int alarm[12]; uint32_t seq = 0; bool bbOk = false; float bb[4]; uint32_t gridStamp = 0;
    Inst() { kind = O_INST; for (int& a : alarm) a = -1; }
};
struct LayerRt { int id; std::string name; int type; double depth; float x = 0, y = 0, hs = 0, vs = 0; bool visible = true, temp = false; BgEl bg; std::vector<AssetSpr> spr; };
struct Camera { double x = 0, y = 0, w = 0, h = 0, ang = 0; };
struct DsMap { std::map<std::string, std::pair<Value, Value>> m; };   // clave con prefijo de tipo -> (clave, valor)
struct DsGrid { int w, h; ValVec v; };
struct DsPrio { std::vector<std::pair<double, Value>> v; };
struct Buffer { std::vector<uint8_t> d; size_t pos = 0; int type = 1; };
template <class T> struct Pool { std::vector<std::unique_ptr<T>> v; T* get(int i) { return i >= 0 && i < (int)v.size() ? v[i].get() : nullptr; }
    T* get(const Value& x) { return x.isNum() ? get(x.ival()) : nullptr; }
    int add(T* p) { for (size_t k = 0; k < v.size(); k++) if (!v[k]) { v[k].reset(p); return (int)k; } v.emplace_back(p); return (int)v.size() - 1; } void del(int i) { if (get(i)) v[i].reset(); } };

struct Input { bool key[256] = {}, keyP[256] = {}, keyR[256] = {}; bool mb[4] = {}, mbP[4] = {}, mbR[4] = {}; int wheel = 0; double mx = 0, my = 0;   // mx, my: ventana
    bool pad = false, gp[16] = {}, gpP[16] = {}, gpR[16] = {}; float ax[4] = {}, margen = 0; float eje(int k) const { float o = k < 2 ? 0.f : ax[k ^ 1]; return ax[k] * ax[k] + o * o < margen * margen ? 0.f : ax[k]; } /* margen: "Stick deadzones" del juego; en la derecha cuenta la inclinacion total, para apuntar sin saltos */ int lastKey = 0; std::string lastChar, text; };
struct Cfg { std::string data, save; int w = 960, h = 540; int64_t seed = -1; bool verbose = false; };

struct Game {
    Data d; Cfg cfg; Input in;
    std::vector<std::string> names; std::unordered_map<std::string, int> nameId;
    std::vector<Code> code; std::unordered_map<std::string, int> codeByName;
    struct FuncRef { std::string name; Fn fn; int code; int val; }; std::vector<FuncRef> funcs;   // seccion FUNC
    std::vector<std::pair<int, int>> varRef;   // seccion VARI: (nombre, ambito)
    std::vector<Sprite> sprites; std::vector<TPag> tpag; std::vector<Font> fonts; std::vector<ObjDef> objs; std::vector<Sound> sounds; std::vector<RoomDef> rooms; std::vector<int> scripts;   // script -> codigo
    std::unordered_map<std::string, int> assetIdx; std::unordered_map<std::string, std::vector<std::string>> tags; std::vector<std::string> shaderNames; std::vector<std::pair<int, int>> pageSize; std::vector<std::string> audioFile;

    Obj* global = nullptr; std::unordered_map<int, Inst*> byId; std::vector<Inst*> insts; std::vector<Inst*> graveyard; std::vector<std::vector<Inst*>> byObj;   // solo activas, por objeto exacto
    // Descendientes de k que ahora tienen alguna instancia, en el mismo orden que kids. Buscar por un objeto padre recorria cientos de listas vacias.
    // Quien cambie byObj sube objSello si una lista pasa de vacia a no vacia o al reves.
    uint32_t objSello = 1; std::vector<std::pair<uint32_t, std::vector<int>>> objVivos;
    const std::vector<int>& vivos(int k) { if (objVivos.size() < objs.size()) objVivos.resize(objs.size()); auto& c = objVivos[k]; if (c.first != objSello) { c.first = objSello; c.second.clear(); for (int o : objs[k].kids) if (!byObj[o].empty()) c.second.push_back(o); } return c.second; }
    int nextId = 0; uint32_t nextSeq = 1; std::vector<std::unique_ptr<LayerRt>> layers; int nextLayer = 1000000; bool orderDirty = true;
    struct SavedRoom { std::vector<Inst*> insts; std::vector<std::unique_ptr<LayerRt>> layers; }; std::unordered_map<int, SavedRoom> saved; std::unordered_map<int, bool> roomPersist;
    int room = -1, nextRoom = -1; bool started = false, ended = false, restart = false; int roomW = 0, roomH = 0; double gameSpeed = 60;
    Pool<Camera> cams; int viewCam[8] = {-1, -1, -1, -1, -1, -1, -1, -1}; bool viewOn = false, viewVis[8] = {}; int appSurf = -1, appW = 480, appH = 270; double guiW = 960, guiH = 540; bool appDraw = true;
    int evObj = -1, evType = -1, evSub = -1; int asyncMap = -1; uint64_t frame = 0, detLect = 0; double deltaUs = 16667, t0 = 0;
    Pool<DsMap> maps; Pool<ValVec> lists; Pool<DsGrid> grids; Pool<DsPrio> prios; Pool<Buffer> bufs;
    uint32_t rs[16]; int ri = 0; std::vector<std::pair<int, Value>> async;   // (subevento de Other, mapa)
    std::vector<std::vector<int>> evObjs[16];   // por tipo: subevento -> objetos que lo tienen (con herencia)

    bool load(std::string& err); void start(); bool step(); void draw();   // step: false = el juego termino
    int nid(const std::string& s); int eventCode(int obj, int type, int sub, int* owner = nullptr); void runEvent(Inst* i, int type, int sub); void runOn(int code, Obj* self, Obj* other);
    void eventAll(int type, int sub); Inst* create(double x, double y, int obj, int layer, double depth, bool withLayer, const RoomInst* ri = nullptr, bool run = true); void destroy(Inst* i, bool ev = true); void setActive(Inst* i, bool a);
    void gotoRoom(int r); void enterRoom(int r); void parseRoom(RoomDef& r); bool isA(int obj, int anc) { while (obj >= 0) { if (obj == anc) return true; obj = objs[obj].parent; } return false; }
    LayerRt* layer(const Value& v); LayerRt* layerById(int id); void asyncEvent(int sub, std::vector<std::pair<const char*, Value>> kv);
    double random(double n); uint32_t rnd(); void seed(uint32_t s); void gc(); void sweep();
    void spriteBox(const Inst* i, float bb[4]); const float* bbox(Inst* i); int maskOf(const Inst* i) const { return i->maskIdx >= 0 ? i->maskIdx : i->sprite; }
};
extern Game G;
__attribute__((cold)) void logf(const char* f, ...);
void registerFn(const char* name, Fn f); Fn findFn(const std::string& n);
struct Reg { Reg(const char* n, Fn f) { registerFn(n, f); } };
#define FN(NM) static Value fn_##NM(Ctx& c, Value* a, int n); static Reg reg_##NM(#NM, fn_##NM); static Value fn_##NM([[maybe_unused]] Ctx& c, [[maybe_unused]] Value* a, [[maybe_unused]] int n)
#define ALIAS(n, o) static Reg reg_##n(#n, fn_##o)

Value execCode(int code, Obj* self, Obj* other, Value* args, int n);
Value callValue(const Value& f, Ctx& c, Value* args, int n);   // funcion, metodo o indice de script
Obj* resolveObj(const Value& v, Ctx& c);                       // struct o primera instancia; nullptr si no hay
void resolveAll(const Value& v, Ctx& c, std::vector<Inst*>& out);
struct Contorno { std::string clave; uint32_t col = 0; Value ini; bool habia = false, viva = false, saltado = false; };   // textos con contorno (fn_draw.cpp)
Value getVar(Obj* o, int nid, bool* ok = nullptr); void setVar(Obj* o, int nid, const Value& v); bool hasVar(Obj* o, int nid);
Value getBuiltin(Inst* i, int b); void setBuiltin(Inst* i, int b, const Value& v); Value getGlobalB(int b, int idx, Ctx& c); void setGlobalB(int b, int idx, const Value& v);
Obj* newStruct(); Value newMap(); std::string mapKey(const Value& k); Value& mapRef(DsMap& m, const Value& k);
Inst* findInst(const Value& v, Ctx& c); Value jsonStr(const Value& v, bool pretty = false); Value jsonParse(const std::string& s, bool asMaps);
void drawInst(Inst* i); void drawPartSystems(double hi, double lo); void updateParticles(); double nowMs(); std::string savePath(const std::string& f);
constexpr int kCodeBase = 100000;   // valores de funcion: < kCodeBase integradas (indice de FUNC), >= codigo

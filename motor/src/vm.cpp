// VM: cada bloque de bytecode se traduce una vez a instrucciones de tamano fijo (saltos, constantes y ambitos ya resueltos) y se interpreta.
#include "rt.h"
#include <cstddef>
#include <set>
#include <cstdio>

enum Op : uint8_t { NOP, PUSHN, PUSHB, PUSHI64, PUSHS, PUSHU, LDLOC, STLOC, LDARG, STARG, LDSELF, STSELF, LDGLOB, STGLOB, LDV, STV, STVI, LDSTK, STSTK, STSTKI, LDARR, LDARRW, STARR, STARRI,
    ARGIDX, ARGC, LDGB, PUSHAF, PUSHAC, POPAF, ADD, SUB, MUL, DIV, IDIV, MOD, AND, OR, XOR, SHL, SHR, NEG, NOT, BNOT, TOBOOL, CEQ, CNE, CLT, CLE, CGT, CGE, JMP, JT, JF, DUPN, SWAPN, POPZ, CALLC, CALLB, CALLX, CALLV,
    RET, EXIT, WITH, WITHNEXT, WITHEXIT, SETOWN, STATICOK, SETSTATIC, INHERIT, JNLT, JNLE, JNGT, JNGE, JNEQ, JNNE,
    // superinstrucciones: van en la primera de la secuencia y leen las siguientes en su sitio (los saltos a mitad de secuencia siguen valiendo)
    F_SW, F_KEQT, F_KJN, F_KADD, F_KSUB, F_KMUL, F_KARR, F_INC, F_LL, F_LKEQT, F_LKJN, F_LJN, LDCAMPO, OP_N };
// ambitos (campo k)
enum Sc : uint8_t { S_SELF, S_OTHER, S_GLOBAL, S_LOCAL, S_ARG, S_STATIC, S_OBJ, S_STACK, S_STACK9 };

static Value* gStk = nullptr;   // crece hacia abajo
static Value* gSp = nullptr; static Value* gLoc = nullptr; static Value* gLp = nullptr; static Value *gStkLim, *gLocEnd;
static int64_t gOwner = 0; static int gDepth = 0;
struct WithF { std::vector<Obj*> l; size_t k; Obj *self, *other; };
static std::vector<WithF> gWith;
static constexpr int kStk = 65536, kLoc = 65536;
Fondo::Nodo* Fondo::libre[Fondo::kMax / 16 + 1];
void* Fondo::llena(size_t k) { const size_t t = k ? k * 16 : 16, n = 8192 / t; char* p = (char*)::operator new(n * t); for (size_t q = 1; q < n; q++) { Nodo* o = (Nodo*)(p + q * t); o->sig = libre[k]; libre[k] = o; } return p; }
void valueFree(VT t, void* p) { if (t == V_STR) delete (StrObj*)p; else if (t == V_ARR) delete (ArrObj*)p; else { Obj* o = (Obj*)p; if (o->kind == O_METHOD) delete (Method*)o; else if (o->kind == O_INST) delete (Inst*)o; else delete o; } }
static_assert(offsetof(Obj, rc) == 0 && offsetof(ArrObj, rc) == 0 && offsetof(StrObj, rc) == 0, "rc debe ir primero");

static std::unordered_map<std::string, StrObj*> gInt;   // constantes de cadena
static StrObj* intern(const char* s) { auto it = gInt.find(s); if (it != gInt.end()) return it->second; StrObj* o = new StrObj{1, s}; gInt[s] = o; return o; }

static int avisos = 0;
#define AVISO(...) do { if (avisos < 300) { avisos++; logf(__VA_ARGS__); } } while (0)

// ---- traduccion
// Variables de fabrica que son un campo suelto de la instancia (x, y, sprite_index...): donde esta el campo y de que tipo es, para leerlo sin
// pasar por getBuiltin. 0 = no es un campo suelto (bbox, image_number...).
static uint16_t campoDe(int id) {
    static Inst* q = new Inst(); auto f = [&](float& m) { return (uint16_t)((char*)&m - (char*)q | 0x4000); }; auto n = [&](int& m) { return (uint16_t)((char*)&m - (char*)q | 0x8000); };
    switch (id) { case B_x: return f(q->x); case B_y: return f(q->y); case B_xprevious: return f(q->xprev); case B_yprevious: return f(q->yprev); case B_xstart: return f(q->xstart); case B_ystart: return f(q->ystart);
    case B_hspeed: return f(q->hsp); case B_vspeed: return f(q->vsp); case B_speed: return f(q->spd); case B_direction: return f(q->dir); case B_image_index: return f(q->img); case B_image_speed: return f(q->imgSpd);
    case B_image_xscale: return f(q->xs); case B_image_yscale: return f(q->ys); case B_image_angle: return f(q->ang); case B_image_alpha: return f(q->alpha);
    case B_object_index: return n(q->object); case B_id: return n(q->id); case B_layer: return n(q->layer); case B_sprite_index: return n(q->sprite); case B_mask_index: return n(q->maskIdx); }
    return 0;
}
static inline double leeCampo(const Obj* o, uint16_t n) { const char* p = (const char*)static_cast<const Inst*>(o) + (n & 0x3fff); return n & 0x4000 ? (double)*(const float*)p : (double)*(const int*)p; }
static int scopeOf(int inst) { switch (inst) { case -1: case -6: return S_SELF; case -2: return S_OTHER; case -5: return S_GLOBAL; case -7: return S_LOCAL; case -15: return S_ARG; case -16: return S_STATIC; default: return S_OBJ; } }
static void decode(Code& c) {
    c.decoded = true; Data& d = G.d; const uint32_t base = c.addr, end = c.addr + c.len;
    struct E { uint8_t sz; bool m9; }; std::unordered_map<uint32_t, std::vector<E>> in; std::vector<uint32_t> work{base + c.off}; in[base + c.off] = {};
    std::map<uint32_t, std::vector<Ins>> out; std::map<uint32_t, uint32_t> fall; IntMap loc; int nloc = 0;
    auto local = [&](int id) { int s = loc.find(id); if (s < 0) { s = nloc++; loc.put(id, s); } return s; };
    auto argNum = [&](int id) { const std::string& s = G.names[id]; if (s.compare(0, 8, "argument") == 0 && s.size() > 8 && s[8] >= '0' && s[8] <= '9') { int k = std::atoi(s.c_str() + 8); c.narg = std::max(c.narg, k + 1); return k; } return -1; };
    c.narg = c.nargs;
    static const uint8_t tsz[16] = {8, 4, 4, 8, 4, 16, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4};
    while (!work.empty()) {
        uint32_t a = work.back(); work.pop_back(); std::vector<E> st = in[a];
        while (a < end && !out.count(a)) {
            uint32_t w = d.u(a); int op = w >> 24, t1 = w >> 16 & 15, t2 = w >> 20 & 15; int16_t lo = (int16_t)w; uint32_t sz = 4; std::vector<Ins>& o = out[a]; uint32_t jump = 0; bool stop = false;
            auto emit = [&](int op, int k = 0, int n = 0, int a = 0) -> Ins& { Ins i; std::memset(&i, 0, sizeof i); i.op = (uint8_t)op; i.k = (uint8_t)k; i.n = (uint16_t)n; i.a = a; o.push_back(i); return o.back(); };
            auto pop = [&](int n = 1) { while (n-- > 0 && !st.empty()) st.pop_back(); };
            auto push = [&](int s) { st.push_back({(uint8_t)s, false}); };
            auto stackInst = [&]() { bool m = !st.empty() && st.back().m9; pop(); if (m) pop(); return m ? S_STACK9 : S_STACK; };   // -9: la instancia esta debajo
            switch (op) {
            case 0x84: emit(PUSHN).d = lo; st.push_back({4, lo == -9}); break;
            case 0xC0: case 0xC1: case 0xC2: case 0xC3:
                if (t1 == 0) { sz = 12; double v; std::memcpy(&v, &d.b[a + 4], 8); emit(PUSHN).d = v; push(8); }
                else if (t1 == 1) { sz = 8; emit(PUSHN).d = d.f(a + 4); push(4); }
                else if (t1 == 3) { sz = 12; int64_t v; std::memcpy(&v, &d.b[a + 4], 8); emit(PUSHN).d = (double)v; push(8); if (v > (1ll << 53) || v < -(1ll << 53)) AVISO("[vm] entero de 64 bits grande en %s\n", c.name); }
                else if (t1 == 2) { sz = 8; if (lo == 0x4655) emit(PUSHN).d = G.funcs[d.u(a + 4)].val; else emit(PUSHN).d = d.i(a + 4); push(4); }
                else if (t1 == 4) { sz = 8; emit(PUSHB).d = d.i(a + 4); push(4); }
                else if (t1 == 15) { emit(PUSHN).d = lo; st.push_back({4, lo == -9}); }
                else if (t1 == 6) { sz = 8; emit(PUSHS).s = intern(d.s(d.u(d.ch["STRG"].first + 4 + 4 * d.u(a + 4)) + 4)); push(4); }
                else if (t1 == 5) {
                    sz = 8; uint32_t v = d.u(a + 4); int kind = v >> 24 & 0xf8, id = G.varRef[v & 0x7ffffff].first; int an = argNum(id);
                    if (kind == 0xA0) {
                        if (id == B_undefined) emit(PUSHU); else if (id == B_infinity) emit(PUSHN).d = INFINITY;
                        else if (an >= 0 && lo != -7) emit(LDARG, 0, 0, an); else if (id == B_argument_count) emit(ARGC);
                        else if (lo == -7) emit(LDLOC, 0, 0, local(id)); else if (id > B__g && id < B_END && lo != -5) emit(LDGB, 0, 0, id);
                        else if (lo == -5) emit(LDGLOB, 0, 0, id); else if (scopeOf(lo) == S_SELF) emit(LDSELF, 0, 0, id); else if (lo == -9) { emit(LDSTK, stackInst(), 0, id); } else emit(LDV, scopeOf(lo), 0, id).ic.slot = lo;
                    } else if (kind == 0x80) { int s = stackInst(); emit(LDSTK, s, 0, id); }
                    else { pop(); int s = -1; bool m = !st.empty() && st.back().m9; pop(); if (m) { pop(); s = 1; } else s = 0; emit(kind == 0x90 ? LDARRW : LDARR, s, 0, id); if (G.names[id] == "argument") o.back().op = ARGIDX; else if (loc.find(id) < 0) local(id); o.back().ic.slot = local(id); }
                    push(16);
                } break;
            case 0x45: { sz = 8; uint32_t v = d.u(a + 4); int kind = v >> 24 & 0xf8, id = G.varRef[v & 0x7ffffff].first; int an = argNum(id); bool b = t2 == 4; int inv = t1 == 2;
                if (kind == 0xA0) { pop(); if (an >= 0 && lo != -7) emit(STARG, b, 0, an); else if (lo == -7) emit(STLOC, b, 0, local(id)); else if (lo == -5) emit(STGLOB, b, 0, id); else if (scopeOf(lo) == S_SELF) { if (id > B__g && id < B_END) emit(STV, S_GLOBAL, 1, id); else emit(STSELF, b, 0, id); } else emit(STV, scopeOf(lo), 0, id).ic.slot = lo; }
                else if (kind == 0x80) { int s; if (inv) pop(); s = stackInst(); if (!inv) pop(); emit(inv ? STSTKI : STSTK, s, 0, id); }
                else { if (inv) pop(); pop(); bool m = !st.empty() && st.back().m9; pop(); if (m) pop(); if (!inv) pop(); emit(inv ? STARRI : STARR, m, 0, id).ic.slot = local(id); }
                break; }
            case 0x86: { int n = lo & 0xff, m = (uint16_t)lo >> 8; if (m & 0x80) { int need = n * tsz[t1], b2 = ((m & 0x7f) >> 3) * tsz[t1], k = 0, j = 0; std::vector<E> top, bot;
                    while (need > 0 && !st.empty()) { need -= st.back().sz; top.push_back(st.back()); pop(); k++; } while (b2 > 0 && !st.empty()) { b2 -= st.back().sz; bot.push_back(st.back()); pop(); j++; }
                    st.insert(st.end(), top.rbegin(), top.rend()); st.insert(st.end(), bot.rbegin(), bot.rend()); if (k && j) emit(SWAPN, 0, k, j); }
                else { int need = (n + 1) * tsz[t1], k = 0; for (int q = (int)st.size() - 1; need > 0 && q >= 0; q--) { need -= st[q].sz; k++; } std::vector<E> cp(st.end() - k, st.end()); st.insert(st.end(), cp.begin(), cp.end()); emit(DUPN, 0, k); } break; }
            case 0x07: { if (t2 == 4 && t1 != 4) { uint32_t nx = d.u(a + 4) >> 24; if (nx != 0xb7 && nx != 0xb8) emit(TOBOOL); } bool m = !st.empty() && st.back().m9; pop(); st.push_back({tsz[t2], m}); break; }
            case 0x08: case 0x09: case 0x0a: case 0x0b: case 0x0c: case 0x0d: case 0x0e: case 0x0f: case 0x10: case 0x13: case 0x14: { static const uint8_t m[] = {MUL, DIV, IDIV, MOD, ADD, SUB, AND, OR, XOR, 0, 0, SHL, SHR}; emit(m[op - 8], t1 == 4 && t2 == 4); pop(2); push(std::max(tsz[t1], tsz[t2])); break; }
            case 0x11: emit(NEG); break;
            case 0x12: emit(t1 == 4 ? NOT : BNOT); break;
            case 0x15: { static const uint8_t m[] = {0, CLT, CLE, CEQ, CNE, CGE, CGT}; emit(m[(w >> 8) & 7]); pop(2); push(4); break; }
            case 0x99: emit(CALLV, 0, lo); pop(lo + 2); push(16); break;
            case 0x9c: emit(RET); stop = true; break; case 0x9d: emit(EXIT); stop = true; break;
            case 0x9e: emit(POPZ); pop(); break;
            case 0xb6: case 0xb7: case 0xb8: case 0xba: case 0xbb: { int32_t of = (int32_t)(w << 9) >> 9; jump = a + 4 * of; bool ex = (w & 0xffffff) == 0xf00000;
                if (op == 0xb6) { emit(JMP); stop = true; } else if (op == 0xb7) { emit(JT); pop(); } else if (op == 0xb8) { emit(JF); pop(); } else if (op == 0xba) { emit(WITH, stackInst()); } else if (ex) { emit(WITHEXIT); jump = 0; } else emit(WITHNEXT);
                if (jump) o.back().a = (int32_t)jump; break; }
            case 0xd9: { sz = 8; auto& f = G.funcs[d.u(a + 4)]; int n = (uint16_t)w; pop(n); push(16); if (f.code >= 0) emit(CALLC, 0, n, f.code); else if (f.name == "event_inherited") emit(INHERIT, 0, n); else if (f.fn) emit(CALLB, 0, n, (int)d.u(a + 4)).fn = f.fn; else emit(CALLX, 0, n, (int)d.u(a + 4)); break; }
            case 0xff: switch (lo) {
                case -1: break; case -2: emit(PUSHAF); pop(2); push(16); break; case -3: emit(POPAF); pop(3); break; case -4: emit(PUSHAC); pop(2); push(16); break;
                case -5: emit(SETOWN); pop(); break; case -6: emit(STATICOK); push(4); break; case -7: emit(SETSTATIC); break; case -8: case -9: break;
                case -11: sz = 8; emit(PUSHN).d = d.u(a + 4) & 0xffffff; push(16); break; case -12: sz = 8; emit(PUSHN).d = G.funcs[d.u(a + 4)].val; push(16); break;
                default: AVISO("[vm] break %d en %s\n", lo, c.name); } break;
            default: AVISO("[vm] opcode %02x en %s+%x\n", op, c.name, a - base); }
            if (jump && !in.count(jump)) { in[jump] = st; work.push_back(jump); } else if (jump && in[jump].size() != st.size()) AVISO("[vm] pila distinta en %s+%x (%d y %d)\n", c.name, jump - base, (int)in[jump].size(), (int)st.size());
            uint32_t nx = a + sz; if (stop) { fall[a] = 0; break; }
            fall[a] = nx; if (out.count(nx)) break; if (!in.count(nx)) in[nx] = st; else st = in[nx]; a = nx;
        }
    }
    // volcado en orden de direccion; si lo que sigue no es el siguiente bloque se anade un salto
    std::unordered_map<uint32_t, int> pos; size_t tot = 0; for (auto& p : out) tot += p.second.size(); c.ins.reserve(tot + 8);
    for (auto it = out.begin(); it != out.end(); ++it) { pos[it->first] = (int)c.ins.size(); c.ins.insert(c.ins.end(), it->second.begin(), it->second.end()); uint32_t f = fall[it->first]; auto nx = std::next(it);
        if (f && (nx == out.end() || nx->first != f)) { Ins i; std::memset(&i, 0, sizeof i); if (out.count(f)) { i.op = JMP; i.a = (int32_t)f; } else i.op = EXIT; c.ins.push_back(i); } }
    { Ins i; std::memset(&i, 0, sizeof i); i.op = EXIT; c.ins.push_back(i); }
    std::vector<bool> tgt(c.ins.size() + 1);
    for (auto& i : c.ins) if (i.op == JMP || i.op == JT || i.op == JF || i.op == WITH || i.op == WITHNEXT) { auto p = pos.find((uint32_t)i.a); if (p == pos.end() && (uint32_t)i.a >= c.len) { i.a = (int32_t)c.ins.size() - 1; tgt[i.a] = true; } else if (p == pos.end()) { AVISO("[vm] salto fuera en %s\n", c.name); i.op = EXIT; } else { i.a = p->second; tgt[i.a] = true; } }
    // comparar y saltar en una sola instruccion
    for (size_t k = 0; k + 1 < c.ins.size(); k++) if (c.ins[k + 1].op == JF && !tgt[k + 1]) { int o = -1; switch (c.ins[k].op) { case CLT: o = JNLT; break; case CLE: o = JNLE; break; case CGT: o = JNGT; break; case CGE: o = JNGE; break; case CEQ: o = JNEQ; break; case CNE: o = JNNE; break; } if (o >= 0) { c.ins[k].op = (uint8_t)o; c.ins[k].a = c.ins[k + 1].a; } }
    c.nloc = nloc;
    for (auto& i : c.ins) if ((i.op == LDSELF || i.op == LDSTK) && i.a < B_INST_END) if (uint16_t k = campoDe(i.a)) { i.n = k; if (i.op == LDSELF) i.op = LDCAMPO; }
    // superinstrucciones: las secuencias mas frecuentes en partida (contadas con VMSTAT)
    static const bool sinSuper = std::getenv("DE_SINSUPER") != nullptr; if (sinSuper) return;
    for (size_t k = 0; k + 3 < c.ins.size(); k++) {
        Ins* q = &c.ins[k]; auto jn = [](int o) { return o >= JNLT && o <= JNNE; }; int f = -1;
        if (q->op == DUPN && q->n == 1 && q[1].op == PUSHN && q[2].op == CEQ && q[3].op == JT) f = F_SW;
        else if (q->op == PUSHN) f = q[1].op == CEQ && q[2].op == JT ? F_KEQT : jn(q[1].op) ? F_KJN : q[1].op == ADD ? F_KADD : q[1].op == SUB ? F_KSUB : q[1].op == MUL ? F_KMUL : q->d == -7 && q[1].op == LDLOC && q[2].op == LDARR && !q[2].k ? F_KARR : -1;
        else if (q->op == LDLOC) f = q[1].op == PUSHN && q[2].op == ADD && q[3].op == STLOC && !q[3].k ? F_INC : q[1].op == PUSHN && q[2].op == CEQ && q[3].op == JT ? F_LKEQT : q[1].op == PUSHN && jn(q[2].op) ? F_LKJN : jn(q[1].op) ? F_LJN : q[1].op == LDLOC ? F_LL : -1;
        if (f >= 0) q->op = (uint8_t)f;
    }
}

// ---- acceso a variables
Obj* resolveObj(const Value& v, Ctx& c) {
    if (v.t == V_OBJ) return v.o->kind == O_METHOD ? v.o : v.o;
    if (!v.isNum()) return nullptr;
    int k = v.ival();
    if (k >= 100000) { auto it = G.byId.find(k); return it == G.byId.end() ? nullptr : it->second; }
    if (k >= 0) { if (k >= (int)G.objs.size()) return nullptr; for (int o : G.vivos(k)) for (Inst* i : G.byObj[o]) if (!i->dead) return i; return nullptr; }
    switch (k) { case -1: case -6: return c.self; case -2: return c.other ? c.other : c.self; case -5: return G.global; case -3: return G.insts.empty() ? nullptr : G.insts[0]; default: return nullptr; }
}
void resolveAll(const Value& v, Ctx& c, std::vector<Inst*>& out) {
    if (v.t == V_OBJ) { if (v.o->kind == O_INST) out.push_back((Inst*)v.o); return; }
    if (!v.isNum()) return;
    int k = v.ival();
    if (k == -3) { for (Inst* i : G.insts) if (i->active && !i->dead) out.push_back(i); return; }
    if (k >= 0 && k < 100000) { if (k < (int)G.objs.size()) for (int o : G.vivos(k)) for (Inst* i : G.byObj[o]) if (!i->dead) out.push_back(i); return; }
    Obj* o = resolveObj(v, c); if (o && o->kind == O_INST && ((Inst*)o)->active) out.push_back((Inst*)o);
}
Value getVar(Obj* o, int id, bool* ok) {
    if (ok) *ok = true;
    if (o->kind == O_INST && id < B_INST_END) return getBuiltin((Inst*)o, id);
    if (Value* v = o->getp(id)) return *v;
    if (ok) *ok = false;
    return Value::undef();
}
bool hasVar(Obj* o, int id) { return (o->kind == O_INST && id < B_INST_END) || o->getp(id); }
void setVar(Obj* o, int id, const Value& v) { if (o->kind == O_INST && id < B_INST_END) setBuiltin((Inst*)o, id, v); else o->ref(id) = v; }

static std::string who(Obj* o) { if (!o) return "nada"; if (o->kind == O_INST) return G.objs[((Inst*)o)->object].name; if (o == G.global) return "global"; return o->ctor >= 0 ? std::string("struct ") + G.code[o->ctor].name : "struct"; }
static Value ldSlow(Code& c, Ins& i, Obj* o) {
    if (o && o->kind == O_INST && i.a < B_INST_END) return getBuiltin((Inst*)o, i.a);
    if (o) { if (Value* v = o->get(i.a)) { if (o->lay->shared) { i.ic.lay = o->lay; i.ic.slot = (int)(v - o->f.data()); } return *v; }   // las tablas sueltas se liberan: su direccion puede volver con otros campos
        if (Value* v = o->getp(i.a)) return *v; if (o != G.global && i.op == LDSELF && i.a >= B_END) { auto it = G.assetIdx.find(G.names[i.a]); if (it != G.assetIdx.end()) return Value(it->second); } }
    AVISO("[gml] %s: %s.%s no existe\n", c.name, who(o).c_str(), G.names[i.a].c_str());
    return Value::undef();
}
static inline Value ld(Code& c, Ins& i, Obj* o) { if (o && o->lay == i.ic.lay && i.ic.lay && i.ic.slot < (int)o->f.size()) { Value& v = o->f[i.ic.slot]; if (v.t != V_UNSET) return v; } return ldSlow(c, i, o); }
static void st(Ins& i, Obj* o, Value&& v) {
    if (v.t == V_UNSET) v.t = V_UNDEF;
    if (o->lay == i.ic.lay && i.ic.lay) { o->slot(i.ic.slot) = std::move(v); return; }
    if (o->kind == O_INST && i.a < B_INST_END) { setBuiltin((Inst*)o, i.a, v); return; }
    int s = o->lay->add(i.a); if (o->lay->shared) { i.ic.lay = o->lay; i.ic.slot = s; } o->slot(s) = std::move(v);
}
static Obj* scopeObj(int s, int inst, Ctx& c, Code& co) { switch (s) { case S_SELF: return c.self; case S_OTHER: return c.other ? c.other : c.self; case S_GLOBAL: return G.global; case S_STATIC: return co.statics; default: return resolveObj(Value(inst), c); } }
static ArrObj* uniq(Value& v) {   // array listo para escribir, segun el dueno
    if (v.t != V_ARR) { v = Value(newArr()); v.a->owner = gOwner; return v.a; }
    if (v.a->rc > 1 && v.a->owner != gOwner) { ArrObj* n = newArr(); n->v = v.a->v; n->owner = gOwner; v = Value(n); } else v.a->owner = gOwner;
    return v.a;
}
static Value& elem(ArrObj* a, int k) { static Value tr; if (k < 0) { AVISO("[gml] indice de array negativo\n"); tr = Value(); return tr; } if (k >= (int)a->v.size()) a->v.resize(k + 1); return a->v[k]; }

Value callValue(const Value& f, Ctx& c, Value* args, int n) {
    if (f.t == V_OBJ && f.o->kind == O_METHOD) { Method* m = (Method*)f.o; Value keep = f; if (m->self.isUndef()) return callValue(Value(m->func), c, args, n); Obj* s = resolveObj(m->self, c); if (!s) { AVISO("[gml] metodo %s sin dueno\n", m->func >= kCodeBase ? G.code[m->func - kCodeBase].name : "?"); return Value::undef(); } Ctx k{s, c.self}; return callValue(Value(m->func), k, args, n); }
    if (f.isNum()) { int k = f.ival(); if (k >= kCodeBase && k - kCodeBase < (int)G.code.size()) return execCode(k - kCodeBase, c.self, c.other, args, n); if (k >= 0 && k < (int)G.funcs.size() && G.funcs[k].fn) return G.funcs[k].fn(c, args, n); }
    AVISO("[gml] llamada a un valor que no es funcion: %s\n", f.str().c_str()); return Value::undef();
}

static const char* gCur = ""; const char* vmCurrent() { return gCur; }
std::string vmTrace; static std::vector<Code*> gTrace;
std::string vmStack() { std::string s; for (size_t k = gTrace.size(); k-- > 0 && gTrace.size() - k < 8;) s += std::string(k + 1 == gTrace.size() ? "" : " < ") + gTrace[k]->name; return s; }
static Value exec(Code& c, Ctx x, Value* args, int argc);
// Medidor de tiempo propio (guion "nativas 1"): cada cambio de script o funcion nativa apunta lo pasado en la bolsa anterior
#ifdef __vita__
extern "C" unsigned sceKernelGetProcessTimeLow(void);
static inline uint32_t reloj() { return sceKernelGetProcessTimeLow(); }
#else
static inline uint32_t reloj() { return (uint32_t)(int64_t)(nowMs() * 1000000); }   // en PC son nanosegundos: leer "ms" como us
#endif
// prepara codigo en los ratos libres: la primera vez que se usa un evento grande costaba 10-40 ms en la Vita. Devuelve cuantos quedan.
int preparaCodigo(double ms) { static size_t k = 0; const double t = nowMs(); while (k < G.code.size() && nowMs() - t < ms) { if (!G.code[k].decoded && G.code[k].len < 60000) decode(G.code[k]); k++; } return (int)(G.code.size() - k); }
bool gNat = false; struct Bolsa { const void* k; bool nativa; uint32_t us, n; }; static Bolsa gBolsas[4096]; static Bolsa* gBolsa = &gBolsas[4095]; static uint32_t gBolT = 0;
static Bolsa* bolsa(const void* k, bool nat) { uint32_t h = (uint32_t)((uintptr_t)k >> 1) * 2654435761u >> 20; for (int q = 0; q < 4094; q++, h = (h + 1) % 4095) { if (gBolsas[h].k == k) return &gBolsas[h]; if (!gBolsas[h].k) { gBolsas[h].k = k; gBolsas[h].nativa = nat; return &gBolsas[h]; } } return &gBolsas[4095]; }
struct Mide { Bolsa* ant = nullptr; Mide(const void* k, bool nat) { if (!gNat) return; uint32_t t = reloj(); gBolsa->us += t - gBolT; gBolT = t; ant = gBolsa; gBolsa = bolsa(k, nat); gBolsa->n++; } ~Mide() { if (!ant) return; uint32_t t = reloj(); gBolsa->us += t - gBolT; gBolT = t; gBolsa = ant; } };
void natOut(int fr) {
    uint32_t t0 = reloj(); for (int k = 0; k < 10000; k++) { volatile uint32_t q = reloj(); (void)q; } logf("[nativas] cada lectura del reloj: %.3f us\n", (reloj() - t0) / 10000.0);
    for (int nat = 0; nat < 2; nat++) { std::vector<Bolsa*> v; double s = 0, c = 0; for (int k = 0; k < 4095; k++) if (gBolsas[k].k && gBolsas[k].nativa == !!nat && gBolsas[k].n) { v.push_back(&gBolsas[k]); s += gBolsas[k].us; c += gBolsas[k].n; }
        std::sort(v.begin(), v.end(), [](Bolsa* a, Bolsa* b) { return a->us > b->us; }); logf("[nativas] %s: %.2f ms y %.0f llamadas por frame\n", nat ? "funciones" : "scripts", s / 1000 / fr, c / fr);
        for (size_t k = 0; k < v.size() && k < 32; k++) { const char* nm = "?"; if (!nat) nm = ((Code*)v[k]->k)->name; else for (auto& f : G.funcs) if ((const void*)f.fn == v[k]->k) { nm = f.name.c_str(); break; } logf("[nativas] %7.3f ms %7.1f veces %6.2f us  %s\n", v[k]->us / 1000.0 / fr, (double)v[k]->n / fr, (double)v[k]->us / v[k]->n, nm); } }
    for (auto& b : gBolsas) b.us = b.n = 0; }
static uint32_t gVueltas = 0; double gPasoT = 0;   // vigilante de bucles sin fin
static void vigila(Obj* o) { static int av = 0; if (gPasoT > 0 && nowMs() - gPasoT > 4000 && av++ < 3) { logf("[vm] bucle largo: %s\n", vmStack().c_str()); if (o && o->kind == O_INST) { Inst* i = (Inst*)o; Value z = getVar(i, G.nid("z")); logf("[vm] bucle largo: %s x %.2f y %.2f z %.2f\n", G.objs[i->object].name.c_str(), (double)i->x, (double)i->y, z.isNum() ? z.num() : -9999.0); } extern void logFlush(); logFlush(); gPasoT = nowMs(); } }
// Atajo: input(botones, tipo) se llama unas 30 veces por fotograma y casi siempre por botones que nadie toca (1,6 ms en la Vita). Si ninguno esta
// pulsado ni acaba de cambiar, el script siempre termina devolviendo 0. La primera llamada de cada fotograma se ejecuta entera (actualiza el
// seguimiento de los sticks) y tambien las que preguntan por ejes, raton o rueda. DE_SINATAJO=1 lo apaga en PC.
static int gInCode = -2;
static bool nadaPulsado(const Value* a, int n) {
    if (n < 1) return false;
    auto libre = [](const Value& v) { if (v.t != V_REAL) return false; int k = (int)v.r; if (k != v.r) return false; if (k >= 32769 && k <= 32784) { k -= 32769; return !G.in.gp[k] && !G.in.gpP[k] && !G.in.gpR[k]; } return k >= 6 && k < 256 && !G.in.key[k] && !G.in.keyP[k] && !G.in.keyR[k]; };
    if (a[0].t == V_ARR) { for (auto& e : a[0].a->v) if (!libre(e)) return false; return true; } return libre(a[0]);
}
// Lo mismo con ejes y raton: devuelve 1 si la respuesta ya se sabe (en r), 0 si hay que ejecutar el script. Las pulsaciones nuevas de los sticks
// (tipo 1 por encima del umbral) llevan memoria dentro del script y siempre van por el camino largo.
static bool entradaDirecta(const Value* a, int n, Value& r) {
    if (n < 1) return false; static const int cm = G.nid("controlMode"), sl = G.nid("gamepadSlot"); static const int gm = [] { auto it = G.assetIdx.find("game"); return it == G.assetIdx.end() ? -1 : it->second; }();
    if (n > 1 && !a[1].isNum()) return false; const int t = n > 1 ? a[1].ival() : 0; if (t < 0 || t > 2 || gm < 0 || !G.in.pad || !getVar(G.global, cm).truthy()) return false;
    Inst* g = nullptr; for (Inst* i : G.byObj[gm]) if (!i->dead) { g = i; break; } if (!g || getVar(g, sl).num() != 0) return false;
    auto uno = [&](const Value& v) -> int {   // 0 libre, 1 respuesta en r, -1 no se sabe
        if (v.t != V_REAL) return -1; const int k = (int)v.r; if (k != v.r) return -1;
        if (k >= 32769 && k <= 32784) { const int b = k - 32769; if (t == 0 ? G.in.gp[b] : t == 1 ? G.in.gpP[b] : G.in.gpR[b]) { r = Value(true); return 1; } return 0; }
        if (k >= -135 && k <= -128) { static const int eje[8] = {1, 0, 1, 0, 3, 2, 3, 2}; const int q = -128 - k; const double e = G.in.eje(eje[q]), p = (q & 2) ? e : -e; if (t == 0) { if (p > 1e-5) { r = Value(p); return 1; } return p > 0 ? -1 : 0; } if (t == 1) return p > 0.69 ? -1 : 0; return 0; }
        if (k >= 1 && k <= 3) return !G.in.mb[k] && !G.in.mbP[k] && !G.in.mbR[k] && !G.in.mb[0] && !G.in.mbP[0] && !G.in.mbR[0] ? 0 : -1;
        if (k == -38 || k == -39) return G.in.wheel == 0 ? 0 : -1;
        return k >= 6 && k < 256 && !G.in.key[k] && !G.in.keyP[k] && !G.in.keyR[k] ? 0 : -1;
    };
    if (a[0].t == V_ARR) { for (auto& e : a[0].a->v) { const int q = uno(e); if (q < 0) return false; if (q) return true; } r = Value(0); return true; }
    const int q = uno(a[0]); if (q < 0) return false; if (!q) r = Value(0); return true;
}
static int gCadCode = -2;   // evento que compone la imagen final: ver Cadena en fn_draw.cpp
bool gCompleto = std::getenv("DE_COMPLETO") != nullptr;
void cadenaEntra(Obj* self); void cadenaSale();
// Recortes de dibujo que no tocan la logica (DE_COMPLETO=1 o "completo" en el guion los apagan): los textos animados con contorno se vuelven a
// componer cada 8 fotogramas (el juego los guarda en una superficie) y el minimapa del HUD, uno de cada dos. Si cambia el texto o la superficie, al momento.
static int gTxtCode = -2, gHudCode = -1;
bool saltaMapa(Ctx& c, const Value& v) {
    if (gCompleto || gHudCode < 0 || !v.isNum() || gTrace.empty() || gTrace.back() != &G.code[gHudCode] || !c.self) return false;
    static const int obj = [] { auto it = G.assetIdx.find("levelController"); return it == G.assetIdx.end() ? -1 : it->second; }(), id = G.nid("mapSurface");
    if (obj < 0 || v.num() != obj) return false;
    static int sup = -1; static uint64_t fr = 0; const int s = getVar(c.self, id).ival(); const bool salta = s == sup && G.frame == fr + 1 && (G.frame & 1); sup = s; fr = G.frame; return salta;
}
// El HUD solo se compone en los fotogramas pares (los impares hacen el segundo contorno): en los impares lo que el juego pinta en sus superficies
// no se veria. Se salta el dibujo pero se ejecuta el codigo (contadores, azar). La capa de la mirilla se pinta siempre.
// Lo mismo con la capa de manchas de sangre ya compuesta (finalSurface de bloodController): se rehace uno de cada cuatro fotogramas.
static int gSangreCode = -1;
// Hueco de las puertas (wallSurface de northPassage): no cambia mientras la puerta no se mueva. Se rehace si cambia algo suyo y, por si cambia la
// pared del fondo, cada 30 fotogramas.
static int gPuertaCode = -1;
static bool puertaQuieta(Ctx& c, int h) {
    static const int ws = G.nid("wallSurface"), zi = G.nid("z"); if (getVar(c.self, ws).ival() != h || c.self->kind != O_INST) return false;
    struct P { float x, y, z, xs; uint64_t hecho, ult; int obj; }; static std::unordered_map<int, P> M; Inst* i = (Inst*)c.self; const float z = (float)getVar(i, zi).num();
    P& p = M[h]; const bool ok = p.obj == i->id && p.x == i->x && p.y == i->y && p.z == z && p.xs == i->xs && p.ult + 1 == G.frame && G.frame - p.hecho < 30u + (h & 7);
    p.x = i->x; p.y = i->y; p.z = z; p.xs = i->xs; p.obj = i->id; p.ult = G.frame; if (!ok) p.hecho = G.frame; return ok;
}
bool hudMudo(Ctx& c, int h) {
    if (!gCompleto && gPuertaCode >= 0 && c.self && !gTrace.empty() && gTrace.back() == &G.code[gPuertaCode]) return puertaQuieta(c, h);
    if (!gCompleto && gSangreCode >= 0 && c.self && !gTrace.empty() && gTrace.back() == &G.code[gSangreCode]) {
        static const int fi = G.nid("finalSurface"); static int v = 0; static uint64_t ult = 0, hecho = 0; if (getVar(c.self, fi).ival() != h) return false;
        const bool ok = h == v && ult + 1 == G.frame && G.frame - hecho < 4; v = h; ult = G.frame; if (!ok) hecho = G.frame; return ok; }
    if (gCompleto || !(G.frame & 1) || !c.self || gTrace.empty() || gHudCode < 0 || gTrace.back() != &G.code[gHudCode]) { return false; }
    static const int id[4] = {G.nid("hpSurface"), G.nid("gunDrawSurface"), G.nid("mapSurface"), G.nid("guiSurface")}; static int v[4]; static uint64_t fr[4];
    for (int k = 0; k < 4; k++) if (getVar(c.self, id[k]).ival() == h) { const bool ok = v[k] == h && fr[k] + 2 == G.frame; v[k] = h; fr[k] = G.frame; return ok; }
    return false;
}
bool sinFrasco() { return !gCompleto && gHudCode >= 0 && !gTrace.empty() && gTrace.back() == &G.code[gHudCode]; }   // particulas del frasco de vida: fuera
struct TextoQuieto { Obj* o = nullptr; int id = 0;
    TextoQuieto(int code, Value* a, int n) { if (code != gTxtCode || gCompleto || (G.frame & 7) == 0 || n < 3 || a[2].t != V_OBJ) return; static const int k = G.nid("animated"); id = k; if (!getVar(a[2].o, id).truthy()) return; o = a[2].o; ++o->rc; setVar(o, id, Value(false)); }
    ~TextoQuieto() { if (o) { setVar(o, id, Value(true)); Value v(o); --o->rc; } } };
void quitaOpcionesPC(Obj* menu);
struct MenuVideo { Obj* o = nullptr;
    MenuVideo(int code, Obj* self) { static const int q = [] { auto i = G.codeByName.find("gml_Object_videoSettingsMenu_Create_0"); return i == G.codeByName.end() ? -1 : i->second; }(); if (code == q) o = self; }
    ~MenuVideo() { if (o) quitaOpcionesPC(o); } };
// Contorno de los textos flotantes: ver contornoAntes en fn_draw.cpp
bool contornoAntes(const Value* a, int n, Contorno& k); void contornoDespues(const Contorno& k);
struct ContornoVivo { Contorno k; bool on = false;
    ContornoVivo(int code, const Value* a, int n) { static const int q = [] { auto i = G.codeByName.find("gml_Script_drawTextBasicOutlineThickness"); return i == G.codeByName.end() ? -1 : i->second; }(); if (code == q) on = contornoAntes(a, n, k); }
    ~ContornoVivo() { if (on) contornoDespues(k); } };

// Scripts escritos en C++ (work/nativo/nativas.cpp, fuera del repo porque reproduce scripts del juego). Sin ese archivo se usa siempre el bytecode.
static bool gMueve = false;   // la llamada viene de CALLC: sus argumentos no se vuelven a leer y se pueden mover en vez de copiar
// Ancho y alto de los textos por piezas: el juego los vuelve a medir letra a letra varias veces por fotograma. Se recuerdan mientras no cambien el
// texto, la letra ni los efectos, y se repasan cada 16 fotogramas por si cambia el mando.
extern int gFont;
struct Medida { const Obj* o; int code, font, n; double a1; uint64_t fr; Value raw, len, r; };
static std::vector<Medida> gMed; static size_t gMedK = 0; static int gMedC[3] = {-2, -2, -2};
static Medida* medida(int code, Value* a, int n, bool& hay) {
    hay = false; if (gCompleto || n < 1 || a[0].t != V_OBJ) return nullptr; static const int up = G.nid("updatedEffects"), rs = G.nid("rawString"), ln = G.nid("length"); Obj* o = a[0].o;
    if (getVar(o, up).truthy()) return nullptr; const double a1 = n > 1 && a[1].isNum() ? a[1].num() : -1; Value raw = getVar(o, rs), len = getVar(o, ln);
    for (auto& m : gMed) if (m.o == o && m.code == code && m.font == gFont && m.n == n && m.a1 == a1) { hay = G.frame - m.fr < 16 && valEq(m.raw, raw) && valEq(m.len, len); m.raw = raw; m.len = len; if (!hay) m.fr = G.frame; return &m; }
    if (gMed.size() < 24) gMed.emplace_back(); Medida& m = gMed[gMedK++ % 24 < gMed.size() ? (gMedK - 1) % 24 : gMed.size() - 1]; m = {o, code, gFont, n, a1, G.frame, raw, len, Value()}; return &m;
}
bool gSoloGml = false;   // un nativo que no cubre el caso lo activa y vuelve a llamar a execCode
typedef Value (*Nativo)(Ctx&, Value*, int); static std::vector<Nativo> gScrNat;
#ifdef DE_NATIVAS
void nativasPon(std::vector<Nativo>& t);
#endif
Value execCode(int code, Obj* self, Obj* other, Value* args, int n) {
    if (gScrNat.empty()) { gScrNat.assign(G.code.size() + 1, nullptr);
#ifdef DE_NATIVAS
        nativasPon(gScrNat);
#endif
    }
    if (gMedC[0] == -2) { const char* q[3] = {"gml_Script_getPiecesWidth", "gml_Script_getPiecesHeight", "gml_Script_getPiecesHeightExt"}; for (int k = 0; k < 3; k++) { auto it = G.codeByName.find(q[k]); gMedC[k] = it == G.codeByName.end() ? -1 : it->second; } }
    if (code == gMedC[0] || code == gMedC[1] || code == gMedC[2]) {
        static bool dentro = false; bool hay; if (!dentro) if (Medida* m = medida(code, args, n, hay)) {
            if (hay) { gMueve = false; return m->r; }
            const size_t k = m - gMed.data(); dentro = true; Value r = execCode(code, self, other, args, n); dentro = false; gMed[k].r = r; return r; }
    }
    if (gSoloGml) gSoloGml = false; else if (Nativo f = gScrNat[code]) { gMueve = false; Ctx c{self, other}; return f(c, args, n); }
    if (code == gInCode) { static uint64_t fr = ~0ull; if (fr != G.frame) fr = G.frame; else { if (nadaPulsado(args, n)) return Value(0); Value r; if (entradaDirecta(args, n, r)) return r; } }
    else if (gInCode == -2) { auto it = G.codeByName.find("gml_Script_input"); gInCode = it == G.codeByName.end() || std::getenv("DE_SINATAJO") ? -1 : it->second; }
    if (!gStk) { gStk = new Value[kStk]; gSp = gStk + kStk; gStkLim = gStk + 512; gLoc = new Value[kLoc]; gLp = gLoc; gLocEnd = gLoc + kLoc - 512; }
    Code& c = G.code[code]; if (!c.decoded) decode(c);
    if (gDepth > 400 || gSp < gStkLim || gLp > gLocEnd) { AVISO("[vm] desbordamiento en %s: %s\n", c.name, vmStack().c_str()); return Value::undef(); }
    if (!c.statics) { c.statics = newStruct(); ++c.statics->rc; }
    // Fallo del juego: con el stick derecho, input(eje, 1) guarda un numero donde habia una lista y la llamada siguiente no sale nunca del bucle que
    // la rellena (la galeria se congelaba). Se vuelve a poner como lista con ese mismo valor.
    static const int inFijo = [] { auto it = G.codeByName.find("gml_Script_input"); return it == G.codeByName.end() ? -1 : it->second; }();
    if (code == inFijo) { static const int nm[2] = {G.nid("rhPress"), G.nid("rvPress")}; for (int q : nm) { Value v = getVar(c.statics, q); if (v.isNum()) { Value l(newArr(1)); l.a->v[0] = v; setVar(c.statics, q, l); } } }
    gDepth++; c.calls++; gTrace.push_back(&c);
    if (gCadCode == -2) { auto it = G.codeByName.find("gml_Object_game_Draw_64"); gCadCode = it == G.codeByName.end() || std::getenv("DE_SINCADENA") ? -1 : it->second; }
    if (gTxtCode == -2) { auto b = [](const char* q) { auto it = G.codeByName.find(q); return it == G.codeByName.end() ? -1 : it->second; }; gTxtCode = b("gml_Script_drawTextExtOutlineThickness"); gHudCode = b("gml_Object_player_Draw_64"); gSangreCode = b("gml_Object_bloodController_Draw_0"); gPuertaCode = b("gml_Object_northPassage_Draw_0"); }
    TextoQuieto quieto(code, args, n);
    ContornoVivo contorno(code, args, n);
    MenuVideo video(code, self);
    if (code == gCadCode) { cadenaEntra(self); struct Sale { ~Sale() { cadenaSale(); } } sale; Mide md(&c, false); Value r = exec(c, Ctx{self, other}, args, n); gTrace.pop_back(); gDepth--; return r; }
    Mide md(&c, false); Value r = exec(c, Ctx{self, other}, args, n);
    gTrace.pop_back(); gDepth--; return r;
}

static Value bitop(int op, const Value& a, const Value& b) { int64_t p = a.toI64(), q = b.toI64(), r = 0; switch (op) { case AND: r = p & q; break; case OR: r = p | q; break; case XOR: r = p ^ q; break; case SHL: r = p << (q & 63); break; case SHR: r = p >> (q & 63); break; } if (a.t != V_I64 && b.t != V_I64) return Value((double)r); return Value::i64(r); }
static Value arith(Code& c, int op, const Value& a, const Value& b) {
    if (a.isStr() || b.isStr()) { if (op == ADD) return Value((a.isStr() ? a.s->s : a.str()) + (b.isStr() ? b.s->s : b.str())); AVISO("[gml] %s: operacion con una cadena\n", c.name); }
    else if (!a.isNum() || !b.isNum()) AVISO("[gml] %s: operacion con %s y %s\n", c.name, a.str().substr(0, 40).c_str(), b.str().substr(0, 40).c_str());
    if (a.t == V_I64 && b.t == V_I64) switch (op) { case ADD: return Value::i64(a.i + b.i); case SUB: return Value::i64(a.i - b.i); case MUL: return Value::i64(a.i * b.i); }
    double p = a.num(), q = b.num();
    switch (op) { case ADD: return Value(p + q); case SUB: return Value(p - q); case MUL: return Value(p * q); case DIV: return Value(p / q); case IDIV: return q == 0 ? Value(0) : Value(std::trunc(p / q)); default: return q == 0 ? Value(0) : Value(std::fmod(p, q)); }
}
static inline bool rel(int op, const Value& a, const Value& b) {
    if (a.t <= V_BOOL && b.t <= V_BOOL) { double k = a.r - b.r; if (a.r == b.r) k = 0; switch (op) { case CLT: return k < -1e-5; case CLE: return k <= 1e-5; case CGT: return k > 1e-5; case CGE: return k >= -1e-5; case CEQ: return k <= 1e-5 && k >= -1e-5; default: return !(k <= 1e-5 && k >= -1e-5); } }
    if (op == CEQ) return valEq(a, b);
    if (op == CNE) return !valEq(a, b);
    int k = valCmp(a, b); if (k == 2) return false;
    switch (op) { case CLT: return k < 0; case CLE: return k <= 0; case CGT: return k > 0; default: return k >= 0; }
}

#ifdef VMSTAT
bool vmStatOn = false; uint64_t gVs1[256], gVs2[65536]; std::unordered_map<uint32_t, uint64_t> gVs3; std::unordered_map<void*, uint64_t> gVsF; std::unordered_map<Code*, uint64_t> gVsC;
void vmStatOut(int fr) {
    static const char* N[] = {"NOP", "PUSHN", "PUSHB", "PUSHI64", "PUSHS", "PUSHU", "LDLOC", "STLOC", "LDARG", "STARG", "LDSELF", "STSELF", "LDGLOB", "STGLOB", "LDV", "STV", "STVI", "LDSTK", "STSTK", "STSTKI", "LDARR", "LDARRW", "STARR", "STARRI", "ARGIDX", "ARGC", "LDGB", "PUSHAF", "PUSHAC", "POPAF", "ADD", "SUB", "MUL", "DIV", "IDIV", "MOD", "AND", "OR", "XOR", "SHL", "SHR", "NEG", "NOT", "BNOT", "TOBOOL", "CEQ", "CNE", "CLT", "CLE", "CGT", "CGE", "JMP", "JT", "JF", "DUPN", "SWAPN", "POPZ", "CALLC", "CALLB", "CALLX", "CALLV", "RET", "EXIT", "WITH", "WITHNEXT", "WITHEXIT", "SETOWN", "STATICOK", "SETSTATIC", "INHERIT", "JNLT", "JNLE", "JNGT", "JNGE", "JNEQ", "JNNE", "F_SW", "F_KEQT", "F_KJN", "F_KADD", "F_KSUB", "F_KMUL", "F_KARR", "F_INC", "F_LL", "F_LKEQT", "F_LKJN", "F_LJN", "LDCAMPO"};
    uint64_t t = 0; for (auto v : gVs1) t += v; std::printf("[vs] %.0f instrucciones por frame\n", (double)t / fr);
    std::vector<std::pair<uint64_t, std::string>> v; auto out = [&](const char* q, size_t m) { std::sort(v.rbegin(), v.rend()); std::printf("[vs] %s:", q); for (size_t k = 0; k < v.size() && k < m; k++) std::printf(" %s %.0f,", v[k].second.c_str(), (double)v[k].first / fr); std::printf("\n"); v.clear(); };
    for (int k = 0; k < OP_N; k++) if (gVs1[k]) v.push_back({gVs1[k], N[k]}); out("ops", 40);
    for (int k = 0; k < 65536; k++) if (gVs2[k]) v.push_back({gVs2[k], std::string(N[k >> 8]) + "+" + N[k & 255]}); out("pares", 45);
    for (auto& p : gVs3) v.push_back({p.second, std::string(N[p.first >> 16]) + "+" + N[p.first >> 8 & 255] + "+" + N[p.first & 255]}); out("trios", 40);
    for (auto& p : gVsF) { std::string q = "?"; for (auto& f : G.funcs) if ((void*)f.fn == p.first) { q = f.name; break; } v.push_back({p.second, q}); } out("funciones", 45); for (auto& p : gVsC) v.push_back({p.second, p.first->name}); out("codigos", 45); }
#endif
static constexpr uint8_t kRel[] = {CLT, CLE, CGT, CGE, CEQ, CNE};
// Fallo del juego (o algo que no imitamos): enemy_Step_2 empuja al enemigo 8 pixeles hacia el centro de la sala mientras toque un muro, y la cabeza de
// Diavola es tan grande que siempre toca: iba y venia entre dos puntos y el juego se quedaba colgado. El bucle solo depende de la posicion, asi que
// si vuelve a una ya vista no puede acabar: entonces se sale y el enemigo se queda donde estaba. Si el bucle acaba solo, no cambia nada.
struct SinFin { Inst* i; float x0, y0, x, y; double z; unsigned n = 0, tope = 2; };
static bool sinFin(SinFin& f) {
    static const int zi = G.nid("z"); const Value v = getVar(f.i, zi); const double z = v.isNum() ? v.num() : 0;
    if (f.n && f.i->x == f.x && f.i->y == f.y && z == f.z) { f.i->x = f.x0; f.i->y = f.y0; f.i->bbOk = false; static std::set<int> ya; if (ya.insert(f.i->object).second) logf("[vm] %s: empujon sin fin contra un muro, se queda en %.0f,%.0f\n", G.objs[f.i->object].name.c_str(), f.x0, f.y0); return true; }
    if (++f.n == f.tope || f.n == 1) { f.x = f.i->x; f.y = f.i->y; f.z = z; if (f.n > 1) f.tope *= 2; }
    return false;
}
static Value exec(Code& c, Ctx x, Value* args, int argc) {
    static const Code* const enem2 = [] { auto it = G.codeByName.find("gml_Object_enemy_Step_2"); return it == G.codeByName.end() ? nullptr : &G.code[it->second]; }();
    SinFin fin; fin.i = &c == enem2 && x.self && x.self->kind == O_INST ? (Inst*)x.self : nullptr; if (fin.i) { fin.x0 = fin.i->x; fin.y0 = fin.i->y; }
    Value* const L = gLp; Value* const A = L + c.nloc; Value* const sp0 = gSp; gLp = A + c.narg; const size_t w0 = gWith.size();
    for (int k = 0; k < c.nloc; k++) L[k] = Value::undef();
    if (gMueve) { gMueve = false; for (int k = 0; k < c.narg; k++) { if (k < argc) A[k] = std::move(args[k]); else A[k] = Value::undef(); } }
    else for (int k = 0; k < c.narg; k++) { if (k < argc) A[k] = args[k]; else A[k] = Value::undef(); }
    Value* sp = gSp; Ins* const I = c.ins.data(); Ins* ip = I; Value ret = Value::undef(); static std::vector<Inst*> tmp;
    #define PUSH(v) do { *--sp = (v); } while (0)
    #define SYNC gSp = sp
    // Salto directo de una instruccion a la siguiente (la Vita acierta mejor el destino que con un solo switch). VA solo fuera de los
    // bloques con objetos vivos, porque un goto calculado no los destruye.
#ifdef VMSTAT
    #define VA break
#else
    #define VA do { ii = ip++; goto *T[ii->op]; } while (0)
    static const void* const T[OP_N] = {&&L_NOP, &&L_PUSHN, &&L_PUSHB, &&L_mal, &&L_PUSHS, &&L_PUSHU, &&L_LDLOC, &&L_STLOC, &&L_LDARG, &&L_STARG, &&L_LDSELF, &&L_STSELF, &&L_LDGLOB, &&L_STGLOB, &&L_LDV, &&L_STV, &&L_mal, &&L_LDSTK, &&L_STSTK, &&L_STSTKI, &&L_LDARR, &&L_LDARRW, &&L_STARR, &&L_STARRI, &&L_ARGIDX, &&L_ARGC, &&L_LDGB, &&L_PUSHAF, &&L_PUSHAC, &&L_POPAF, &&L_ADD, &&L_SUB, &&L_MUL, &&L_DIV, &&L_IDIV, &&L_MOD, &&L_AND, &&L_OR, &&L_XOR, &&L_SHL, &&L_SHR, &&L_NEG, &&L_NOT, &&L_BNOT, &&L_TOBOOL, &&L_CEQ, &&L_CNE, &&L_CLT, &&L_CLE, &&L_CGT, &&L_CGE, &&L_JMP, &&L_JT, &&L_JF, &&L_DUPN, &&L_SWAPN, &&L_POPZ, &&L_CALLC, &&L_CALLB, &&L_CALLX, &&L_CALLV, &&L_RET, &&L_EXIT, &&L_WITH, &&L_WITHNEXT, &&L_WITHEXIT, &&L_SETOWN, &&L_STATICOK, &&L_SETSTATIC, &&L_INHERIT, &&L_JNLT, &&L_JNLE, &&L_JNGT, &&L_JNGE, &&L_JNEQ, &&L_JNNE, &&L_F_SW, &&L_F_KEQT, &&L_F_KJN, &&L_F_KADD, &&L_F_KSUB, &&L_F_KMUL, &&L_F_KARR, &&L_F_INC, &&L_F_LL, &&L_F_LKEQT, &&L_F_LKJN, &&L_F_LJN, &&L_LDCAMPO};
#endif
    Ins* ii;
    for (;;) {
        ii = ip++;
#ifdef VMSTAT
        { extern uint64_t gVs1[256], gVs2[65536]; extern std::unordered_map<uint32_t, uint64_t> gVs3; static int a1 = 0, a2 = 0; if (vmStatOn) { gVsC[&c]++; gVs1[ii->op]++; gVs2[a1 << 8 | ii->op]++; gVs3[(uint32_t)a2 << 16 | a1 << 8 | ii->op]++; if (ii->op == CALLB) gVsF[(void*)ii->fn]++; } a2 = a1; a1 = ii->op; }
#endif
        switch (ii->op) {
        case NOP: L_NOP: VA;
        case F_SW: L_F_SW: {
            if (sp->t <= V_BOOL) { const double r = sp->r; for (;;) { const double k = r - ip[0].d; if ((k <= 1e-5 && k >= -1e-5) || r == ip[0].d) { ip = I + ip[2].a; break; } ip += 3; if (ip->op != F_SW) break; ip++; } }   // cadena de "case": sin volver al despacho
            else { Value kv(ip[0].d); if (rel(CEQ, sp[0], kv)) ip = I + ip[2].a; else ip += 3; } } VA;
        case F_KEQT: L_F_KEQT: { Value kv(ii->d); bool r = rel(CEQ, sp[0], kv); if (sp->t >= V_STR) *sp = Value(); sp++; if (r) ip = I + ip[1].a; else ip += 2; } VA;
        case F_KJN: L_F_KJN: { Value kv(ii->d); bool r = rel(kRel[ip[0].op - JNLT], sp[0], kv); if (sp->t >= V_STR) *sp = Value(); sp++; if (!r) ip = I + ip[0].a; else ip += 2; } VA;
        case F_KADD: L_F_KADD: if (sp->t != V_REAL) goto pushn; sp->r += ii->d; ip++; VA;
        case F_KSUB: L_F_KSUB: if (sp->t != V_REAL) goto pushn; sp->r -= ii->d; ip++; VA;
        case F_KMUL: L_F_KMUL: if (sp->t != V_REAL) goto pushn; sp->r *= ii->d; ip++; VA;
        case F_KARR: L_F_KARR: { const Value &ix = L[ip[0].a], &ar = L[ip[1].ic.slot]; if (ix.t != V_REAL || ar.t != V_ARR) goto pushn; int k = ix.ival(); auto& v = ar.a->v; if (k < 0 || k >= (int)v.size()) goto pushn; *--sp = v[k]; ip += 2; } VA;
        case F_INC: L_F_INC: { const Value& v = L[ii->a]; if (v.t != V_REAL) goto ldloc; double r = v.r + ip[0].d; Value& w = L[ip[2].a]; if (w.t >= V_STR) w = Value(r); else { w.t = V_REAL; w.r = r; } ip += 3; } VA;
        case F_LL: L_F_LL: *--sp = L[ii->a]; *--sp = L[ip->a]; ip++; VA;
        case F_LKEQT: L_F_LKEQT: { Value kv(ip[0].d); if (rel(CEQ, L[ii->a], kv)) ip = I + ip[2].a; else ip += 3; } VA;
        case F_LKJN: L_F_LKJN: { Value kv(ip[0].d); if (!rel(kRel[ip[1].op - JNLT], L[ii->a], kv)) ip = I + ip[1].a; else ip += 3; } VA;
        case F_LJN: L_F_LJN: { bool r = rel(kRel[ip[0].op - JNLT], sp[0], L[ii->a]); if (sp->t >= V_STR) *sp = Value(); sp++; if (!r) ip = I + ip[0].a; else ip += 2; } VA;
        case PUSHN: L_PUSHN: pushn: --sp; *sp = Value(ii->d); VA;
        case PUSHB: L_PUSHB: PUSH(Value(ii->d != 0)); VA;
        case PUSHS: L_PUSHS: { Value v; v.t = V_STR; v.s = ii->s; ++ii->s->rc; *--sp = std::move(v); } VA;
        case PUSHU: L_PUSHU: PUSH(Value::undef()); VA;
        case LDLOC: L_LDLOC: ldloc: *--sp = L[ii->a]; VA;
        case STLOC: L_STLOC: L[ii->a] = std::move(*sp); if (ii->k && L[ii->a].t == V_REAL) L[ii->a].t = V_BOOL; sp++; VA;
        case LDARG: L_LDARG: *--sp = A[ii->a]; VA;
        case STARG: L_STARG: A[ii->a] = std::move(*sp++); VA;
        case LDCAMPO: L_LDCAMPO: if (x.self && x.self->kind == O_INST) { double r = leeCampo(x.self, ii->n); --sp; *sp = Value(r); VA; }   // en un struct es una variable normal
            [[fallthrough]];
        case LDSELF: L_LDSELF: *--sp = ld(c, *ii, x.self); VA;
        case STSELF: L_STSELF: st(*ii, x.self, std::move(*sp)); sp++; VA;
        case LDGLOB: L_LDGLOB: *--sp = ld(c, *ii, G.global); VA;
        case STGLOB: L_STGLOB: st(*ii, G.global, std::move(*sp)); sp++; VA;
        case LDV: L_LDV: { Obj* o = ii->k == S_OBJ ? resolveObj(Value(ii->ic.slot), x) : scopeObj(ii->k, 0, x, c); if (ii->k == S_OBJ) { bool ok = false; Value v = o ? getVar(o, ii->a, &ok) : Value::undef(); if (!ok) AVISO("[gml] %s: objeto %d.%s no existe\n", c.name, ii->ic.slot, G.names[ii->a].c_str()); PUSH(std::move(v)); } else *--sp = ld(c, *ii, o); } VA;
        case STV: L_STV: { Value v = std::move(*sp++); if (ii->n) { SYNC; setGlobalB(ii->a, 0, v); break; } if (ii->k == S_OBJ) { std::vector<Inst*> all; resolveAll(Value(ii->ic.slot), x, all); for (Inst* q : all) setVar(q, ii->a, v); } else st(*ii, scopeObj(ii->k, 0, x, c), std::move(v)); } VA;
        case LDSTK: L_LDSTK: { Obj* o; Value v = std::move(*sp++); if (ii->k == S_STACK9) v = std::move(*sp++); o = resolveObj(v, x); if (!o) { AVISO("[gml] %s: (%s).%s sin instancia\n", c.name, v.str().substr(0, 40).c_str(), G.names[ii->a].c_str()); PUSH(Value::undef()); } else if (ii->n && o->kind == O_INST) *--sp = Value(leeCampo(o, ii->n)); else *--sp = ld(c, *ii, o); } VA;
        case STSTK: L_STSTK: case STSTKI: L_STSTKI: { Value v, t; if (ii->op == STSTKI) v = std::move(*sp++); t = std::move(*sp++); if (ii->k == S_STACK9) t = std::move(*sp++); if (ii->op == STSTK) v = std::move(*sp++);
            if (t.isNum() && t.num() >= 0 && t.num() < 100000) { std::vector<Inst*> all; resolveAll(t, x, all); for (Inst* q : all) setVar(q, ii->a, v); } else if (Obj* o = resolveObj(t, x)) st(*ii, o, std::move(v)); else AVISO("[gml] %s: escribir (%s).%s sin instancia\n", c.name, t.str().substr(0, 40).c_str(), G.names[ii->a].c_str()); break; }
        case ARGIDX: L_ARGIDX: { int k = sp[0].ival(); sp += 2; PUSH(k < 0 ? Value::undef() : k < c.narg ? A[k] : k < argc ? args[k] : Value::undef()); } VA;
        case LDARR: L_LDARR: case LDARRW: L_LDARRW: case STARR: L_STARR: case STARRI: L_STARRI: {
            Value val; if (ii->op == STARRI) val = std::move(*sp++);
            int idx = sp->ival(); sp++; Value t = std::move(*sp++); if (ii->k) t = std::move(*sp++); if (ii->op == STARR) val = std::move(*sp++);
            int in = t.isNum() ? t.ival() : 0; Value* slot = nullptr; Obj* o = nullptr;
            if (ii->a < B_END && ii->a > B__g && in != -7 && in != -15) { SYNC; if (ii->op == STARR || ii->op == STARRI) setGlobalB(ii->a, idx, val); else PUSH(getGlobalB(ii->a, idx, x)); break; }
            if (t.isNum() && in == -7) slot = &L[ii->ic.slot];
            else if (t.isNum() && in == -15) { const std::string& s = G.names[ii->a]; slot = &A[std::min(c.narg - 1, std::atoi(s.c_str() + 8))]; }
            else { o = t.isNum() && in == -16 ? c.statics : resolveObj(t, x); if (!o) { AVISO("[gml] %s: array (%s).%s sin instancia\n", c.name, t.str().substr(0, 40).c_str(), G.names[ii->a].c_str()); if (ii->op == LDARR || ii->op == LDARRW) PUSH(Value::undef()); break; }
                if (ii->a == B_alarm && o->kind == O_INST) { Inst* q = (Inst*)o; if (idx >= 0 && idx < 12) { if (ii->op == LDARR) PUSH(Value(q->alarm[idx])); else q->alarm[idx] = val.ival(); } break; }
                slot = o->getp(ii->a); if (!slot && ii->op != LDARR) slot = &o->ref(ii->a); }
            if (ii->op == LDARR) { if (slot && slot->t == V_ARR) { auto& v = slot->a->v; if (idx >= 0 && idx < (int)v.size()) { Value r = v[idx]; PUSH(std::move(r)); } else { AVISO("[gml] %s: %s[%d] fuera (%d)\n", c.name, G.names[ii->a].c_str(), idx, (int)v.size()); PUSH(Value::undef()); } } else { AVISO("[gml] %s: %s.%s no es array\n", c.name, who(o).c_str(), G.names[ii->a].c_str()); PUSH(Value::undef()); } break; }
            ArrObj* a = uniq(*slot); Value& e = elem(a, idx); if (ii->op == LDARRW) { uniq(e); Value r = e; PUSH(std::move(r)); } else e = std::move(val); break; }
        case PUSHAF: L_PUSHAF: { int k = sp->ival(); sp++; Value a = std::move(*sp); if (a.t == V_ARR && k >= 0 && k < (int)a.a->v.size()) *sp = a.a->v[k]; else { AVISO("[gml] %s: indice %d fuera de array\n", c.name, k); *sp = Value::undef(); } } VA;
        case PUSHAC: L_PUSHAC: { int k = sp->ival(); sp++; Value a = std::move(*sp); if (a.t == V_ARR) { Value& e = elem(a.a, k); uniq(e); *sp = e; } } VA;
        case POPAF: L_POPAF: { int k = sp->ival(); sp++; Value a = std::move(*sp++); Value v = std::move(*sp++); if (a.t == V_ARR) elem(a.a, k) = std::move(v); } VA;
        case ARGC: L_ARGC: PUSH(Value(argc)); VA;
        case LDGB: L_LDGB: { SYNC; Value v = getGlobalB(ii->a, 0, x); PUSH(std::move(v)); } VA;
        case ADD: L_ADD: if (sp[0].t == V_REAL && sp[1].t == V_REAL) { sp[1].r += sp[0].r; sp++; } else { Value r = arith(c, ADD, sp[1], sp[0]); *sp++ = Value(); *sp = std::move(r); } VA;
        case SUB: L_SUB: if (sp[0].t == V_REAL && sp[1].t == V_REAL) { sp[1].r -= sp[0].r; sp++; } else { Value r = arith(c, SUB, sp[1], sp[0]); *sp++ = Value(); *sp = std::move(r); } VA;
        case MUL: L_MUL: if (sp[0].t == V_REAL && sp[1].t == V_REAL) { sp[1].r *= sp[0].r; sp++; } else { Value r = arith(c, MUL, sp[1], sp[0]); *sp++ = Value(); *sp = std::move(r); } VA;
        case DIV: L_DIV: case IDIV: L_IDIV: case MOD: L_MOD: { Value r = arith(c, ii->op, sp[1], sp[0]); *sp++ = Value(); *sp = std::move(r); } VA;
        case AND: L_AND: case OR: L_OR: case XOR: L_XOR: if (ii->k) { bool p = sp[1].truthy(), q = sp[0].truthy(); sp++; *sp = Value(ii->op == AND ? p && q : ii->op == OR ? p || q : p != q); break; } [[fallthrough]];
        case SHL: L_SHL: case SHR: L_SHR: { Value r = bitop(ii->op, sp[1], sp[0]); sp++; *sp = std::move(r); } VA;
        case NEG: L_NEG: if (sp->t == V_I64) sp->i = -sp->i; else *sp = Value(-sp->num()); VA;
        case NOT: L_NOT: *sp = Value(!sp->truthy()); VA;
        case BNOT: L_BNOT: *sp = sp->t == V_I64 ? Value::i64(~sp->i) : Value((double)~sp->toI64()); VA;
        case TOBOOL: L_TOBOOL: if (sp->t != V_BOOL) *sp = Value(sp->truthy()); VA;
        case CEQ: L_CEQ: case CNE: L_CNE: case CLT: L_CLT: case CLE: L_CLE: case CGT: L_CGT: case CGE: L_CGE: { bool r = rel(ii->op, sp[1], sp[0]); *sp++ = Value(); *sp = Value(r); } VA;
        case JNLT: L_JNLT: case JNLE: L_JNLE: case JNGT: L_JNGT: case JNGE: L_JNGE: case JNEQ: L_JNEQ: case JNNE: L_JNNE: { bool r = rel(kRel[ii->op - JNLT], sp[1], sp[0]); if (sp[0].t >= V_STR) *sp = Value(); if (sp[1].t >= V_STR) sp[1] = Value(); sp += 2; if (!r) ip = I + ii->a; else ip++; } VA;
        case JMP: L_JMP: if (I + ii->a < ip && !(++gVueltas & 0xFFFFF)) vigila(x.self); if (fin.i && I + ii->a < ip && sinFin(fin)) VA; ip = I + ii->a; VA;
        case JT: L_JT: { bool b = sp->truthy(); if (sp->t >= V_STR) *sp = Value(); sp++; if (b) ip = I + ii->a; } VA;
        case JF: L_JF: { bool b = sp->truthy(); if (sp->t >= V_STR) *sp = Value(); sp++; if (!b) ip = I + ii->a; } VA;
        case DUPN: L_DUPN: for (int k = 0; k < ii->n; k++) { --sp; *sp = sp[ii->n]; } VA;
        case SWAPN: L_SWAPN: std::rotate(sp, sp + ii->n, sp + ii->n + ii->a); VA;   // los n de arriba pasan debajo de los a siguientes
        case POPZ: L_POPZ: *sp++ = Value(); VA;
        case CALLC: L_CALLC: { SYNC; gMueve = true; Value r = execCode(ii->a, x.self, x.other, sp, ii->n); gMueve = false; for (int k = 0; k < ii->n; k++, sp++) if (sp->t >= V_STR) *sp = Value(); *--sp = std::move(r); } VA;
        case CALLB: L_CALLB: { SYNC; Mide md((const void*)ii->fn, true); Value r = ii->fn(x, sp, ii->n); for (int k = 0; k < ii->n; k++, sp++) if (sp->t >= V_STR) *sp = Value(); *--sp = std::move(r); } VA;
        case CALLX: L_CALLX: { static std::unordered_map<int, int> visto; if (!visto[ii->a]++) logf("[gml] funcion sin implementar: %s (en %s)\n", G.funcs[ii->a].name.c_str(), c.name); for (int k = 0; k < ii->n; k++) *sp++ = Value(); PUSH(Value()); } VA;
        case CALLV: L_CALLV: { Value f = std::move(*sp++), s = std::move(*sp++); SYNC; Obj* o = resolveObj(s, x); Ctx k{o ? o : x.self, x.self}; Value r = callValue(f, k, sp, ii->n); for (int q = 0; q < ii->n; q++) *sp++ = Value(); *--sp = std::move(r); } VA;
        case INHERIT: L_INHERIT: { SYNC; int own = -1, t = G.evType, sb = G.evSub, eo = G.evObj; if (eo >= 0) { int cd = G.objs[eo].parent >= 0 ? G.eventCode(G.objs[eo].parent, t, sb, &own) : -1; if (cd >= 0) { G.evObj = own; execCode(cd, x.self, x.other, nullptr, 0); G.evObj = eo; G.evType = t; G.evSub = sb; } } PUSH(Value()); } VA;
        case SETOWN: L_SETOWN: gOwner = sp->toI64(); sp++; VA;
        case STATICOK: L_STATICOK: PUSH(Value(c.staticDone)); VA;
        case SETSTATIC: L_SETSTATIC: c.staticDone = true; VA;
        case WITH: L_WITH: { Value v = std::move(*sp++); if (ii->k == S_STACK9) v = std::move(*sp++); WithF w; w.k = 0; w.self = x.self; w.other = x.other; tmp.clear();
            if (v.isNum() && (v.num() >= 0 || v.ival() == -3)) { resolveAll(v, x, tmp); for (Inst* q : tmp) w.l.push_back(q); } else if (Obj* o = resolveObj(v, x)) { if (o->kind != O_INST || !((Inst*)o)->dead) w.l.push_back(o); }
            if (w.l.empty()) { w.l.push_back(nullptr); gWith.push_back(std::move(w)); ip = I + ii->a; break; }
            for (Obj* o : w.l) ++o->rc; x.other = x.self; x.self = w.l[0]; gWith.push_back(std::move(w)); break; }
        case WITHNEXT: L_WITHNEXT: { WithF& w = gWith.back(); w.k++; while (w.k < w.l.size() && w.l[w.k]->kind == O_INST && (((Inst*)w.l[w.k])->dead || !((Inst*)w.l[w.k])->active)) w.k++;
            if (w.k < w.l.size()) { x.self = w.l[w.k]; ip = I + ii->a; break; } [[fallthrough]]; }
        case WITHEXIT: L_WITHEXIT: { WithF w = std::move(gWith.back()); gWith.pop_back(); x.self = w.self; x.other = w.other; for (Obj* o : w.l) if (o) Value::drop(V_OBJ, o); } VA;
        case RET: L_RET: ret = std::move(*sp++); [[fallthrough]];
        case EXIT: L_EXIT:
            while (gWith.size() > w0) { WithF w = std::move(gWith.back()); gWith.pop_back(); for (Obj* o : w.l) if (o) Value::drop(V_OBJ, o); }
            while (sp < sp0) *sp++ = Value();
            for (Value* p = L; p < A + c.narg; p++) if (p->t >= V_STR) *p = Value();
            gSp = sp0; gLp = L; return ret;
        default: L_mal: AVISO("[vm] op %d\n", ii->op); }
    }
}

// ---- construccion de structs, metodos y estaticos
Obj* newStruct() { static Layout* l = nullptr; Obj* o = new Obj(); (void)l; extern void trackObj(Obj*); trackObj(o); o->lay = new Layout(); o->lay->shared = false; return o; }
static std::unordered_map<int, Layout*> gCtorLay;
FN(__placeholder) { return Value(); }
static Value fnThis(Ctx& c, Value*, int) { return c.self ? (c.self->kind == O_INST ? Value(((Inst*)c.self)->id) : Value(c.self)) : Value(-4); }
static Value fnOther(Ctx& c, Value*, int) { Obj* o = c.other ? c.other : c.self; return o ? (o->kind == O_INST ? Value(((Inst*)o)->id) : Value(o)) : Value(-4); }
static Value fnGlobal(Ctx&, Value*, int) { return Value(G.global); }
static Value fnNull(Ctx&, Value*, int) { return Value::undef(); }
static Value fnArr(Ctx&, Value* a, int n) { ArrObj* r = newArr(n); for (int k = 0; k < n; k++) r->v[k] = a[k]; return Value(r); }
extern void trackObj(Obj*);
static Value fnNew(Ctx& c, Value* a, int n) {
    int f = -1; if (a[0].t == V_OBJ && a[0].o->kind == O_METHOD) f = ((Method*)a[0].o)->func; else if (a[0].isNum()) f = a[0].ival();
    if (f < kCodeBase) { AVISO("[gml] constructor no valido %s\n", a[0].str().c_str()); return Value::undef(); }
    int cd = f - kCodeBase; Obj* o = new Obj(); trackObj(o); Layout*& l = gCtorLay[cd]; if (!l) l = new Layout(); o->lay = l; o->ctor = cd; Value keep(o); Code& k = G.code[cd]; if (!k.statics) { k.statics = newStruct(); ++k.statics->rc; } o->proto = k.statics;
    execCode(cd, o, c.self, a + 1, n - 1); return keep;
}
static Value fnCopyStatic(Ctx&, Value* a, int) { int cd = (a[0].isNum() ? a[0].ival() : a[0].t == V_OBJ && a[0].o->kind == O_METHOD ? ((Method*)a[0].o)->func : -1) - kCodeBase; if (cd < 0 || gTrace.empty()) return Value(); Code& p = G.code[cd]; if (!p.statics) { p.statics = newStruct(); ++p.statics->rc; } if (gTrace.back()->statics != p.statics) { gTrace.back()->statics->proto = p.statics; gTrace.back()->statics->ctor = -2 - cd; } return Value(); }
static Value fnSetStatic(Ctx&, Value*, int) { return Value(); }
static Value fnThrow(Ctx&, Value* a, int n) { logf("[gml] throw: %s en %s\n", n ? a[0].str().c_str() : "", vmStack().c_str()); return Value(); }
static Reg r1("@@This@@", fnThis), r2("@@Other@@", fnOther), r3("@@Global@@", fnGlobal), r4("@@NullObject@@", fnNull), r5("@@NewGMLArray@@", fnArr), r6("@@NewGMLObject@@", fnNew), r7("@@CopyStatic@@", fnCopyStatic), r8("@@SetStatic@@", fnSetStatic), r9("@@throw@@", fnThrow);
FN(method) { Method* m = new Method(); trackObj(m); static Layout campos; m->lay = &campos; m->self = a[0].isNum() && a[0].num() == -16 ? Value::undef() : a[0]; if (a[1].t == V_OBJ && a[1].o->kind == O_METHOD) m->func = ((Method*)a[1].o)->func; else m->func = a[1].ival(); return Value((Obj*)m); }
FN(method_get_self) { return a[0].t == V_OBJ && a[0].o->kind == O_METHOD ? ((Method*)a[0].o)->self : Value::undef(); }
FN(is_method) { return Value(a[0].t == V_OBJ && a[0].o->kind == O_METHOD); }
static bool instOf(Obj* o, int cd) { if (o->ctor == cd) return true; for (Obj* p = o->proto; p && p->proto; p = p->proto) if (-2 - p->ctor == cd) return true; return false; }
FN(is_instanceof) { return Value(a[0].t == V_OBJ && a[0].o->kind == O_STRUCT && instOf(a[0].o, a[1].ival() - kCodeBase)); }
FN(instanceof) { if (a[0].t != V_OBJ) return Value::undef(); if (a[0].o->ctor < 0) return Value("struct"); std::string s = G.code[a[0].o->ctor].name; if (s.compare(0, 11, "gml_Script_") == 0) s = s.substr(11); if (s.find("@") != std::string::npos || s.find("___struct___") != std::string::npos) return Value("struct"); return Value(s); }

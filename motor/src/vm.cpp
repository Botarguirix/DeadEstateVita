// VM: cada bloque de bytecode se traduce una vez a instrucciones de tamano fijo (saltos, constantes y ambitos ya resueltos) y se interpreta.
#include "rt.h"
#include <cstddef>
#include <cstdio>

enum Op : uint8_t { NOP, PUSHN, PUSHB, PUSHI64, PUSHS, PUSHU, LDLOC, STLOC, LDARG, STARG, LDSELF, STSELF, LDGLOB, STGLOB, LDV, STV, STVI, LDSTK, STSTK, STSTKI, LDARR, LDARRW, STARR, STARRI,
    ARGIDX, ARGC, LDGB, PUSHAF, PUSHAC, POPAF, ADD, SUB, MUL, DIV, IDIV, MOD, AND, OR, XOR, SHL, SHR, NEG, NOT, BNOT, TOBOOL, CEQ, CNE, CLT, CLE, CGT, CGE, JMP, JT, JF, DUPN, SWAPN, POPZ, CALLC, CALLB, CALLX, CALLV,
    RET, EXIT, WITH, WITHNEXT, WITHEXIT, SETOWN, STATICOK, SETSTATIC, INHERIT, JNLT, JNLE, JNGT, JNGE, JNEQ, JNNE,
    // superinstrucciones: van en la primera de la secuencia y leen las siguientes en su sitio (los saltos a mitad de secuencia siguen valiendo)
    F_SW, F_KEQT, F_KJN, F_KADD, F_KSUB, F_KMUL, F_KARR, F_INC, F_LL, F_LKEQT, F_LKJN, F_LJN, OP_N };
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
    if (o) { if (Value* v = o->get(i.a)) { i.ic.lay = o->lay; i.ic.slot = (int)(v - o->f.data()); return *v; } if (Value* v = o->getp(i.a)) return *v; if (o != G.global && i.op == LDSELF && i.a >= B_END) { auto it = G.assetIdx.find(G.names[i.a]); if (it != G.assetIdx.end()) return Value(it->second); } }
    AVISO("[gml] %s: %s.%s no existe\n", c.name, who(o).c_str(), G.names[i.a].c_str());
    return Value::undef();
}
static inline Value ld(Code& c, Ins& i, Obj* o) { if (o && o->lay == i.ic.lay && i.ic.lay && i.ic.slot < (int)o->f.size()) { Value& v = o->f[i.ic.slot]; if (v.t != V_UNSET) return v; } return ldSlow(c, i, o); }
static void st(Ins& i, Obj* o, Value&& v) {
    if (v.t == V_UNSET) v.t = V_UNDEF;
    if (o->lay == i.ic.lay && i.ic.lay) { o->slot(i.ic.slot) = std::move(v); return; }
    if (o->kind == O_INST && i.a < B_INST_END) { setBuiltin((Inst*)o, i.a, v); return; }
    int s = o->lay->add(i.a); i.ic.lay = o->lay; i.ic.slot = s; o->slot(s) = std::move(v);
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
static void vigila() { static int av = 0; if (gPasoT > 0 && nowMs() - gPasoT > 4000 && av++ < 3) { logf("[vm] bucle largo: %s\n", vmStack().c_str()); extern void logFlush(); logFlush(); gPasoT = nowMs(); } }
// Atajo: input(botones, tipo) se llama unas 30 veces por fotograma y casi siempre por botones que nadie toca (1,6 ms en la Vita). Si ninguno esta
// pulsado ni acaba de cambiar, el script siempre termina devolviendo 0. La primera llamada de cada fotograma se ejecuta entera (actualiza el
// seguimiento de los sticks) y tambien las que preguntan por ejes, raton o rueda. DE_SINATAJO=1 lo apaga en PC.
static int gInCode = -2;
static bool nadaPulsado(const Value* a, int n) {
    if (n < 1) return false;
    auto libre = [](const Value& v) { if (v.t != V_REAL) return false; int k = (int)v.r; if (k != v.r) return false; if (k >= 32769 && k <= 32784) { k -= 32769; return !G.in.gp[k] && !G.in.gpP[k] && !G.in.gpR[k]; } return k >= 6 && k < 256 && !G.in.key[k] && !G.in.keyP[k] && !G.in.keyR[k]; };
    if (a[0].t == V_ARR) { for (auto& e : a[0].a->v) if (!libre(e)) return false; return true; } return libre(a[0]);
}
Value execCode(int code, Obj* self, Obj* other, Value* args, int n) {
    if (code == gInCode) { static uint64_t fr = ~0ull; if (fr != G.frame) fr = G.frame; else if (nadaPulsado(args, n)) return Value(0); }
    else if (gInCode == -2) { auto it = G.codeByName.find("gml_Script_input"); gInCode = it == G.codeByName.end() || std::getenv("DE_SINATAJO") ? -1 : it->second; }
    if (!gStk) { gStk = new Value[kStk]; gSp = gStk + kStk; gStkLim = gStk + 512; gLoc = new Value[kLoc]; gLp = gLoc; gLocEnd = gLoc + kLoc - 512; }
    Code& c = G.code[code]; if (!c.decoded) decode(c);
    if (gDepth > 400 || gSp < gStkLim || gLp > gLocEnd) { AVISO("[vm] desbordamiento en %s: %s\n", c.name, vmStack().c_str()); return Value::undef(); }
    if (!c.statics) { c.statics = newStruct(); ++c.statics->rc; }
    gDepth++; c.calls++; gTrace.push_back(&c);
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
    static const char* N[] = {"NOP", "PUSHN", "PUSHB", "PUSHI64", "PUSHS", "PUSHU", "LDLOC", "STLOC", "LDARG", "STARG", "LDSELF", "STSELF", "LDGLOB", "STGLOB", "LDV", "STV", "STVI", "LDSTK", "STSTK", "STSTKI", "LDARR", "LDARRW", "STARR", "STARRI", "ARGIDX", "ARGC", "LDGB", "PUSHAF", "PUSHAC", "POPAF", "ADD", "SUB", "MUL", "DIV", "IDIV", "MOD", "AND", "OR", "XOR", "SHL", "SHR", "NEG", "NOT", "BNOT", "TOBOOL", "CEQ", "CNE", "CLT", "CLE", "CGT", "CGE", "JMP", "JT", "JF", "DUPN", "SWAPN", "POPZ", "CALLC", "CALLB", "CALLX", "CALLV", "RET", "EXIT", "WITH", "WITHNEXT", "WITHEXIT", "SETOWN", "STATICOK", "SETSTATIC", "INHERIT", "JNLT", "JNLE", "JNGT", "JNGE", "JNEQ", "JNNE", "F_SW", "F_KEQT", "F_KJN", "F_KADD", "F_KSUB", "F_KMUL", "F_KARR", "F_INC", "F_LL", "F_LKEQT", "F_LKJN", "F_LJN"};
    uint64_t t = 0; for (auto v : gVs1) t += v; std::printf("[vs] %.0f instrucciones por frame\n", (double)t / fr);
    std::vector<std::pair<uint64_t, std::string>> v; auto out = [&](const char* q, size_t m) { std::sort(v.rbegin(), v.rend()); std::printf("[vs] %s:", q); for (size_t k = 0; k < v.size() && k < m; k++) std::printf(" %s %.0f,", v[k].second.c_str(), (double)v[k].first / fr); std::printf("\n"); v.clear(); };
    for (int k = 0; k < OP_N; k++) if (gVs1[k]) v.push_back({gVs1[k], N[k]}); out("ops", 40);
    for (int k = 0; k < 65536; k++) if (gVs2[k]) v.push_back({gVs2[k], std::string(N[k >> 8]) + "+" + N[k & 255]}); out("pares", 45);
    for (auto& p : gVs3) v.push_back({p.second, std::string(N[p.first >> 16]) + "+" + N[p.first >> 8 & 255] + "+" + N[p.first & 255]}); out("trios", 40);
    for (auto& p : gVsF) { std::string q = "?"; for (auto& f : G.funcs) if ((void*)f.fn == p.first) { q = f.name; break; } v.push_back({p.second, q}); } out("funciones", 45); for (auto& p : gVsC) v.push_back({p.second, p.first->name}); out("codigos", 45); }
#endif
static constexpr uint8_t kRel[] = {CLT, CLE, CGT, CGE, CEQ, CNE};
static Value exec(Code& c, Ctx x, Value* args, int argc) {
    Value* const L = gLp; Value* const A = L + c.nloc; Value* const sp0 = gSp; gLp = A + c.narg; const size_t w0 = gWith.size();
    for (int k = 0; k < c.nloc; k++) L[k] = Value::undef();
    for (int k = 0; k < c.narg; k++) { if (k < argc) A[k] = args[k]; else A[k] = Value::undef(); }
    Value* sp = gSp; Ins* const I = c.ins.data(); Ins* ip = I; Value ret = Value::undef(); static std::vector<Inst*> tmp;
    #define PUSH(v) do { *--sp = (v); } while (0)
    #define SYNC gSp = sp
    for (;;) {
        Ins& i = *ip++;
#ifdef VMSTAT
        { extern uint64_t gVs1[256], gVs2[65536]; extern std::unordered_map<uint32_t, uint64_t> gVs3; static int a1 = 0, a2 = 0; if (vmStatOn) { gVsC[&c]++; gVs1[i.op]++; gVs2[a1 << 8 | i.op]++; gVs3[(uint32_t)a2 << 16 | a1 << 8 | i.op]++; if (i.op == CALLB) gVsF[(void*)i.fn]++; } a2 = a1; a1 = i.op; }
#endif
        switch (i.op) {
        case NOP: break;
        case F_SW: { Value kv(ip[0].d); if (rel(CEQ, sp[0], kv)) ip = I + ip[2].a; else ip += 3; break; }
        case F_KEQT: { Value kv(i.d); bool r = rel(CEQ, sp[0], kv); if (sp->t >= V_STR) *sp = Value(); sp++; if (r) ip = I + ip[1].a; else ip += 2; break; }
        case F_KJN: { Value kv(i.d); bool r = rel(kRel[ip[0].op - JNLT], sp[0], kv); if (sp->t >= V_STR) *sp = Value(); sp++; if (!r) ip = I + ip[0].a; else ip += 2; break; }
        case F_KADD: if (sp->t != V_REAL) goto pushn; sp->r += i.d; ip++; break;
        case F_KSUB: if (sp->t != V_REAL) goto pushn; sp->r -= i.d; ip++; break;
        case F_KMUL: if (sp->t != V_REAL) goto pushn; sp->r *= i.d; ip++; break;
        case F_KARR: { const Value &ix = L[ip[0].a], &ar = L[ip[1].ic.slot]; if (ix.t != V_REAL || ar.t != V_ARR) goto pushn; int k = ix.ival(); auto& v = ar.a->v; if (k < 0 || k >= (int)v.size()) goto pushn; *--sp = v[k]; ip += 2; break; }
        case F_INC: { const Value& v = L[i.a]; if (v.t != V_REAL) goto ldloc; double r = v.r + ip[0].d; Value& w = L[ip[2].a]; if (w.t >= V_STR) w = Value(r); else { w.t = V_REAL; w.r = r; } ip += 3; break; }
        case F_LL: *--sp = L[i.a]; *--sp = L[ip->a]; ip++; break;
        case F_LKEQT: { Value kv(ip[0].d); if (rel(CEQ, L[i.a], kv)) ip = I + ip[2].a; else ip += 3; break; }
        case F_LKJN: { Value kv(ip[0].d); if (!rel(kRel[ip[1].op - JNLT], L[i.a], kv)) ip = I + ip[1].a; else ip += 3; break; }
        case F_LJN: { bool r = rel(kRel[ip[0].op - JNLT], sp[0], L[i.a]); if (sp->t >= V_STR) *sp = Value(); sp++; if (!r) ip = I + ip[0].a; else ip += 2; break; }
        case PUSHN: pushn: --sp; *sp = Value(i.d); break;
        case PUSHB: PUSH(Value(i.d != 0)); break;
        case PUSHS: { Value v; v.t = V_STR; v.s = i.s; ++i.s->rc; *--sp = std::move(v); break; }
        case PUSHU: PUSH(Value::undef()); break;
        case LDLOC: ldloc: *--sp = L[i.a]; break;
        case STLOC: L[i.a] = std::move(*sp); if (i.k && L[i.a].t == V_REAL) L[i.a].t = V_BOOL; sp++; break;
        case LDARG: *--sp = A[i.a]; break;
        case STARG: A[i.a] = std::move(*sp++); break;
        case LDSELF: *--sp = ld(c, i, x.self); break;
        case STSELF: st(i, x.self, std::move(*sp)); sp++; break;
        case LDGLOB: *--sp = ld(c, i, G.global); break;
        case STGLOB: st(i, G.global, std::move(*sp)); sp++; break;
        case LDV: { Obj* o = i.k == S_OBJ ? resolveObj(Value(i.ic.slot), x) : scopeObj(i.k, 0, x, c); if (i.k == S_OBJ) { bool ok = false; Value v = o ? getVar(o, i.a, &ok) : Value::undef(); if (!ok) AVISO("[gml] %s: objeto %d.%s no existe\n", c.name, i.ic.slot, G.names[i.a].c_str()); PUSH(std::move(v)); } else *--sp = ld(c, i, o); break; }
        case STV: { Value v = std::move(*sp++); if (i.n) { SYNC; setGlobalB(i.a, 0, v); break; } if (i.k == S_OBJ) { std::vector<Inst*> all; resolveAll(Value(i.ic.slot), x, all); for (Inst* q : all) setVar(q, i.a, v); } else st(i, scopeObj(i.k, 0, x, c), std::move(v)); break; }
        case LDSTK: { Obj* o; Value v = std::move(*sp++); if (i.k == S_STACK9) v = std::move(*sp++); o = resolveObj(v, x); if (!o) { AVISO("[gml] %s: (%s).%s sin instancia\n", c.name, v.str().substr(0, 40).c_str(), G.names[i.a].c_str()); PUSH(Value::undef()); } else *--sp = ld(c, i, o); break; }
        case STSTK: case STSTKI: { Value v, t; if (i.op == STSTKI) v = std::move(*sp++); t = std::move(*sp++); if (i.k == S_STACK9) t = std::move(*sp++); if (i.op == STSTK) v = std::move(*sp++);
            if (t.isNum() && t.num() >= 0 && t.num() < 100000) { std::vector<Inst*> all; resolveAll(t, x, all); for (Inst* q : all) setVar(q, i.a, v); } else if (Obj* o = resolveObj(t, x)) st(i, o, std::move(v)); else AVISO("[gml] %s: escribir (%s).%s sin instancia\n", c.name, t.str().substr(0, 40).c_str(), G.names[i.a].c_str()); break; }
        case ARGIDX: { int k = sp[0].ival(); sp += 2; PUSH(k < 0 ? Value::undef() : k < c.narg ? A[k] : k < argc ? args[k] : Value::undef()); break; }
        case LDARR: case LDARRW: case STARR: case STARRI: {
            Value val; if (i.op == STARRI) val = std::move(*sp++);
            int idx = sp->ival(); sp++; Value t = std::move(*sp++); if (i.k) t = std::move(*sp++); if (i.op == STARR) val = std::move(*sp++);
            int in = t.isNum() ? t.ival() : 0; Value* slot = nullptr; Obj* o = nullptr;
            if (i.a < B_END && i.a > B__g && in != -7 && in != -15) { SYNC; if (i.op == STARR || i.op == STARRI) setGlobalB(i.a, idx, val); else PUSH(getGlobalB(i.a, idx, x)); break; }
            if (t.isNum() && in == -7) slot = &L[i.ic.slot];
            else if (t.isNum() && in == -15) { const std::string& s = G.names[i.a]; slot = &A[std::min(c.narg - 1, std::atoi(s.c_str() + 8))]; }
            else { o = t.isNum() && in == -16 ? c.statics : resolveObj(t, x); if (!o) { AVISO("[gml] %s: array (%s).%s sin instancia\n", c.name, t.str().substr(0, 40).c_str(), G.names[i.a].c_str()); if (i.op == LDARR || i.op == LDARRW) PUSH(Value::undef()); break; }
                if (i.a == B_alarm && o->kind == O_INST) { Inst* q = (Inst*)o; if (idx >= 0 && idx < 12) { if (i.op == LDARR) PUSH(Value(q->alarm[idx])); else q->alarm[idx] = val.ival(); } break; }
                slot = o->getp(i.a); if (!slot && i.op != LDARR) slot = &o->ref(i.a); }
            if (i.op == LDARR) { if (slot && slot->t == V_ARR) { auto& v = slot->a->v; if (idx >= 0 && idx < (int)v.size()) { Value r = v[idx]; PUSH(std::move(r)); } else { AVISO("[gml] %s: %s[%d] fuera (%d)\n", c.name, G.names[i.a].c_str(), idx, (int)v.size()); PUSH(Value::undef()); } } else { AVISO("[gml] %s: %s.%s no es array\n", c.name, who(o).c_str(), G.names[i.a].c_str()); PUSH(Value::undef()); } break; }
            ArrObj* a = uniq(*slot); Value& e = elem(a, idx); if (i.op == LDARRW) { uniq(e); Value r = e; PUSH(std::move(r)); } else e = std::move(val); break; }
        case PUSHAF: { int k = sp->ival(); sp++; Value a = std::move(*sp); if (a.t == V_ARR && k >= 0 && k < (int)a.a->v.size()) *sp = a.a->v[k]; else { AVISO("[gml] %s: indice %d fuera de array\n", c.name, k); *sp = Value::undef(); } break; }
        case PUSHAC: { int k = sp->ival(); sp++; Value a = std::move(*sp); if (a.t == V_ARR) { Value& e = elem(a.a, k); uniq(e); *sp = e; } break; }
        case POPAF: { int k = sp->ival(); sp++; Value a = std::move(*sp++); Value v = std::move(*sp++); if (a.t == V_ARR) elem(a.a, k) = std::move(v); break; }
        case ARGC: PUSH(Value(argc)); break;
        case LDGB: { SYNC; Value v = getGlobalB(i.a, 0, x); PUSH(std::move(v)); break; }
        case ADD: if (sp[0].t == V_REAL && sp[1].t == V_REAL) { sp[1].r += sp[0].r; sp++; } else { Value r = arith(c, ADD, sp[1], sp[0]); *sp++ = Value(); *sp = std::move(r); } break;
        case SUB: if (sp[0].t == V_REAL && sp[1].t == V_REAL) { sp[1].r -= sp[0].r; sp++; } else { Value r = arith(c, SUB, sp[1], sp[0]); *sp++ = Value(); *sp = std::move(r); } break;
        case MUL: if (sp[0].t == V_REAL && sp[1].t == V_REAL) { sp[1].r *= sp[0].r; sp++; } else { Value r = arith(c, MUL, sp[1], sp[0]); *sp++ = Value(); *sp = std::move(r); } break;
        case DIV: case IDIV: case MOD: { Value r = arith(c, i.op, sp[1], sp[0]); *sp++ = Value(); *sp = std::move(r); break; }
        case AND: case OR: case XOR: if (i.k) { bool p = sp[1].truthy(), q = sp[0].truthy(); sp++; *sp = Value(i.op == AND ? p && q : i.op == OR ? p || q : p != q); break; } [[fallthrough]];
        case SHL: case SHR: { Value r = bitop(i.op, sp[1], sp[0]); sp++; *sp = std::move(r); break; }
        case NEG: if (sp->t == V_I64) sp->i = -sp->i; else *sp = Value(-sp->num()); break;
        case NOT: *sp = Value(!sp->truthy()); break;
        case BNOT: *sp = sp->t == V_I64 ? Value::i64(~sp->i) : Value((double)~sp->toI64()); break;
        case TOBOOL: if (sp->t != V_BOOL) *sp = Value(sp->truthy()); break;
        case CEQ: case CNE: case CLT: case CLE: case CGT: case CGE: { bool r = rel(i.op, sp[1], sp[0]); *sp++ = Value(); *sp = Value(r); break; }
        case JNLT: case JNLE: case JNGT: case JNGE: case JNEQ: case JNNE: { bool r = rel(kRel[i.op - JNLT], sp[1], sp[0]); if (sp[0].t >= V_STR) *sp = Value(); if (sp[1].t >= V_STR) sp[1] = Value(); sp += 2; if (!r) ip = I + i.a; else ip++; break; }
        case JMP: if (I + i.a < ip && !(++gVueltas & 0xFFFFF)) vigila(); ip = I + i.a; break;
        case JT: { bool b = sp->truthy(); if (sp->t >= V_STR) *sp = Value(); sp++; if (b) ip = I + i.a; break; }
        case JF: { bool b = sp->truthy(); if (sp->t >= V_STR) *sp = Value(); sp++; if (!b) ip = I + i.a; break; }
        case DUPN: for (int k = 0; k < i.n; k++) { --sp; *sp = sp[i.n]; } break;
        case SWAPN: std::rotate(sp, sp + i.n, sp + i.n + i.a); break;   // los n de arriba pasan debajo de los a siguientes
        case POPZ: *sp++ = Value(); break;
        case CALLC: { SYNC; Value r = execCode(i.a, x.self, x.other, sp, i.n); for (int k = 0; k < i.n; k++) *sp++ = Value(); *--sp = std::move(r); break; }
        case CALLB: { SYNC; Mide md((const void*)i.fn, true); Value r = i.fn(x, sp, i.n); for (int k = 0; k < i.n; k++) *sp++ = Value(); *--sp = std::move(r); break; }
        case CALLX: { static std::unordered_map<int, int> visto; if (!visto[i.a]++) logf("[gml] funcion sin implementar: %s (en %s)\n", G.funcs[i.a].name.c_str(), c.name); for (int k = 0; k < i.n; k++) *sp++ = Value(); PUSH(Value()); break; }
        case CALLV: { Value f = std::move(*sp++), s = std::move(*sp++); SYNC; Obj* o = resolveObj(s, x); Ctx k{o ? o : x.self, x.self}; Value r = callValue(f, k, sp, i.n); for (int q = 0; q < i.n; q++) *sp++ = Value(); *--sp = std::move(r); break; }
        case INHERIT: { SYNC; int own = -1, t = G.evType, sb = G.evSub, eo = G.evObj; if (eo >= 0) { int cd = G.objs[eo].parent >= 0 ? G.eventCode(G.objs[eo].parent, t, sb, &own) : -1; if (cd >= 0) { G.evObj = own; execCode(cd, x.self, x.other, nullptr, 0); G.evObj = eo; G.evType = t; G.evSub = sb; } } PUSH(Value()); break; }
        case SETOWN: gOwner = sp->toI64(); sp++; break;
        case STATICOK: PUSH(Value(c.staticDone)); break;
        case SETSTATIC: c.staticDone = true; break;
        case WITH: { Value v = std::move(*sp++); if (i.k == S_STACK9) v = std::move(*sp++); WithF w; w.k = 0; w.self = x.self; w.other = x.other; tmp.clear();
            if (v.isNum() && (v.num() >= 0 || v.ival() == -3)) { resolveAll(v, x, tmp); for (Inst* q : tmp) w.l.push_back(q); } else if (Obj* o = resolveObj(v, x)) { if (o->kind != O_INST || !((Inst*)o)->dead) w.l.push_back(o); }
            if (w.l.empty()) { w.l.push_back(nullptr); gWith.push_back(std::move(w)); ip = I + i.a; break; }
            for (Obj* o : w.l) ++o->rc; x.other = x.self; x.self = w.l[0]; gWith.push_back(std::move(w)); break; }
        case WITHNEXT: { WithF& w = gWith.back(); w.k++; while (w.k < w.l.size() && w.l[w.k]->kind == O_INST && (((Inst*)w.l[w.k])->dead || !((Inst*)w.l[w.k])->active)) w.k++;
            if (w.k < w.l.size()) { x.self = w.l[w.k]; ip = I + i.a; break; } [[fallthrough]]; }
        case WITHEXIT: { WithF w = std::move(gWith.back()); gWith.pop_back(); x.self = w.self; x.other = w.other; for (Obj* o : w.l) if (o) Value::drop(V_OBJ, o); break; }
        case RET: ret = std::move(*sp++); [[fallthrough]];
        case EXIT:
            while (gWith.size() > w0) { WithF w = std::move(gWith.back()); gWith.pop_back(); for (Obj* o : w.l) if (o) Value::drop(V_OBJ, o); }
            while (sp < sp0) *sp++ = Value();
            for (Value* p = L; p < A + c.narg; p++) if (p->t >= V_STR) *p = Value();
            gSp = sp0; gLp = L; return ret;
        default: AVISO("[vm] op %d\n", i.op); }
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
FN(method) { Method* m = new Method(); trackObj(m); m->lay = new Layout(); m->lay->shared = false; m->self = a[0].isNum() && a[0].num() == -16 ? Value::undef() : a[0]; if (a[1].t == V_OBJ && a[1].o->kind == O_METHOD) m->func = ((Method*)a[1].o)->func; else m->func = a[1].ival(); return Value((Obj*)m); }
FN(method_get_self) { return a[0].t == V_OBJ && a[0].o->kind == O_METHOD ? ((Method*)a[0].o)->self : Value::undef(); }
FN(is_method) { return Value(a[0].t == V_OBJ && a[0].o->kind == O_METHOD); }
static bool instOf(Obj* o, int cd) { if (o->ctor == cd) return true; for (Obj* p = o->proto; p && p->proto; p = p->proto) if (-2 - p->ctor == cd) return true; return false; }
FN(is_instanceof) { return Value(a[0].t == V_OBJ && a[0].o->kind == O_STRUCT && instOf(a[0].o, a[1].ival() - kCodeBase)); }
FN(instanceof) { if (a[0].t != V_OBJ) return Value::undef(); if (a[0].o->ctor < 0) return Value("struct"); std::string s = G.code[a[0].o->ctor].name; if (s.compare(0, 11, "gml_Script_") == 0) s = s.substr(11); if (s.find("@") != std::string::npos || s.find("___struct___") != std::string::npos) return Value("struct"); return Value(s); }

// Funciones integradas: matematicas, cadenas, arrays, structs, estructuras de datos, JSON y buferes.
#include "rt.h"
#include "video.h"
#include <cstdio>
#define N(k) (k < n ? a[k].num() : 0.0)
#define I(k) (k < n ? a[k].ival() : 0)
#define S(k) cadRef(a[k])
static const double RAD = M_PI / 180;

// ---- matematicas
FN(random) { return Value(G.random(N(0))); }
FN(random_range) { double p = N(0), q = N(1); return Value(p + G.random(q - p)); }
FN(irandom) { double m = std::floor(N(0)); return Value(std::floor(G.random(m + (m >= 0 ? 1 : -1)))); }
FN(irandom_range) { double p = std::floor(N(0)), q = std::floor(N(1)); if (p > q) std::swap(p, q); return Value(p + std::floor(G.random(q - p + 1))); }
FN(randomize) { uint32_t s = G.cfg.seed >= 0 ? (uint32_t)G.cfg.seed : (uint32_t)(nowMs() * 1000) ^ 0x5bd1e995u; G.seed(s); return Value(s); }
FN(random_set_seed) { G.seed((uint32_t)a[0].toI64()); return Value(); }
FN(choose) { return n ? a[std::min(n - 1, (int)G.random(n))] : Value(); }
FN(lerp) { double p = N(0), q = N(1); return Value(p + (q - p) * N(2)); }
FN(lengthdir_x) { double v = N(0) * std::cos(N(1) * RAD); double r = std::round(v); return Value(std::fabs(v - r) < 1e-4 ? r : v); }
FN(lengthdir_y) { double v = -N(0) * std::sin(N(1) * RAD); double r = std::round(v); return Value(std::fabs(v - r) < 1e-4 ? r : v); }
FN(point_direction) { double x = N(2) - N(0), y = N(3) - N(1); if (x == 0 && y == 0) return Value(0); double d = std::atan2(-y, x) / RAD; return Value(d < 0 ? d + 360 : d); }
FN(point_distance) { return Value(std::hypot(N(2) - N(0), N(3) - N(1))); }
FN(point_distance_3d) { double x = N(3) - N(0), y = N(4) - N(1), z = N(5) - N(2); return Value(std::sqrt(x * x + y * y + z * z)); }
FN(angle_difference) { double d = std::fmod(N(0) - N(1), 360); if (d > 180) d -= 360; if (d < -180) d += 360; return Value(d); }
FN(max) { double m = N(0); for (int k = 1; k < n; k++) m = std::max(m, a[k].num()); return Value(m); }
FN(min) { double m = N(0); for (int k = 1; k < n; k++) m = std::min(m, a[k].num()); return Value(m); }
FN(clamp) { return Value(std::min(std::max(N(0), N(1)), N(2))); }
FN(mean) { double s = 0; for (int k = 0; k < n; k++) s += a[k].num(); return Value(n ? s / n : 0); }
FN(sign) { double v = N(0); return Value(v > 0 ? 1 : v < 0 ? -1 : 0); }
FN(floor) { return Value(std::floor(N(0))); }
FN(ceil) { return Value(std::ceil(N(0))); }
FN(round) { return Value(std::nearbyint(N(0))); }
FN(frac) { double v = N(0); return Value(v - std::trunc(v)); }
FN(abs) { return Value(std::fabs(N(0))); }
FN(sqrt) { return Value(std::sqrt(std::max(0.0, N(0)))); }
FN(sqr) { return Value(N(0) * N(0)); }
FN(power) { return Value(std::pow(N(0), N(1))); }
FN(sin) { return Value(std::sin(N(0))); }
FN(cos) { return Value(std::cos(N(0))); }
FN(dsin) { return Value(std::sin(N(0) * RAD)); }
FN(dcos) { return Value(std::cos(N(0) * RAD)); }
FN(int64) { return Value::i64(a[0].toI64()); }
FN(real) { if (a[0].isStr()) { const char* p = a[0].s->s.c_str(); if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) return Value((double)std::strtoll(p, nullptr, 16)); } return Value(N(0)); }
FN(point_in_rectangle) { return Value(N(0) >= N(2) && N(0) <= N(4) && N(1) >= N(3) && N(1) <= N(5)); }
FN(point_in_circle) { return Value(std::hypot(N(0) - N(2), N(1) - N(3)) <= N(4)); }
FN(rectangle_in_rectangle) { double l = std::min(N(0), N(2)), r = std::max(N(0), N(2)), t = std::min(N(1), N(3)), b = std::max(N(1), N(3)), L = std::min(N(4), N(6)), R = std::max(N(4), N(6)), T = std::min(N(5), N(7)), B = std::max(N(5), N(7));
    if (l > R || r < L || t > B || b < T) return Value(0); return Value(l >= L && r <= R && t >= T && b <= B ? 1 : 2); }

// ---- tipos
FN(is_struct) { return Value(a[0].t == V_OBJ && a[0].o->kind == O_STRUCT); }
FN(is_array) { return Value(a[0].isArr()); }
FN(is_string) { return Value(a[0].isStr()); }
FN(is_real) { return Value(a[0].t == V_REAL); }
FN(is_undefined) { return Value(a[0].isUndef()); }

// ---- cadenas (indices en caracteres UTF-8, desde 1)
static size_t adv(const std::string& s, size_t p) { if (p >= s.size()) return s.size(); p++; while (p < s.size() && (s[p] & 0xC0) == 0x80) p++; return p; }
static size_t bytePos(const std::string& s, int k) { size_t p = 0; while (k-- > 0 && p < s.size()) p = adv(s, p); return p; }
static int ulen(const std::string& s) { int k = 0; for (char c : s) k += (c & 0xC0) != 0x80; return k; }
static uint32_t cpAt(const std::string& s, size_t p) { if (p >= s.size()) return 0; uint8_t c = s[p]; if (c < 0x80) return c; int m = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1; uint32_t v = c & (0x3F >> m); for (int k = 1; k <= m && p + k < s.size(); k++) v = v << 6 | (s[p + k] & 0x3F); return v; }
static std::string utf8(uint32_t c) { std::string s; if (c < 0x80) s += (char)c; else if (c < 0x800) { s += (char)(0xC0 | c >> 6); s += (char)(0x80 | (c & 63)); } else if (c < 0x10000) { s += (char)(0xE0 | c >> 12); s += (char)(0x80 | (c >> 6 & 63)); s += (char)(0x80 | (c & 63)); } else { s += (char)(0xF0 | c >> 18); s += (char)(0x80 | (c >> 12 & 63)); s += (char)(0x80 | (c >> 6 & 63)); s += (char)(0x80 | (c & 63)); } return s; }
FN(string) { if (n > 1 && a[0].isStr()) { std::string s = a[0].s->s, o; for (size_t k = 0; k < s.size(); k++) if (s[k] == '{' && k + 2 < s.size() && s[k + 1] >= '0' && s[k + 1] <= '9') { size_t e = s.find('}', k); int q = std::atoi(&s[k + 1]); if (e != std::string::npos && q + 1 < n) { o += a[q + 1].str(); k = e; continue; } o += s[k]; } else o += s[k]; return Value(o); } return a[0].isStr() ? a[0] : Value(a[0].str()); }
FN(string_length) { return Value(ulen(S(0))); }
FN(string_byte_length) { return Value((int)S(0).size()); }
FN(string_byte_at) { std::string s = S(0); int k = I(1) - 1; return Value(k >= 0 && k < (int)s.size() ? (int)(uint8_t)s[k] : 0); }
FN(string_char_at) { const std::string& s = S(0); size_t p = bytePos(s, std::max(1, I(1)) - 1); return Value(s.substr(p, adv(s, p) - p)); }
FN(string_copy) { std::string s = S(0); int i = I(1), c2 = I(2); if (i < 1) { i = 1; } if (c2 <= 0) return Value(""); size_t p = bytePos(s, i - 1), q = p; while (c2-- > 0 && q < s.size()) q = adv(s, q); return Value(s.substr(p, q - p)); }
FN(string_delete) { std::string s = S(0); int i = std::max(1, I(1)), c2 = I(2); size_t p = bytePos(s, i - 1), q = p; while (c2-- > 0 && q < s.size()) q = adv(s, q); s.erase(p, q - p); return Value(s); }
FN(string_insert) { std::string s = S(1); s.insert(bytePos(s, std::max(1, I(2)) - 1), S(0)); return Value(s); }
FN(string_pos) { std::string s = S(1); size_t p = s.find(S(0)); return Value(p == std::string::npos ? 0 : ulen(s.substr(0, p)) + 1); }
FN(string_repeat) { std::string s = S(0), o; for (int k = I(1); k > 0; k--) o += s; return Value(o); }
FN(string_upper) { std::string s = S(0); for (char& ch : s) if (ch >= 'a' && ch <= 'z') ch -= 32; return Value(s); }
FN(string_lower) { std::string s = S(0); for (char& ch : s) if (ch >= 'A' && ch <= 'Z') ch += 32; return Value(s); }
FN(string_letters) { std::string o; for (char ch : S(0)) if (std::isalpha((uint8_t)ch)) o += ch; return Value(o); }
FN(string_digits) { std::string o; for (char ch : S(0)) if (ch >= '0' && ch <= '9') o += ch; return Value(o); }
static Value repl(const std::string& s0, const std::string& f, const std::string& t, bool all) { if (f.empty()) return Value(s0); std::string o; size_t p = 0; for (;;) { size_t q = s0.find(f, p); if (q == std::string::npos) break; o.append(s0, p, q - p); o += t; p = q + f.size(); if (!all) break; } o.append(s0, p, std::string::npos); return Value(o); }
FN(string_replace) { return repl(S(0), S(1), S(2), false); }
FN(string_replace_all) { return repl(S(0), S(1), S(2), true); }
FN(string_format) { char b[96]; std::snprintf(b, sizeof b, "%*.*f", std::max(0, I(1)) + (I(2) > 0 ? I(2) + 1 : 0), std::max(0, I(2)), N(0)); return Value(b); }
FN(chr) { return Value(utf8((uint32_t)I(0))); }
FN(ord) { return Value(cpAt(S(0), 0)); }

// ---- arrays
FN(array_length) { return Value(a[0].isArr() ? (int)a[0].a->v.size() : 0); }
FN(array_create) { ArrObj* r = newArr(std::max(0, I(0))); if (n > 1) for (auto& v : r->v) v = a[1]; return Value(r); }
FN(array_push) { if (a[0].isArr()) for (int k = 1; k < n; k++) a[0].a->v.push_back(a[k]); return Value(); }
static int off(ArrObj* r, double k) { int z = (int)r->v.size(), i = (int)k; return i < 0 ? std::max(0, i + z) : std::min(i, z); }
FN(array_insert) { if (!a[0].isArr()) return Value(); auto& v = a[0].a->v; int i = I(1); if (i < 0) i = std::max(0, i + (int)v.size()); if (i > (int)v.size()) v.resize(i); v.insert(v.begin() + i, a + 2, a + n); return Value(); }
FN(array_delete) { if (!a[0].isArr()) return Value(); auto& v = a[0].a->v; int i = off(a[0].a, N(1)), c2 = I(2); if (c2 < 0) { int e = i + 1; i = std::max(0, e + c2); c2 = e - i; } c2 = std::min(c2, (int)v.size() - i); if (c2 > 0) v.erase(v.begin() + i, v.begin() + i + c2); return Value(); }
FN(array_get) { if (!a[0].isArr()) return Value::undef(); int k = I(1); auto& v = a[0].a->v; return k >= 0 && k < (int)v.size() ? v[k] : Value::undef(); }
FN(array_set) { if (!a[0].isArr() || I(1) < 0) return Value(); auto& v = a[0].a->v; int k = I(1); if (k >= (int)v.size()) v.resize(k + 1); v[k] = a[2]; return Value(); }
static bool arrEq(const Value& p, const Value& q) { if (p.isArr() && q.isArr()) { if (p.a == q.a) return true; if (p.a->v.size() != q.a->v.size()) return false; for (size_t k = 0; k < p.a->v.size(); k++) if (!arrEq(p.a->v[k], q.a->v[k])) return false; return true; } return valEq(p, q); }
FN(array_equals) { return Value(arrEq(a[0], a[1])); }
FN(array_copy) { if (!a[0].isArr() || !a[2].isArr()) return Value(); int d = std::max(0, I(1)), s = off(a[2].a, N(3)), c2 = I(4); ValVec t; for (int k = 0; k < c2 && s + k < (int)a[2].a->v.size(); k++) t.push_back(a[2].a->v[s + k]); auto& v = a[0].a->v; if (d + t.size() > v.size()) v.resize(d + t.size()); for (size_t k = 0; k < t.size(); k++) v[d + k] = t[k]; return Value(); }
FN(array_concat) { ArrObj* r = newArr(); for (int k = 0; k < n; k++) if (a[k].isArr()) r->v.insert(r->v.end(), a[k].a->v.begin(), a[k].a->v.end()); return Value(r); }
static void shuf(ValVec& v) { for (int k = (int)v.size() - 1; k > 0; k--) std::swap(v[k], v[(int)G.random(k + 1)]); }
FN(array_shuffle) { ArrObj* r = newArr(); if (a[0].isArr()) r->v = a[0].a->v; shuf(r->v); return Value(r); }
FN(array_shuffle_ext) { if (a[0].isArr()) shuf(a[0].a->v); return a[0]; }
FN(array_sort) { if (!a[0].isArr()) return Value(); ValVec v = a[0].a->v; if (n > 1 && (a[1].isObj() || (a[1].t == V_REAL && a[1].r >= kCodeBase))) { Value f = a[1]; std::stable_sort(v.begin(), v.end(), [&](const Value& p, const Value& q) { Value t[2] = {p, q}; return callValue(f, c, t, 2).num() < 0; }); } else { bool up = n < 2 || a[1].truthy(); std::stable_sort(v.begin(), v.end(), [&](const Value& p, const Value& q) { int k = valCmp(p, q); return up ? k == -1 : k == 1; }); } a[0].a->v = v; return Value(); }
FN(array_find_index) { if (!a[0].isArr()) return Value(-1); ValVec v = a[0].a->v; for (size_t k = 0; k < v.size(); k++) { Value t[2] = {v[k], Value((int)k)}; if (callValue(a[1], c, t, 2).truthy()) return Value((int)k); } return Value(-1); }
FN(array_contains) { if (a[0].isArr()) for (auto& v : a[0].a->v) if (valEq(v, a[1])) return Value(true); return Value(false); }
FN(array_pop) { if (!a[0].isArr() || a[0].a->v.empty()) return Value::undef(); Value v = a[0].a->v.back(); a[0].a->v.pop_back(); return v; }

// ---- structs y variables por nombre
static Obj* objOf(const Value& v, Ctx& c) { return resolveObj(v, c); }
static Value names(Obj* o) { ArrObj* r = newArr(); if (o && o->lay) for (size_t k = 0; k < o->lay->ids.size() && k < o->f.size(); k++) if (o->f[k].t != V_UNSET) r->v.push_back(Value(G.names[o->lay->ids[k]])); return Value(r); }
FN(struct_get_names) { return names(a[0].isObj() ? a[0].o : nullptr); }
ALIAS(variable_struct_get_names, struct_get_names);
FN(struct_exists) { return Value(a[0].isObj() && G.nameId.count(S(1)) && a[0].o->getp(G.nid(S(1)))); }
ALIAS(variable_struct_exists, struct_exists);
FN(struct_get) { if (!a[0].isObj()) return Value::undef(); auto it = G.nameId.find(S(1)); Value* v = it == G.nameId.end() ? nullptr : a[0].o->getp(it->second); return v ? *v : Value::undef(); }
ALIAS(variable_struct_get, struct_get);
FN(struct_set) { if (a[0].isObj()) a[0].o->ref(G.nid(S(1))) = a[2]; return Value(); }
ALIAS(variable_struct_set, struct_set);
FN(struct_get_from_hash) { return Value::undef(); }
FN(variable_instance_exists) { Obj* o = objOf(a[0], c); auto it = G.nameId.find(S(1)); return Value(o && it != G.nameId.end() && hasVar(o, it->second)); }
FN(variable_instance_get) { Obj* o = objOf(a[0], c); auto it = G.nameId.find(S(1)); return o && it != G.nameId.end() ? getVar(o, it->second) : Value::undef(); }
FN(variable_instance_set) { if (Obj* o = objOf(a[0], c)) setVar(o, G.nid(S(1)), a[2]); return Value(); }
FN(variable_global_exists) { auto it = G.nameId.find(S(0)); return Value(it != G.nameId.end() && G.global->get(it->second)); }
FN(variable_global_get) { auto it = G.nameId.find(S(0)); Value* v = it == G.nameId.end() ? nullptr : G.global->get(it->second); return v ? *v : Value::undef(); }
FN(variable_global_set) { G.global->ref(G.nid(S(0))) = a[1]; return Value(); }

// ---- mapas
std::string mapKey(const Value& k) { if (k.isStr()) return "s" + k.s->s; if (k.isNum()) { char b[40]; std::snprintf(b, sizeof b, "n%.10g", k.num()); return b; } if (k.t >= V_ARR) { char b[40]; std::snprintf(b, sizeof b, "p%p", (void*)k.rc); return b; } return "u"; }
Value& mapRef(DsMap& m, const Value& k) { auto& e = m.m[mapKey(k)]; e.first = k; return e.second; }
Value newMap() { return Value(G.maps.add(new DsMap())); }
FN(ds_map_create) { return newMap(); }
FN(ds_map_destroy) { G.maps.del(I(0)); return Value(); }
FN(ds_map_clear) { if (auto* m = G.maps.get(a[0])) m->m.clear(); return Value(); }
FN(ds_map_size) { auto* m = G.maps.get(a[0]); return Value(m ? (int)m->m.size() : 0); }
FN(ds_map_find_value) { if (auto* m = G.maps.get(a[0])) { auto it = m->m.find(mapKey(a[1])); if (it != m->m.end()) return it->second.second; } return Value::undef(); }
FN(ds_map_exists) { auto* m = G.maps.get(a[0]); return Value(m && m->m.count(mapKey(a[1]))); }
FN(ds_map_set) { if (auto* m = G.maps.get(a[0])) mapRef(*m, a[1]) = a[2]; return Value(); }
ALIAS(ds_map_replace, ds_map_set);
FN(ds_map_add) { auto* m = G.maps.get(a[0]); if (!m || m->m.count(mapKey(a[1]))) return Value(false); mapRef(*m, a[1]) = a[2]; return Value(true); }
FN(ds_map_delete) { if (auto* m = G.maps.get(a[0])) m->m.erase(mapKey(a[1])); return Value(); }
FN(ds_map_find_first) { auto* m = G.maps.get(a[0]); return m && !m->m.empty() ? m->m.begin()->second.first : Value::undef(); }
FN(ds_map_find_next) { if (auto* m = G.maps.get(a[0])) { auto it = m->m.upper_bound(mapKey(a[1])); if (it != m->m.end()) return it->second.first; } return Value::undef(); }
FN(ds_map_keys_to_array) { ArrObj* r = newArr(); if (auto* m = G.maps.get(a[0])) for (auto& e : m->m) r->v.push_back(e.second.first); return Value(r); }
FN(ds_map_values_to_array) { ArrObj* r = newArr(); if (auto* m = G.maps.get(a[0])) for (auto& e : m->m) r->v.push_back(e.second.second); return Value(r); }
FN(ds_exists) { int k = I(0); switch (I(1)) { case 1: return Value(G.maps.get(k) != nullptr); case 2: return Value(G.lists.get(k) != nullptr); case 5: return Value(G.grids.get(k) != nullptr); case 6: return Value(G.prios.get(k) != nullptr); } return Value(false); }

// ---- listas
FN(ds_list_create) { return Value(G.lists.add(new ValVec())); }
FN(ds_list_destroy) { G.lists.del(I(0)); return Value(); }
FN(ds_list_clear) { if (auto* l = G.lists.get(a[0])) l->clear(); return Value(); }
FN(ds_list_size) { auto* l = G.lists.get(a[0]); return Value(l ? (int)l->size() : 0); }
FN(ds_list_empty) { auto* l = G.lists.get(a[0]); return Value(!l || l->empty()); }
FN(ds_list_add) { if (auto* l = G.lists.get(a[0])) for (int k = 1; k < n; k++) l->push_back(a[k]); return Value(); }
FN(ds_list_find_value) { auto* l = G.lists.get(a[0]); int k = I(1); return l && k >= 0 && k < (int)l->size() ? (*l)[k] : Value::undef(); }
FN(ds_list_set) { if (auto* l = G.lists.get(a[0])) { int k = I(1); if (k >= 0) { if (k >= (int)l->size()) l->resize(k + 1); (*l)[k] = a[2]; } } return Value(); }
FN(ds_list_replace) { if (auto* l = G.lists.get(a[0])) { int k = I(1); if (k >= 0 && k < (int)l->size()) (*l)[k] = a[2]; } return Value(); }
FN(ds_list_delete) { if (auto* l = G.lists.get(a[0])) { int k = I(1); if (k >= 0 && k < (int)l->size()) l->erase(l->begin() + k); } return Value(); }
FN(ds_list_find_index) { if (auto* l = G.lists.get(a[0])) for (size_t k = 0; k < l->size(); k++) if (valEq((*l)[k], a[1])) return Value((int)k); return Value(-1); }
FN(ds_list_copy) { auto *p = G.lists.get(a[0]), *q = G.lists.get(a[1]); if (p && q) *p = *q; return Value(); }
FN(ds_list_shuffle) { if (auto* l = G.lists.get(a[0])) shuf(*l); return Value(); }

// ---- rejillas y colas de prioridad
FN(ds_grid_create) { auto* g = new DsGrid{std::max(0, I(0)), std::max(0, I(1)), {}}; g->v.resize((size_t)g->w * g->h); return Value(G.grids.add(g)); }
FN(ds_grid_destroy) { G.grids.del(I(0)); return Value(); }
FN(ds_grid_width) { auto* g = G.grids.get(a[0]); return Value(g ? g->w : 0); }
FN(ds_grid_height) { auto* g = G.grids.get(a[0]); return Value(g ? g->h : 0); }
static Value* cell(DsGrid* g, int x, int y) { return g && x >= 0 && y >= 0 && x < g->w && y < g->h ? &g->v[(size_t)y * g->w + x] : nullptr; }
FN(ds_grid_get) { Value* v = cell(G.grids.get(a[0]), I(1), I(2)); return v ? *v : Value::undef(); }
FN(ds_grid_set) { if (Value* v = cell(G.grids.get(a[0]), I(1), I(2))) *v = a[3]; return Value(); }
FN(ds_grid_clear) { if (auto* g = G.grids.get(a[0])) for (auto& v : g->v) v = a[1]; return Value(); }
FN(ds_grid_resize) { if (auto* g = G.grids.get(a[0])) { DsGrid h{I(1), I(2), {}}; h.v.resize((size_t)h.w * h.h); for (int y = 0; y < std::min(g->h, h.h); y++) for (int x = 0; x < std::min(g->w, h.w); x++) h.v[(size_t)y * h.w + x] = g->v[(size_t)y * g->w + x]; *g = std::move(h); } return Value(); }
static Value gridFind(Value* a, int n, int modo) { auto* g = G.grids.get(a[0]); if (g) for (int x = std::max(0, I(1)); x <= std::min(g->w - 1, I(3)); x++) for (int y = std::max(0, I(2)); y <= std::min(g->h - 1, I(4)); y++) if (valEq(*cell(g, x, y), a[5])) return modo == 0 ? Value(true) : Value(modo == 1 ? x : y); return modo == 0 ? Value(false) : Value(-1); }
FN(ds_grid_value_exists) { return gridFind(a, n, 0); }
FN(ds_grid_value_x) { return gridFind(a, n, 1); }
FN(ds_grid_value_y) { return gridFind(a, n, 2); }
FN(ds_priority_create) { return Value(G.prios.add(new DsPrio())); }
FN(ds_priority_destroy) { G.prios.del(I(0)); return Value(); }
FN(ds_priority_clear) { if (auto* p = G.prios.get(a[0])) p->v.clear(); return Value(); }
FN(ds_priority_size) { auto* p = G.prios.get(a[0]); return Value(p ? (int)p->v.size() : 0); }
FN(ds_priority_add) { if (auto* p = G.prios.get(a[0])) p->v.push_back({N(2), a[1]}); return Value(); }
static Value prio(Value* a, bool mx, bool del) { auto* p = G.prios.get(a[0]); if (!p || p->v.empty()) return Value::undef(); size_t b = 0; for (size_t k = 1; k < p->v.size(); k++) if (mx ? p->v[k].first > p->v[b].first : p->v[k].first < p->v[b].first) b = k; Value v = p->v[b].second; if (del) p->v.erase(p->v.begin() + b); return v; }
FN(ds_priority_find_max) { return prio(a, true, false); }
FN(ds_priority_delete_max) { return prio(a, true, true); }
FN(ds_priority_delete_min) { return prio(a, false, true); }

// ---- JSON
static void jesc(std::string& o, const std::string& s) { o += '"'; for (char ch : s) switch (ch) { case '"': o += "\\\""; break; case '\\': o += "\\\\"; break; case '\n': o += "\\n"; break; case '\r': o += "\\r"; break; case '\t': o += "\\t"; break; default: if ((uint8_t)ch < 32) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", ch); o += b; } else o += ch; } o += '"'; }
static std::vector<const void*> jCamino;   // objetos abiertos: una referencia circular se escribe como null (si no, la salida crece sin fin)
static void jput(std::string& o, const Value& v, int dep) {
    if (dep > 40) { o += "null"; return; }
    switch (v.t) { case V_REAL: { char b[40]; if (v.r == std::floor(v.r) && std::fabs(v.r) < 1e15) std::snprintf(b, sizeof b, "%.1f", v.r); else std::snprintf(b, sizeof b, "%.15g", v.r); o += b; break; } case V_BOOL: o += v.r > 0.5 ? "true" : "false"; break; case V_I64: o += std::to_string(v.i); break; case V_STR: jesc(o, v.s->s); break;
    case V_ARR: { if (std::find(jCamino.begin(), jCamino.end(), (const void*)v.a) != jCamino.end()) { o += "null"; break; } jCamino.push_back(v.a); o += '['; for (size_t k = 0; k < v.a->v.size(); k++) { if (k) o += ','; jput(o, v.a->v[k], dep + 1); } o += ']'; jCamino.pop_back(); break; }
    case V_OBJ: { if (v.o->kind == O_METHOD || std::find(jCamino.begin(), jCamino.end(), (const void*)v.o) != jCamino.end()) { o += "null"; break; } jCamino.push_back(v.o); o += '{'; bool f = true; for (size_t k = 0; k < v.o->lay->ids.size() && k < v.o->f.size(); k++) { const Value& x = v.o->f[k]; if (x.t == V_UNSET || (x.t == V_OBJ && x.o->kind == O_METHOD)) continue; if (!f) o += ','; f = false; jesc(o, G.names[v.o->lay->ids[k]]); o += ':'; jput(o, x, dep + 1); } o += '}'; jCamino.pop_back(); break; } default: o += "null"; } }
Value jsonStr(const Value& v, bool) { std::string o; jput(o, v, 0); return Value(o); }
struct JP { const std::string& s; size_t p = 0; bool maps, bad = false;
    void ws() { while (p < s.size() && std::isspace((uint8_t)s[p])) p++; }
    std::string str() { std::string o; p++; while (p < s.size() && s[p] != '"') { if (s[p] == '\\' && p + 1 < s.size()) { char ch = s[++p]; switch (ch) { case 'n': o += '\n'; break; case 't': o += '\t'; break; case 'r': o += '\r'; break; case 'b': o += '\b'; break; case 'f': o += '\f'; break; case 'u': o += utf8((uint32_t)std::strtoul(s.substr(p + 1, 4).c_str(), nullptr, 16)); p += 4; break; default: o += ch; } p++; } else o += s[p++]; } p++; return o; }
    Value val() { ws(); if (p >= s.size()) { bad = true; return Value::undef(); } char ch = s[p];
        if (ch == '"') return Value(str());
        if (ch == '{') { p++; Value r; Obj* o = nullptr; DsMap* m = nullptr; if (maps) { r = newMap(); m = G.maps.get(r); } else { o = newStruct(); r = Value(o); } for (;;) { ws(); if (p >= s.size()) { bad = true; break; } if (s[p] == '}') { p++; break; } if (s[p] == ',') { p++; continue; } if (s[p] != '"') { bad = true; break; } std::string k = str(); ws(); if (p < s.size() && s[p] == ':') p++; Value v = val(); if (bad) break; if (maps) { m = G.maps.get(r); mapRef(*m, Value(k)) = v; } else o->ref(G.nid(k)) = v; } return r; }
        if (ch == '[') { p++; ValVec l; for (;;) { ws(); if (p >= s.size()) { bad = true; break; } if (s[p] == ']') { p++; break; } if (s[p] == ',') { p++; continue; } l.push_back(val()); if (bad) break; } if (maps) return Value(G.lists.add(new ValVec(l))); ArrObj* r = newArr(); r->v = l; return Value(r); }
        if (!s.compare(p, 4, "true")) { p += 4; return Value(true); } if (!s.compare(p, 5, "false")) { p += 5; return Value(false); } if (!s.compare(p, 4, "null")) { p += 4; return Value::undef(); }
        char* e; double d = std::strtod(s.c_str() + p, &e); if (e == s.c_str() + p) { bad = true; return Value::undef(); } p = e - s.c_str(); return Value(d); } };
Value jsonParse(const std::string& s, bool m) { JP j{s, 0, m}; Value v = j.val(); return j.bad ? (m ? Value(-1) : Value::undef()) : v; }
FN(json_stringify) { return jsonStr(a[0]); }
FN(json_parse) { return jsonParse(S(0), false); }
FN(json_decode) { std::string s = S(0); Value v = jsonParse(s, true); size_t p = s.find_first_not_of(" \r\n\t"); if (p != std::string::npos && s[p] == '{') return v; Value m = newMap(); mapRef(*G.maps.get(m), Value("default")) = v; return m; }
FN(json_encode) { std::string o = "{"; if (auto* m = G.maps.get(a[0])) for (auto& e : m->m) { if (o.size() > 1) o += ","; jesc(o, e.second.first.str()); o += ":"; jput(o, e.second.second, 0); } return Value(o + "}"); }
// Mapas, listas y rejillas a texto (ds_*_write): formato propio, con el tipo de cada clave
static std::string jstr(const Value& v) { return jsonStr(v).s->s; }
static Value pairArr(const Value& p, const Value& q) { ArrObj* r = newArr(2); r->v[0] = p; r->v[1] = q; return Value(r); }
FN(ds_map_write) { ArrObj* r = newArr(); if (auto* m = G.maps.get(a[0])) for (auto& e : m->m) r->v.push_back(pairArr(e.second.first, e.second.second)); return Value("DEM1" + jstr(Value(r))); }
FN(ds_map_read) { auto* m = G.maps.get(a[0]); std::string s = S(1); if (!m || s.compare(0, 4, "DEM1")) return Value(); m->m.clear(); Value v = jsonParse(s.substr(4), false); if (v.isArr()) for (auto& e : v.a->v) if (e.isArr() && e.a->v.size() == 2) mapRef(*m, e.a->v[0]) = e.a->v[1]; return Value(); }
FN(ds_list_write) { ArrObj* r = newArr(); if (auto* l = G.lists.get(a[0])) r->v = *l; return Value("DEL1" + jstr(Value(r))); }
FN(ds_list_read) { auto* l = G.lists.get(a[0]); std::string s = S(1); if (!l || s.compare(0, 4, "DEL1")) return Value(); Value v = jsonParse(s.substr(4), false); if (v.isArr()) *l = v.a->v; return Value(); }
FN(ds_grid_write) { ArrObj* r = newArr(); if (auto* g = G.grids.get(a[0])) { r->v = g->v; r->v.push_back(Value(g->w)); r->v.push_back(Value(g->h)); } return Value("DEG1" + jstr(Value(r))); }
FN(ds_grid_read) { auto* g = G.grids.get(a[0]); std::string s = S(1); if (!g || s.compare(0, 4, "DEG1")) return Value(); Value v = jsonParse(s.substr(4), false); if (v.isArr() && v.a->v.size() >= 2) { auto& q = v.a->v; g->h = q.back().ival(); q.pop_back(); g->w = q.back().ival(); q.pop_back(); q.resize((size_t)g->w * g->h); g->v = q; } return Value(); }
FN(ds_map_secure_save) { Value t = fn_ds_map_write(c, a, 1); FILE* f = std::fopen(savePath(S(1)).c_str(), "wb"); if (f) { std::fwrite(t.s->s.data(), 1, t.s->s.size(), f); std::fclose(f); } return Value(); }
static bool slurp(const std::string& p, std::string& o) { FILE* f = std::fopen(p.c_str(), "rb"); if (!f) return false; char b[8192]; size_t k; while ((k = std::fread(b, 1, sizeof b, f)) > 0) o.append(b, k); std::fclose(f); return true; }
FN(ds_map_secure_load) { std::string s; if (!slurp(savePath(S(0)), s)) return Value(-1); Value q[2] = {newMap(), Value(s)}; fn_ds_map_read(c, q, 2); return q[0]; }

// ---- buferes
static int tsize(int t) { static const int z[] = {0, 1, 1, 2, 2, 4, 4, 2, 4, 8, 1, 0, 8, 0}; return t >= 0 && t < 14 ? z[t] : 1; }
FN(buffer_create) { auto* b = new Buffer(); b->d.resize(std::max(0, I(0))); b->type = I(1); return Value(G.bufs.add(b)); }
FN(buffer_delete) { G.bufs.del(I(0)); return Value(); }
FN(buffer_exists) { return Value(G.bufs.get(a[0]) != nullptr); }
FN(buffer_get_size) { auto* b = G.bufs.get(a[0]); return Value(b ? (int)b->d.size() : 0); }
FN(buffer_tell) { auto* b = G.bufs.get(a[0]); return Value(b ? (int)b->pos : 0); }
FN(buffer_seek) { if (auto* b = G.bufs.get(a[0])) { int64_t p = I(2); p += I(1) == 1 ? (int64_t)b->pos : I(1) == 2 ? (int64_t)b->d.size() : 0; b->pos = (size_t)std::max<int64_t>(0, p); return Value((double)b->pos); } return Value(); }
static Value bget(Buffer* b, size_t& p, int t) {
    if (t == 11 || t == 13) { std::string s; while (p < b->d.size() && (t == 13 || b->d[p])) s += (char)b->d[p++]; if (t == 11) p++; return Value(s); }
    int z = tsize(t); if (p + z > b->d.size()) return Value::undef(); const uint8_t* q = &b->d[p]; p += z;
    #define R(T) { T v; std::memcpy(&v, q, sizeof v); return Value((double)v); }
    switch (t) { case 1: return Value((int)*q); case 2: return Value((int)(int8_t)*q); case 3: R(uint16_t) case 4: R(int16_t) case 5: R(uint32_t) case 6: R(int32_t) case 8: R(float) case 9: R(double) case 10: return Value(*q != 0); case 12: { int64_t v; std::memcpy(&v, q, 8); return Value::i64(v); } } return Value();
}
FN(buffer_read) { auto* b = G.bufs.get(a[0]); return b ? bget(b, b->pos, I(1)) : Value::undef(); }
FN(buffer_peek) { auto* b = G.bufs.get(a[0]); size_t p = std::max(0, I(1)); return b ? bget(b, p, I(2)) : Value::undef(); }
FN(buffer_write) { auto* b = G.bufs.get(a[0]); if (!b) return Value(-1); int t = I(1); uint8_t q[8]; std::string s; const uint8_t* src = q; size_t z = tsize(t);
    #define W(T, e) { T v = (T)(e); std::memcpy(q, &v, sizeof v); break; }
    switch (t) { case 1: case 10: W(uint8_t, a[2].toI64()) case 2: W(int8_t, a[2].toI64()) case 3: W(uint16_t, a[2].toI64()) case 4: W(int16_t, a[2].toI64()) case 5: W(uint32_t, a[2].toI64()) case 6: W(int32_t, a[2].toI64()) case 8: W(float, N(2)) case 9: W(double, N(2)) case 12: W(int64_t, a[2].toI64()) case 11: case 13: s = S(2); z = s.size() + (t == 11); src = (const uint8_t*)s.c_str(); break; }
    if (b->pos + z > b->d.size()) { if (b->type == 1 || b->type == 2 || b->type == 3) b->d.resize(b->pos + z); else return Value(-2); } std::memcpy(&b->d[b->pos], src, z); b->pos += z; return Value(0); }
static const char* B64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
FN(buffer_base64_decode) { auto* b = new Buffer(); uint32_t v = 0; int k = 0; for (char ch : S(0)) { const char* p = std::strchr(B64, ch); if (!p || !ch) continue; v = v << 6 | (uint32_t)(p - B64); if (++k == 4) { b->d.push_back(v >> 16); b->d.push_back(v >> 8 & 255); b->d.push_back(v & 255); k = 0; v = 0; } } if (k == 3) { b->d.push_back(v >> 10); b->d.push_back(v >> 2 & 255); } else if (k == 2) b->d.push_back(v >> 4); return Value(G.bufs.add(b)); }
FN(buffer_load) { std::string s; if (!slurp(savePath(S(0)), s)) return Value(-1); auto* b = new Buffer(); b->d.assign(s.begin(), s.end()); return Value(G.bufs.add(b)); }
FN(buffer_save) { auto* b = G.bufs.get(a[0]); FILE* f = b ? std::fopen(savePath(S(1)).c_str(), "wb") : nullptr; if (f) { std::fwrite(b->d.data(), 1, b->d.size(), f); std::fclose(f); } return Value(); }
static int gAsyncId = 1; int nextAsyncId() { return gAsyncId++; }
static bool gGrp = false; static bool gGrpAny = false;
static void ioDone(int id, bool ok) { G.asyncEvent(72, {{"id", Value(id)}, {"status", Value(ok)}, {"error", Value(0)}}); }
FN(buffer_async_group_begin) { gGrp = true; gGrpAny = true; return Value(); }
FN(buffer_async_group_option) { return Value(); }
FN(buffer_async_group_end) { gGrp = false; int id = nextAsyncId(); ioDone(id, gGrpAny); return Value(id); }
FN(buffer_save_async) { auto* b = G.bufs.get(a[0]); bool ok = false; if (b) { int o = I(2), z = I(3); if (z < 0) z = (int)b->d.size(); z = std::min(z, (int)b->d.size() - o); FILE* f = std::fopen(savePath(S(1)).c_str(), "wb"); if (f) { ok = z <= 0 || std::fwrite(b->d.data() + o, 1, z, f) == (size_t)z; std::fclose(f); } } if (gGrp) { gGrpAny &= ok; return Value(0); } int id = nextAsyncId(); ioDone(id, ok); return Value(id); }
FN(buffer_load_async) { auto* b = G.bufs.get(a[0]); std::string s; bool ok = b && slurp(savePath(S(1)), s); if (ok) { int o = I(2); int z = I(3); if (z >= 0) s.resize(std::min(s.size(), (size_t)z)); if (b->d.size() < o + s.size()) b->d.resize(o + s.size()); std::memcpy(b->d.data() + o, s.data(), s.size()); b->pos = 0; } if (gGrp) { gGrpAny &= ok; return Value(0); } int id = nextAsyncId(); ioDone(id, ok); return Value(id); }

// ---- archivos
struct TF { std::string s, path; size_t p = 0; bool w = false; }; static Pool<TF> gTf;
FN(file_exists) { const std::string nm = S(0); if (nm.size() > 4 && nm.compare(nm.size() - 4, 4, ".mp4") == 0) return Value(video::api && video::api->hay(nm)); FILE* f = std::fopen(savePath(S(0)).c_str(), "rb"); if (f) std::fclose(f); return Value(f != nullptr); }
FN(file_delete) { return Value(std::remove(savePath(S(0)).c_str()) == 0); }
FN(directory_exists) { return Value(true); }
FN(directory_create) { return Value(); }
FN(file_find_first) { return Value(""); }
FN(file_find_next) { return Value(""); }
FN(file_find_close) { return Value(); }
FN(file_text_open_read) { auto* t = new TF(); if (!slurp(savePath(S(0)), t->s)) { delete t; return Value(-1); } return Value(gTf.add(t)); }
FN(file_text_open_write) { auto* t = new TF(); t->w = true; t->path = savePath(S(0)); return Value(gTf.add(t)); }
FN(file_text_write_string) { if (auto* t = gTf.get(a[0])) t->s += S(1); return Value(); }
FN(file_text_writeln) { if (auto* t = gTf.get(a[0])) t->s += "\n"; return Value(); }
FN(file_text_read_string) { auto* t = gTf.get(a[0]); if (!t) return Value(""); size_t e = std::min(t->s.find('\n', t->p), t->s.size()); std::string s = t->s.substr(t->p, e - t->p); t->p = e; while (!s.empty() && s.back() == '\r') s.pop_back(); return Value(s); }
FN(file_text_readln) { auto* t = gTf.get(a[0]); if (t) { size_t e = t->s.find('\n', t->p); t->p = e == std::string::npos ? t->s.size() : e + 1; } return Value(""); }
FN(file_text_eof) { auto* t = gTf.get(a[0]); return Value(!t || t->p >= t->s.size()); }
FN(file_text_close) { if (auto* t = gTf.get(a[0])) { if (t->w) { FILE* f = std::fopen(t->path.c_str(), "wb"); if (f) { std::fwrite(t->s.data(), 1, t->s.size(), f); std::fclose(f); } } gTf.del(I(0)); } return Value(); }
FN(ini_open) { return Value(); }
FN(ini_close) { return Value(); }
FN(ini_write_real) { return Value(); }
FN(gc_collect) { return Value(); }   // el recolector propio corre solo entre pasos
FN(gc_enable) { return Value(); }
FN(show_debug_message) { if (G.cfg.verbose && n) logf("[juego] %s\n", S(0).substr(0, 400).c_str()); return Value(); }
FN(show_message) { logf("[mensaje] %s\n", S(0).c_str()); return Value(); }
FN(show_message_async) { logf("[mensaje] %s\n", S(0).c_str()); return Value(nextAsyncId()); }
FN(show_error) { logf("[error del juego] %s\n", S(0).c_str()); return Value(); }

// Valores de GML 2.3+: real, bool, int64, undefined, cadena, array (por referencia, copia al escribir segun dueno), struct y metodo.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

enum VT : uint8_t { V_REAL, V_BOOL, V_I64, V_UNDEF, V_UNSET, V_STR, V_ARR, V_OBJ };   // de V_STR en adelante llevan contador

// Reserva propia de bloques pequenos (listas por tamano). Solo para lo que crea el hilo del juego: cadenas, arrays y sus datos.
struct Fondo {
    static constexpr size_t kMax = 512; struct Nodo { Nodo* sig; }; static Nodo* libre[kMax / 16 + 1];
    static void* pide(size_t n) { if (n > kMax) return ::operator new(n); size_t k = (n + 15) >> 4; if (Nodo* p = libre[k]) { libre[k] = p->sig; return p; } return llena(k); }
    static void suelta(void* p, size_t n) { if (n > kMax) { ::operator delete(p); return; } size_t k = (n + 15) >> 4; ((Nodo*)p)->sig = libre[k]; libre[k] = (Nodo*)p; }
    static void* llena(size_t k);
};
template <class T> struct FondoAl { typedef T value_type; FondoAl() {} template <class U> FondoAl(const FondoAl<U>&) {} T* allocate(size_t n) { return (T*)Fondo::pide(n * sizeof(T)); } void deallocate(T* p, size_t n) { Fondo::suelta(p, n * sizeof(T)); } template <class U> bool operator==(const FondoAl<U>&) const { return true; } template <class U> bool operator!=(const FondoAl<U>&) const { return false; } };
struct StrObj { int rc; std::string s; static void* operator new(size_t n) { return Fondo::pide(n); } static void operator delete(void* p, size_t n) { Fondo::suelta(p, n); } };
struct ArrObj;
struct Obj;
void valueFree(VT t, void* p);

struct Value {
    VT t; union { double r; int64_t i; StrObj* s; ArrObj* a; Obj* o; int* rc; };
    Value() : t(V_REAL), r(0) {}
    Value(double d) : t(V_REAL), r(d) {}
    Value(int d) : t(V_REAL), r(d) {}
    Value(uint32_t d) : t(V_REAL), r(d) {}
    Value(bool b) : t(V_BOOL), r(b ? 1.0 : 0.0) {}
    Value(const char* c) : t(V_STR) { s = new StrObj{1, c}; }
    Value(std::string c) : t(V_STR) { s = new StrObj{1, std::move(c)}; }
    explicit Value(ArrObj* x);   // suma una referencia
    explicit Value(Obj* x);
    static Value undef() { Value v; v.t = V_UNDEF; return v; }
    static Value unset() { Value v; v.t = V_UNSET; return v; }
    static Value i64(int64_t x) { Value v; v.t = V_I64; v.i = x; return v; }
    Value(const Value& v) : t(v.t) { i = v.i; if (t >= V_STR) ++*rc; }
    Value(Value&& v) noexcept : t(v.t) { i = v.i; v.t = V_REAL; }
    Value& operator=(const Value& v) { if (v.t >= V_STR) ++*v.rc; VT ot = t; void* p = rc; t = v.t; i = v.i; if (ot >= V_STR) drop(ot, p); return *this; }
    Value& operator=(Value&& v) noexcept { if (this == &v) return *this; VT ot = t; void* p = rc; t = v.t; i = v.i; v.t = V_REAL; if (ot >= V_STR) drop(ot, p); return *this; }
    ~Value() { if (t >= V_STR) drop(t, rc); }
    static void drop(VT t, void* p) { if (--*(int*)p == 0) valueFree(t, p); }

    bool isNum() const { return t <= V_I64; }
    bool isStr() const { return t == V_STR; }
    bool isArr() const { return t == V_ARR; }
    bool isObj() const { return t == V_OBJ; }
    bool isUndef() const { return t == V_UNDEF || t == V_UNSET; }
    double num() const { if (t <= V_BOOL) return r; return numSlow(); }
    double numSlow() const;
    int64_t toI64() const { if (t == V_I64) return i; double d = num(); return (int64_t)d; }
    int ival() const { double d = num(); return d >= 2147483647.0 ? (int)(uint32_t)(int64_t)d : d <= -2147483648.0 ? INT32_MIN : (int)d; }
    bool truthy() const { return t <= V_BOOL ? r > 0.5 : t == V_I64 ? i > 0 : t == V_OBJ || t == V_ARR; }
    std::string str() const;   // como string()
};

typedef std::vector<Value, FondoAl<Value>> ValVec;
struct ArrObj { int rc; int64_t owner; ValVec v; static void* operator new(size_t n) { return Fondo::pide(n); } static void operator delete(void* p, size_t n) { Fondo::suelta(p, n); } };
// cadena de un argumento sin copiarla (si no era cadena, se convierte en un hueco que rota)
inline const std::string& cadRef(const Value& v) { if (v.t == V_STR) return v.s->s; static std::string t[32]; static int k = 0; std::string& q = t[k++ & 31]; q = v.str(); return q; }
inline Value::Value(ArrObj* x) : t(V_ARR) { a = x; ++x->rc; }
inline ArrObj* newArr(size_t n = 0) { return new ArrObj{0, 0, ValVec(n)}; }

// Tabla entero -> entero pequena, de direccionamiento abierto
struct IntMap {
    std::vector<std::pair<int, int>> t; int n = 0;
    int find(int k) const { if (t.empty()) return -1; size_t m = t.size() - 1, h = (uint32_t)k * 2654435761u >> 7 & m; while (t[h].first != -1) { if (t[h].first == k) return t[h].second; h = (h + 1) & m; } return -1; }
    void put(int k, int v) {
        if ((size_t)(n + 1) * 2 > t.size()) { std::vector<std::pair<int, int>> o(t.empty() ? 8 : t.size() * 2, {-1, 0}); o.swap(t); n = 0; for (auto& p : o) if (p.first != -1) put(p.first, p.second); }
        size_t m = t.size() - 1, h = (uint32_t)k * 2654435761u >> 7 & m; while (t[h].first != -1 && t[h].first != k) h = (h + 1) & m;
        if (t[h].first == -1) { n++; t[h].first = k; } t[h].second = v;
    }
};
// Reparto de variables compartido por todas las instancias de un objeto o los structs de un mismo constructor. Solo crece,
// asi que un hueco (Layout, posicion) guardado en una instruccion vale para siempre.
struct Layout { IntMap m; std::vector<int> ids; bool shared = true;
    int find(int id) const { return m.find(id); }
    int add(int id) { int s = m.find(id); if (s < 0) { s = (int)ids.size(); ids.push_back(id); m.put(id, s); } return s; } };

enum OKind : uint8_t { O_STRUCT, O_METHOD, O_INST };
struct Obj {
    int rc = 0; OKind kind = O_STRUCT; bool mark = false; Layout* lay = nullptr; ValVec f; Obj* proto = nullptr;   // proto: estaticos del constructor
    int ctor = -1;           // codigo del constructor (-1: struct suelto)
    Obj *prev = nullptr, *next = nullptr;   // lista de todos, para el recolector de ciclos
    Value* get(int id) { int s = lay ? lay->find(id) : -1; if (s >= 0 && s < (int)f.size() && f[s].t != V_UNSET) return &f[s]; return nullptr; }
    Value* getp(int id) { for (Obj* o = this; o; o = o->proto) if (Value* v = o->get(id)) return v; return nullptr; }
    Value& slot(int s) { if (s >= (int)f.size()) f.resize(std::max((size_t)s + 1, lay->ids.size()), Value::unset()); return f[s]; }
    Value& ref(int id) { return slot(lay->add(id)); }
    ~Obj();   // sin destructor virtual: rc tiene que ser el primer campo (Value cuenta a traves de el); borrar siempre con valueFree
};
struct Method : Obj { Value self; int func = -1; Method() { kind = O_METHOD; } };   // func: como los valores de funcion (>= 100000: codigo)
inline Value::Value(Obj* x) : t(V_OBJ) { o = x; ++x->rc; }
std::string realStr(double d);
bool valEq(const Value& a, const Value& b);
int valCmp(const Value& a, const Value& b);   // -1, 0, 1; 2 = no comparable

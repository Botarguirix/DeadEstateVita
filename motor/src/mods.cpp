#include "mods.h"
#include <cstdlib>
#include "gfx.h"
#include "rt.h"
#include "../third_party/stb_truetype.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <unordered_map>

namespace mods {
namespace {
struct Ttf { std::string nombre, ruta; };
std::vector<Ttf> gTtf; std::string gIni; Sistema gSis = nullptr;
constexpr int kSis = 4;   // en la lista van primero: original, las 4 del sistema y las .ttf
int gFuente = 0, gFila = 0; bool gAbierto = false, gSoltar = false; bool gAnt[16] = {};
bool gVer[6] = {true, true, true, true, true, std::getenv("DE_COMPLETO") != nullptr};   // particulas, sangre, restos, luces, sombras, polvo (apagado de serie: recorte, ~4 fps en los jefes)
const char* const kClave[6] = {"particulas", "sangre", "restos", "luces", "sombras", "polvo"};
const char* const kNombre[6] = {"Partículas / Particles", "Sangre / Blood", "Restos en el suelo / Debris", "Luces / Lighting", "Sombras / Shadows", "Polvo / Dust"};
constexpr int kFilas = 8;   // fuente, 6 interruptores, volver

struct Glifo { float u, v, w, h, x, y, av; };
struct Atlas { int tex = -1; std::unordered_map<uint32_t, Glifo> g; };
std::unordered_map<int, Atlas> gAtlas;   // fuente * 1000 + alto

std::vector<unsigned char> lee(const std::string& ruta) {
    std::vector<unsigned char> d; FILE* f = std::fopen(ruta.c_str(), "rb"); if (!f) return d;
    std::fseek(f, 0, SEEK_END); long n = std::ftell(f); std::fseek(f, 0, SEEK_SET);
    if (n > 0 && n <= 2 * 1024 * 1024) { d.resize((size_t)n); if (std::fread(d.data(), 1, d.size(), f) != d.size()) d.clear(); }
    std::fclose(f); return d;
}

Atlas* atlas(int fuente, int alto) {
    if (fuente < 1 || fuente > (int)gTtf.size() || alto < 4) return nullptr;
    const bool delSistema = gSis && fuente <= kSis;
    alto = std::min(alto, 48); const int k = fuente * 1000 + alto;
    auto it = gAtlas.find(k); if (it != gAtlas.end()) return it->second.tex == -1 ? nullptr : &it->second;
    Atlas& a = gAtlas[k]; const int W = 512, H = 512; std::vector<unsigned char> a8((size_t)W * H, 0); int px = 1, py = 1, fila = 0;
    auto sitio = [&](int w, int h) { if (px + w + 1 > W) { px = 1; py += fila + 1; fila = 0; } return py + h + 1 <= H; };
    if (delSistema) {
        std::vector<uint8_t> g8;
        for (uint32_t c = 32; c < 256; c++) {
            if (c >= 127 && c < 160) continue;
            int w = 0, h = 0, x = 0, y = 0; float av = 0; if (!gSis(fuente, alto, c, g8, w, h, x, y, av)) continue;
            if (!sitio(w, h)) break;
            for (int r = 0; r < h; r++) std::memcpy(a8.data() + (size_t)(py + r) * W + px, g8.data() + (size_t)r * w, (size_t)w);
            a.g[c] = Glifo{(float)px, (float)py, (float)w, (float)h, (float)x, (float)y, av};
            px += w + 1; fila = std::max(fila, h);
        }
        if (a.g.empty()) return nullptr;
    } else {
    std::vector<unsigned char> d = lee(gTtf[(size_t)fuente - 1].ruta); stbtt_fontinfo fi;
    if (d.empty() || !stbtt_InitFont(&fi, d.data(), stbtt_GetFontOffsetForIndex(d.data(), 0))) return nullptr;
    int x0, y0, x1, y1; if (!stbtt_GetCodepointBox(&fi, 'H', &x0, &y0, &x1, &y1) || y1 <= 0) return nullptr;
    const float s = (float)alto / y1;   // la H mide 'alto' pixeles desde la linea base
    for (uint32_t c = 32; c < 256; c++) {
        if (c >= 127 && c < 160) continue;
        if (!stbtt_FindGlyphIndex(&fi, (int)c)) continue;
        int bx0, by0, bx1, by1, av, lsb; stbtt_GetCodepointBitmapBox(&fi, (int)c, s, s, &bx0, &by0, &bx1, &by1); stbtt_GetCodepointHMetrics(&fi, (int)c, &av, &lsb);
        const int w = bx1 - bx0, h = by1 - by0;
        if (!sitio(w, h)) break;
        if (w > 0 && h > 0) stbtt_MakeCodepointBitmap(&fi, a8.data() + (size_t)py * W + px, w, h, W, s, s, (int)c);
        a.g[c] = Glifo{(float)px, (float)py, (float)w, (float)h, (float)bx0, (float)by0, av * s};
        px += w + 1; fila = std::max(fila, h);
    }
    }
    std::vector<unsigned char> rgba((size_t)W * H * 4, 255);
    for (size_t i = 0; i < a8.size(); i++) rgba[i * 4 + 3] = a8[i] > 100 ? 255 : 0;   // sin suavizado, como las letras del juego
    a.tex = gfx::createDynamic(rgba.data(), W, H, false);
    return a.tex == -1 ? nullptr : &a;
}

void guarda() {
    if (FILE* f = std::fopen(gIni.c_str(), "w")) { std::fprintf(f, "font=%d\n", gFuente); for (int k = 0; k < 6; k++) std::fprintf(f, "%s=%d\n", kClave[k], gVer[k] ? 1 : 0); std::fclose(f); }
}

void rect(float x, float y, float w, float h, uint32_t col, float al) {
    const float xy[8] = {x, y, x + w, y, x + w, y + h, x, y + h}, uv[8] = {0, 0, 0, 0, 0, 0, 0, 0}; const uint32_t c[4] = {col, col, col, col};
    gfx::quad(-1, xy, uv, c, al);
}

int deMenu() { for (size_t k = 0; k < gTtf.size(); k++) if (gTtf[k].nombre.rfind("Jersey 15", 0) == 0) return (int)k + 1; return gTtf.empty() ? 0 : 1; }

// texto del menu (color 0xBBGGRR); devuelve el ancho
float texto(int fuente, int alto, float x, float y, const std::string& s, uint32_t col, bool pinta = true) {
    Atlas* a = atlas(fuente, alto); if (!a) return 0; float ox = x; const uint32_t c4[4] = {col, col, col, col};
    for (size_t p = 0; p < s.size();) {
        uint32_t c = (unsigned char)s[p++];
        if (c >= 0xC0) { int m = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1; c &= 0x3Fu >> m; while (m-- > 0 && p < s.size()) c = c << 6 | (s[p++] & 0x3F); }
        auto it = a->g.find(c); if (it == a->g.end()) { ox += alto * 0.5f; continue; } const Glifo& g = it->second;
        if (pinta && g.w > 0) {
            const float X = std::floor(ox + g.x), Y = y + alto + g.y, xy[8] = {X, Y, X + g.w, Y, X + g.w, Y + g.h, X, Y + g.h}, uv[8] = {g.u, g.v, g.u + g.w, g.v, g.u + g.w, g.v + g.h, g.u, g.v + g.h};
            gfx::quad(a->tex, xy, uv, c4, 1);
        }
        ox += g.av;
    }
    return ox - x;
}
}

void sistema(Sistema s) { gSis = s; }

void init(const std::vector<std::string>& carpetas, const std::string& ini) {
    gIni = ini;
    gTtf = {{"Sistema negrita / Bold", "C:/Windows/Fonts/arialbd.ttf"}, {"Sistema normal / Regular", "C:/Windows/Fonts/arial.ttf"},
            {"Sistema estrecha / Narrow", "C:/Windows/Fonts/ARIALN.TTF"}, {"Sistema remates / Serif", "C:/Windows/Fonts/times.ttf"}};
    for (const std::string& dir : carpetas) {
        std::vector<Ttf> aqui;
        if (DIR* d = opendir(dir.c_str())) {
            while (dirent* e = readdir(d)) { std::string n = e->d_name; if (n.size() > 4 && (n.compare(n.size() - 4, 4, ".ttf") == 0 || n.compare(n.size() - 4, 4, ".TTF") == 0)) { std::string nom = n.substr(0, n.size() - 4); std::replace(nom.begin(), nom.end(), '_', ' '); aqui.push_back({nom, dir + "/" + n}); } }
            closedir(d);
        }
        std::sort(aqui.begin(), aqui.end(), [](const Ttf& a, const Ttf& b) { return a.nombre < b.nombre; });
        gTtf.insert(gTtf.end(), aqui.begin(), aqui.end());
    }
    if (FILE* f = std::fopen(ini.c_str(), "r")) {
        char l[64]; while (std::fgets(l, sizeof l, f)) { char q[32]; int v; if (std::sscanf(l, "%31[a-z]=%d", q, &v) != 2) continue; if (!std::strcmp(q, "font")) gFuente = v; for (int k = 0; k < 6; k++) if (!std::strcmp(q, kClave[k])) gVer[k] = v != 0; }
        std::fclose(f);
    }
    if (gFuente < 0 || gFuente > (int)gTtf.size()) gFuente = 0;
}

bool abierto() { return gAbierto; }
int fuente() { return gFuente; }
bool particulas() { return gVer[0]; }
void pon(int i, bool v) { if (i >= 0 && i < 6) gVer[i] = v; }
bool sinSangre() { return !gVer[1]; }

bool oculto(int obj) {
    if (gVer[1] && gVer[2] && gVer[3] && gVer[4] && gVer[5]) return false;
    static const char* const n[6] = {"blood", "bloodController", "gib", "lighting", "shadowController", "dustController"}; static const int sw[6] = {1, 1, 2, 3, 4, 5};
    static int id[6]; static bool listo = false;
    if (!listo) { for (int k = 0; k < 6; k++) { auto it = G.assetIdx.find(n[k]); id[k] = it == G.assetIdx.end() ? -1 : it->second; } listo = true; }
    for (int k = 0; k < 6; k++) if (id[k] == obj && !gVer[sw[k]]) return true;
    return false;
}

bool entrada(bool* gp) {
    const bool combo = gp[6] && gp[7] && gp[8];
    bool p[16]; for (int k = 0; k < 16; k++) { p[k] = gp[k] && !gAnt[k]; gAnt[k] = gp[k]; }
    const bool nuevo = combo && (p[6] || p[7] || p[8]);
    if (!gAbierto) {
        if (nuevo) { gAbierto = true; gFila = 0; }
        else { if (gSoltar) { bool alguno = false; for (int k = 0; k < 16; k++) alguno |= gp[k]; if (!alguno) gSoltar = false; std::memset(gp, 0, 16 * sizeof(bool)); } return false; }
    } else {
        if (p[12]) gFila = (gFila + kFilas - 1) % kFilas;
        if (p[13]) gFila = (gFila + 1) % kFilas;
        const int d = p[14] ? -1 : (p[15] || p[0]) ? 1 : 0;
        const bool original = p[2] && gFila == 0 && gFuente != 0;   // cuadrado: vuelve directamente a la letra del juego
        if (original || (d && gFila == 0)) {
            const int n = (int)gTtf.size() + 1; gFuente = original ? 0 : (gFuente + d + n) % n;
            for (auto it = gAtlas.begin(); it != gAtlas.end();) {   // solo quedan en memoria las letras de la fuente elegida y las del menu
                const int f = it->first / 1000; if (f == gFuente || f == deMenu()) { ++it; continue; }
                if (it->second.tex != -1) gfx::freeDynamic(it->second.tex); it = gAtlas.erase(it);
            }
        }
        else if (d && gFila < kFilas - 1) gVer[gFila - 1] = !gVer[gFila - 1];
        if (p[1] || nuevo || (p[0] && gFila == kFilas - 1)) { gAbierto = false; gSoltar = true; guarda(); }
    }
    std::memset(gp, 0, 16 * sizeof(bool));
    return gAbierto;
}

void dibuja(int w, int h) {
    gfx::setCamera(0, 0, 960, 540, 0, 0, w, h, 0); gfx::shaderSet(-1); gfx::setBlend(0); gfx::setFilter(false); gfx::colorMask(true, true, true, true);
    rect(0, 0, 960, 540, 0x20140E, 1);
    const int f = deMenu();
    texto(f, 34, 60, 30, "MODS", 0xFFFFFF);
    for (int k = 0; k < kFilas; k++) {
        const float y = 100.f + k * 42; const uint32_t col = k == gFila ? 0x40E0FF : 0xE0D8D0;
        if (k == gFila) rect(46, y - 9, 868, 38, 0x503828, 1);
        if (k == 0) { texto(f, 20, 60, y, "Fuente / Font", col); texto(f, 20, 480, y, "<  " + (gFuente ? gTtf[(size_t)gFuente - 1].nombre : std::string("Original del juego")) + "  >", col); texto(f, 16, 830, y + 2, std::to_string(gFuente + 1) + "/" + std::to_string(gTtf.size() + 1), 0xA09890); }
        else if (k < kFilas - 1) { texto(f, 20, 60, y, kNombre[k - 1], col); texto(f, 20, 480, y, gVer[k - 1] ? "Sí / On" : "No / Off", col); }
        else texto(f, 20, 60, y, "Volver / Back", col);
    }
    rect(46, 440, 868, 1, 0x806050, 1);
    if (gFuente) { texto(gFuente, 18, 60, 452, "¿Quién dispara? ¡Dead Estate! ÁÉÍÓÚ ñ 0123456789", 0xFFFFFF); texto(gFuente, 18, 60, 478, "HEALTH  WEAPON  MONEY  $88  MAP", 0xFFFFFF); }
    texto(f, 16, 60, 510, "Izquierda / derecha cambia · Cuadrado / Square: letra original · O o L+R+SELECT vuelve", 0xA09890);
}

bool letra(uint32_t c, int alto, Letra& l) {
    Atlas* a = atlas(gFuente, alto); if (!a) return false; auto it = a->g.find(c); if (it == a->g.end()) return false;
    const Glifo& g = it->second; l = Letra{a->tex, g.u, g.v, g.w, g.h, g.x, g.y}; return true;
}
}

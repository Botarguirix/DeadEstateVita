// Conversor de PC: prepara los datos de TU copia de Dead Estate para la Vita.
//   deconv "carpeta del juego" salida [--solo-datos | --solo-audio | --solo-texturas]
// Salida: game.dat (data.win sin texturas ni audio, con los recortes recolocados), tex/N.vdx, tex/paginas.txt, audio/*, audio/lista.txt
#include "dxt.h"
#include "../src/qoi_gm.h"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <thread>
#ifdef _WIN32
#include <direct.h>
#define MK(p) _mkdir(p)
#else
#include <sys/stat.h>
#define MK(p) mkdir(p, 0777)
#endif
typedef std::vector<uint8_t> Bytes;
static bool slurp(const std::string& p, Bytes& o) { FILE* f = std::fopen(p.c_str(), "rb"); if (!f) return false; std::fseek(f, 0, SEEK_END); long n = std::ftell(f); std::fseek(f, 0, SEEK_SET); o.resize(n); bool ok = std::fread(o.data(), 1, n, f) == (size_t)n; std::fclose(f); return ok; }
static uint32_t U(const Bytes& b, size_t o) { uint32_t v; std::memcpy(&v, &b[o], 4); return v; }
static std::map<std::string, std::pair<uint32_t, uint32_t>> chunks(const Bytes& b) { std::map<std::string, std::pair<uint32_t, uint32_t>> m; for (size_t o = 8; o + 8 <= b.size();) { uint32_t l = U(b, o + 4); m[std::string((const char*)&b[o], 4)] = {(uint32_t)o + 8, l}; o += 8 + (size_t)l; } return m; }
constexpr int P = 1024, C = P / 4;
struct Page { int id, w, h; Bytes px; std::vector<int> sky; int used = 0; };
static std::mutex gM; static std::condition_variable gCv; static std::deque<std::shared_ptr<Page>> gQ; static bool gFin = false; static std::string gOut; static std::atomic<int> gErr{0};
static void worker() { for (;;) { std::shared_ptr<Page> p; { std::unique_lock<std::mutex> l(gM); gCv.wait(l, [] { return gFin || !gQ.empty(); }); if (gQ.empty()) return; p = gQ.front(); gQ.pop_front(); } gCv.notify_all(); if (!dxt::write(gOut + "/tex/" + std::to_string(p->id) + ".vdx", p->px.data(), p->w, p->h)) gErr++; } }
static void send(std::shared_ptr<Page> p) { std::unique_lock<std::mutex> l(gM); gCv.wait(l, [] { return gQ.size() < 8; }); gQ.push_back(p); gCv.notify_all(); }
static bool place(Page& p, int w, int h, int& ox, int& oy) { int by = 1 << 30, bx = -1; for (int x = 0; x + w <= C; x++) { int y = 0; for (int k = x; k < x + w && y < by; k++) y = std::max(y, p.sky[k]); if (y + h <= C && y < by) { by = y; bx = x; } } if (bx < 0) return false; for (int k = bx; k < bx + w; k++) p.sky[k] = by + h; ox = bx * 4; oy = by * 4; p.used += w * h; return true; }
int main(int argc, char** argv) {
    if (argc < 3) { std::printf("uso: deconv \"carpeta del juego\" salida [--solo-datos|--solo-audio]\n"); return 2; }
    std::string dir = argv[1]; gOut = argv[2]; bool audio = true, tex = true; for (int k = 3; k < argc; k++) { if (!std::strcmp(argv[k], "--solo-audio")) tex = false; if (!std::strcmp(argv[k], "--solo-texturas")) audio = false; }
    Bytes b; if (!slurp(dir + "/data.win", b)) { std::printf("No se puede leer %s/data.win\n", dir.c_str()); return 1; }
    auto ch = chunks(b); for (const char* c : {"TXTR", "TPAG", "SPRT", "SOND", "AUDO"}) if (!ch.count(c)) { std::printf("data.win sin seccion %s\n", c); return 1; }
    MK(gOut.c_str()); MK((gOut + "/tex").c_str()); MK((gOut + "/audio").c_str());
    if (audio) {
        std::map<int, Bytes> gr; gr[0] = {}; uint32_t s = ch["SOND"].first, n = U(b, s); FILE* li = std::fopen((gOut + "/audio/lista.txt").c_str(), "wb"); std::set<std::pair<int, int>> hechos; int esc = 0; size_t tot = 0;
        for (uint32_t k = 0; k < n; k++) { uint32_t p = U(b, s + 4 + 4 * k); int g = (int)U(b, p + 28), a = (int)U(b, p + 32); if (a < 0 || !hechos.insert({g, a}).second) continue; if (g && !gr.count(g) && !slurp(dir + "/audiogroup" + std::to_string(g) + ".dat", gr[g])) { std::printf("falta audiogroup%d.dat\n", g); return 1; }
            const Bytes& q = g ? gr[g] : b; auto c2 = chunks(q); uint32_t o = c2["AUDO"].first; if ((uint32_t)a >= U(q, o)) { std::printf("sonido %d fuera del grupo %d\n", a, g); continue; } uint32_t e = U(q, o + 4 + 4 * a), len = U(q, e); bool wav = !std::memcmp(&q[e + 4], "RIFF", 4); char nm[64]; std::snprintf(nm, sizeof nm, "%d_%d.%s", g, a, wav ? "wav" : "ogg"); FILE* f = std::fopen((gOut + "/audio/" + nm).c_str(), "wb"); if (!f || std::fwrite(&q[e + 4], 1, len, f) != len) { std::printf("no se puede escribir %s\n", nm); return 1; } std::fclose(f); std::fprintf(li, "%d %d %s\n", g, a, nm); esc++; tot += len; }
        std::fclose(li); std::printf("audio: %d archivos, %.1f MB\n", esc, tot / 1e6); if (!tex) return 0;
    }
    uint32_t tp = ch["TPAG"].first, nt = U(b, tp), tx = ch["TXTR"].first, np = U(b, tx);
    struct It { int k; uint16_t x, y, w, h; int page; int ord; }; std::vector<It> it(nt); std::map<uint32_t, int> at; for (uint32_t k = 0; k < nt; k++) { uint32_t p = U(b, tp + 4 + 4 * k); at[p] = (int)k; it[k].k = (int)k; std::memcpy(&it[k].x, &b[p], 8); int16_t pg; std::memcpy(&pg, &b[p + 20], 2); it[k].page = pg; it[k].ord = 1 << 20; }
    { uint32_t s = ch["SPRT"].first, n = U(b, s); for (uint32_t k = 0; k < n; k++) { uint32_t p = U(b, s + 4 + 4 * k), q = p + 56; if ((int)U(b, q) == -1) { int ver = U(b, q + 4), ty = U(b, q + 8); if (ty) continue; q += 20 + (ver >= 2) * 4 + (ver >= 3) * 4; } uint32_t c = U(b, q); for (uint32_t j = 0; j < c; j++) { auto f = at.find(U(b, q + 4 + 4 * j)); if (f != at.end()) it[f->second].ord = std::min(it[f->second].ord, (int)k); } } }
    std::sort(it.begin(), it.end(), [](const It& p, const It& q) { if (p.page != q.page) return p.page < q.page; if (p.ord != q.ord) return p.ord < q.ord; return p.k < q.k; });
    std::vector<std::thread> th; for (int k = 0; k < 4; k++) th.emplace_back(worker);
    std::vector<std::shared_ptr<Page>> open; std::vector<std::pair<int, int>> sizes; Bytes src; int sw = 0, shh = 0, cur = -1; std::string err; long used = 0;
    auto neu = [&](int w, int h) { auto p = std::make_shared<Page>(); p->id = (int)sizes.size(); p->w = w; p->h = h; p->px.assign((size_t)w * h * 4, 0); p->sky.assign(C, 0); sizes.push_back({w, h}); return p; };
    auto setT = [&](int k, int x, int y, int w, int h, int pg) { uint32_t p = U(b, tp + 4 + 4 * k); uint16_t v[4] = {(uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h}; std::memcpy(&b[p], v, 8); int16_t g = (int16_t)pg; std::memcpy(&b[p + 20], &g, 2); };
    std::map<std::tuple<int, int, int, int, int>, std::pair<int, std::pair<int, int>>> dup;
    for (auto& i : it) {
        if (i.page < 0 || i.page >= (int)np || !i.w || !i.h) continue;
        if (i.page != cur) { cur = i.page; uint32_t e = U(b, tx + 4 + 4 * cur), off = U(b, e + 24), end = U(b, e + 8); (void)end; if (!vs::qoiGmToRgba(&b[off], ch["TXTR"].first + ch["TXTR"].second - off, src, sw, shh, err)) { std::printf("textura %d: %s\n", cur, err.c_str()); return 1; } std::printf("textura %d/%u: %dx%d (paginas nuevas: %d)\n", cur, np, sw, shh, (int)sizes.size()); std::fflush(stdout); }
        auto key = std::make_tuple(i.page, (int)i.x, (int)i.y, (int)i.w, (int)i.h); auto d = dup.find(key); if (d != dup.end()) { uint32_t p0 = U(b, tp + 4 + 4 * d->second.first); uint16_t v[4]; int16_t g; std::memcpy(v, &b[p0], 8); std::memcpy(&g, &b[p0 + 20], 2); setT(i.k, v[0], v[1], v[2], v[3], g); continue; }
        dup[key] = {i.k, {0, 0}}; int w = i.w, h = i.h, dv = 1; while (w / dv > 2048 || h / dv > 2048) dv *= 2; w /= dv; h /= dv;
        std::shared_ptr<Page> p; int ox = 0, oy = 0; bool solo = w > P - 4 || h > P - 4;
        if (solo) p = neu((w + 3) & ~3, (h + 3) & ~3); else { int cw = (w + 1 + 3) / 4, cy = (h + 1 + 3) / 4; for (auto& q : open) if (place(*q, cw, cy, ox, oy)) { p = q; break; } if (!p) { if (open.size() >= 3) { size_t m = 0; for (size_t k = 1; k < open.size(); k++) if (open[k]->used > open[m]->used) m = k; send(open[m]); open.erase(open.begin() + m); } open.push_back(neu(P, P)); p = open.back(); place(*p, cw, cy, ox, oy); } }
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int X = i.x + x * dv, Y = i.y + y * dv; if (X < sw && Y < shh) std::memcpy(&p->px[((size_t)(oy + y) * p->w + ox + x) * 4], &src[((size_t)Y * sw + X) * 4], 4); }
        // borde repetido un pixel a la derecha y abajo: con escalas no enteras no asoma transparencia
        for (int y = 0; y < h && ox + w < p->w; y++) std::memcpy(&p->px[((size_t)(oy + y) * p->w + ox + w) * 4], &p->px[((size_t)(oy + y) * p->w + ox + w - 1) * 4], 4);
        if (oy + h < p->h) for (int x = 0; x < w; x++) std::memcpy(&p->px[((size_t)(oy + h) * p->w + ox + x) * 4], &p->px[((size_t)(oy + h - 1) * p->w + ox + x) * 4], 4);
        setT(i.k, ox, oy, w, h, p->id); used += (long)w * h; if (solo) send(p);
    }
    for (auto& p : open) send(p); { std::lock_guard<std::mutex> l(gM); gFin = true; } gCv.notify_all(); for (auto& t : th) t.join();
    FILE* f = std::fopen((gOut + "/tex/paginas.txt").c_str(), "wb"); long tot = 0; for (auto& s : sizes) { std::fprintf(f, "%d %d\n", s.first, s.second); tot += (long)s.first * s.second; } std::fclose(f);
    f = std::fopen((gOut + "/game.dat").c_str(), "wb"); uint32_t n = tx - 8; if (!f || std::fwrite(b.data(), 1, n, f) != n) { std::printf("no se puede escribir game.dat\n"); return 1; } std::fclose(f);
    std::printf("texturas: %d paginas, %.1f MB en la GPU, %.0f %% aprovechado, errores %d\n", (int)sizes.size(), tot / 1e6, 100.0 * used / tot, gErr.load()); return gErr ? 1 : 0;
}

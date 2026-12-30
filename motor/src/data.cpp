// Lectura del data.win recortado (sin texturas ni audio): indices de recursos y enlace de variables y funciones.
#include "rt.h"
#include <cstdarg>
#include <cstdio>
Game G; Fn stubFor(const std::string& s);
static std::unordered_map<std::string, Fn>& fnTab() { static std::unordered_map<std::string, Fn> t; return t; }
void registerFn(const char* n, Fn f) { fnTab()[n] = f; }
Fn findFn(const std::string& n) { auto it = fnTab().find(n); return it == fnTab().end() ? nullptr : it->second; }
int Game::nid(const std::string& s) { auto it = nameId.find(s); if (it != nameId.end()) return it->second; int k = (int)names.size(); names.push_back(s); nameId[s] = k; return k; }

bool Game::load(std::string& err) {
    FILE* f = std::fopen((cfg.data + "/game.dat").c_str(), "rb"); if (!f) { err = "Falta " + cfg.data + "/game.dat"; return false; }
    std::setvbuf(f, nullptr, _IONBF, 0); std::fseek(f, 0, SEEK_END); long n = std::ftell(f); std::fseek(f, 0, SEEK_SET); d.b.resize(n); bool ok = std::fread(d.b.data(), 1, n, f) == (size_t)n; std::fclose(f);
    if (!ok || n < 64 || std::memcmp(d.b.data(), "FORM", 4)) { err = "game.dat ilegible"; return false; }
    for (uint32_t o = 8; o + 8 <= (uint32_t)n;) { std::string c((char*)&d.b[o], 4); uint32_t l = d.u(o + 4); d.ch[c] = {o + 8, l}; o += 8 + l; }
#define X(n) nid(#n);
    BI_INST(X) BI_GLOB(X)
#undef X
    // paginas y recortes
    for (uint32_t k = 0, c = d.cnt("TPAG"); k < c; k++) { uint32_t p = d.at("TPAG", k); TPag t; std::memcpy(&t, &d.b[p], 22); tpag.push_back(t); }
    std::unordered_map<uint32_t, int> tp; for (uint32_t k = 0, c = d.cnt("TPAG"); k < c; k++) tp[d.at("TPAG", k)] = (int)k;
    for (uint32_t k = 0, c = d.cnt("SPRT"); k < c; k++) {
        uint32_t p = d.at("SPRT", k); Sprite s; s.name = d.s(d.u(p)); s.w = d.i(p + 4); s.h = d.i(p + 8); s.l = d.i(p + 12); s.r = d.i(p + 16); s.b = d.i(p + 20); s.t = d.i(p + 24);
        s.bboxMode = d.i(p + 40); s.sep = d.i(p + 44); s.ox = d.i(p + 48); s.oy = d.i(p + 52); s.speed = 1; s.speedType = 1; uint32_t q = p + 56;
        if (d.i(q) == -1) { int ver = d.i(q + 4), ty = d.i(q + 8); s.speed = d.f(q + 12); s.speedType = d.i(q + 16); q += 20; if (ver >= 2) q += 4; if (ver >= 3) q += 4; if (ty != 0) { logf("[datos] sprite %s de tipo %d\n", s.name.c_str(), ty); sprites.push_back(s); continue; } }
        uint32_t c2 = d.u(q); q += 4; for (uint32_t j = 0; j < c2; j++, q += 4) { auto it = tp.find(d.u(q)); s.frames.push_back(it == tp.end() ? -1 : it->second); }
        s.nmask = d.i(q); s.masks = q + 4;
        // El juego guarda cada mascara recortada a la caja del sprite (formato de GameMaker 2024.6): se extiende al tamano completo, que es como
        // se consulta. Leerla como si fuera entera deformaba las colisiones precisas de todo sprite con la caja menor que la imagen.
        if (s.sep == 1 && s.nmask > 0 && s.l >= 0 && s.t >= 0 && s.r < s.w && s.b < s.h && s.r >= s.l && s.b >= s.t && (s.l > 0 || s.t > 0 || s.r < s.w - 1 || s.b < s.h - 1)) {
            const int cw = s.r - s.l + 1, ch = s.b - s.t + 1, cs = (cw + 7) / 8, st = (s.w + 7) / 8; s.entera.assign((size_t)st * s.h * s.nmask, 0);
            for (int f = 0; f < s.nmask; f++) for (int y = 0; y < ch; y++) for (int x = 0; x < cw; x++)
                if (d.b[s.masks + ((size_t)f * ch + y) * cs + (x >> 3)] & (0x80 >> (x & 7))) s.entera[((size_t)f * s.h + y + s.t) * st + ((x + s.l) >> 3)] |= (uint8_t)(0x80 >> ((x + s.l) & 7));
        }
        assetIdx[s.name] = (int)k; sprites.push_back(std::move(s));
    }
    for (uint32_t k = 0, c = d.cnt("FONT"); k < c; k++) {
        uint32_t p = d.at("FONT", k); Font t; t.name = d.s(d.u(p)); t.size = std::fabs(d.f(p + 8)); t.tpag = tp[d.u(p + 28)]; t.sx = d.f(p + 32); t.sy = d.f(p + 36); t.asc = d.i(p + 44);
        uint32_t q = p + 56, c2 = d.u(q); q += 4;
        for (uint32_t j = 0; j < c2; j++) { uint32_t g = d.u(q + 4 * j); Glyph G1; uint32_t cp = d.h(g); G1.x = d.h(g + 2); G1.y = d.h(g + 4); G1.w = d.h(g + 6); G1.h = d.h(g + 8); G1.shift = (int16_t)d.h(g + 10); G1.off = (int16_t)d.h(g + 12);
            int nk = d.h(g + 16); for (int z = 0; z < nk; z++) G1.kern.push_back({d.h(g + 18 + 4 * z), (int16_t)d.h(g + 20 + 4 * z)}); t.lineH = std::max(t.lineH, (int)G1.h); t.g[cp] = G1; }
        assetIdx[t.name] = (int)k; fonts.push_back(std::move(t));
    }
    for (uint32_t k = 0, c = d.cnt("SOND"); k < c; k++) { uint32_t p = d.at("SOND", k); Sound s; s.name = d.s(d.u(p)); s.vol = d.f(p + 20); s.pitch = 1;   /* p + 24 no es la velocidad: en este juego vale 0 en los 543 sonidos y usarlo los dejaba parados en la primera muestra */ s.group = d.i(p + 28); s.audio = d.i(p + 32); s.len = d.f(p + 36); assetIdx[s.name] = (int)k; sounds.push_back(s); }
    for (uint32_t k = 0, c = d.cnt("SHDR"); k < c; k++) { shaderNames.push_back(d.s(d.u(d.at("SHDR", k)))); assetIdx[shaderNames.back()] = (int)k; }
    for (uint32_t k = 0, c = d.cnt("SEQN") ? d.u(d.ch["SEQN"].first + 4) : 0; k < c; k++) assetIdx[d.s(d.u(d.u(d.ch["SEQN"].first + 8 + 4 * k)))] = (int)k;
    // codigo
    for (uint32_t k = 0, c = d.cnt("CODE"); k < c; k++) { uint32_t p = d.at("CODE", k); Code q; q.name = d.s(d.u(p)); q.len = d.u(p + 4); q.nargs = d.h(p + 10) & 0x7fff; q.addr = p + 12 + d.i(p + 12); q.off = d.u(p + 16); codeByName[q.name] = (int)k; code.push_back(std::move(q)); }
    for (uint32_t k = 0, c = d.cnt("SCPT"); k < c; k++) { uint32_t p = d.at("SCPT", k); uint32_t id = d.u(p + 4); scripts.push_back(id & 0x7fffffff); std::string s = d.s(d.u(p)); if (id != 0xffffffff && (id & 0x80000000u)) code[id & 0x7fffffff].ctor = true;
        if (s.compare(0, 11, "gml_Script_") == 0) s = s.substr(11); assetIdx[s] = kCodeBase + (int)(id & 0x7fffffff); }
    // variables: el desplazamiento de cada uso se cambia por el indice de VARI (27 bits bajos)
    { auto [p, l] = d.ch["VARI"]; for (uint32_t q = p + 12; q + 20 <= p + l; q += 20) { int id = nid(d.s(d.u(q))), cnt = d.i(q + 12); uint32_t a = d.u(q + 16); int me = (int)varRef.size(); varRef.push_back({id, d.i(q + 4)});
        for (int k = 0; k < cnt; k++) { uint32_t w = d.u(a + 4), nx = w & 0x7ffffff; w = (w & 0xf8000000u) | me; std::memcpy(&d.b[a + 4], &w, 4); a += nx; } } }
    { uint32_t p = d.ch["FUNC"].first, c = d.u(p), q = p + 4; int faltan = 0; std::string lf; for (uint32_t k = 0; k < c; k++, q += 12) {
        FuncRef r; r.name = d.s(d.u(q)); r.fn = nullptr; r.code = -1; auto it = codeByName.find(r.name); if (it != codeByName.end()) { r.code = it->second; r.val = kCodeBase + r.code; } else { r.val = (int)k; r.fn = findFn(r.name); if (!r.fn) r.fn = stubFor(r.name); }
        int cnt = d.i(q + 4); if (!r.fn && r.code < 0 && cnt > 0) { faltan++; lf += r.name + " "; }
        uint32_t a = d.u(q + 8); for (int j = 0; j < cnt; j++) { uint32_t nx = d.u(a) & 0x7ffffff, w = k; std::memcpy(&d.b[a], &w, 4); uint32_t i = d.u(a - 4); if ((i >> 24) == 0xC0) { i = (i & 0xffff0000u) | 0x4655; std::memcpy(&d.b[a - 4], &i, 4); } else if ((i >> 24) == 0xFF) { i = (i & 0xffff0000u) | (uint16_t)-12; std::memcpy(&d.b[a - 4], &i, 4); } a += nx; }
        funcs.push_back(std::move(r)); }
      if (faltan) logf("[datos] %d funciones integradas sin implementar: %s\n", faltan, lf.c_str()); }
    // objetos
    for (uint32_t k = 0, c = d.cnt("OBJT"); k < c; k++) {
        uint32_t p = d.at("OBJT", k); ObjDef o; o.name = d.s(d.u(p)); o.sprite = d.i(p + 4); o.visible = d.i(p + 8); o.solid = d.i(p + 16); o.depth = d.i(p + 20); o.persistent = d.i(p + 24); o.parent = d.i(p + 28); if (o.parent < 0) o.parent = -1; o.mask = d.i(p + 32);
        uint32_t q = p + 84 + 8 * d.u(p + 68), nt = d.u(q);   // fisica: 68 = numero de vertices
        for (uint32_t t = 0; t < nt; t++) { uint32_t e = d.u(q + 4 + 4 * t), ne = d.u(e); for (uint32_t j = 0; j < ne; j++) { uint32_t s = d.u(e + 4 + 4 * j); int sub = d.i(s); if (d.u(s + 4)) { int ci = d.i(d.u(s + 8) + 32); if (ci >= 0) o.ev[(int)t << 16 | sub] = ci; } } }
        assetIdx[o.name] = (int)k; objs.push_back(std::move(o));
    }
    byObj.resize(objs.size());
    for (size_t k = 0; k < objs.size(); k++) for (int p = (int)k; p >= 0; p = objs[p].parent) objs[p].kids.push_back((int)k);
    for (int t = 0; t < 16; t++) { std::map<int, std::vector<int>> m; std::vector<int> subs; for (auto& o : objs) for (auto& e : o.ev) if (e.first >> 16 == t) m[e.first & 0xffff]; if (m.empty()) continue; evObjs[t].resize(m.rbegin()->first + 1);
        for (auto& s : m) for (size_t k = 0; k < objs.size(); k++) if (eventCode((int)k, t, s.first) >= 0) evObjs[t][s.first].push_back((int)k); }
    for (uint32_t k = 0, c = d.cnt("ROOM"); k < c; k++) { uint32_t p = d.at("ROOM", k); RoomDef r; r.name = d.s(d.u(p)); r.w = d.i(p + 8); r.h = d.i(p + 12); r.persistent = d.i(p + 20); r.cc = d.i(p + 32); r.off = p; assetIdx[r.name] = (int)k; rooms.push_back(std::move(r)); }
    { uint32_t p = d.ch["GEN8"].first; nextId = std::max(100000, d.i(p + 12)) + 1; logf("[datos] primera instancia nueva: %d\n", nextId); }
    { auto it = d.ch.find("TAGS"); if (it != d.ch.end()) { uint32_t p = (it->second.first + 3) & ~3u; if (d.u(p) == 1) { uint32_t nt = d.u(p + 4), q = p + 8 + 4 * nt, na = d.u(q); q += 4; static const char* sec[] = {"OBJT", "SPRT", "SOND", "ROOM", "", "SCPT", "", "FONT", "SHDR"};
        for (uint32_t k = 0; k < na; k++) { uint32_t e = d.u(q + 4 * k), id = d.u(e); int ty = id >> 24, ix = id & 0xffffff; std::string nm; if (ty < 9 && sec[ty][0] && ix < (int)d.cnt(sec[ty])) nm = d.s(d.u(d.at(sec[ty], ix))); if (nm.empty()) continue; auto& v = tags[nm]; for (uint32_t j = 0; j < d.u(e + 4); j++) v.push_back(d.s(d.u(e + 8 + 4 * j))); } } } }
    if (FILE* a = std::fopen((cfg.data + "/tex/paginas.txt").c_str(), "rb")) { int w, h; while (std::fscanf(a, "%d %d", &w, &h) == 2) pageSize.push_back({w, h}); std::fclose(a); } else { err = "Faltan las texturas (" + cfg.data + "/tex/paginas.txt)"; return false; }
    if (FILE* a = std::fopen((cfg.data + "/audio/lista.txt").c_str(), "rb")) { int g, k; char nm[64]; std::map<std::pair<int, int>, int> ix; while (std::fscanf(a, "%d %d %63s", &g, &k, nm) == 3) { ix[{g, k}] = (int)audioFile.size(); audioFile.push_back(cfg.data + "/audio/" + nm); } std::fclose(a); for (auto& s : sounds) { auto z = ix.find({s.group, s.audio}); s.audio = z == ix.end() ? -1 : z->second; } } else for (auto& s : sounds) s.audio = -1;
    logf("[datos] %d sprites, %d objetos, %d salas, %d bloques de codigo, %d nombres, %d con etiquetas\n", (int)sprites.size(), (int)objs.size(), (int)rooms.size(), (int)code.size(), (int)names.size(), (int)tags.size());
    return true;
}

void Game::parseRoom(RoomDef& r) {
    if (r.parsed) return;
    if (r.base >= 0) {   // copia: se rellena ahora, con los numeros de instancia que se le reservaron
        const RoomDef& b = rooms[r.base]; r.parsed = true; r.layers = b.layers; r.order = b.order; if (r.vacia) return; r.insts = b.insts; int id = r.id0;
        for (auto& i : r.insts) { int o = i.id; i.id = id++; for (auto& l : r.layers) for (int& q : l.insts) if (q == o) q = i.id; } return;
    }
    r.parsed = true; uint32_t p = r.off, ol = d.u(p + 48), ll = d.u(p + 88);
    for (uint32_t k = 0, c = d.u(ol); k < c; k++) { uint32_t q = d.u(ol + 4 + 4 * k); r.insts.push_back({(float)d.i(q), (float)d.i(q + 4), d.i(q + 8), d.i(q + 12), d.i(q + 16), d.f(q + 20), d.f(q + 24), d.f(q + 28), d.i(q + 32), d.u(q + 36), d.f(q + 40), d.i(q + 44)}); }
    for (uint32_t k = 0, c = d.u(ll); k < c; k++) {
        uint32_t q = d.u(ll + 4 + 4 * k); LayerDef l; l.name = d.s(d.u(q)); l.id = d.i(q + 4); l.type = d.i(q + 8); l.depth = d.i(q + 12); l.x = d.f(q + 16); l.y = d.f(q + 20); l.hs = d.f(q + 24); l.vs = d.f(q + 28); l.visible = d.i(q + 32);
        uint32_t e = q + 48 + 12 * d.u(q + 44);   // efecto de capa: activo, tipo, propiedades
        if (l.type == 2) for (uint32_t j = 0, m = d.u(e); j < m; j++) l.insts.push_back(d.i(e + 4 + 4 * j));
        else if (l.type == 1) { l.bg.visible = d.i(e); l.bg.sprite = d.i(e + 8); l.bg.htile = d.i(e + 12); l.bg.vtile = d.i(e + 16); l.bg.stretch = d.i(e + 20); l.bg.col = d.u(e + 24); l.bg.frame = d.f(e + 28); l.bg.spd = d.f(e + 32); l.bg.spdType = d.i(e + 36); }
        else if (l.type == 3) { uint32_t s = d.u(e + 4); for (uint32_t j = 0, m = d.u(s); j < m; j++) { uint32_t z = d.u(s + 4 + 4 * j); l.spr.push_back({d.i(z + 4), (float)d.i(z + 8), (float)d.i(z + 12), d.f(z + 16), d.f(z + 20), d.u(z + 24), d.f(z + 28), d.i(z + 32), d.f(z + 36), d.f(z + 40)}); } }
        r.layers.push_back(std::move(l));
    }
}

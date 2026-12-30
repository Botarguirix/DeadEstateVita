// Runner de PC (pruebas): SDL2 + OpenGL 2.1. Ventana de 960x540, la misma imagen que en la Vita.
//   derun datos partidas [--frames N] [--turbo] [--shot FRAME archivo.bmp] [--key FRAME TECLA] [--hold FRAME TECLA DURACION] [--pad FRAME BOTON DUR]
//         [--det SEMILLA] [--hash N] [--goto FRAME SALA] [--prof] [--verbose] [--gc]
#include "rt.h"
#include "audio.h"
#include "bot.h"
#include "gfx.h"
#include "mods.h"
#include <array>
#include <SDL.h>
#include <SDL_opengl.h>
#ifdef _WIN32
#include <direct.h>
#define MK(p) _mkdir(p)
#else
#include <sys/stat.h>
#define MK(p) mkdir(p, 0777)
#endif
extern bool gProf; extern std::unordered_map<int, std::pair<double, int>> gProfT; void warmShaders(); void logFlush();
#ifdef _WIN32
// DE_MUESTRA=desde,hasta: muestrea el hilo principal entre esos fotogramas y escribe direcciones y veces en work/muestra.txt (para addr2line)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
static volatile int gMst = 0; static HANDLE gMain; static std::map<std::pair<DWORD64, DWORD64>, int> gMh;
static DWORD WINAPI muestra(void*) { timeBeginPeriod(1); while (gMst < 2) { Sleep(1); if (gMst != 1) continue; CONTEXT c; c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER; DWORD64 ip = 0, q = 0; static const DWORD64 b = (DWORD64)GetModuleHandle(nullptr); const DWORD64 e = b + 0x400000; if (SuspendThread(gMain) == (DWORD)-1) continue; if (GetThreadContext(gMain, &c)) { ip = c.Rip; if (ip < b || ip >= e) for (DWORD64* r = (DWORD64*)c.Rsp, *l = r + 120; r < l; r++) if (*r > b + 0x1000 && *r < e) { q = *r; break; } } ResumeThread(gMain); if (ip) gMh[{ip, q}]++; } return 0; }
static void muestraFin() { gMst = 2; Sleep(20); DWORD64 b = (DWORD64)GetModuleHandle(nullptr); FILE* f = std::fopen("work/muestra.txt", "w"); if (!f) return; for (auto& p : gMh) { HMODULE m = nullptr; char nm[260] = "-"; if (p.first.second && GetModuleHandleExA(6, (LPCSTR)p.first.first, &m)) GetModuleFileNameA(m, nm, 260); const char* z = std::strrchr(nm, 92); std::fprintf(f, "%llx %d %s\n", (unsigned long long)((p.first.second ? p.first.second - 1 : p.first.first) - b), p.second, p.first.second ? (z ? z + 1 : nm) : "-"); } std::fclose(f); }
#endif
#ifdef _WIN32
// al fallar, direcciones relativas al ejecutable (addr2line -e derun.exe -f -C 0x140000000+X)
extern std::string vmStack();
static volatile long gLatidoPc = 0;   // fotograma en curso; el vigilante avisa si deja de avanzar
static DWORD WINAPI vigila(void*) { long u = -1; int q = 0; for (;;) { Sleep(1000); if (gLatidoPc != u) { u = gLatidoPc; q = 0; } else if (u > 0 && ++q == 15) { std::printf("[colgado] f%ld scripts %s\n", u, vmStack().c_str()); std::fflush(stdout); ExitProcess(97); } } }
static LONG WINAPI caida(EXCEPTION_POINTERS* e) { const DWORD64 b = (DWORD64)GetModuleHandle(nullptr); void* p[40]; const int n = RtlCaptureStackBackTrace(0, 40, p, nullptr); std::printf("[caida] codigo %08lx en %llx\n[caida] pila", e->ExceptionRecord->ExceptionCode, (unsigned long long)((DWORD64)e->ExceptionRecord->ExceptionAddress - b)); for (int k = 0; k < n; k++) std::printf(" %llx", (unsigned long long)((DWORD64)p[k] - b)); std::printf("\n[caida] rax %llx rbx %lld", e->ContextRecord->Rax, (long long)(int)e->ContextRecord->Rbx); std::printf("\n[caida] scripts %s\n", vmStack().c_str()); std::fflush(stdout); return EXCEPTION_EXECUTE_HANDLER; }
#endif
static int mapKey(SDL_Keycode k) {
    if (k >= SDLK_a && k <= SDLK_z) return 'A' + (k - SDLK_a); if (k >= SDLK_0 && k <= SDLK_9) return '0' + (k - SDLK_0); if (k >= SDLK_F1 && k <= SDLK_F12) return 112 + (k - SDLK_F1);
    switch (k) { case SDLK_LEFT: return 37; case SDLK_UP: return 38; case SDLK_RIGHT: return 39; case SDLK_DOWN: return 40; case SDLK_ESCAPE: return 27; case SDLK_RETURN: return 13; case SDLK_SPACE: return 32; case SDLK_BACKSPACE: return 8; case SDLK_TAB: return 9; case SDLK_LSHIFT: case SDLK_RSHIFT: return 16; case SDLK_LCTRL: case SDLK_RCTRL: return 17; case SDLK_LALT: return 18; } return -1; }
static void audioCb(void*, Uint8* s, int len) { audio::mix((int16_t*)s, len / 4); }
static void grab(std::vector<uint8_t>& px) { px.resize(960 * 540 * 3); glPixelStorei(GL_PACK_ALIGNMENT, 1); glReadPixels(0, 0, 960, 540, GL_BGR, GL_UNSIGNED_BYTE, px.data()); }
static void saveBmp(const std::string& path) { std::vector<uint8_t> px; grab(px); FILE* f = std::fopen(path.c_str(), "wb"); if (!f) return; uint32_t n = 960 * 540 * 3; uint8_t h[54] = {'B', 'M'}; auto put = [&](int o, uint32_t v) { std::memcpy(h + o, &v, 4); }; put(2, 54 + n); put(10, 54); put(14, 40); put(18, 960); put(22, 540); h[26] = 1; h[28] = 24; put(34, n); std::fwrite(h, 1, 54, f); std::fwrite(px.data(), 1, n, f); std::fclose(f); }
int main(int argc, char** argv) {
    if (argc < 3) { std::printf("uso: derun datos partidas [opciones]\n"); return 2; }
    #ifdef _WIN32
    SetUnhandledExceptionFilter(caida); CreateThread(nullptr, 0, vigila, nullptr, 0, nullptr);
#endif
    G.cfg.data = argv[1]; G.cfg.save = argv[2]; MK(argv[2]); int frames = -1, hashN = 0, dump = -1, bot = -1; std::string ver; std::vector<std::array<int, 3>> ejes; bool turbo = false, prof = false; struct Ev { int f, tipo, k; bool on; }; std::vector<Ev> evs; std::vector<std::pair<int, std::string>> shots, gos, pons;
    for (int i = 3; i < argc; i++) { std::string o = argv[i]; auto nx = [&] { return i + 1 < argc ? argv[++i] : (char*)"0"; };
        if (o == "--frames") frames = std::atoi(nx()); else if (o == "--turbo") turbo = true; else if (o == "--prof") prof = gProf = true; else if (o == "--verbose") G.cfg.verbose = true; else if (o == "--det") G.cfg.seed = std::atoi(nx()); else if (o == "--hash") hashN = std::atoi(nx());
        else if (o == "--shot") { int f = std::atoi(nx()); shots.push_back({f, nx()}); } else if (o == "--goto") { int f = std::atoi(nx()); gos.push_back({f, nx()}); }
        else if (o == "--key") { int f = std::atoi(nx()), k = std::atoi(nx()); evs.push_back({f, 0, k, true}); evs.push_back({f + 6, 0, k, false}); } else if (o == "--hold" || o == "--pad") { int f = std::atoi(nx()), k = std::atoi(nx()), d = std::atoi(nx()); int t = o == "--pad"; evs.push_back({f, t, k, true}); evs.push_back({f + d, t, k, false}); if (t) G.in.pad = true; }
        else if (o == "--eje") { int f = std::atoi(nx()), k = std::atoi(nx()), v = std::atoi(nx()), d = std::atoi(nx()); ejes.push_back({f, k, v}); ejes.push_back({f + d, k, 0}); G.in.pad = true; } else if (o == "--bot") { bot = std::atoi(nx()); G.in.pad = true; } else if (o == "--dump") dump = std::atoi(nx()); else if (o == "--ver") { ver = nx(); } else if (o == "--mando") G.in.pad = true; else if (o == "--pon") { int f = std::atoi(nx()); pons.push_back({f, nx()}); } }
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER)) { std::printf("SDL: %s\n", SDL_GetError()); return 1; }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1); SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    gfx::gSinCulling = std::getenv("DE_SINCULLING") != nullptr; gfx::gSinZona = std::getenv("DE_SINZONA") != nullptr; gfx::gZonaGeo = std::getenv("DE_ZONAGEO") != nullptr;
    const int pant = std::getenv("DE_PANTALLA") ? std::atoi(std::getenv("DE_PANTALLA")) : 0; for (int k = 0; k < SDL_GetNumVideoDisplays(); k++) { SDL_Rect r{}; SDL_GetDisplayBounds(k, &r); std::printf("[pc] pantalla %d %s %d,%d %dx%d\n", k, SDL_GetDisplayName(k), r.x, r.y, r.w, r.h); }
    SDL_Window* win = SDL_CreateWindow("Dead Estate (PC, pruebas)", SDL_WINDOWPOS_CENTERED_DISPLAY(pant), SDL_WINDOWPOS_CENTERED_DISPLAY(pant), 960, 540, SDL_WINDOW_OPENGL); SDL_GLContext ctx = win ? SDL_GL_CreateContext(win) : nullptr; if (!ctx) { std::printf("GL: %s\n", SDL_GetError()); return 1; } SDL_GL_SetSwapInterval(turbo ? 0 : 1);
    std::printf("[pc] GL: %s | %s\n", (const char*)glGetString(GL_RENDERER), (const char*)glGetString(GL_VERSION));
    if (const char* n = std::getenv("DE_DESTINOS")) { gfx::gFbosMax = std::max(4, std::atoi(n)); }   // tope pequeno para forzar los cambios de destino
    std::string err; double t0 = nowMs(); if (!G.load(err)) { std::printf("error: %s\n", err.c_str()); return 1; }
    gfx::gLogHook = [](const char* m) { logf("%s", m); }; gfx::init(G.cfg.data + "/tex", 512u << 20); for (size_t k = 0; k < G.pageSize.size(); k++) gfx::setPageSize((int)k, G.pageSize[k].first, G.pageSize[k].second); gfx::setScreen(960, 540, 960, 540); gfx::flushLog();
    audio::init(); SDL_AudioDeviceID dev = 0; if (!turbo) { SDL_AudioSpec w{}, h{}; w.freq = audio::kRate; w.format = AUDIO_S16SYS; w.channels = 2; w.samples = 1024; w.callback = audioCb; dev = SDL_OpenAudioDevice(nullptr, 0, &w, &h, 0); if (dev) SDL_PauseAudioDevice(dev, 0); }
    { const char* d = std::getenv("DE_FUENTES"); mods::init({d ? d : "motor/vita/fuentes", std::string(argv[2]) + "/fuentes"}, std::string(argv[2]) + "/mods.ini"); }
    bool menu = false; std::vector<int16_t> mud(1470); if (std::getenv("DE_ICONOS")) { extern void iconosVita(); iconosVita(); } G.start(); logf("[pc] arranque %.0f ms\n", nowMs() - t0); bool quit = false; bool cur[256] = {}, gp[16] = {}, mb[4] = {}; SDL_GameController* pad = nullptr; double tS = 0, tD = 0, peor = 0, sig = nowMs(); int cuenta = 0;
    int m0 = -1, m1 = -1; if (const char* z = std::getenv("DE_MUESTRA")) { std::sscanf(z, "%d,%d", &m0, &m1); DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &gMain, 0, FALSE, DUPLICATE_SAME_ACCESS); CreateThread(nullptr, 0, muestra, nullptr, 0, nullptr); }
    for (int f = 0; !quit && (frames < 0 || f < frames); f++) {
#ifdef VMSTAT
        { extern bool vmStatOn; extern void vmStatOut(int); if (f == 2700) vmStatOn = true; if (f == frames - 1) vmStatOut(f - 2700); }
#endif
        if (const char* q = std::getenv("DE_ENEMIGOS")) { extern void pruebaCrea(const std::string&, int); extern void pruebaVida(); if (f > 2000) pruebaVida(); if (f >= 2600 && f % 600 == 200) { std::string l = q; for (size_t a = 0; a < l.size();) { size_t b = l.find(',', a); if (b == std::string::npos) b = l.size(); pruebaCrea(l.substr(a, b - a), 2); a = b + 1; } } }
        if (const char* zn = std::getenv("DE_NATIVAS")) { extern bool gNat; extern void natOut(int); static int n0 = std::atoi(zn); if (f == n0) gNat = true; static int dn = std::getenv("DE_NATN") ? std::atoi(std::getenv("DE_NATN")) : 2000; if (f == n0 + dn) { natOut(dn); gNat = false; } }
        if (f == m0) gMst = 1; if (f == m1) muestraFin();
        SDL_Event e; G.in.wheel = 0;
        while (SDL_PollEvent(&e)) { if (e.type == SDL_QUIT) quit = true; else if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) { int k = mapKey(e.key.keysym.sym); if (e.key.keysym.sym == SDLK_F10) quit = true; if (k >= 0) { cur[k] = e.type == SDL_KEYDOWN; if (cur[k]) G.in.lastKey = k; } } else if (e.type == SDL_MOUSEMOTION) { G.in.mx = e.motion.x; G.in.my = e.motion.y; } else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) { int b = e.button.button == 1 ? 1 : e.button.button == 3 ? 2 : 3; mb[b] = e.type == SDL_MOUSEBUTTONDOWN; } else if (e.type == SDL_MOUSEWHEEL) G.in.wheel = e.wheel.y; else if (e.type == SDL_CONTROLLERDEVICEADDED && !pad) { pad = SDL_GameControllerOpen(e.cdevice.which); G.in.pad = pad != nullptr; } }
        if (pad) { static const int m[16] = {SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, -1, -2, SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_LEFTSTICK, SDL_CONTROLLER_BUTTON_RIGHTSTICK, SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT}; for (int k = 0; k < 16; k++) gp[k] = m[k] >= 0 ? SDL_GameControllerGetButton(pad, (SDL_GameControllerButton)m[k]) : SDL_GameControllerGetAxis(pad, m[k] == -1 ? SDL_CONTROLLER_AXIS_TRIGGERLEFT : SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 8000; for (int k = 0; k < 4; k++) G.in.ax[k] = SDL_GameControllerGetAxis(pad, (SDL_GameControllerAxis)k) / 32767.f; }
        for (auto& v : evs) if (v.f == f) { if (v.tipo) gp[v.k & 15] = v.on; else { cur[v.k & 255] = v.on; if (v.on) G.in.lastKey = v.k; } }
        for (auto& v : ejes) if (v[0] == f) G.in.ax[v[1] & 3] = v[2] / 100.f;
        if (bot >= 0 && f >= bot) botStep(f, gp);
        for (int k = 0; k < 256; k++) { G.in.keyP[k] = cur[k] && !G.in.key[k]; G.in.keyR[k] = !cur[k] && G.in.key[k]; G.in.key[k] = cur[k]; } bool gm[16]; for (int k = 0; k < 16; k++) gm[k] = gp[k]; menu = mods::entrada(gm); for (int k = 0; k < 16; k++) { G.in.gpP[k] = gm[k] && !G.in.gp[k]; G.in.gpR[k] = !gm[k] && G.in.gp[k]; G.in.gp[k] = gm[k]; } for (int k = 1; k < 4; k++) { G.in.mbP[k] = mb[k] && !G.in.mb[k]; G.in.mbR[k] = !mb[k] && G.in.mb[k]; G.in.mb[k] = mb[k]; }
        for (auto& g : pons) if (g.first == f) { extern void pruebaPon(const std::string&); pruebaPon(g.second); }
        for (auto& g : gos) if (g.first == f) { auto it = G.assetIdx.find(g.second); if (it != G.assetIdx.end()) G.gotoRoom(it->second); else logf("[pc] sala %s no existe\n", g.second.c_str()); }
        #ifdef _WIN32
        gLatidoPc = f;
#endif
        if (turbo && gMst != 1) audio::mix(mud.data(), 735), [&] { static const char* w = std::getenv("DE_WAV"); static FILE* h = w ? std::fopen(w, "wb") : nullptr; if (h) std::fwrite(mud.data(), 2, 1470, h); if (w && f % 300 == 299) logf("[sonido] f%d %s\n", f, audio::resumen().c_str()); }(); double a = nowMs(); if (!menu && !G.step()) break; double b = nowMs(); { static const char* tz = std::getenv("DE_TRAZA"); gfx::gTraza = tz && std::atoi(tz) == f; if (tz) gfx::setDiscard(f < std::atoi(tz) - 12); } gfx::beginFrame(); if (menu) mods::dibuja(G.cfg.w, G.cfg.h); else G.draw(); gfx::endFrame(); double c = nowMs(); tS += b - a; tD += c - b; peor = std::max(peor, c - a); cuenta++;
        for (auto& s : shots) if (s.first == f) saveBmp(s.second);
        if (hashN && f % hashN == 0) { std::vector<uint8_t> px; grab(px); uint64_t h = 1469598103934665603ull; for (uint8_t v : px) h = (h ^ v) * 1099511628211ull; uint64_t l = 1469598103934665603ull; const char* sin = std::getenv("DE_HUELLA_SIN"); for (Inst* i : G.insts) if (!sin || G.objs[i->object].name != sin) for (float v : {i->x, i->y, i->img, (float)i->object}) { uint32_t u; std::memcpy(&u, &v, 4); l = (l ^ u) * 1099511628211ull; } std::printf("[huella] %d %016llx %016llx\n", f, (unsigned long long)l, (unsigned long long)h); }
        if (f == dump) { extern void gcCenso(); gcCenso(); int k = 0; for (Inst* i : G.insts) if (k++ < 400) { std::printf("[inst] %d %s x%.2f y%.2f spr %s img %.2f esc %.2f,%.2f ang %.1f alfa %.2f prof %g capa %d %s%s\n", i->id, G.objs[i->object].name.c_str(), i->x, i->y, i->sprite >= 0 ? G.sprites[i->sprite].name.c_str() : "-", i->img, i->xs, i->ys, i->ang, i->alpha, i->depth, i->layer, i->visible ? "" : "oculta ", i->active ? "" : "inactiva"); if (G.objs[i->object].name == ver) for (size_t j = 0; j < i->f.size(); j++) if (i->f[j].t != V_UNSET) std::printf("    .%s = %s\n", G.names[i->lay->ids[j]].c_str(), i->f[j].str().substr(0, 160).c_str()); } }
        if (cuenta == 300) { logf("[perf] frame %d: logica %.2f ms, dibujo %.2f ms, peor %.1f, instancias %d\n", f, tS / cuenta, tD / cuenta, peor, (int)G.insts.size()); tS = tD = peor = 0; cuenta = 0; }
        SDL_GL_SwapWindow(win); if (!turbo) { sig += 1000 / G.gameSpeed; double q = sig - nowMs(); if (q > 1) SDL_Delay((Uint32)q); else if (q < -100) sig = nowMs(); }
    }
    if (prof) { std::vector<std::pair<double, int>> v; for (auto& p : gProfT) v.push_back({p.second.first, p.first}); std::sort(v.rbegin(), v.rend()); for (size_t k = 0; k < v.size() && k < 25; k++) std::printf("%9.1f ms %7d  %s\n", v[k].first, gProfT[v[k].second].second, G.code[v[k].second].name); }
    if (std::getenv("DE_MEMORIA")) { extern void censoMemoria(); censoMemoria(); }
    if (std::getenv("DE_PREPARA")) { extern int preparaCodigo(double); double t = nowMs(); preparaCodigo(1e9); size_t b = 0, n = 0; for (auto& c : G.code) { b += c.ins.capacity() * sizeof(Ins); n += c.decoded; } std::printf("[prepara] %d codigos, %.0f ms, %d KB\n", (int)n, nowMs() - t, (int)(b >> 10)); }
    if (std::getenv("DE_SUELOS")) { void sprDrawId(int, double, float, float, float, float, float, uint32_t, float); int h = gfx::surfaceCreate(512, 512); for (size_t k = 0; k < G.sprites.size(); k++) { auto& q = G.sprites[k]; if (!q.alive || q.name.size() < 5 || q.name.find("Floor") == std::string::npos) continue; gfx::surfaceSetTarget(h); gfx::clearAlpha(0, 0); sprDrawId((int)k, 0, q.ox, q.oy, 1, 1, 0, 0xFFFFFF, 1); gfx::surfaceResetTarget(); std::printf("[suelo] %s %06x %06x\n", q.name.c_str(), (unsigned)gfx::surfaceGetPixel(h, 0, 0) & 0xFFFFFF, (unsigned)gfx::surfaceGetPixel(h, 0, 1) & 0xFFFFFF); } }
    if (const char* q = std::getenv("DE_PAGINAS")) gfx::usadas(q);
    logFlush(); if (dev) SDL_CloseAudioDevice(dev); std::fflush(stdout); std::_Exit(0);
}

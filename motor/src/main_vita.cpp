// Plataforma PS Vita: vitaGL, SceCtrl, SceTouch y SceAudioOut (piezas de los ports anteriores de _VitaComun).
//   ux0:data/deadestate/datos/  game.dat, tex/, audio/   (los genera deconv en el PC a partir de tu copia de Steam)
//   ux0:data/deadestate/save/   partidas, dead.log y boot.txt (el paquete de pruebas usa save_pruebas/, con guion.txt)
// Mando del juego: Cruz, Circulo, Cuadrado y Triangulo = caras; L y R = gatillos (L2/R2); Select y Start.
// Pantalla tactil o panel trasero: mitad izquierda = L1 (especial), mitad derecha = R1 (reciclar).
#include "video.h"
#include "rt.h"
#include "audio.h"
#include "mods.h"
#include <psp2/kernel/sysmem.h>
#include <psp2/pvf.h>
#ifdef DE_PRUEBAS
#include "bot.h"
#endif
#include "gfx.h"
extern bool gNat; void natOut(int); extern bool gProf; extern std::unordered_map<int, std::pair<double, int>> gProfT;
#include <malloc.h>
#include <psp2/audioout.h>
#include <psp2/ctrl.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/message_dialog.h>
#include <psp2/power.h>
#include <psp2/touch.h>
#include <vitaGL.h>

int _newlib_heap_size_user = 120 * 1024 * 1024;
unsigned int sceUserMainThreadStackSize = 4 * 1024 * 1024;   // GML anidado
extern "C" int sceAppMgrGrowMemory(unsigned int size, int killMiniApps);   // lo habilita el plugin DMR
void logFlush();
static const char* kRoot = "ux0:data/deadestate";
#ifdef DE_PRUEBAS   // paquete de pruebas (cmake -DDE_PRUEBAS=ON): guiones y partidas en su propia carpeta; el paquete para jugar no lleva nada automatico
#define SAVE "/save_pruebas"
#else
#define SAVE "/save"
#endif

// fopen no es seguro entre hilos en este SDK (__sfp sin candado): --wrap=__sfp
static SceKernelLwMutexWork gSfpMx; static bool gSfpOk = false;
__attribute__((constructor(101))) static void sfpIni() { gSfpOk = sceKernelCreateLwMutex(&gSfpMx, "de_sfp", 2, 0, nullptr) >= 0; }
extern "C" void* __real___sfp(void* r);
extern "C" void* __wrap___sfp(void* r) { if (gSfpOk) sceKernelLockLwMutex(&gSfpMx, 1, nullptr); void* f = __real___sfp(r); if (gSfpOk) sceKernelUnlockLwMutex(&gSfpMx, 1); return f; }

// vitaGL no mira los errores de GXM. Si no se puede crear un destino de dibujo, no se abre la escena, sceGxmReserve* falla y vitaGL escribe las
// esquinas (+-1.0) y matrices en un puntero sin iniciar: memoria ajena rota o cierre en vglSetUniformData. Aqui se anota el error, se reintenta con
// menos aperturas por fotograma y, si aun asi no hay sitio, se escribe en un bufer propio.
#include <psp2/gxm.h>
namespace gfx { extern int gEscenas; }
static int gRtVivos = 0, gGxmAvisos = 0; alignas(16) static uint8_t gBasura[16384];
#define GXMLOG(...) do { if (gGxmAvisos < 60) { gGxmAvisos++; logf(__VA_ARGS__); } } while (0)
static int gGxmBuenos = 0; static SceGxmRenderTarget *volatile gRtAbierto = nullptr, *volatile gRtPend = nullptr;   // destino con la escena abierta, y el que espera a que se cierre para destruirlo
struct Esc { unsigned w = 0, h = 0, dib = 0, ind = 0, us = 0; bool prof = false; void* dat = nullptr; }; static Esc gEsc[64]; static volatile int gEscN = 0; static volatile bool gMideEsc = false;   // guion "escenas FRAME x"
extern "C" {
int __real_sceGxmReserveVertexDefaultUniformBuffer(SceGxmContext*, void**); int __real_sceGxmReserveFragmentDefaultUniformBuffer(SceGxmContext*, void**);
int __real_sceGxmCreateRenderTarget(const SceGxmRenderTargetParams*, SceGxmRenderTarget**); int __real_sceGxmDestroyRenderTarget(SceGxmRenderTarget*);
int __real_sceGxmBeginScene(SceGxmContext*, unsigned, const SceGxmRenderTarget*, const SceGxmValidRegion*, SceGxmSyncObject*, SceGxmSyncObject*, const SceGxmColorSurface*, const SceGxmDepthStencilSurface*);
int __wrap_sceGxmReserveVertexDefaultUniformBuffer(SceGxmContext* c, void** b) { int r = __real_sceGxmReserveVertexDefaultUniformBuffer(c, b); if (r < 0) { *b = gBasura; GXMLOG("[gxm] uniformes de vertices: 0x%08x\n", r); } return r; }
int __wrap_sceGxmReserveFragmentDefaultUniformBuffer(SceGxmContext* c, void** b) { int r = __real_sceGxmReserveFragmentDefaultUniformBuffer(c, b); if (r < 0) { *b = gBasura; GXMLOG("[gxm] uniformes de fragmentos: 0x%08x\n", r); } return r; }
int __wrap_sceGxmCreateRenderTarget(const SceGxmRenderTargetParams* p, SceGxmRenderTarget** t) {
    SceGxmRenderTargetParams q = *p; if (gfx::gEscenas > 0) q.scenesPerFrame = (uint16_t)gfx::gEscenas; int r = __real_sceGxmCreateRenderTarget(&q, t);
    while (r < 0 && q.scenesPerFrame > 1) { GXMLOG("[gxm] destino %dx%d con %d escenas: 0x%08x (%d vivos)\n", q.width, q.height, q.scenesPerFrame, r, gRtVivos); q.scenesPerFrame /= 2; r = __real_sceGxmCreateRenderTarget(&q, t); }
    if (r >= 0) { gRtVivos++; if (gGxmBuenos++ >= 60) return r; logf("[gxm] destino %dx%d, %d escenas (%d vivos)\n", q.width, q.height, q.scenesPerFrame, gRtVivos); return r; } GXMLOG("[gxm] destino %dx%d, %d escenas: 0x%08x (%d vivos)\n", q.width, q.height, q.scenesPerFrame, r, gRtVivos); return r; }
int __wrap_sceGxmDestroyRenderTarget(SceGxmRenderTarget* t) { if (t && t == gRtAbierto && !gRtPend) { gRtPend = t; return 0; } int r = __real_sceGxmDestroyRenderTarget(t); if (r >= 0) gRtVivos--; else GXMLOG("[gxm] destruir destino: 0x%08x\n", r); return r; }
int __wrap_sceGxmBeginScene(SceGxmContext* c, unsigned f, const SceGxmRenderTarget* t, const SceGxmValidRegion* v, SceGxmSyncObject* a, SceGxmSyncObject* b, const SceGxmColorSurface* s, const SceGxmDepthStencilSurface* d) { if (SceGxmRenderTarget* q = gRtPend; q && q != t) { gRtPend = nullptr; sceGxmFinish(c); if (__real_sceGxmDestroyRenderTarget(q) >= 0) gRtVivos--; } int r = __real_sceGxmBeginScene(c, f, t, v, a, b, s, d); if (r >= 0) gRtAbierto = const_cast<SceGxmRenderTarget*>(t); if (r < 0) GXMLOG("[gxm] abrir escena: 0x%08x\n", r);
    if (gMideEsc && gEscN < 64) { Esc& e = gEsc[gEscN]; e = Esc(); if (s) { e.dat = sceGxmColorSurfaceGetData(s); SceGxmColorSurface q = *s; unsigned x0, y0, x1, y1; sceGxmColorSurfaceGetClip(&q, &x0, &y0, &x1, &y1); e.w = x1 + 1; e.h = y1 + 1; } e.prof = d != nullptr; }
    return r; }
int __real_sceGxmDraw(SceGxmContext*, SceGxmPrimitiveType, SceGxmIndexFormat, const void*, unsigned);
int __wrap_sceGxmDraw(SceGxmContext* c, SceGxmPrimitiveType p, SceGxmIndexFormat f, const void* i, unsigned n) { if (gMideEsc && gEscN < 64) { gEsc[gEscN].dib++; gEsc[gEscN].ind += n; } return __real_sceGxmDraw(c, p, f, i, n); }
int __real_sceGxmEndScene(SceGxmContext*, const SceGxmNotification*, const SceGxmNotification*);
int __wrap_sceGxmEndScene(SceGxmContext* c, const SceGxmNotification* v, const SceGxmNotification* f) {   // medidor: cada escena por separado, esperando a la GPU
    gRtAbierto = nullptr; if (!gMideEsc) return __real_sceGxmEndScene(c, v, f); unsigned a = sceKernelGetProcessTimeLow(); int r = __real_sceGxmEndScene(c, v, f); sceGxmFinish(c); if (gEscN < 64) gEsc[gEscN++].us = sceKernelGetProcessTimeLow() - a; return r; }
}

static uint64_t gBootT0 = 0;
static void bootMark(const char* s) { uint64_t t = sceKernelGetProcessTimeWide(); if (!gBootT0) gBootT0 = t; char b[96]; int n = std::snprintf(b, sizeof b, "%s %u ms\n", s, (unsigned)((t - gBootT0) / 1000)); SceUID f = sceIoOpen("ux0:data/deadestate" SAVE "/boot.txt", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0666); if (f >= 0) { sceIoWrite(f, b, n); sceIoClose(f); } }

// ---- sonido: un hilo mezcla por adelantado y otro solo entrega
static const int kGrain = 1024, kBloques = 5; static int16_t gSon[kBloques][kGrain * 2]; static SceUID gLibre = -1, gListo = -1; static volatile unsigned gCortes = 0, gMezclaMax = 0;
static int mixThread(SceSize, void*) { for (int w = 0;; w = (w + 1) % kBloques) { sceKernelWaitSema(gLibre, 1, nullptr); uint64_t t = sceKernelGetProcessTimeWide(); audio::mix(gSon[w], kGrain); unsigned u = (unsigned)(sceKernelGetProcessTimeWide() - t); if (u > gMezclaMax) gMezclaMax = u; sceKernelSignalSema(gListo, 1); } return 0; }
static int outThread(SceSize, void*) {
    int port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, kGrain, audio::kRate, SCE_AUDIO_OUT_MODE_STEREO); if (port < 0) { logf("[sonido] sin puerto %08X\n", port); return 0; }
    int vol[2] = {SCE_AUDIO_VOLUME_0DB, SCE_AUDIO_VOLUME_0DB}; sceAudioOutSetVolume(port, (SceAudioOutChannelFlag)(SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH), vol); bool antes = false;
    for (int r = 0;; r = (r + 1) % kBloques) { if (sceKernelPollSema(gListo, 1) < 0) { if (antes) gCortes++; sceKernelWaitSema(gListo, 1, nullptr); } sceAudioOutOutput(port, gSon[r]); if (antes) sceKernelSignalSema(gLibre, 1); antes = true; }
    return 0;
}
static int logThread(SceSize, void*) { for (;;) { sceKernelDelayThread(2000000); logFlush(); } return 0; }
// Vigilante: si el juego deja de avanzar 4 s, apunta que hace cada hilo (hasta 3 veces). Duerme casi siempre.
namespace gfx { int colaEstado(char* b, size_t n); } std::string vmStack(); static volatile int gLatido = 0, gFaseV = 0; static SceUID gPrincipal = -1;
static int vigilante(SceSize, void*) {
    int ult = -1, quieto = 0, av = 0; for (;;) { sceKernelDelayThread(1000000); if (gLatido != ult || !gLatido) { ult = gLatido; quieto = 0; continue; } if (++quieto < 4 || quieto % 4 || av >= 3) continue; av++;
        char q[160]; const SceUID gl = gfx::colaEstado(q, sizeof q); auto est = [](const char* n, SceUID id) { SceKernelThreadInfo t{}; t.size = sizeof t; const int r = sceKernelGetThreadInfo(id, &t); logf("[colgado] hilo %s: %x estado %d espera %d en %x\n", n, r, (int)t.status, (int)t.waitType, (unsigned)t.waitId); };
        logf("[colgado] f%d fase %d, %d s | %s\n", ult, gFaseV, quieto, q); est("juego", gPrincipal); est("gl", gl); logFlush(); logf("[colgado] pila: %s\n", vmStack().c_str()); logFlush(); }
    return 0;
}
// Letras del sistema (scePvf) para el menu MODS. Se leen de la consola: el VPK no lleva esos archivos.
static ScePvfPointer pvfPide(ScePvfPointer, ScePvfU32 n) { return std::malloc(n); }
static ScePvfPointer pvfCambia(ScePvfPointer, ScePvfPointer p, ScePvfU32 n) { return std::realloc(p, n); }
static void pvfSuelta(ScePvfPointer, ScePvfPointer p) { std::free(p); }
static bool letraSistema(int estilo, int alto, uint32_t c, std::vector<uint8_t>& alfa, int& w, int& h, int& x, int& y, float& av) {
    static ScePvfLibId lib = nullptr; static ScePvfFontId f = nullptr; static int puesto = 0, medida = 0;
    if (!lib) { ScePvfInitRec ini{}; ini.maxNumFonts = 2; ini.allocFunc = pvfPide; ini.reallocFunc = pvfCambia; ini.freeFunc = pvfSuelta; ScePvfError err = 0; lib = scePvfNewLib(&ini, &err); if (!lib) return false; scePvfSetResolution(lib, 72.f, 72.f); }
    if (puesto != estilo) {
        if (f) { scePvfClose(f); f = nullptr; }
        ScePvfFontStyleInfo st{}; st.languageCode = SCE_PVF_LANGUAGE_LATIN; st.familyCode = estilo == 4 ? SCE_PVF_FAMILY_SERIF : SCE_PVF_FAMILY_SANSERIF; st.style = estilo == 1 ? SCE_PVF_STYLE_BOLD : estilo == 3 ? SCE_PVF_STYLE_NARROW : SCE_PVF_STYLE_REGULAR;
        ScePvfError err = 0; const ScePvfFontIndex idx = scePvfFindOptimumFont(lib, &st, &err);
        if (idx >= 0) f = scePvfOpen(lib, idx, SCE_PVF_FILEBASEDSTREAM, &err);
        if (!f) f = scePvfOpenDefaultLatinFontOnSharedMemory(lib, &err);
        if (!f) { logf("[fuente] sistema %d: 0x%08X\n", estilo, (unsigned)err); return false; }
        puesto = estilo; medida = 0;
    }
    if (medida != alto) {   // tamano con el que la H mide 'alto'
        float px = alto * 1.4f; scePvfSetCharSize(f, px, px); ScePvfCharInfo ci{};
        if (scePvfGetCharInfo(f, 'H', &ci) >= 0 && ci.glyphMetrics.height64 > 0) px *= alto * 64.f / ci.glyphMetrics.height64;
        scePvfSetCharSize(f, px, px); medida = alto;
    }
    if (c != 32 && !scePvfIsElement(f, (ScePvfCharCode)c)) return false;
    ScePvfCharInfo ci{}; if (scePvfGetCharInfo(f, (ScePvfCharCode)c, &ci) < 0) return false;
    const ScePvfIGlyphMetricsInfo& m = ci.glyphMetrics; av = m.horizontalAdvance64 / 64.f;
    const int izq = (int)std::floor(m.horizontalBearingX64 / 64.f) - 1, arriba = (int)std::ceil(m.horizontalBearingY64 / 64.f) + 1;
    w = (int)std::ceil(m.width64 / 64.f) + 3; h = (int)std::ceil(m.height64 / 64.f) + 3; if (c == 32 || m.width64 == 0 || m.height64 == 0) w = h = 0;
    if (w > 128 || h > 128) return false;
    x = izq; y = -arriba; alfa.assign((size_t)(w * h), 0);
    if (w > 0) { ScePvfUserImageBufferRec ib{}; ib.pixelFormat = SCE_PVF_USERIMAGE_DIRECT8; ib.xPos64 = -izq * 64; ib.yPos64 = arriba * 64; ib.rect.width = (ScePvfU16)w; ib.rect.height = (ScePvfU16)h; ib.bytesPerLine = (ScePvfU16)w; ib.buffer = alfa.data();
        if (scePvfGetCharGlyphImage(f, (ScePvfCharCode)c, &ib) < 0) return false; }
    return true;
}
static void hilo(const char* n, SceKernelThreadEntry f, int pri, int cpu) { SceUID t = sceKernelCreateThread(n, f, pri, 0x10000, 0, cpu, nullptr); if (t >= 0) sceKernelStartThread(t, 0, nullptr); }

static void showError(const std::string& m) {
    SceMsgDialogUserMessageParam u{}; u.buttonType = SCE_MSG_DIALOG_BUTTON_TYPE_OK; u.msg = (const SceChar8*)m.c_str(); SceMsgDialogParam p; sceMsgDialogParamInit(&p); p.mode = SCE_MSG_DIALOG_MODE_USER_MSG; p.userMsgParam = &u;
    if (sceMsgDialogInit(&p) < 0) return; while (sceMsgDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_RUNNING) { glClearColor(0.05f, 0.05f, 0.1f, 1); glClear(GL_COLOR_BUFFER_BIT); vglSwapBuffers(GL_TRUE); } sceMsgDialogTerm();
}
static int gArm = 0;
static void relojes() { if (scePowerSetArmClockFrequency(500) < 0) scePowerSetArmClockFrequency(444); scePowerSetBusClockFrequency(222); scePowerSetGpuClockFrequency(222); scePowerSetGpuXbarClockFrequency(166); gArm = scePowerGetArmClockFrequency(); }

int main() {
    sceIoMkdir("ux0:data", 0777); sceIoMkdir(kRoot, 0777); std::string root = kRoot, save = root + SAVE; sceIoMkdir(save.c_str(), 0777);
    { SceUID f = sceIoOpen((save + "/boot.txt").c_str(), SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666); if (f >= 0) sceIoClose(f); } bootMark("main");
    { uint32_t f; __asm__ volatile("vmrs %0, fpscr" : "=r"(f)); f &= ~((1u << 24) | (1u << 25)); __asm__ volatile("vmsr fpscr, %0" :: "r"(f)); }   // IEEE completo, como en PC
    relojes(); int extra = 0; for (int mb = 128; mb >= 16; mb /= 2) if (sceAppMgrGrowMemory((unsigned)mb << 20, 1) >= 0) { extra = mb; break; }
    sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(), SCE_KERNEL_CPU_MASK_USER_0); bootMark(extra ? "dmr ok" : "dmr no");
    vglSetupRenderTargetScenesNum(3, 4);   /* la superficie del juego lleva 8: ver __wrap_sceGxmCreateRenderTarget */ { SceKernelFreeMemorySizeInfo mi{}; mi.size = sizeof mi; sceKernelGetFreeMemorySize(&mi);   /* la memoria contigua queda libre (y 16 MB de video): la necesita el decodificador de los videos */ vglInitWithCustomThreshold(0, 960, 544, 16 * 1024 * 1024, 16 * 1024 * 1024, mi.size_phycont, 0, SCE_GXM_MULTISAMPLE_NONE); } vglWaitVblankStart(GL_TRUE); bootMark("vgl ok");
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE); sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_START); sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
    G.cfg.data = root + "/datos"; G.cfg.save = save; std::string err; double t0 = nowMs(); G.in.pad = true; hilo("de_log", logThread, 0x10000100 + 20, SCE_KERNEL_CPU_MASK_USER_2);
    if (!G.load(err)) { logf("[vita] %s\n", err.c_str()); logFlush(); showError("No se encuentran los datos del juego.\n\nConviertelos en tu PC con tu copia de Steam\ny copialos a ux0:data/deadestate/datos/\n\n(" + err + ")"); sceKernelExitProcess(0); }
    bootMark("datos ok"); logf("[vita] datos en %.0f ms | CPU %d MHz, GPU %d MHz | DMR %d MB | vitaGL libre: VRAM %u, RAM %u, phycont %u MB\n", nowMs() - t0, scePowerGetArmClockFrequency(), scePowerGetGpuClockFrequency(), extra, (unsigned)(vglMemFree(VGL_MEM_VRAM) >> 20), (unsigned)(vglMemFree(VGL_MEM_RAM) >> 20), (unsigned)(vglMemFree(VGL_MEM_PHYCONT) >> 20));
    gfx::gLogHook = [](const char* m) { logf("%s", m); }; gfx::gShaderCacheDir = root + "/shcache"; sceIoMkdir(gfx::gShaderCacheDir.c_str(), 0777);
    size_t libre = (size_t)gfx::gpuFreeMB() << 20; gfx::init(G.cfg.data + "/tex", libre > (72u << 20) ? libre - (48u << 20) : 24u << 20); for (size_t k = 0; k < G.pageSize.size(); k++) gfx::setPageSize((int)k, G.pageSize[k].first, G.pageSize[k].second); gfx::preparaSup(G.cfg.w > 480 ? 480 : G.cfg.w, 270, 12); logf("[precarga] %d paginas en segundo plano\n", gfx::precargaLista("app0:/calientes.txt")); gfx::setScreen(960, 540, 960, 540, 2); gfx::flushLog();
    audio::init(); gLibre = sceKernelCreateSema("de_libre", 0, kBloques, kBloques + 1, nullptr); gListo = sceKernelCreateSema("de_listo", 0, 0, kBloques + 1, nullptr); hilo("de_mezcla", mixThread, 0x10000100 - 8, SCE_KERNEL_CPU_MASK_USER_1); hilo("de_audio", outThread, 0x10000100 - 16, SCE_KERNEL_CPU_MASK_USER_1);
    extern std::unordered_map<int, bool> gShOff; extern bool gSinCadena; struct Od { int f; std::string q, n; }; std::vector<Od> ods;   // "sinshader FRAME NOMBRE", "sinobj FRAME OBJETO", "conshaders FRAME x", "eje FRAME EJE:VALOR" (15 fotogramas, de -100 a 100)
    // Pruebas: save/guion.txt con lineas "pad FRAME BOTON DURACION", "bot FRAME", "semilla N", "fin FRAME", "rapido FRAME" (sin dibujar hasta ahi)
    struct Ev { int f, k; bool on; }; std::vector<Ev> evs; int mideF = -1, sinHilo = 0, bot = -1, fin = -1, rapido = 0; bool guion = false;
#ifdef DE_PRUEBAS
    if (FILE* f = std::fopen((save + "/guion.txt").c_str(), "r")) { char l[128]; while (std::fgets(l, sizeof l, f)) { int a = 0, b = 0, c = 0; if (std::sscanf(l, "pad %d %d %d", &a, &b, &c) == 3) { evs.push_back({a, b & 15, true}); evs.push_back({a + c, b & 15, false}); } else if (char q[32], nm[64]; std::sscanf(l, "%31s %d %63s", q, &a, nm) == 3) ods.push_back({a, q, nm}); else if (std::sscanf(l, "rapido %d", &a) == 1) rapido = a; else if (std::sscanf(l, "perfil %d", &a) == 1) gProf = gfx::gCrono = a; else if (std::sscanf(l, "nativas %d", &a) == 1) gNat = a; else if (std::sscanf(l, "midegpu %d", &a) == 1) gfx::mideGpu(a); else if (std::sscanf(l, "sinhilogl %d", &a) == 1) sinHilo = a; else if (std::sscanf(l, "sinculling %d", &a) == 1) gfx::gSinCulling = a; else if (std::sscanf(l, "bot %d", &a) == 1) bot = a; else if (std::sscanf(l, "semilla %d", &a) == 1) G.cfg.seed = a; else if (std::sscanf(l, "fin %d", &a) == 1) fin = a; } std::fclose(f); guion = true; logf("[vita] guion de pruebas: %d pulsaciones, bot %d, fin %d\n", (int)evs.size() / 2, bot, fin); }
#endif
    if (!sinHilo) gfx::arrancaCola(); logf("[gfx] OpenGL en %s\n", sinHilo ? "el hilo del juego" : "su propio hilo");
    gPrincipal = sceKernelGetThreadId(); hilo("de_vigila", vigilante, 0x10000100, 0);
    sceIoMkdir((root + "/fuentes").c_str(), 0777); mods::sistema(letraSistema); mods::init({"app0:/fuentes", root + "/fuentes"}, save + "/mods.ini");
    { extern void iconosVita(); iconosVita(); }
    G.start(); bootMark("start ok"); logf("[vita] arranque %.0f ms\n", nowMs() - t0);
    bool ev[16] = {}; double tS = 0, tD = 0, tE = 0, peor = 0; int n = 0, tarde = 0; uint64_t ini = sceKernelGetProcessTimeWide(), prev = ini;
    { video::registraVita(); }
    { extern void warmShaders(); double t = nowMs(); warmShaders(); logf("[vita] shaders preparados en %.0f ms\n", nowMs() - t); }   // compilado al primer uso, shWave paraba 564 ms al entrar al piso 2
    for (int f = 0; fin < 0 || f < fin; f++) {
        SceCtrlData p{}; sceCtrlPeekBufferPositive(0, &p, 1); uint32_t b = p.buttons; { SceCtrlData q{}; if (sceCtrlPeekBufferPositiveExt2(0, &q, 1) >= 0) b |= q.buttons; }
        bool gp[16] = {!!(b & SCE_CTRL_CROSS), !!(b & SCE_CTRL_CIRCLE), !!(b & SCE_CTRL_SQUARE), !!(b & SCE_CTRL_TRIANGLE), false, false, !!(b & (SCE_CTRL_LTRIGGER | SCE_CTRL_L1)), !!(b & (SCE_CTRL_RTRIGGER | SCE_CTRL_R1)), !!(b & SCE_CTRL_SELECT), !!(b & SCE_CTRL_START), false, false, !!(b & SCE_CTRL_UP), !!(b & SCE_CTRL_DOWN), !!(b & SCE_CTRL_LEFT), !!(b & SCE_CTRL_RIGHT)};
        for (int port : {SCE_TOUCH_PORT_FRONT, SCE_TOUCH_PORT_BACK}) { SceTouchData t{}; if (sceTouchPeek(port, &t, 1) > 0) for (unsigned k = 0; k < t.reportNum; k++) gp[t.report[k].x < 960 ? 4 : 5] = true; }
        auto ax = [](uint8_t v) { float q = (v - 128) / 127.f; return std::fabs(q) < 0.15f ? 0.f : std::max(-1.f, std::min(1.f, q)); }; G.in.ax[0] = ax(p.lx); G.in.ax[1] = ax(p.ly); G.in.ax[2] = ax(p.rx); G.in.ax[3] = ax(p.ry);
#ifdef DE_PRUEBAS
        if (guion) { for (auto& e : evs) if (e.f == f) ev[e.k] = e.on; for (int k = 0; k < 16; k++) gp[k] |= ev[k]; for (auto& o : ods) if (int k, v; o.q == "eje" && f >= o.f && f < o.f + 15 && std::sscanf(o.n.c_str(), "%d:%d", &k, &v) == 2) G.in.ax[k & 3] = v / 100.f; if (bot >= 0 && f >= bot) botStep(f, gp); }
        { extern void pruebaCrea(const std::string&, int); extern void pruebaVida(); static bool vida = false; for (auto& o : ods) if (o.f == f) { if (o.q == "inmortal") vida = true; else if (o.q.compare(0, 4, "crea") == 0) pruebaCrea(o.n, std::max(1, std::atoi(o.q.c_str() + 4))); } if (vida) pruebaVida(); }
        for (auto& o : ods) if (o.f == f) { logf("[guion] f%d %s %s\n", f, o.q.c_str(), o.n.c_str()); auto it = G.assetIdx.find(o.n); if (o.q == "pelicula") { auto k = G.codeByName.find("gml_Script_playVideo"); if (k != G.codeByName.end() && !G.insts.empty()) { Value arg(o.n); execCode(k->second, G.insts[0], G.insts[0], &arg, 1); } else logf("[guion] sin playVideo\n"); } else if (o.q == "apaga") mods::pon(std::atoi(o.n.c_str()), false); else if (o.q == "conshaders") gShOff.clear(); else if (o.q == "sinzona") gfx::gSinZona = true; else if (o.q == "conzona") gfx::gSinZona = false; else if (o.q == "pon") { extern void pruebaPon(const std::string&); pruebaPon(o.n); } else if (o.q == "destinos") gfx::gFbosMax = std::max(4, std::atoi(o.n.c_str())); else if (o.q == "escenas") mideF = f; else if (o.q == "sincadena") gSinCadena = true; else if (o.q == "concadena") gSinCadena = false; else if (o.q == "eje") {} else if (it == G.assetIdx.end()) logf("[guion] no existe %s\n", o.n.c_str()); else if (o.q == "ve") G.gotoRoom(it->second); else if (o.q == "sinshader") gShOff[it->second] = true; else if (o.q == "sinobj") for (Inst* i : G.insts) if (G.isA(i->object, it->second)) i->visible = false; }
#endif
        const bool menu = mods::entrada(gp); if (menu) for (float& v : G.in.ax) v = 0;
        for (int k = 0; k < 16; k++) { G.in.gpP[k] = gp[k] && !G.in.gp[k]; G.in.gpR[k] = !gp[k] && G.in.gp[k]; G.in.gp[k] = gp[k]; }
        if (mideF == f) { gfx::vaciaCola(); gEscN = 0; gMideEsc = true; }
        else if (mideF >= 0 && f == mideF + 1) { gfx::vaciaCola(); gMideEsc = false; mideF = -1; unsigned s = 0; for (int k = 0; k < gEscN; k++) { Esc& e = gEsc[k]; s += e.us; logf("[escena] %2d %4ux%-4u %p prof %d, %3u dibujos %5u indices: %5u us\n", k, e.w, e.h, e.dat, (int)e.prof, e.dib, e.ind, e.us); } logf("[escena] total %u us en %d escenas\n", s, (int)gEscN); }
        gLatido = f + 1; gFaseV = 1; double a = nowMs(); if (!menu && !G.step()) break; double m = nowMs(); gFaseV = 2; gfx::setDiscard(f < rapido); gfx::beginFrame(); if (menu) mods::dibuja(G.cfg.w, G.cfg.h); else G.draw(); gfx::endFrame(); double z = nowMs(); gFaseV = 3; if (f >= rapido || f % 8 == 0) gfx::presenta(); gFaseV = 4; tE += nowMs() - z;   // vitaGL libera recursos (lista fija) al entregar: nunca dejar de hacerlo
        if (f < 3) { char t[32]; std::snprintf(t, sizeof t, "frame %d", f); bootMark(t); }
        uint64_t now = sceKernelGetProcessTimeWide(); if (now - prev > 17500) tarde++; prev = now; tS += m - a; tD += z - m; peor = std::max(peor, z - a); n++; { extern int preparaCodigo(double); static bool listo = false; const double hueco = 11 - (z - a); if (!listo && f > 120 && hueco > 1 && !preparaCodigo(std::min(6.0, hueco))) { listo = true; logf("[codigo] preparado entero en f%d\n", f); } } { static double w0 = 0; static int l0 = 0; auto& pq = gfx::perf(); const double w = pq.waitMs - (pq.waitMs < w0 ? 0 : w0); const int l = pq.loads - (pq.loads < l0 ? 0 : l0); std::string q = gfx::esperadas(); if (z - a > 40) logf("[paron] f%d sala %d: logica %.0f ms, dibujo %.0f ms (esperando paginas %.0f ms:%s), %d subidas\n", f, G.room, m - a, z - m, w, q.c_str(), l); w0 = pq.waitMs; l0 = pq.loads; }
        if (now - ini >= 5000000) {
            if (scePowerGetArmClockFrequency() != gArm || scePowerGetGpuClockFrequency() != 222) relojes();   // vuelta del reposo
            struct mallinfo mi = mallinfo(); int pg = 0; size_t tb = 0; gfx::stats(pg, tb); auto& pf = gfx::perf();
            logf("[perf] f%d %s: %.1f fps, logica %.2f ms, dibujo %.2f ms, peor %.1f, tarde %d/%d | %d instancias, %ld vertices y %d lotes por frame | heap %u de %u KB | texturas %d (%u MB, %d expulsadas), gpu libre %d MB | sonido cortes %u, mezcla peor %u ms\n", f, G.rooms[G.room].name.c_str(), n * 1e6 / (now - ini), tS / n, tD / n, peor, tarde, n, (int)G.insts.size(), pf.verts / n, pf.draws / n, (unsigned)(mi.uordblks >> 10), (unsigned)(mi.arena >> 10), pg, (unsigned)(tb >> 20), pf.evictions, gfx::gpuFreeMB(), gCortes, gMezclaMax / 1000);
            logf("[tiempos] gl %.2f ms, entrega %.2f ms, quads fuera %ld por frame\n", pf.flushMs / n, tE / n, gfx::gFuera / n); { long e, o; gfx::esperasCola(e, o); unsigned h, g, w; gfx::tiemposCola(h, g, w); logf("[cola] %ld ordenes por frame, %ld esperas en %d frames | hilo de OpenGL %.2f ms: ordenes %.2f, esperar a la GPU %.2f, entregar %.2f\n", o / n, e, n, h / 1e3 / n, (h - g - w) / 1e3 / n, g / 1e3 / n, w / 1e3 / n); } tE = 0; gfx::gFuera = 0; logf("[sonido] %s\n", audio::resumen().c_str());
            if (gProf) { std::vector<std::pair<double, int>> v; for (auto& p : gProfT) v.push_back({p.second.first, p.first}); std::sort(v.rbegin(), v.rend()); for (size_t k = 0; k < v.size() && k < 14; k++) logf("[perfil] %7.3f ms/frame %6.1f veces  %s\n", v[k].first / n, (double)gProfT[v[k].second].second / n, G.code[v[k].second].name); gProfT.clear(); } if (gNat) natOut(n);
            pf = gfx::Perf(); tS = tD = peor = 0; n = tarde = 0; gMezclaMax = 0; ini = now; }
    }
    logf("[vita] fin\n"); logFlush(); sceKernelExitProcess(0); return 0;
}

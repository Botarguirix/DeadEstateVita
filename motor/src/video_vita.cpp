// Reproductor de los videos en la Vita: sceAvPlayer decodifica el H.264, aqui se pasa de NV12 a RGBA y el sonido va por su propio puerto.
#include "video.h"
#include <psp2/audioout.h>
#include <psp2/avplayer.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/sysmodule.h>
#include <psp2/gxm.h>
#include <psp2/kernel/sysmem.h>
#include <arm_neon.h>
#include <malloc.h>
#include <cstring>
#include <vector>

void logf(const char* fmt, ...);

namespace {
SceAvPlayerHandle gP = 0; SceUID gHilo = -1; volatile bool gFin = false; std::vector<uint8_t> gRgba; int gW = 0, gH = 0; bool gHubo = false; uint64_t gAbierto = 0, gPos = 0, gDur = 0; float gVol = 1; int gPuerto = -1;

void* pide(void*, uint32_t al, uint32_t n) { return memalign(al < 16 ? 16 : al, n); }
void suelta(void*, void* p) { free(p); }
// memoria de los fotogramas: el decodificador pide memoria contigua y visible por la GPU. Se pide al sistema (main_vita deja libre la
// contigua, y 8 MB de la de video, al iniciar vitaGL)
void* pideCuadro(void*, uint32_t al, uint32_t n) {
    for (SceKernelMemBlockType t : {SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW, SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW}) {
        const uint32_t paso = t == SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW ? 256 * 1024 : 1024 * 1024, tam = (n + paso - 1) & ~(paso - 1);
        SceKernelAllocMemBlockOpt o; std::memset(&o, 0, sizeof o); o.size = sizeof o; o.attr = SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_ALIGNMENT; o.alignment = al > paso ? al : paso;
        const SceUID b = sceKernelAllocMemBlock("de_video", t, tam, t == SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW ? &o : nullptr);   // la contigua ya sale alineada a 1 MB y rechaza las opciones if (b < 0) { logf("[video] bloque %08X: %08X\n", (unsigned)t, (unsigned)b); continue; }
        void* p = nullptr; sceKernelGetMemBlockBase(b, &p);
        if (sceGxmMapMemory(p, tam, (SceGxmMemoryAttribFlags)(SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE)) >= 0) return p;
        sceKernelFreeMemBlock(b);
    }
    logf("[video] sin memoria para %u KB de fotogramas\n", (unsigned)(n >> 10)); return nullptr;
}
void sueltaCuadro(void*, void* p) { if (!p) return; const SceUID b = sceKernelFindMemBlockByAddr(p, 0); sceGxmUnmapMemory(p); if (b >= 0) sceKernelFreeMemBlock(b); }

int sonido(SceSize, void*) {
    static int16_t* buf = (int16_t*)memalign(64, 1024 * 2 * sizeof(int16_t)); int n = 0;
    while (!gFin) {
        SceAvPlayerFrameInfo f; std::memset(&f, 0, sizeof f);
        if (!gP || !sceAvPlayerIsActive(gP) || !sceAvPlayerGetAudioData(gP, &f)) { sceKernelDelayThread(3000); continue; }
        const int16_t* s = (const int16_t*)f.pData; int q = f.details.audio.size / 4;   // muestras estereo
        while (q > 0 && !gFin) { const int c = q < 1024 - n ? q : 1024 - n; std::memcpy(buf + n * 2, s, (size_t)c * 4); n += c; s += c * 2; q -= c; if (n == 1024) { sceAudioOutOutput(gPuerto, buf); n = 0; } }
    }
    return 0;
}
void ponVolumen() { if (gPuerto >= 0) { int v[2]; v[0] = v[1] = (int)(SCE_AUDIO_OUT_MAX_VOL * (gVol < 0 ? 0 : gVol > 1 ? 1 : gVol)); sceAudioOutSetVolume(gPuerto, (SceAudioOutChannelFlag)(SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH), v); } }

void cierra() {
    if (!gP) return;
    gFin = true; if (gHilo >= 0) { sceKernelWaitThreadEnd(gHilo, nullptr, nullptr); sceKernelDeleteThread(gHilo); gHilo = -1; }
    sceAvPlayerStop(gP); sceAvPlayerClose(gP); gP = 0;
    if (gPuerto >= 0) { sceAudioOutReleasePort(gPuerto); gPuerto = -1; }
}
std::string rutaDe(const std::string& nombre) { return "ux0:data/deadestate/videos/" + nombre; }
bool hay(const std::string& nombre) { SceIoStat st; return sceIoGetstat(rutaDe(nombre).c_str(), &st) >= 0; }
bool abre(const std::string& nombre) {
    cierra();
    const std::string ruta = rutaDe(nombre);
    if (!hay(nombre)) { logf("[video] falta %s (se genera con tools/videos.py)\n", ruta.c_str()); return false; }
    static bool modulo = false; if (!modulo) { if (sceSysmoduleLoadModule(SCE_SYSMODULE_AVPLAYER) < 0) return false; modulo = true; }
    SceAvPlayerInitData d; std::memset(&d, 0, sizeof d); d.memoryReplacement.allocate = pide; d.memoryReplacement.deallocate = suelta; d.memoryReplacement.allocateTexture = pideCuadro; d.memoryReplacement.deallocateTexture = sueltaCuadro;
    d.basePriority = 0xA0; d.numOutputVideoFrameBuffers = 3; d.autoStart = SCE_TRUE;
    gP = sceAvPlayerInit(&d); if (!gP || ((uint32_t)gP & 0xFFFF0000u) == 0x806A0000u) { logf("[video] sceAvPlayerInit %08X\n", (unsigned)gP); gP = 0; return false; }   // el manejador es una direccion: como entero sale negativo
    const int r = sceAvPlayerAddSource(gP, ruta.c_str()); if (r < 0) { logf("[video] %s: %08X\n", ruta.c_str(), (unsigned)r); sceAvPlayerClose(gP); gP = 0; return false; }
    gHubo = false; gW = gH = 0; gPos = gDur = 0; gAbierto = sceKernelGetProcessTimeWide();
    gPuerto = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_VOICE, 1024, 48000, SCE_AUDIO_OUT_MODE_STEREO); ponVolumen();
    gFin = false; if (gPuerto >= 0) { gHilo = sceKernelCreateThread("de_video_son", sonido, 0x10000100 - 10, 0x4000, 0, 0, nullptr); if (gHilo >= 0) sceKernelStartThread(gHilo, 0, nullptr); }
    logf("[video] %s\n", nombre.c_str()); return true;
}
int estado() {
    if (!gP) return 0;
    const bool activo = sceAvPlayerIsActive(gP);
    // "reproduciendo" en cuanto el decodificador esta activo: el juego no pide fotogramas mientras diga "preparando"
    if (activo) { gHubo = true; return 2; }
    return !gHubo && sceKernelGetProcessTimeWide() - gAbierto < 5000000ull ? 1 : 0;
}
// NV12 (BT.601, rango de television) a RGBA, 16 puntos a la vez. El decodificador deja la imagen con ancho y alto multiplos de 16.
void aRgba(const uint8_t* src, int w, int h) {
    const int pa = (w + 15) & ~15, pl = (h + 15) & ~15; const uint8_t* uv = src + (size_t)pa * pl; gRgba.resize((size_t)w * h * 4);
    static std::vector<uint8_t> linY, linC; linY.resize(pa); linC.resize(pa);   // la memoria del decodificador no tiene cache: leerla a lineas
    for (int y = 0; y < h; y++) {
        std::memcpy(linY.data(), src + (size_t)y * pa, pa); if (!(y & 1)) std::memcpy(linC.data(), uv + (size_t)(y / 2) * pa, pa);
        uint8_t* d = &gRgba[(size_t)y * w * 4];
        for (int x = 0; x + 16 <= w; x += 16, d += 64) {
            const uint8x16_t yy = vld1q_u8(&linY[x]); const uint8x8x2_t c = vld2_u8(&linC[x]);
            const int16x8_t u = vreinterpretq_s16_u16(vsubl_u8(c.val[0], vdup_n_u8(128))), v = vreinterpretq_s16_u16(vsubl_u8(c.val[1], vdup_n_u8(128)));
            const int16x8_t rc = vmulq_n_s16(v, 102), gc = vmlaq_n_s16(vmulq_n_s16(u, 25), v, 52), bc = vmulq_n_s16(u, 127);
            const int16x8x2_t r2 = vzipq_s16(rc, rc), g2 = vzipq_s16(gc, gc), b2 = vzipq_s16(bc, bc);
            for (int k = 0; k < 2; k++) {
                const uint8x8_t ym = vqsub_u8(k ? vget_high_u8(yy) : vget_low_u8(yy), vdup_n_u8(16));
                const int16x8_t l = vreinterpretq_s16_u16(vmull_u8(ym, vdup_n_u8(74)));
                uint8x8x4_t o; o.val[0] = vqshrun_n_s16(vqaddq_s16(l, r2.val[k]), 6); o.val[1] = vqshrun_n_s16(vqsubq_s16(l, g2.val[k]), 6); o.val[2] = vqshrun_n_s16(vqaddq_s16(l, b2.val[k]), 6); o.val[3] = vdup_n_u8(255);
                vst4_u8(d + k * 32, o);
            }
        }
    }
}
bool cuadro(const uint8_t*& rgba, int& w, int& h) {
    if (!gP) return false;
    SceAvPlayerFrameInfo f; std::memset(&f, 0, sizeof f);
    if (!sceAvPlayerIsActive(gP) || !sceAvPlayerGetVideoData(gP, &f)) return false;
    gW = f.details.video.width; gH = f.details.video.height; gPos = f.timeStamp;
    if (gW <= 0 || gH <= 0 || (gW & 15) || gW > 960 || gH > 544) return false;
    aRgba(f.pData, gW, gH); rgba = gRgba.data(); w = gW; h = gH; return true;
}
double posicion() { return (double)gPos; }
double duracion() {
    if (!gP) return 0;
    if (!gDur) { SceAvPlayerStreamInfo i; std::memset(&i, 0, sizeof i); if (sceAvPlayerGetStreamInfo(gP, 0, &i) >= 0) gDur = i.duration; }
    return (double)gDur;
}
void volumen(float v) { gVol = v; ponVolumen(); }
const video::Api kApi = {abre, cierra, estado, cuadro, posicion, duracion, volumen, hay};
}
namespace video { void registraVita() { api = &kApi; } }

// Cola de ordenes de OpenGL. El hilo del juego solo las anota y otro hilo, en otro nucleo, las ejecuta: en la Vita las llamadas a vitaGL
// costaban unos 6 ms por fotograma en el mismo nucleo que el juego. En PC se anotan igual pero las ejecuta el mismo hilo al vaciar la cola,
// asi las huellas comprueban que el orden y los datos no cambian. Lo que devuelve algo (crear, leer, subir texturas) espera a que la cola
// quede vacia y se llama directamente: nunca hay dos hilos dentro de OpenGL a la vez.
#pragma once
#include "sysmutex.h"
#include <cstring>
#include <new>
#include <utility>
#include <vector>
namespace cola {
struct Cab { void (*f)(void*); unsigned tam; };
struct Trozo { char* p; size_t uso, cap; };
struct Pila {   // trozos que se conservan entre fotogramas
    std::vector<Trozo> t; size_t k = 0;
    void vacia() { for (auto& q : t) q.uso = 0; k = 0; }
    char* pide(size_t n) { n = (n + 7) & ~(size_t)7; for (;; k++) { if (k == t.size()) { size_t c = n > 65536 ? n : 65536; t.push_back({(char*)::operator new(c), 0, c}); } if (t[k].uso + n <= t[k].cap) { char* r = t[k].p + t[k].uso; t[k].uso += n; return r; } } }
};
struct Lista { Pila ord, dat; int n = 0; };
// Tres listas: una se anota, otra se ejecuta y la tercera guarda los datos de vertices que aun puede usar la que se ejecuta.
static Lista gL[3]; static int gA = 0; static bool gHilo = false, gPend = false; static Lista* gToca = nullptr; static long gEsperas = 0, gOrdenes = 0;
static vs::SysSema *gVe = nullptr, *gHecho = nullptr;
static void (*volatile gEnCurso)(void*) = nullptr; static volatile unsigned gHechas = 0;   // para el vigilante: orden que se esta ejecutando
static void corre(Lista& l) { for (auto& t : l.ord.t) for (size_t p = 0; p < t.uso;) { Cab* c = (Cab*)(t.p + p); p += c->tam; gEnCurso = c->f; c->f(c + 1); gHechas = gHechas + 1; } gEnCurso = nullptr; }
static inline void espera() { if (gPend) { gHecho->wait(); gPend = false; } }
static void envia() {
    espera(); Lista& l = gL[gA]; if (!l.n) return; gOrdenes += l.n;
    if (gHilo) { gToca = &l; gPend = true; gVe->post(); } else corre(l);
    gA = (gA + 1) % 3; gL[gA].ord.vacia(); gL[gA].dat.vacia(); gL[gA].n = 0;
}
static void sinc() { if (!gL[gA].n && !gPend) return; gEsperas++; envia(); espera(); }
// Si el otro hilo esta parado y ya hay trabajo, que vaya empezando
static inline void adelanta() { if (!gHilo || gL[gA].n < 150) return; if (gPend) { if (!gHecho->prueba()) return; gPend = false; } envia(); }
template <class F> static inline void mete(F f) {
    static_assert(alignof(F) <= 8, "alineacion"); constexpr size_t tam = (sizeof(Cab) + sizeof(F) + 7) & ~(size_t)7; Lista& l = gL[gA]; char* p = l.ord.pide(tam);
    Cab* c = (Cab*)p; c->f = [](void* q) { (*(F*)q)(); }; c->tam = tam; new (c + 1) F(f); l.n++;
}
static inline void* copia(const void* d, size_t n) { void* p = gL[gA].dat.pide(n); std::memcpy(p, d, n); return p; }
static inline float* reserva(size_t n) { return (float*)gL[gA].dat.pide(n * sizeof(float)); }
#ifdef __vita__
extern "C" unsigned sceKernelGetProcessTimeLow(void);
static volatile unsigned gUsHilo = 0, gUsGpu = 0, gUsEntrega = 0; static bool gMideGpu = false;   // us del hilo de OpenGL (total), esperando a la GPU y entregando
static SceUID gHiloId = -1;
static int hiloGL(SceSize, void*) { for (;;) { gVe->wait(); unsigned t = sceKernelGetProcessTimeLow(); corre(*gToca); gUsHilo += sceKernelGetProcessTimeLow() - t; gHecho->post(); } return 0; }
static void arranca() { if (gHilo) return; gVe = new vs::SysSema; gHecho = new vs::SysSema; SceUID t = gHiloId = sceKernelCreateThread("de_gl", hiloGL, 0x10000100, 0x40000, 0, SCE_KERNEL_CPU_MASK_USER_2, nullptr); if (t < 0) return; sinc(); gHilo = true; sceKernelStartThread(t, 0, nullptr); }
#endif
}   // namespace cola

#define COLA(n) template <class... A> static inline void q_##n(A... a) { cola::mete([=] { n(a...); }); }
#define COLA_FV(n, c) static inline void q_##n(GLint l, GLsizei k, const GLfloat* v) { const GLfloat* d = (const GLfloat*)cola::copia(v, sizeof(GLfloat) * (c) * k); cola::mete([=] { n(l, k, d); }); }
#define SINC(n) template <class... A> static inline auto s_##n(A... a) { cola::sinc(); return n(a...); }
COLA(glTexParameteri)
COLA(glBindFramebuffer)
COLA(glUniform1i)
COLA(glColorMask)
COLA(glBindTexture)
COLA(glBindBuffer)
COLA(glVertexAttribPointer)
COLA(glUseProgram)
COLA(glEnableVertexAttribArray)
COLA(glDisableVertexAttribArray)
COLA(glDisable)
COLA(glEnable)
COLA(glMatrixMode)
COLA(glLoadIdentity)
COLA(glClearColor)
COLA(glClear)
COLA(glActiveTexture)
COLA(glViewport)
COLA(glEnableClientState)
COLA(glTranslatef)
COLA(glScissor)
COLA(glOrtho)
COLA(glVertexPointer)
COLA(glTexCoordPointer)
COLA(glColorPointer)
COLA(glRotatef)
COLA(glDrawArrays)
COLA(glBlendFunc)
COLA_FV(glUniform1fv, 1)
COLA_FV(glUniform2fv, 2)
COLA_FV(glUniform3fv, 3)
COLA_FV(glUniform4fv, 4)
static inline void q_glUniformMatrix4fv(GLint l, GLsizei k, GLboolean t, const GLfloat* v) { const GLfloat* d = (const GLfloat*)cola::copia(v, sizeof(GLfloat) * 16 * k); cola::mete([=] { glUniformMatrix4fv(l, k, t, d); }); }
SINC(glAttachShader)
SINC(glBindAttribLocation)
SINC(glBufferData)
SINC(glCheckFramebufferStatus)
SINC(glCompileShader)
SINC(glCompressedTexImage2D)
SINC(glCreateProgram)
SINC(glCreateShader)
SINC(glDeleteFramebuffers)
SINC(glDeleteTextures)
SINC(glFinish)
SINC(glFramebufferTexture2D)
SINC(glGenBuffers)
SINC(glGenFramebuffers)
SINC(glGenTextures)
SINC(glGetAttribLocation)
SINC(glGetError)
SINC(glGetIntegerv)
SINC(glGetProgramInfoLog)
SINC(glGetProgramiv)
SINC(glGetShaderInfoLog)
SINC(glGetShaderiv)
SINC(glGetUniformLocation)
SINC(glLinkProgram)
SINC(glMapBufferRange)
SINC(glPixelStorei)
SINC(glReadPixels)
SINC(glShaderBinary)
SINC(glShaderSource)
SINC(glTexImage2D)
SINC(glUnmapBuffer)
#ifdef __vita__
COLA(glBlendEquation)
SINC(vglGetShaderBinary)
SINC(vglGetTexDataPointer)
SINC(vglMemFree)
SINC(vglSetSemanticBindingMode)
#endif
static inline void borraTex(GLuint id) { cola::mete([=] { glDeleteTextures(1, &id); }); }   // en orden, sin esperar al otro hilo
static inline void finGpu() { glFinish(); }   // la de verdad: se llama desde el hilo de OpenGL
#undef glTexParameteri
#define glTexParameteri q_glTexParameteri
#undef glBindFramebuffer
#define glBindFramebuffer q_glBindFramebuffer
#undef glUniform1i
#define glUniform1i q_glUniform1i
#undef glColorMask
#define glColorMask q_glColorMask
#undef glBindTexture
#define glBindTexture q_glBindTexture
#undef glBindBuffer
#define glBindBuffer q_glBindBuffer
#undef glVertexAttribPointer
#define glVertexAttribPointer q_glVertexAttribPointer
#undef glUseProgram
#define glUseProgram q_glUseProgram
#undef glEnableVertexAttribArray
#define glEnableVertexAttribArray q_glEnableVertexAttribArray
#undef glDisableVertexAttribArray
#define glDisableVertexAttribArray q_glDisableVertexAttribArray
#undef glDisable
#define glDisable q_glDisable
#undef glEnable
#define glEnable q_glEnable
#undef glMatrixMode
#define glMatrixMode q_glMatrixMode
#undef glLoadIdentity
#define glLoadIdentity q_glLoadIdentity
#undef glClearColor
#define glClearColor q_glClearColor
#undef glClear
#define glClear q_glClear
#undef glActiveTexture
#define glActiveTexture q_glActiveTexture
#undef glViewport
#define glViewport q_glViewport
#undef glEnableClientState
#define glEnableClientState q_glEnableClientState
#undef glTranslatef
#define glTranslatef q_glTranslatef
#undef glScissor
#define glScissor q_glScissor
#undef glOrtho
#define glOrtho q_glOrtho
#undef glVertexPointer
#define glVertexPointer q_glVertexPointer
#undef glTexCoordPointer
#define glTexCoordPointer q_glTexCoordPointer
#undef glColorPointer
#define glColorPointer q_glColorPointer
#undef glRotatef
#define glRotatef q_glRotatef
#undef glDrawArrays
#define glDrawArrays q_glDrawArrays
#undef glBlendFunc
#define glBlendFunc q_glBlendFunc
#undef glUniform1fv
#define glUniform1fv q_glUniform1fv
#undef glUniform2fv
#define glUniform2fv q_glUniform2fv
#undef glUniform3fv
#define glUniform3fv q_glUniform3fv
#undef glUniform4fv
#define glUniform4fv q_glUniform4fv
#undef glUniformMatrix4fv
#define glUniformMatrix4fv q_glUniformMatrix4fv
#undef glAttachShader
#define glAttachShader s_glAttachShader
#undef glBindAttribLocation
#define glBindAttribLocation s_glBindAttribLocation
#undef glBufferData
#define glBufferData s_glBufferData
#undef glCheckFramebufferStatus
#define glCheckFramebufferStatus s_glCheckFramebufferStatus
#undef glCompileShader
#define glCompileShader s_glCompileShader
#undef glCompressedTexImage2D
#define glCompressedTexImage2D s_glCompressedTexImage2D
#undef glCreateProgram
#define glCreateProgram s_glCreateProgram
#undef glCreateShader
#define glCreateShader s_glCreateShader
#undef glDeleteFramebuffers
#define glDeleteFramebuffers s_glDeleteFramebuffers
#undef glDeleteTextures
#define glDeleteTextures s_glDeleteTextures
#undef glFinish
#define glFinish s_glFinish
#undef glFramebufferTexture2D
#define glFramebufferTexture2D s_glFramebufferTexture2D
#undef glGenBuffers
#define glGenBuffers s_glGenBuffers
#undef glGenFramebuffers
#define glGenFramebuffers s_glGenFramebuffers
#undef glGenTextures
#define glGenTextures s_glGenTextures
#undef glGetAttribLocation
#define glGetAttribLocation s_glGetAttribLocation
#undef glGetError
#define glGetError s_glGetError
#undef glGetIntegerv
#define glGetIntegerv s_glGetIntegerv
#undef glGetProgramInfoLog
#define glGetProgramInfoLog s_glGetProgramInfoLog
#undef glGetProgramiv
#define glGetProgramiv s_glGetProgramiv
#undef glGetShaderInfoLog
#define glGetShaderInfoLog s_glGetShaderInfoLog
#undef glGetShaderiv
#define glGetShaderiv s_glGetShaderiv
#undef glGetUniformLocation
#define glGetUniformLocation s_glGetUniformLocation
#undef glLinkProgram
#define glLinkProgram s_glLinkProgram
#undef glMapBufferRange
#define glMapBufferRange s_glMapBufferRange
#undef glPixelStorei
#define glPixelStorei s_glPixelStorei
#undef glReadPixels
#define glReadPixels s_glReadPixels
#undef glShaderBinary
#define glShaderBinary s_glShaderBinary
#undef glShaderSource
#define glShaderSource s_glShaderSource
#undef glTexImage2D
#define glTexImage2D s_glTexImage2D
#undef glUnmapBuffer
#define glUnmapBuffer s_glUnmapBuffer
#ifdef __vita__
#undef glBlendEquation
#define glBlendEquation q_glBlendEquation
#undef vglGetShaderBinary
#define vglGetShaderBinary s_vglGetShaderBinary
#undef vglGetTexDataPointer
#define vglGetTexDataPointer s_vglGetTexDataPointer
#undef vglMemFree
#define vglMemFree s_vglMemFree
#undef vglSetSemanticBindingMode
#define vglSetSemanticBindingMode s_vglSetSemanticBindingMode
#endif

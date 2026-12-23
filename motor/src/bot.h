// Bot de pruebas comun a PC y Vita: anda, apunta, dispara, salta y confirma. Determinista (misma semilla, mismos botones).
#pragma once
#include "rt.h"
#include <cmath>
inline void botStep(int f, bool* gp) {
    static uint32_t br = 12345; auto rnd = [&](int n) { br ^= br << 13; br ^= br >> 17; br ^= br << 5; return (int)(br % (uint32_t)n); };
    static float dir = 0, ap = 0; if (f % 45 == 0) dir = rnd(8) * 0.785398f; if (f % 30 == 0) ap = rnd(628) / 100.f;
    G.in.ax[0] = std::cos(dir); G.in.ax[1] = std::sin(dir); G.in.ax[2] = std::cos(ap); G.in.ax[3] = std::sin(ap); for (int k : {0, 2, 4, 5, 7}) gp[k] = false;
    if (f % 60 < 40) gp[7] = true; int w = f % 97; if (w < 4) gp[4] = true; if (w > 50 && w < 54) gp[0] = true; if (w > 70 && w < 74) gp[2] = true; if (w > 80 && w < 84) gp[5] = true;
}

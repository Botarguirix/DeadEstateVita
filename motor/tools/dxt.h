// Compresor DXT5 y escritor de paginas .vdx (VDX4: DXT + LZ4). Sacado del conversor comun de los otros ports.
#pragma once
#include "../src/lz4lite.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
namespace dxt {
constexpr uint32_t GL_DXT5 = 0x83F3;

inline int expand5(int v) { return (v << 3) | (v >> 2); }
inline int expand6(int v) { return (v << 2) | (v >> 4); }
inline uint16_t pack565(int r, int g, int b) {
    r = std::min(255, std::max(0, r)); g = std::min(255, std::max(0, g)); b = std::min(255, std::max(0, b));
    return (uint16_t)(((r * 31 + 127) / 255) << 11 | ((g * 63 + 127) / 255) << 5 | ((b * 31 + 127) / 255));
}
inline void unpack565(uint16_t c, int& r, int& g, int& b) { r = expand5(c >> 11); g = expand6((c >> 5) & 63); b = expand5(c & 31); }

// bloque de color de 8 bytes. px: 16 pixeles RGB; active: mascara de los que cuentan (los transparentes no ensucian el color)
inline void encodeColor(uint8_t* out, const int px[16][3], uint32_t active) {
    if (!active) { std::memset(out, 0, 8); return; }
    // media y covarianza de los pixeles activos
    int n = 0; double mean[3] = {0, 0, 0};
    int mn[3] = {255, 255, 255}, mx[3] = {0, 0, 0};
    for (int i = 0; i < 16; i++) if (active >> i & 1) {
        n++;
        for (int c = 0; c < 3; c++) { mean[c] += px[i][c]; mn[c] = std::min(mn[c], px[i][c]); mx[c] = std::max(mx[c], px[i][c]); }
    }
    for (int c = 0; c < 3; c++) mean[c] /= n;
    if (mn[0] == mx[0] && mn[1] == mx[1] && mn[2] == mx[2]) {   // color unico
        uint16_t q = pack565(mn[0], mn[1], mn[2]);
        // elegir el mejor par (q, q') para aproximar mejor: basta c0=q, todos los indices 0
        out[0] = q & 255; out[1] = q >> 8; out[2] = q & 255; out[3] = q >> 8; std::memset(out + 4, 0, 4);
        return;
    }
    double cov[6] = {0, 0, 0, 0, 0, 0}; // rr rg rb gg gb bb
    for (int i = 0; i < 16; i++) if (active >> i & 1) {
        double d0 = px[i][0] - mean[0], d1 = px[i][1] - mean[1], d2 = px[i][2] - mean[2];
        cov[0] += d0 * d0; cov[1] += d0 * d1; cov[2] += d0 * d2; cov[3] += d1 * d1; cov[4] += d1 * d2; cov[5] += d2 * d2;
    }
    // eje principal (iteracion de potencias), arrancando por la diagonal de la caja
    double v[3] = {(double)(mx[0] - mn[0]), (double)(mx[1] - mn[1]), (double)(mx[2] - mn[2])};
    for (int it = 0; it < 4; it++) {
        double x = cov[0] * v[0] + cov[1] * v[1] + cov[2] * v[2];
        double y = cov[1] * v[0] + cov[3] * v[1] + cov[4] * v[2];
        double z = cov[2] * v[0] + cov[4] * v[1] + cov[5] * v[2];
        double m = std::max(std::fabs(x), std::max(std::fabs(y), std::fabs(z)));
        if (m < 1e-9) break;
        v[0] = x / m; v[1] = y / m; v[2] = z / m;
    }
    int lo = -1, hi = -1; double tlo = 1e30, thi = -1e30;
    for (int i = 0; i < 16; i++) if (active >> i & 1) {
        double t = (px[i][0] - mean[0]) * v[0] + (px[i][1] - mean[1]) * v[1] + (px[i][2] - mean[2]) * v[2];
        if (t < tlo) { tlo = t; lo = i; }
        if (t > thi) { thi = t; hi = i; }
    }
    uint16_t e0 = pack565(px[hi][0], px[hi][1], px[hi][2]), e1 = pack565(px[lo][0], px[lo][1], px[lo][2]);
    uint8_t idx[16];
    for (int pass = 0; pass < 3; pass++) {
        if (e0 < e1) std::swap(e0, e1);
        int pal[4][3];
        unpack565(e0, pal[0][0], pal[0][1], pal[0][2]); unpack565(e1, pal[1][0], pal[1][1], pal[1][2]);
        for (int c = 0; c < 3; c++) { pal[2][c] = (2 * pal[0][c] + pal[1][c]) / 3; pal[3][c] = (pal[0][c] + 2 * pal[1][c]) / 3; }
        static const double T[4] = {1.0, 0.0, 2.0 / 3.0, 1.0 / 3.0};
        double a = 0, b = 0, cc = 0, P[3] = {0, 0, 0}, Q[3] = {0, 0, 0};
        for (int i = 0; i < 16; i++) {
            int best = 0, bd = 1 << 30;
            for (int k = 0; k < 4; k++) {
                int d0 = px[i][0] - pal[k][0], d1 = px[i][1] - pal[k][1], d2 = px[i][2] - pal[k][2];
                int d = d0 * d0 + d1 * d1 + d2 * d2;
                if (d < bd) { bd = d; best = k; }
            }
            idx[i] = (uint8_t)best;
            if (active >> i & 1) {
                double t = T[best], s = 1.0 - t;
                a += t * t; b += t * s; cc += s * s;
                for (int c = 0; c < 3; c++) { P[c] += t * px[i][c]; Q[c] += s * px[i][c]; }
            }
        }
        if (pass == 2) break;
        double det = a * cc - b * b;
        if (std::fabs(det) < 1e-6) break;
        double r0[3], r1[3];
        for (int c = 0; c < 3; c++) { r0[c] = (cc * P[c] - b * Q[c]) / det; r1[c] = (a * Q[c] - b * P[c]) / det; }
        uint16_t n0 = pack565((int)std::lround(r0[0]), (int)std::lround(r0[1]), (int)std::lround(r0[2]));
        uint16_t n1 = pack565((int)std::lround(r1[0]), (int)std::lround(r1[1]), (int)std::lround(r1[2]));
        if (n0 == e0 && n1 == e1) break;
        e0 = n0; e1 = n1;
    }
    // el modo de 4 colores exige c0 > c1; si son iguales todos los indices deben ser 0
    if (e0 == e1) std::memset(idx, 0, 16);
    else if (e0 < e1) { std::swap(e0, e1); for (int i = 0; i < 16; i++) idx[i] = idx[i] < 2 ? (uint8_t)(idx[i] ^ 1) : (uint8_t)(idx[i] ^ 1); }
    out[0] = e0 & 255; out[1] = e0 >> 8; out[2] = e1 & 255; out[3] = e1 >> 8;
    uint32_t bits = 0;
    for (int i = 0; i < 16; i++) bits |= (uint32_t)idx[i] << (2 * i);
    std::memcpy(out + 4, &bits, 4);
}

// bloque de alfa DXT5 de 8 bytes
inline void encodeAlpha(uint8_t* out, const int a[16]) {
    int mn = 255, mx = 0;
    for (int i = 0; i < 16; i++) { mn = std::min(mn, a[i]); mx = std::max(mx, a[i]); }
    if (mn == mx) { out[0] = out[1] = (uint8_t)mx; std::memset(out + 2, 0, 6); return; }
    int pal[8]; pal[0] = mx; pal[1] = mn;
    for (int k = 1; k <= 6; k++) pal[1 + k] = ((7 - k) * mx + k * mn) / 7;
    uint64_t bits = 0;
    for (int i = 0; i < 16; i++) {
        int best = 0, bd = 1 << 30;
        for (int k = 0; k < 8; k++) { int d = std::abs(a[i] - pal[k]); if (d < bd) { bd = d; best = k; } }
        bits |= (uint64_t)best << (3 * i);
    }
    out[0] = (uint8_t)mx; out[1] = (uint8_t)mn;
    for (int i = 0; i < 6; i++) out[2 + i] = (uint8_t)(bits >> (8 * i));
}

// RGBA -> archivo .vdx DXT5 (w y h multiplos de 4)
inline bool write(const std::string& path, const uint8_t* px, int w, int h) {
    std::vector<uint8_t> b((size_t)w * h);
    for (int by = 0; by < h / 4; by++) for (int bx = 0; bx < w / 4; bx++) {
        uint8_t* dst = &b[((size_t)by * (w / 4) + bx) * 16]; int rgb[16][3], al[16]; uint32_t act = 0;
        for (int k = 0; k < 16; k++) { const uint8_t* p = &px[((size_t)(by * 4 + (k >> 2)) * w + bx * 4 + (k & 3)) * 4]; for (int c = 0; c < 3; c++) rgb[k][c] = p[c]; al[k] = p[3]; if (p[3]) act |= 1u << k; }
        if (!act) std::memset(dst, 0, 16); else { encodeAlpha(dst, al); encodeColor(dst + 8, rgb, act); }
    }
    std::vector<uint8_t> z; lz4lite::compress(b.data(), b.size(), z); bool pk = z.size() < b.size();
    uint32_t hd[8] = {0x34584456u, (uint32_t)w, (uint32_t)h, (uint32_t)w, (uint32_t)h, GL_DXT5, (uint32_t)b.size(), pk ? (uint32_t)z.size() : 0};
    FILE* f = std::fopen(path.c_str(), "wb"); if (!f) return false; const auto& o = pk ? z : b;
    bool ok = std::fwrite(hd, 1, 32, f) == 32 && std::fwrite(o.data(), 1, o.size(), f) == o.size(); return std::fclose(f) == 0 && ok;
}
} // namespace dxt

// Texturas de GameMaker 2022+: bloque "2zoq" (BZip2 sobre la variante propia de QOI de YoYo) -> RGBA de 8 bits.
#pragma once
#include <bzlib.h>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace vs {

// "2zoq": u16 ancho, u16 alto, u32 tamano descomprimido, BZip2. Dentro, "fioq": u16 ancho, u16 alto, u32 longitud, datos.
inline bool qoiGmToRgba(const uint8_t* in, size_t len, std::vector<uint8_t>& px, int& w, int& h, std::string& err) {
    std::vector<uint8_t> raw;
    if (len >= 12 && !std::memcmp(in, "2zoq", 4)) {
        uint32_t n; std::memcpy(&n, in + 8, 4);
        if (n < 12 || n > 256u * 1024 * 1024) { err = "textura 2zoq con tamano imposible"; return false; }
        raw.resize(n); unsigned int out = n;
        int r = BZ2_bzBuffToBuffDecompress((char*)raw.data(), &out, (char*)const_cast<uint8_t*>(in + 12), (unsigned)(len - 12), 0, 0);
        if (r != BZ_OK || out < 12) { err = "BZip2: error " + std::to_string(r); return false; }
        raw.resize(out); in = raw.data(); len = out;
    }
    if (len < 12 || std::memcmp(in, "fioq", 4)) { err = "textura que no es fioq"; return false; }
    uint16_t a16, b16; std::memcpy(&a16, in + 4, 2); std::memcpy(&b16, in + 6, 2); w = a16; h = b16;
    uint32_t dl; std::memcpy(&dl, in + 8, 4);
    if (!w || !h || dl > len - 12) { err = "fioq corrupto"; return false; }
    const uint8_t *p = in + 12, *e = p + dl;
    px.resize((size_t)w * h * 4);
    uint8_t idx[64][4] = {}, r = 0, g = 0, b = 0, a = 255; int run = 0;
    auto sx = [](uint32_t v, int bits) { int s = 32 - bits; return (int32_t)(v << s) >> s; };   // con signo de "bits" bits
    for (size_t k = 0, n = px.size(); k < n; k += 4) {
        if (run > 0) run--;
        else if (p < e) {
            uint32_t b1 = *p++;
            auto sig = [&] { return p < e ? (uint32_t)*p++ : 0u; };
            if ((b1 & 0xC0) == 0x00) { const uint8_t* q = idx[b1]; r = q[0]; g = q[1]; b = q[2]; a = q[3]; }
            else if ((b1 & 0xE0) == 0x40) run = (int)(b1 & 0x1F);
            else if ((b1 & 0xE0) == 0x60) run = (int)(((b1 & 0x1F) << 8) | sig()) + 32;
            else if ((b1 & 0xC0) == 0x80) { r += (uint8_t)sx(b1 >> 4, 2); g += (uint8_t)sx(b1 >> 2, 2); b += (uint8_t)sx(b1, 2); }
            else if ((b1 & 0xE0) == 0xC0) { uint32_t m = (b1 << 8) | sig(); r += (uint8_t)sx(m >> 8, 5); g += (uint8_t)sx(m >> 4, 4); b += (uint8_t)sx(m, 4); }
            else if ((b1 & 0xF0) == 0xE0) { uint32_t m = (b1 << 8) | sig(); m = (m << 8) | sig(); r += (uint8_t)sx(m >> 15, 5); g += (uint8_t)sx(m >> 10, 5); b += (uint8_t)sx(m >> 5, 5); a += (uint8_t)sx(m, 5); }
            else { if (b1 & 8) r = (uint8_t)sig(); if (b1 & 4) g = (uint8_t)sig(); if (b1 & 2) b = (uint8_t)sig(); if (b1 & 1) a = (uint8_t)sig(); }
            uint8_t* q = idx[(r ^ g ^ b ^ a) & 63]; q[0] = r; q[1] = g; q[2] = b; q[3] = a;
        }
        px[k] = r; px[k + 1] = g; px[k + 2] = b; px[k + 3] = a;
    }
    return true;
}

} // namespace vs

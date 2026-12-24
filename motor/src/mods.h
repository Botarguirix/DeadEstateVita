// Menu MODS (L+R+SELECT): fuente del texto e interruptores de cosas que solo se ven. No toca la logica del juego.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace mods {
struct Letra { int tex; float u, v, w, h, x, y; };   // x, y: desde el origen de la letra en la linea base, en pixeles del atlas
// Letras del sistema de la Vita (scePvf), sin repartir archivos: estilo 1 negrita, 2 normal, 3 estrecha, 4 con remates.
// Da el dibujo (alfa) de la letra c con una H de 'alto' pixeles; x, y desde el origen en la linea base; av = avance.
typedef bool (*Sistema)(int estilo, int alto, uint32_t c, std::vector<uint8_t>& alfa, int& w, int& h, int& x, int& y, float& av);
void sistema(Sistema s);   // antes de init; en PC no se llama y se usan letras de Windows parecidas (solo para probar)
void init(const std::vector<std::string>& carpetas, const std::string& ini);
bool entrada(bool* gp);        // gp[16] como el mando del juego; true = el menu esta abierto (el juego no avanza)
bool abierto();
void dibuja(int w, int h);     // pantalla entera del menu (entre beginFrame y endFrame)
int fuente();                  // 0 = la original del juego
bool particulas();
bool oculto(int objeto);       // objeto que no se dibuja con los interruptores puestos
bool sinSangre();
void pon(int i, bool v);       // interruptor i desde el guion de pruebas (0 particulas ... 5 polvo); no se guarda
void pon(int i, bool v);       // interruptor i desde el guion de pruebas (0 particulas ... 5 polvo); no se guarda
// letra c de la fuente elegida con una H de 'alto' pixeles; false = no la tiene (usar la del juego)
bool letra(uint32_t c, int alto, Letra& l);
}

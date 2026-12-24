// Videos de las secuencias. En la Vita los reproduce sceAvPlayer (video_vita.cpp); en PC no hay reproductor y el juego los da por terminados.
#pragma once
#include <cstdint>
#include <string>

namespace video {
struct Api {
    bool (*abre)(const std::string& nombre);                    // nombre del archivo del juego (p. ej. anyaIntro.mp4)
    void (*cierra)();
    int (*estado)();                                            // como video_get_status: 0 cerrado o terminado, 1 preparando, 2 reproduciendo
    bool (*cuadro)(const uint8_t*& rgba, int& w, int& h);       // true si hay un fotograma nuevo
    double (*posicion)();                                       // milisegundos
    double (*duracion)();
    void (*volumen)(float v);
    bool (*hay)(const std::string& nombre);                     // para file_exists: el juego no abre un video que no este
};
extern const Api* api;
void registraVita();
}

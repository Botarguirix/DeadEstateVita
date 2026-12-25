# Dead Estate PSVITA v0.2.3-alpha

Port nativo no oficial de Dead Estate para PS Vita, con motor propio (no es un emulador). **Versión preliminar: espera fallos.**

**ULTRA IA VIBECODED:** código, herramientas, pruebas y documentación escritos por una IA (Claude Opus 5.6 y Claude Sonnet 5.6, de Anthropic, con Claude Code).

## Aviso legal y versión de la tienda

Este proyecto no apoya ni facilita la piratería. **Hace falta tu propia copia de Steam**; aquí no hay código, gráficos, música ni textos del juego. Proyecto de fans sin ánimo de lucro, sin relación con los autores, Steam ni Sony.

Probado con App ID 1484720, build 19883523 (`data.win` de 76.636.556 bytes).

## Novedades

- Vídeos: se ven si los conviertes tú con `tools/videos.py` (opcional, unos 51 MB). Sin ellos se omiten, como antes. El sonido de los vídeos no se ha comprobado.
- Corregido un cuelgue en la galería al mover el stick derecho.
- **Corregido un cierre en plena partida** (la imagen se quedaba fija): la GPU acababa de pintar en memoria que ya se había soltado.
- Corregido un fallo de memoria en el sonido.
- La galería ya no agota los destinos de dibujo de la consola al cargar los cuadros.
- Corregidas las colisiones de unos 200 sprites, que usaban una forma deformada, y las variables iniciales de algunos objetos.
- Los avisos en pantalla muestran los botones de la Vita en vez de los de Xbox.
- El juego acumula mucha menos memoria en cada piso (medido en PC).
- Menos parones: los shaders se preparan al arrancar (la primera vez tarda unos segundos más).

## Estado medido

Vita a 444 MHz (GPU a 222), 25-12-2026, con este mismo `devita.vpk`. Dos recorridos automáticos de 9.000 fotogramas, con jugador inmortal y saltando de sala en sala, terminaron sin cierres:

| Zona | fps |
|---|---|
| Menús y selección de personaje | 54-60 |
| Piso 1 y tienda | 47-53 |
| Jefe del piso 1 | 36-49 |
| Piso 2 | 39-43 |
| Jefe del piso 2 | 33-40 |
| Piso 4 | 37-40 |
| Galería | 59 |

Hay parones de hasta 0,5 s al generar un piso y de unos 0,1 s al cambiar de sala.

## Problemas conocidos

- **Si el juego se cierra o se congela**, adjunta `ux0:data/deadestate/save/dead.log` en un aviso. El cierre conocido está corregido, pero solo se ha comprobado con dos recorridos.
- En salas muy cargadas puede faltar algún dibujo pequeño durante un instante (visto en el piso 4).
- Nadie ha jugado una partida entera a mano. Sin probar en la Vita: guardar y continuar, el piso 3 y los siguientes al 4, y Assignment Anya (en PC arranca y se juega el principio).
- El sonido no se ha comprobado de oído.

## Instalación

Hace falta HENkaku o Enso, VitaShell y `libshacccg.suprx`.

1. En el PC (Windows), convierte tu copia: `deconv.exe "C:\Program Files (x86)\Steam\steamapps\common\Dead Estate" datos`
2. Copia la carpeta `datos` a `ux0:data/deadestate/datos/`.
3. Vídeos (opcional, necesita Python y ffmpeg): `python -I tools/videos.py "<carpeta de Dead Estate>" videos` con el archivo del repositorio, y copia `videos` a `ux0:data/deadestate/videos/`.
4. Instala `devita.vpk` con VitaShell.

## Archivos (SHA-256)

- `devita.vpk`: `4b0cc765cba3f4662c1e3461a1bac1a8357e33266b6a0bff5e64a52395a70bd3`
- `deconv.exe`: `8b3ea74552de1ba455965b8d0e4ce4d08a1c144e9f705f615a14c7c660754160`

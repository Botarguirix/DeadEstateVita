# Dead Estate PSVITA v0.2.3-alpha

> BORRADOR: el juego se cierra en partida en la Vita (24 y 25-12); hay arreglo, sin probar en la consola. Además faltan las medidas en la Vita y los SHA-256 (marcados PENDIENTE). No publicar así.

Port nativo no oficial de Dead Estate para PS Vita, con motor propio (no es un emulador). **Versión preliminar: espera fallos.**

**ULTRA IA VIBECODED:** código, herramientas, pruebas y documentación escritos por una IA (Claude Opus 5.6 y Claude Sonnet 5.6, de Anthropic, con Claude Code).

## Aviso legal y versión de la tienda

Este proyecto no apoya ni facilita la piratería. **Hace falta tu propia copia de Steam**; aquí no hay código, gráficos, música ni textos del juego. Proyecto de fans sin ánimo de lucro, sin relación con los autores, Steam ni Sony.

Probado con App ID 1484720, build 19883523 (`data.win` de 76.636.556 bytes).

## Novedades

- Vídeos: se ven si los conviertes tú con `tools/videos.py` (opcional, unos 51 MB). Sin ellos se omiten, como antes. El sonido de los vídeos no se ha comprobado.
- Corregido un cuelgue en la galería al mover el stick derecho.
- Corregido un cierre en plena partida: la GPU acababa de pintar en memoria que ya se había soltado.
- Corregido un fallo de memoria en el sonido.
- La galería ya no agota los destinos de dibujo de la consola al cargar los cuadros.
- Corregidas las colisiones de unos 200 sprites, que usaban una forma deformada, y las variables iniciales de algunos objetos.
- Los avisos en pantalla muestran los botones de la Vita en vez de los de Xbox.
- El juego acumula mucha menos memoria en cada piso (medido en PC).
- Menos parones: los shaders se preparan al arrancar (la primera vez tarda unos segundos más).

## Estado medido

PENDIENTE: medidas de esta compilación en la Vita (tienda, jefes de los pisos 1 y 2, pisos 2 y 4, un vídeo y la galería). Las de 55-60 fps de la hoja de ruta son de una compilación con atajos derivados del juego, que no se publican.

## Problemas conocidos

- **El juego puede quedarse congelado.** Pasó una vez en las pruebas y no se sabe la causa. Si te ocurre, cierra la aplicación y adjunta `ux0:data/deadestate/save/dead.log` en un aviso.
- Nadie ha jugado una partida entera a mano. Sin probar: jefes, tienda, guardado y los demás pisos.
- El sonido no se ha comprobado de oído.

## Instalación

Hace falta HENkaku o Enso, VitaShell y `libshacccg.suprx`.

1. En el PC (Windows), convierte tu copia: `deconv.exe "C:\Program Files (x86)\Steam\steamapps\common\Dead Estate" datos`
2. Copia la carpeta `datos` a `ux0:data/deadestate/datos/`.
3. Vídeos (opcional, necesita Python y ffmpeg): `python -I tools/videos.py "<carpeta de Dead Estate>" videos` con el archivo del repositorio, y copia `videos` a `ux0:data/deadestate/videos/`.
4. Instala `devita.vpk` con VitaShell.

## Archivos (SHA-256)

- `devita.vpk`: PENDIENTE
- `deconv.exe`: PENDIENTE

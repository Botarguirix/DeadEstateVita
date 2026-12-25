# Dead Estate PSVITA v0.2.4-alpha

Port nativo no oficial de Dead Estate para PS Vita, con motor propio (no es un emulador). **Versión preliminar: espera fallos.**

**ULTRA IA VIBECODED:** código, herramientas, pruebas y documentación escritos por una IA (Claude Opus 5.6 y Claude Sonnet 5.6, de Anthropic, con Claude Code).

## Aviso legal y versión de la tienda

Este proyecto no apoya ni facilita la piratería. **Hace falta tu propia copia de Steam**; aquí no hay código, gráficos, música ni textos del juego. Proyecto de fans sin ánimo de lucro, sin relación con los autores, Steam ni Sony.

Probado con App ID 1484720, build 19883523 (`data.win` de 76.636.556 bytes).

## Novedades

- **Corregidos los dibujos pequeños que podían faltar en salas cargadas** (visto en el piso 4). El juego deja imágenes auxiliares sin liberar y se llegaba al límite de destinos de dibujo de la consola; ahora solo ocupan sitio las usadas hace poco.

Si ya tienes la 0.2.3, basta con instalar el VPK encima: los datos convertidos valen igual. Si vienes de una versión anterior, mira también las [notas de la 0.2.3](https://github.com/Botarguirix/DeadEstateVita/releases/tag/v0.2.3-alpha).

## Estado medido

Vita a 444 MHz (GPU a 222), 25-12-2026, con este mismo `devita.vpk`. Un recorrido automático de 9.000 fotogramas, con jugador inmortal y saltando de sala en sala, terminó sin cierres ni errores gráficos (la galería se midió con el mismo código, antes de cambiar el número de versión):

| Zona | fps |
|---|---|
| Menús y selección de personaje | 54-60 |
| Piso 1 y tienda | 47-53 |
| Jefe del piso 1 | 37-48 |
| Piso 2 | 40-43 |
| Jefe del piso 2 | 34-40 |
| Piso 4 | 36-40 |
| Galería | 58 |

Hay parones de hasta 0,5 s al generar un piso y de unos 0,1 s al cambiar de sala.

## Problemas conocidos

- **Si el juego se cierra o se congela**, adjunta `ux0:data/deadestate/save/dead.log` en un aviso. El cierre conocido se corrigió en la 0.2.3 y no ha vuelto a salir, pero solo se ha comprobado con recorridos automáticos.
- Nadie ha jugado una partida entera a mano. Sin probar en la Vita: guardar y continuar, el piso 3 y los siguientes al 4, y Assignment Anya (en PC arranca y se juega el principio).
- El sonido no se ha comprobado de oído.

## Instalación

Hace falta HENkaku o Enso, VitaShell y `libshacccg.suprx`.

1. En el PC (Windows), convierte tu copia: `deconv.exe "C:\Program Files (x86)\Steam\steamapps\common\Dead Estate" datos`
2. Copia la carpeta `datos` a `ux0:data/deadestate/datos/`.
3. Vídeos (opcional, necesita Python y ffmpeg): `python -I tools/videos.py "<carpeta de Dead Estate>" videos` con el archivo del repositorio, y copia `videos` a `ux0:data/deadestate/videos/`.
4. Instala `devita.vpk` con VitaShell.

## Archivos (SHA-256)

- `devita.vpk`: `88c49ff637db6a06d61c9726e420c3a96b1afdec18eaa6ebf9827a94e6a1514e`
- `deconv.exe`: `6c2f36c6b061362de68fc2fac8feaccbc7513f5629beff858ba1e20b65c314e1`

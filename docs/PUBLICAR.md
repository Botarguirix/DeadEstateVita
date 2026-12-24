# Dead Estate PSVITA v0.2.1-alpha

Port nativo no oficial de Dead Estate para PS Vita, con motor propio (no es un emulador). **Versión preliminar: espera fallos.**

**ULTRA IA VIBECODED:** código, herramientas, pruebas y documentación escritos por una IA (Claude Opus 5.6 y Claude Sonnet 5.6, de Anthropic, con Claude Code).

## Aviso legal y versión de la tienda

Este proyecto no apoya ni facilita la piratería. **Hace falta tu propia copia de Steam**; aquí no hay código, gráficos, música ni textos del juego. Proyecto de fans sin ánimo de lucro, sin relación con los autores, Steam ni Sony.

Probado con App ID 1484720, build 19883523 (`data.win` de 76.636.556 bytes).

## Novedades

Probada en una PS Vita real después de publicarla: carga el tercer piso y se juega sin congelarse ni errores de GPU. En ese piso, con muchos enemigos, baja a 18-30 fps. El arreglo del modo de Anya solo se ha comprobado en PC.

- Corregido un cierre al cargar un piso (el motor leía memoria que ya se había movido).
- Corregido un cuelgue del modo de Anya en salas con contenedores de objetos.

De la 0.2.0: menú MODS con L+R+SELECT (fuentes e interruptores visuales).

## Estado medido

Medido en la 0.2.0 en una PS Vita real: **42-49 fps en las salas normales** y 28-40 con muchos enemigos a la vez. Empezar una partida para la imagen medio segundo. Las medidas de 58-60 fps del historial son de una compilación con atajos derivados del juego, que no se publican.

## Problemas conocidos

- **El juego puede quedarse congelado.** Pasó una vez en las pruebas y no se sabe la causa. Si te ocurre, cierra la aplicación y adjunta `ux0:data/deadestate/save/dead.log` en un aviso.
- En PC, dos salas se atascan al entrar de golpe (una del piso 4 y la galería); no se sabe si pasa jugando.
- Nadie ha jugado una partida entera a mano. Sin probar: jefes, tienda, guardado y los demás pisos.
- El sonido no se ha comprobado de oído. Sin vídeos.

## Instalación

Hace falta HENkaku o Enso, VitaShell y `libshacccg.suprx`.

1. En el PC (Windows), convierte tu copia: `deconv.exe "C:\Program Files (x86)\Steam\steamapps\common\Dead Estate" datos`
2. Copia la carpeta `datos` a `ux0:data/deadestate/datos/`.
3. Instala `devita.vpk` con VitaShell.

## Archivos (SHA-256)

- `devita.vpk`: `f224346064f85f90dc21edf2dcb33cc80911b5b634e730cd496660d329e960d7`
- `deconv.exe`: `b819bb2d6be3de4f1b0e01d2ce1c91e90ef46d2b212ec199b0eadfcf294339c6`

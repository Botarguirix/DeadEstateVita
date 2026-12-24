# Dead Estate PSVITA v0.2.2-alpha

Port nativo no oficial de Dead Estate para PS Vita, con motor propio (no es un emulador). **Versión preliminar: espera fallos.**

**ULTRA IA VIBECODED:** código, herramientas, pruebas y documentación escritos por una IA (Claude Opus 5.6 y Claude Sonnet 5.6, de Anthropic, con Claude Code).

## Aviso legal y versión de la tienda

Este proyecto no apoya ni facilita la piratería. **Hace falta tu propia copia de Steam**; aquí no hay código, gráficos, música ni textos del juego. Proyecto de fans sin ánimo de lucro, sin relación con los autores, Steam ni Sony.

Probado con App ID 1484720, build 19883523 (`data.win` de 76.636.556 bytes).

## Novedades

- El polvo en suspensión queda apagado de serie para ganar fps. Se enciende en el menú MODS (L+R+SELECT). Si ya tenías opciones guardadas, se respetan.

De la 0.2.1: corregidos un cierre al cargar un piso y un cuelgue del modo de Anya.

## Estado medido

Esta compilación, probada en una PS Vita real, sin cuelgues ni errores de GPU: 30-32 fps en el jefe del primer piso y unos 39 en el tercer piso. En las primeras salas normales, la 0.2.0 dio 42-49 fps. Las medidas de 58-60 fps del historial son de una compilación con atajos derivados del juego, que no se publican.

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

- `devita.vpk`: `414d5f05842ea45e0d7179ff630fd8e52e44cf77f187aa8b605af2b0ad0653d4`
- `deconv.exe`: `35beb5aee5189ca5575305c99bc9406a51c7ba7b9f091356c58c48da0c01a214`

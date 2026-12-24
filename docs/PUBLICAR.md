# Dead Estate PSVITA v0.1.0-alpha

Port nativo no oficial de Dead Estate para PS Vita, con motor propio (no es un emulador). **Versión preliminar: espera fallos.**

**ULTRA IA VIBECODED:** código, herramientas, pruebas y documentación escritos por una IA (Claude Opus 5.6 y Claude Sonnet 5.6, de Anthropic, con Claude Code).

## Aviso legal y versión de la tienda

Este proyecto no apoya ni facilita la piratería. **Hace falta tu propia copia de Steam**; aquí no hay código, gráficos, música ni textos del juego. Proyecto de fans sin ánimo de lucro, sin relación con los autores, Steam ni Sony.

Probado con App ID 1484720, build 19883523 (`data.win` de 76.636.556 bytes).

## Novedades

Primera versión publicada: se arranca, se elige personaje y se juegan las primeras salas, con sonido.

## Estado medido

En una PS Vita real, **42-49 fps en las salas normales** y 29-40 con muchos enemigos a la vez. Empezar una partida para la imagen medio segundo. Las medidas de 58-60 fps del historial son de una compilación con atajos derivados del juego, que no se publican.

## Problemas conocidos

- **El juego puede quedarse congelado.** Pasó una vez en las pruebas y no se sabe la causa. Si te ocurre, cierra la aplicación y adjunta `ux0:data/deadestate/save/dead.log` en un aviso.
- Nadie ha jugado una partida entera a mano. Sin probar: jefes, tienda, guardado y los demás pisos.
- El sonido no se ha comprobado de oído. Sin vídeos.

## Instalación

Hace falta HENkaku o Enso, VitaShell y `libshacccg.suprx`.

1. En el PC (Windows), convierte tu copia: `deconv.exe "C:\Program Files (x86)\Steam\steamapps\common\Dead Estate" datos`
2. Copia la carpeta `datos` a `ux0:data/deadestate/datos/`.
3. Instala `devita.vpk` con VitaShell.

## Archivos (SHA-256)

- `devita.vpk`: `5fb1313a18620dcf24a05829be1da933dcc04da6fb92b1f175e68493714079f1`
- `deconv.exe`: `115e3ecca77789a1550ac4aedb3da67e3e232653345d6c0a03455b69a6eef803`

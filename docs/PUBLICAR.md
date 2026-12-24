# Dead Estate PSVITA v0.2.0-alpha

Port nativo no oficial de Dead Estate para PS Vita, con motor propio (no es un emulador). **Versión preliminar: espera fallos.**

**ULTRA IA VIBECODED:** código, herramientas, pruebas y documentación escritos por una IA (Claude Opus 5.6 y Claude Sonnet 5.6, de Anthropic, con Claude Code).

## Aviso legal y versión de la tienda

Este proyecto no apoya ni facilita la piratería. **Hace falta tu propia copia de Steam**; aquí no hay código, gráficos, música ni textos del juego. Proyecto de fans sin ánimo de lucro, sin relación con los autores, Steam ni Sony.

Probado con App ID 1484720, build 19883523 (`data.win` de 76.636.556 bytes).

## Novedades

- **Menú MODS con L+R+SELECT** (SELECT solo sigue abriendo el mapa). Se cierra con ○ y guarda lo elegido.
- **Fuente del texto:** la original, cuatro del sistema de la Vita y 15 letras libres (SIL OFL 1.1, avisos incluidos). Puedes añadir las tuyas en `ux0:data/deadestate/fuentes/`.
- **Interruptores solo visuales:** partículas, sangre, restos en el suelo, luces, sombras y polvo. No cambian las reglas del juego. Sin luces, las salas oscuras se ven enteras.
- Un vigilante anota en el registro dónde se paró el juego si se congela.

## Estado medido

En una PS Vita real, **42-49 fps en las salas normales** y 28-40 con muchos enemigos a la vez. Empezar una partida para la imagen medio segundo. Las medidas de 58-60 fps del historial son de una compilación con atajos derivados del juego, que no se publican.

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

- `devita.vpk`: `c599a2d66afc78919dbbe03567bb011e94f56a88ee28e596550f75b94a042abf`
- `deconv.exe`: `d6abb3157e85fddfd1156b453acf27b509fc5ab547f470840d9ce1cd6318e359`

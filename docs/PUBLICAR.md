# Dead Estate PSVITA v0.2.6-alpha

Port nativo no oficial de Dead Estate para PS Vita, con motor propio (no es un emulador). **Versión preliminar: espera fallos.**

**ULTRA IA VIBECODED:** código, herramientas, pruebas y documentación escritos por una IA (Claude Opus 5.6 y Claude Sonnet 5.6, de Anthropic, con Claude Code).

## Aviso legal y versión de la tienda

Este proyecto no apoya ni facilita la piratería. **Hace falta tu propia copia de Steam**; aquí no hay código, gráficos, música ni textos del juego. Proyecto de fans sin ánimo de lucro, sin relación con los autores, Steam ni Sony.

Probado con App ID 1484720, build 19883523 (`data.win` de 76.636.556 bytes).

## Novedades

- **El personaje ya no se mueve solo con palancas gastadas o descentradas.** El juego pide ignorar los movimientos de palanca por debajo del 40 %, pero el motor solo ignoraba el 15 %.
- Ahora se respeta el margen de la opción «Stick deadzones» de los ajustes del juego, que antes no hacía nada.

Si ya tienes la 0.2.3 o posterior, basta con instalar el VPK encima: los datos convertidos valen igual. Si vienes de una versión anterior, mira también las [notas de la 0.2.3](https://github.com/Botarguirix/DeadEstateVita/releases/tag/v0.2.3-alpha). Los arreglos de Diavola y Leviathan llegaron en la [0.2.5](https://github.com/Botarguirix/DeadEstateVita/releases/tag/v0.2.5-alpha).

## Estado medido

Vita a 444 MHz (GPU a 222), 25-12-2026. Recorridos automáticos con jugador inmortal, saltando de sala en sala, sin cierres ni errores gráficos. Leviathan, Diavola y el jefe final del piso 5 se midieron con el código de la 0.2.5; el resto, con la 0.2.4 o anteriores. La 0.2.6 solo cambia la lectura de las palancas:

| Zona | fps |
|---|---|
| Menús y selección de personaje | 54-60 |
| Piso 1 y tienda (jefe) | 47-53 (37-48) |
| Piso 2 (jefe) | 40-43 (34-40) |
| Piso 3 (jefes) | 48-51 (41-50) |
| Piso 4 (jefes) | 36-40 (32-39) |
| Pisos 5 y 6 | 37-41 |
| Jefe final del piso 5 | 35-52 |
| Jefes alternativos | 31-52 |
| Leviathan | 32-43 |
| Diavola, las dos fases | 41-60 |
| Escenas finales | 54-60 |
| Galería | 58 |

Hay parones de hasta 0,5 s al generar un piso y de unos 0,1 s al cambiar de sala.

## Problemas conocidos

- **Si el juego se cierra o se congela**, adjunta `ux0:data/deadestate/save/dead.log` en un aviso.
- Nadie ha jugado una partida entera a mano. Sin probar en la Vita: guardar y continuar, derrotar a Diavola en su segunda fase, ganar al jefe final del piso 5 (en PC funciona, con escena final y créditos) y Assignment Anya (en PC arranca y se juega el principio).
- El fondo animado de Leviathan no se ha revisado a la vista.
- El sonido no se ha comprobado de oído.

## Instalación

Hace falta HENkaku o Enso, VitaShell y `libshacccg.suprx`.

1. En el PC (Windows), convierte tu copia: `deconv.exe "C:\Program Files (x86)\Steam\steamapps\common\Dead Estate" datos`
2. Copia la carpeta `datos` a `ux0:data/deadestate/datos/`.
3. Vídeos (opcional, necesita Python y ffmpeg): `python -I tools/videos.py "<carpeta de Dead Estate>" videos` con el archivo del repositorio, y copia `videos` a `ux0:data/deadestate/videos/`.
4. Instala `devita.vpk` con VitaShell.

## Archivos (SHA-256)

- `devita.vpk`: `e829b41e32db181b4fa7b2981a21900e5088a464d7c1658575d15bf015cf2a67`
- `deconv.exe`: `6c2f36c6b061362de68fc2fac8feaccbc7513f5629beff858ba1e20b65c314e1`

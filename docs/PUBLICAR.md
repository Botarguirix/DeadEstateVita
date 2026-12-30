# Dead Estate PSVITA v0.9.2

Port nativo no oficial de Dead Estate para PS Vita, con motor propio (no es un emulador). **Versión preliminar: espera fallos.**

**ULTRA IA VIBECODED:** código, herramientas, pruebas y documentación escritos por una IA (Claude Opus 5.6 y Claude Sonnet 5.6, de Anthropic, con Claude Code).

## Aviso legal y versión de la tienda

Este proyecto no apoya ni facilita la piratería. **Hace falta tu propia copia de Steam**; aquí no hay código, gráficos, música ni textos del juego. Proyecto de fans sin ánimo de lucro, sin relación con los autores, Steam ni Sony.

Probado con App ID 1484720, build 19883523 (`data.win` de 76.636.556 bytes).

## Novedades

- **El sonido ya funciona.** En las versiones anteriores la música y los efectos se quedaban parados en su primer instante: apenas se oía nada y, al acumularse, saturaban la salida. El motor usaba como velocidad un campo de los datos que en este juego vale 0 en los 543 sonidos. Comprobado de oído en una Vita; en PC, la música coincide con los archivos originales.
- El registro `dead.log` anota ahora si la salida de sonido lleva señal.
- **Herramienta del VPK personal** (`tools/vpk_personal.py`), adjunta en `DeadEstateVita-0.9.2-herramienta-vpk-personal.zip`: descomprímela en una carpeta vacía. Comprueba tu versión del juego, convierte tus datos y compila el VPK en tu PC. Necesita VitaSDK con vitaGL, CMake, Ninja y MSYS2.

  ```
  python tools/vpk_personal.py "<carpeta de Dead Estate>"
  ```

  El VPK que hagas es para tu consola; no lo compartas.

**Actualizar es recomendable para todos.** El sonido de los vídeos y los menús de ajustes de la 0.9 siguen sin comprobar en la consola.

Si ya tienes la 0.2.3 o posterior, basta con instalar el VPK encima: los datos convertidos valen igual. Si vienes de una versión anterior, mira también las [notas de la 0.2.3](https://github.com/Botarguirix/DeadEstateVita/releases/tag/v0.2.3-alpha).

## Estado medido

Vita a 444 MHz (GPU a 222), 25-12-2026. Recorridos automáticos con jugador inmortal, saltando de sala en sala, sin cierres ni errores gráficos. Leviathan, Diavola y el jefe final del piso 5 se midieron con el código de la 0.2.5; el resto, con la 0.2.4 o anteriores. La 0.2.6 solo cambió la lectura de las palancas:

Con la 0.2.8 (27-12) se midieron de nuevo tres jefes en esta versión pública: piso 1 a 38-46 fps, piso 2 a 34-40 y piso 4 a 33-39, sin errores gráficos ni volcados. El resto de la tabla es de versiones anteriores.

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
- Nadie ha jugado una partida entera a mano. Guardar y continuar funciona en la Vita (prueba automática del 29-12: se recuperan piso, vida, dinero, objetos y armas). Sin probar en la Vita: derrotar a Diavola en su segunda fase, ganar al jefe final del piso 5 (en PC funciona, con escena final y créditos) y Assignment Anya (en PC arranca y se juega el principio).
- El bosque del fondo de Leviathan se ve más ralo que en PC por el tope de partículas.
- El sonido de los vídeos está sin comprobar en la consola.

## Instalación

Hace falta HENkaku o Enso, VitaShell y `libshacccg.suprx`.

1. En el PC (Windows), convierte tu copia: `deconv.exe "C:\Program Files (x86)\Steam\steamapps\common\Dead Estate" datos`
2. Copia la carpeta `datos` a `ux0:data/deadestate/datos/`.
3. Vídeos (opcional, necesita Python y ffmpeg): `python -I tools/videos.py "<carpeta de Dead Estate>" videos` con el archivo del repositorio, y copia `videos` a `ux0:data/deadestate/videos/`.
4. Instala `devita.vpk` con VitaShell.

## Archivos (SHA-256)

- `DeadEstateVita-0.9.2-herramienta-vpk-personal.zip`: `ed7244aa23dc5549caf09825bd5daa11d3359515297d418269a909bc557c3909`
- `devita.vpk`: `7f431b34d70d657d14e0d195e2bed16c0857eb27d11fd983df0c5d08d303c06d`
- `deconv.exe`: `11462d397d1b44c973230af9c02195a82d08d0e5a6b7cbb714f5576a002c8a8a`

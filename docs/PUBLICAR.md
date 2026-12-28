# Dead Estate PSVITA v0.9.1

Port nativo no oficial de Dead Estate para PS Vita, con motor propio (no es un emulador). **Versión preliminar: espera fallos.**

**ULTRA IA VIBECODED:** código, herramientas, pruebas y documentación escritos por una IA (Claude Opus 5.6 y Claude Sonnet 5.6, de Anthropic, con Claude Code).

## Aviso legal y versión de la tienda

Este proyecto no apoya ni facilita la piratería. **Hace falta tu propia copia de Steam**; aquí no hay código, gráficos, música ni textos del juego. Proyecto de fans sin ánimo de lucro, sin relación con los autores, Steam ni Sony.

Probado con App ID 1484720, build 19883523 (`data.win` de 76.636.556 bytes).

## Novedades

- **Herramienta para hacer tu VPK personal:** `tools/vpk_personal.py` comprueba tu versión del juego, convierte tus datos y compila el VPK en tu PC. Va adjunta en `DeadEstateVita-0.9.1-herramienta-vpk-personal.zip`: descomprímela en una carpeta vacía. Necesita VitaSDK con vitaGL, CMake, Ninja y MSYS2.

  ```
  python tools/vpk_personal.py "<carpeta de Dead Estate>"
  ```

  Con `--arte` usa tus imágenes en la LiveArea y con `--videos` convierte los vídeos. Los atajos de velocidad no están en el repositorio porque reescriben código del juego: sin ellos el VPK va como el publicado aquí. El VPK que hagas es para tu consola; no lo compartas.
- El motor es el mismo que en la 0.9. El `devita.vpk` y el `deconv.exe` adjuntos se han generado con esta herramienta desde una copia limpia del repositorio.

Los cambios de la 0.9 (menús de ajustes, pantalla fija y sonido interpolado) siguen **comprobados solo en PC, no en una Vita**. El sonido no se ha comprobado de oído.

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
- Nadie ha jugado una partida entera a mano. Sin probar en la Vita: guardar y continuar, derrotar a Diavola en su segunda fase, ganar al jefe final del piso 5 (en PC funciona, con escena final y créditos) y Assignment Anya (en PC arranca y se juega el principio).
- El bosque del fondo de Leviathan se ve más ralo que en PC por el tope de partículas.
- El sonido no se ha comprobado de oído.

## Instalación

Hace falta HENkaku o Enso, VitaShell y `libshacccg.suprx`.

1. En el PC (Windows), convierte tu copia: `deconv.exe "C:\Program Files (x86)\Steam\steamapps\common\Dead Estate" datos`
2. Copia la carpeta `datos` a `ux0:data/deadestate/datos/`.
3. Vídeos (opcional, necesita Python y ffmpeg): `python -I tools/videos.py "<carpeta de Dead Estate>" videos` con el archivo del repositorio, y copia `videos` a `ux0:data/deadestate/videos/`.
4. Instala `devita.vpk` con VitaShell.

## Archivos (SHA-256)

- `DeadEstateVita-0.9.1-herramienta-vpk-personal.zip`: `7d11650803ce583b68493749bfd8f4e0ee3a7b97108374e75f74ba3383c45276`
- `devita.vpk`: `1101ec2186e7f4fc77e3d567fca95872337a5bca7a94354d04963ad8c5584c31`
- `deconv.exe`: `2d01aee7416637635c0e9db576f162646d9a241dbaf99bf2624eced18a182d40`

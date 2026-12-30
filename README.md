# Dead Estate PSVITA

**ULTRA IA VIBECODED!**

[Español](#español) · [English](#english)

![Mapa de controles de PS Vita / PS Vita control map](docs/controls.png)

## Español

Port nativo no oficial de Dead Estate para PS Vita, **en desarrollo**. Usa un motor propio (no es un emulador) que interpreta los datos de tu copia legal de Steam.

**Versión 0.9.3** · Title ID `DEST00001` · Estado: los seis pisos y sus jefes corren en una Vita real, comprobado con recorridos automáticos; nadie ha jugado una partida entera a mano. La versión publicada va a **47-53 fps** en el piso 1, **37-51** en los demás y 31-60 en los jefes; una compilación personal con atajos derivados del juego, que no se publican, llega a 58-60. El cierre en partida de versiones anteriores está corregido (comprobado con dos recorridos automáticos). El sonido funciona desde la 0.9.2, comprobado de oído en una Vita. Guardar y continuar funciona en la consola (prueba automática, 29-12). Detalle en [docs/ROADMAP.md](docs/ROADMAP.md).

### 🤖 Proyecto 100 % "vibecoded"

Todo (código, herramientas, pruebas y documentación) lo escribió una IA. El usuario dirige el proyecto y aporta la consola. Puede haber errores que nadie ha revisado a mano.

| Modelo de IA | Uso |
|---|---|
| **Claude Opus 5.6** (Anthropic), con Claude Code | Diseño, código, depuración en la Vita y documentación |
| **Claude Sonnet 5.6** (Anthropic), con Claude Code | Versiones publicadas, rendimiento, vídeos, correcciones del motor y documentación |

### ⚠️ Aviso legal

- **Este proyecto NO apoya, promueve ni facilita la piratería.** Hace falta tu propia copia legal del juego.
- El repositorio **no incluye el juego**: ni código, gráficos, música, textos ni ejecutable. La única excepción son el icono y las imágenes de la pantalla de inicio (LiveArea), que usan arte de Dead Estate y pertenecen a sus autores. No pidas ni compartas sus archivos.
- Dead Estate pertenece a sus autores. Es un proyecto de fans sin ánimo de lucro, sin relación con ellos, con Steam ni con Sony.

### Versión de Steam necesaria

| Dato | Valor |
|---|---|
| App ID | 1484720 |
| Build probado | 19883523 |
| `data.win` | 76.636.556 bytes |
| SHA-256 | `038a636ce7d1b3d677a4ff5a317f5f522bf5cc31d86b0024a601ea0d2e4d119e` |

```powershell
Get-FileHash "<ruta de Steam>\steamapps\common\Dead Estate\data.win" -Algorithm SHA256
```

### Requisitos

Vita con HENkaku o Enso, VitaShell y `libshacccg.suprx`. El port pide 444-500 MHz de CPU y 222 MHz de GPU; subir más los relojes es decisión tuya, con más calor y desgaste.

### Instalar

1. Descarga `devita.vpk` y `deconv.exe` de la sección Releases.
2. En el PC: `deconv.exe "<carpeta de Dead Estate>" datos` y copia `datos` a `ux0:data/deadestate/datos/`.
   - Vídeos (opcional, unos 51 MB; necesita Python y ffmpeg): `python -I tools/videos.py "<carpeta de Dead Estate>" videos` y copia `videos` a `ux0:data/deadestate/videos/`. Sin ellos, las secuencias se omiten.
3. Instala `devita.vpk` con VitaShell.

### Compilar y probar

1. PC (MSYS2 ucrt64): `cmake -S motor -B build/pc -G Ninja` y `ninja -C build/pc`.
2. Convertir tus datos: `deconv "<carpeta de Dead Estate>" build/datos`.
3. Vita (VitaSDK y vitaGL): el mismo CMake con `vita.toolchain.cmake`; sale `devita.vpk`.
4. Copiar `build/datos` a `ux0:data/deadestate/datos/` e instalar el VPK.

### VPK personal (opcional)

```powershell
python tools/vpk_personal.py "<carpeta de Dead Estate>"
```

Va en el repositorio y adjunta en cada release (`DeadEstateVita-0.9.3-herramienta-vpk-personal.zip` en la 0.9.3). Comprueba tu versión, convierte tus datos y compila el VPK en `build/personal/`. Con `--arte FONDO ICONO LOGO CARGA` usa tus imágenes en la LiveArea. Necesita VitaSDK, CMake, Ninja y MSYS2. Los atajos de velocidad (`work/nativo/`) no están en el repositorio porque reescriben código del juego: sin ellos el VPK va como el público. El resultado es para tu consola: no lo compartas.

### Controles

| Botón | Acción |
|---|---|
| Cruceta o stick izquierdo | Mover |
| Stick derecho | Apuntar |
| ✕ | Disparar / aceptar |
| ○ o L | Saltar |
| □ o SELECT | Mapa |
| △ o mitad derecha táctil | Reciclar |
| R | Disparar |
| Mitad izquierda táctil (pantalla o panel trasero) | Especial |
| START | Pausa |
| L + R + SELECT | Menú MODS: fuente del texto y efectos visuales |

### Créditos

Dead Estate y sus autores · [VitaSDK](https://vitasdk.org) · [vitaGL](https://github.com/Rinnegatamante/vitaGL) · [stb](https://github.com/nothings/stb) (`stb_image`, `stb_truetype`) · letras del menú MODS con licencia SIL OFL 1.1 ([avisos](motor/vita/fuentes/LICENCIAS_OFL.txt)) · SDL2 en PC.

### Documentación

[Hoja de ruta y medidas](docs/ROADMAP.md) · [Estudio de viabilidad](VIABILIDAD_DEAD_ESTATE.md)

## English

Unofficial native PS Vita port of Dead Estate, **work in progress**. It uses its own engine (not an emulator) to interpret the data from your legal Steam copy.

**Version 0.9.3.** All six floors and their bosses run on a real Vita, checked with automated runs; nobody has played a whole run by hand yet. The released build runs at **47-53 fps** on floor 1, **37-51** on the others, and 31-60 against bosses; a personal build with game-derived shortcuts, which are not distributed, reaches 58-60. The mid-game crash of earlier versions is fixed (checked with two automated runs). Sound works since 0.9.2, checked by ear on a Vita; saving and continuing works on the console (automated test).

**Install:** download `devita.vpk` and `deconv.exe` from Releases, run `deconv.exe "<Dead Estate folder>" datos` on your PC, copy `datos` to `ux0:data/deadestate/datos/`, then install the VPK with VitaShell. Videos are optional (about 51 MB): `python -I tools/videos.py "<Dead Estate folder>" videos` and copy `videos` to `ux0:data/deadestate/videos/`.

**Personal VPK (optional):** `python tools/vpk_personal.py "<Dead Estate folder>"` (also attached to the release as `DeadEstateVita-0.9.3-herramienta-vpk-personal.zip`) checks your version, converts your data and builds the VPK in `build/personal/` (VitaSDK, CMake, Ninja, MSYS2). The speed shortcuts are not in the repository because they rewrite game code, so without them it runs like the public build. Do not share the result.

**100% vibecoded:** all code, tools, tests and documentation were written by an AI, **Claude Opus 5.6** and **Claude Sonnet 5.6** (Anthropic) with Claude Code. The user directs the project and provides the console. There may be mistakes nobody has reviewed by hand.

**Legal notice:** this project does NOT support, promote or facilitate piracy. You need your own legal copy. The repository contains no game code, graphics, music, text or executable, except for the icon and LiveArea images, which use Dead Estate artwork and belong to its authors; do not ask for or share game files. Dead Estate belongs to its authors. This is a non-profit fan project, not affiliated with them, Steam or Sony.

**Required Steam version:** App ID 1484720, build 19883523, with the `data.win` size and SHA-256 listed above.

**Requirements:** HENkaku or Enso, VitaShell and `libshacccg.suprx`. Build steps are the same as in the Spanish section. Details (in Spanish): [docs/ROADMAP.md](docs/ROADMAP.md).

# Dead Estate PSVITA

**ULTRA IA VIBECODED!**

[Español](#español) · [English](#english)

## Español

Port nativo no oficial de Dead Estate para PS Vita, **en desarrollo**. Usa un motor propio (no es un emulador) que interpreta los datos de tu copia legal de Steam.

**Sin versión publicada** · Title ID `DEST00001` · Estado: arranca y se juegan las primeras salas en una Vita real a 58-60 fps (menos en combates con muchos enemigos), con sonido (sin comprobar de oído). Jefes, tienda, guardado y el resto de pisos están sin probar. Detalle en [docs/ROADMAP.md](docs/ROADMAP.md).

### 🤖 Proyecto 100 % "vibecoded"

Todo (código, herramientas, pruebas y documentación) lo escribió una IA. El usuario dirige el proyecto y aporta la consola. Puede haber errores que nadie ha revisado a mano.

| Modelo de IA | Uso |
|---|---|
| **Claude Opus 5.6** (Anthropic), con Claude Code | Diseño, código, depuración en la Vita y documentación |

### ⚠️ Aviso legal

- **Este proyecto NO apoya, promueve ni facilita la piratería.** Hace falta tu propia copia legal del juego.
- El repositorio **no incluye el juego**: ni código, gráficos, música, textos ni ejecutable. No pidas ni compartas sus archivos.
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

### Compilar y probar

1. PC (MSYS2 ucrt64): `cmake -S motor -B build/pc -G Ninja` y `ninja -C build/pc`.
2. Convertir tus datos: `deconv "<carpeta de Dead Estate>" build/datos`.
3. Vita (VitaSDK y vitaGL): el mismo CMake con `vita.toolchain.cmake`; sale `devita.vpk`.
4. Copiar `build/datos` a `ux0:data/deadestate/datos/` e instalar el VPK.

### Controles

| Botón | Acción |
|---|---|
| Sticks | Mover y apuntar |
| ✕ | Disparar / aceptar |
| ○ o L | Saltar |
| □ | Mapa |
| △ o mitad derecha táctil | Reciclar |
| R | Disparar |
| Mitad izquierda táctil | Especial |
| START | Pausa |

### Créditos

Dead Estate y sus autores · [VitaSDK](https://vitasdk.org) · [vitaGL](https://github.com/Rinnegatamante/vitaGL) · [stb](https://github.com/nothings/stb) (`stb_image`, `stb_truetype`) · SDL2 en PC.

### Documentación

[Hoja de ruta y medidas](docs/ROADMAP.md) · [Estudio de viabilidad](VIABILIDAD_DEAD_ESTATE.md)

## English

Unofficial native PS Vita port of Dead Estate, **work in progress**. It uses its own engine (not an emulator) to interpret the data from your legal Steam copy.

**No release yet.** It boots and the first rooms are playable on a real Vita at 58-60 fps (lower in crowded fights), with sound enabled (not yet checked by ear). Bosses, shop, saving and the other floors are untested.

**100% vibecoded:** all code, tools, tests and documentation were written by an AI, **Claude Opus 5.6** (Anthropic) with Claude Code. The user directs the project and provides the console. There may be mistakes nobody has reviewed by hand.

**Legal notice:** this project does NOT support, promote or facilitate piracy. You need your own legal copy. The repository contains no game code, graphics, music, text or executable; do not ask for or share game files. Dead Estate belongs to its authors. This is a non-profit fan project, not affiliated with them, Steam or Sony.

**Required Steam version:** App ID 1484720, build 19883523, with the `data.win` size and SHA-256 listed above.

**Requirements:** HENkaku or Enso, VitaShell and `libshacccg.suprx`. Build steps are the same as in the Spanish section. Details (in Spanish): [docs/ROADMAP.md](docs/ROADMAP.md).

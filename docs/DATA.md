# Datos del juego que hacen falta

El repositorio y el VPK solo traen el motor. Cada persona convierte los datos de **su propia copia** (Steam, App ID 1484720, build 19883523; tamaño y SHA-256 de `data.win` en el [README](../README.md)).

| Origen (carpeta del juego) | Herramienta | Destino en la Vita |
|---|---|---|
| `data.win`, audio y texturas | `deconv "<carpeta del juego>" datos` (`motor/tools/deconv.cpp`) | `ux0:data/deadestate/datos/` |
| Los 17 `.mp4` (opcionales) | `python -I tools/videos.py "<carpeta del juego>" videos` (necesita ffmpeg) | `ux0:data/deadestate/videos/` |

`deconv` genera `game.dat` (sin texturas ni audio), `tex/` (páginas DXT5+LZ4) y `audio/`. Los vídeos salen a 640x368, H.264 main, unos 51 MB en total; sin ellos las secuencias se omiten.

Fuentes propias para el menú MODS (opcionales): `.ttf` en `ux0:data/deadestate/fuentes/`.

Partidas, opciones y registro quedan en `ux0:data/deadestate/save/`.

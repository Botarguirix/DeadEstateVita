# Cómo se prueba

## En PC (`derun`)

`derun <datos> <carpeta de partidas> [opciones]`: el mismo motor con SDL2. Opciones: `--frames N`, `--det` (determinista), `--hash N` (huella de lógica e imagen cada N fotogramas), `--shot`, `--goto`, `--pad`, `--eje`, `--key`, `--hold`, `--bot`, `--pon`, `--turbo`, `--prof`, `--verbose`, `--dump`, `--ver`, `--mando`.

Cada optimización se comprueba con `--det --hash`: las huellas de lógica tienen que coincidir con las de antes. Las huellas necesitan una carpeta de partidas nueva y, para ser estables, una copia de los datos sin sonido.

`DE_COMPLETO=1` apaga los recortes visuales; `DE_DESTINOS=N` baja el tope de destinos de dibujo para forzar los cambios.

## En la Vita (guion)

Si existe `ux0:data/deadestate/save/guion.txt`, el juego lo ejecuta solo y escribe en `save/dead.log` los fps, lógica, dibujo y memoria.

| Línea | Qué hace |
|---|---|
| `semilla N` | fija el azar |
| `pad F B D` | pulsa el botón B desde el fotograma F durante D (0 ✕, 1 ○, 2 □, 3 △, 4 y 5 táctil, 6 L, 7 R, 8 Select, 9 Start, 12-15 cruceta) |
| `bot F` | desde F juega solo |
| `inmortal F x` | jugador inmortal |
| `ve F sala` | salta a una sala |
| `pon F objeto:variable:número` | cambia una variable (con `?` la escribe en el registro) |
| `pelicula F nombre.mp4` | abre un vídeo |
| `fin F` | termina en el fotograma F |

Saltar a una sala no equivale a llegar jugando: falta el estado que la partida habría preparado.

## Volcados

`python tools/lee_volcado.py volcado.psp2dmp devita.velf` muestra los hilos, el motivo de la parada y la pila aproximada.

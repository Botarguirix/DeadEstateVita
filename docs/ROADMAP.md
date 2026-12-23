# Dead Estate en PS Vita: hoja de ruta

Leyenda: ✅ visto en la Vita · 🟡 hecho, sin verificar en la Vita · 🖥️ visto solo en PC o Vita3K · ⬜ sin empezar

**Estado (23-12-2026, build t08): arranca y se juegan las primeras salas en una Vita real a 27-30 fps, sin sonido todavía.** Falta llegar a 60.

## Fases

| Fase | Estado | Detalle |
|---|---|---|
| Análisis y viabilidad | 🖥️ | [VIABILIDAD_DEAD_ESTATE.md](../VIABILIDAD_DEAD_ESTATE.md) |
| Convertidor de datos (`deconv`) | 🖥️ | 352 páginas DXT5+LZ4 (47 MB en disco), 543 sonidos (372 MB) |
| Runner propio, bytecode 17 | 🖥️ | Título, menús, selección, varias salas, enemigos, daño, dinero, muerte y nueva partida, con un bot de 7.000 fotogramas |
| Determinismo en PC (`--det`, `--hash`) | 🖥️ | 56 huellas iguales entre dos ejecuciones |
| VPK instalable | ✅ | Instalado y abierto en una PCH-1101 (`DEST00001`, build t01) |
| Vita3K propio | 🖥️ | Menús y primera sala con combate; unos 550 fotogramas de juego sin fallos |
| Primera prueba en una Vita | ✅ | Título, menús, selección, primera sala y paso a la segunda, con HUD, arma y disparos; unos 2 minutos sin cierres |
| Rendimiento a 60 fps | ⬜ | Medido: ver tabla. El menú va a 60; las primeras salas, a 26-30 |
| Descartar lo que cae fuera de la superficie y recortes inútiles | 🖥️ | De 322 a 103 lotes por fotograma en la primera sala (contado en PC). En la Vita (t06) también unos 105, sin medida aislada de lo que ahorra |
| Contorno del HUD con 8 lecturas en vez de los bucles | ✅ | Era lo que más pesaba en la GPU: con el anterior, apagarlo bajaba el fotograma de unos 62 a 35 ms. 137 huellas iguales al shader original en PC |
| Intérprete: superinstrucciones, búsqueda por objeto padre, letras y choques | ✅ | Lógica de 16-18 ms (t04) a 10-13 ms (t06) en la segunda sala; 137 huellas iguales en PC con sonido y 126 sin él |
| Choques por filas, reserva propia de memoria y atajo de botones | ✅ | t08: lógica de la segunda sala de 10-13 ms (t06) a 8-11 ms. 281 huellas iguales en PC |
| OpenGL en otro núcleo (`glcola.h`) | 🖥️ | t09: el juego anota las llamadas y otro hilo las ejecuta. 281 huellas iguales en PC, donde la cola funciona sin hilo; con hilo está sin probar |
| Cierre al entrar en la primera sala | 🟡 | Causa encontrada y corregida (ver «Cierre −1,0»); tres pruebas en la Vita (t06, t07 y t08) de unos 2 minutos sin cierre |
| Sonido en la Vita | ⬜ | 58 WAV grandes pasados a OGG: de 357 a 185 MB; 52 huellas de lógica iguales en PC. Copiado casi entero, sin probar |
| Jefes, tienda, pisos 2 en adelante, Assignment Anya, guardar y cargar | ⬜ | Sin probar en ninguna plataforma |
| Vídeos y secuencias | ⬜ | Ahora se omiten y el juego sigue |
| Menús MODS y TRUCOS | ⬜ | SELECT y SELECT+L+R |
| Paquete para otras personas (convertidor + VPK) | ⬜ | El VPK ya no lleva datos del juego |

## Medidas en la Vita

PCH-1101, CPU 444 MHz, GPU 222 MHz, DMR, build t01, sin sonido (23-12-2026):

| Lugar | fps | Lógica | Dibujo | Lotes |
|---|---|---|---|---|
| Título | 59,9 | 1,1 ms | 8,1 ms | 36 |
| Menú principal | 59,9 | 1,8 ms | 6,3 ms | 28 |
| Selección de personaje | 44-55 | 3,5-5,1 ms | 5,7-15,6 ms | 25-129 |
| Primera sala | 16,4 | 12,9 ms | 47,6 ms | 338 |
| Segunda sala | 15,9 | 12,2 ms | 34,1 ms | 325 |

Build t06, misma consola y relojes, sin sonido, bot jugando:

| Lugar | fps | Lógica | Dibujo | Lotes |
|---|---|---|---|---|
| Menú principal | 57-60 | 1,3-1,5 ms | 6,7-8,6 ms | 28-33 |
| Selección de personaje | 51-55 | 3,0-3,4 ms | 6,5-9,1 ms | 23-34 |
| Primera sala | 28,2 | 9,9 ms | 17,8 ms | 105 |
| Segunda sala, con enemigos | 25,9-30,3 | 10,1-13,4 ms | 16,6-23,0 ms | 104-175 |

Build t08, igual que la anterior: segunda sala a 26,9-30,3 fps, lógica 7,7-10,7 ms y dibujo 16,6-22,7 ms. Ahora manda el dibujo: texto del tutorial 5,6 ms y HUD del jugador 3,9 ms. Las paredes bajan de 2,3 a 0,6 ms y el enemigo de 2,2 a 1,3 ms.

Lo que más pesa en la segunda sala (t06): texto del tutorial 5,9 ms, HUD del jugador 4,0 ms, paredes 2,3 ms y el enemigo 2,2 ms por fotograma.

En la t01: heap 23 MB y texturas 47 MB en juego; 149 MB de memoria de vitaGL libres. Arranque hasta el primer fotograma: 6,1 s.

## Problemas conocidos

- Vita3K: el modo de pruebas `rapido` (avanzar sin dibujar) hizo caer el programa una vez con una escritura inválida y al emulador dos. En modo normal no ha pasado. La causa no está demostrada: vigilarlo en la Vita.
- Sin implementar: `buffer_get_surface`, `buffer_set_surface`, `sprite_save`, `sprite_save_strip`, `is_debug_overlay_open`.
- Las huellas con sonido pueden variar entre dos ejecuciones en PC, porque el juego pregunta si un sonido sigue sonando y eso depende del hilo que carga los archivos (sospecha, no demostrado). Para comparar versiones se usa una copia de los datos sin sonido, que sí es estable.
- La primera vez que se entra a una sala se compila `sh_outline` y hay una pausa de unos 5,4 s; después queda en caché.

## Cierre −1,0 (t02, t03 y t05)

- Síntoma: la Vita cerraba el juego al entrar en la primera sala, dentro de `malloc`, con el valor −1,0 (`0xBF800000`) en un registro.
- Causa, vista en el volcado de la t05: vitaGL escribe los arrays `uniform float X[4]` cada 8 bytes, pero el bloque del shader los tiene cada 4. Con 8 arrays seguidos (el cambio de colores de los personajes) cada uno pisaba al siguiente y el último se salía 16 bytes del bloque.
- Arreglo: el motor convierte esos arrays en `vec4` antes de compilar el shader y no deja enviar más valores de los que caben.
- También se vigilan los errores de GXM que vitaGL no mira (`[gxm]` en el registro).

## Cambios respecto al original

- Contorno del HUD (`sh_outline`): el shader original salía en blanco al compilarse para la Vita. Se usa uno equivalente sin bucles; en PC la imagen es idéntica en las 56 huellas comparadas.

## Controles

Cruz disparar/aceptar · Círculo saltar · Cuadrado mapa · Triángulo o mitad derecha táctil reciclar · L saltar · R disparar · mitad izquierda táctil especial · Start pausa · sticks mover y apuntar.

## Decisiones pendientes

- Vídeos: convertirlos (unos 334 MB) o dejarlos fuera.

## Próximos pasos

1. Medir en la Vita la t09 (OpenGL en otro núcleo) y el sonido.
2. Bajar el texto del tutorial y el HUD, que suman unos 9,5 ms por fotograma.
3. Partidas más largas en la Vita para confirmar que el cierre no vuelve.
4. Guardado, jefes y resto de pisos.
5. Imagen de controles y resto de documentos de la guía de publicación.

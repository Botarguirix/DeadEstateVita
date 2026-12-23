# Dead Estate en PS Vita: estudio de viabilidad

Fecha: 7 de diciembre de 2026. Estudio independiente: no usa código ni datos de otros proyectos.

## Veredicto provisional

**Posible, pero difícil y sin demostrar.** Nada de este juego se ha ejecutado todavía fuera de Windows: lo que sigue sale de analizar sus archivos. Falta la prueba decisiva (abajo).

## El juego

| Dato | Valor |
|---|---|
| Versión analizada | Steam 1484720, build 19883523 |
| Motor | GameMaker moderno (por el formato, 2023.8 o posterior), 64 bits |
| Lógica | Bytecode 17 en máquina virtual (no YYC) |
| Tamaño del código | 2.519 KiB, 431.259 instrucciones, 6.446 entradas |
| Objetos / sprites / salas | 1.869 / 5.541 / 1.295 |
| Resolución y ritmo | 480×270 (la mitad de 960×540) a 60 fps |
| Texturas | 110 páginas, 3 de 8192×8192; 322 MiB en DXT5 |
| Shaders | 23 |
| Audio aparte | 366 MB en dos grupos |
| Vídeos | unos 334 MB |

## A favor

- La lógica está en bytecode, así que se puede interpretar. Si fuera YYC habría que traducir código x86.
- La resolución encaja con la pantalla de la Vita a escala ×2.
- Las salas son pequeñas: 34 instancias colocadas de media y 339 como máximo (más lo que se cree al jugar).
- Hay un motor abierto, Butterscotch, que declara compatibilidad con bytecode 17 y con la Vita. DELTARUNE funciona con él en la consola, a 30 fps fijos según su autor.

## En contra

1. **Texturas.** El grupo principal ocupa 162 MiB en DXT5 y la Vita no admite texturas de más de 4096. Hay que volver a empaquetar las páginas y cargar solo lo que use cada sala.
2. **GML moderno.** Usa a fondo estructuras, métodos, constructores, arrays nuevos, capas y secuencias.
3. **Efectos.** Cambia de superficie en 230 puntos del código y de shader en 108. Cada cambio es caro en la GPU de la Vita.
4. **Procesador.** Es un juego de disparos con muchos proyectiles. No hay ninguna medida de cuánto costaría por fotograma.
5. **Vídeos, Steam y GMLive.** Habría que convertir u omitir los vídeos y sustituir las llamadas de Steam.

## Caminos

| Camino | Valoración |
|---|---|
| Butterscotch | **Recomendado para probar.** No consta que nadie lo haya probado con este juego |
| YoYo Loader | Poco probable: no encontré ninguna prueba con este juego, y gmloader, un proyecto emparentado, llega a GameMaker 2022.x |
| Motor propio desde cero | Meses de trabajo: de 693 funciones integradas, muchas son de GMS 2.3+ |

## Prueba decisiva

1. Ejecutar el juego en PC con Butterscotch: título, selección de personaje y primera planta.
2. Anotar funciones, shaders y efectos que falten.
3. Si se puede jugar una planta, reempaquetar texturas y medir una sala con enemigos en la Vita.

**Seguir** si una planta se juega en PC y la Vita llega a 30 fps en combate. **Parar** si falla GML básico difícil de arreglar o si el combate queda por debajo de 20 fps.

## Límites legales

Hace falta tener el juego comprado. Ni sus datos ni un paquete que los contenga se pueden compartir. GitHub indica que Butterscotch tiene licencia AGPL-3.0 (un port derivado habla de MPL 2.0): si se publica un port, hay que publicar también su código.

## Fuentes

- [Butterscotch](https://github.com/ButterscotchRunner/Butterscotch)
- [DELTARUNE para Vita](https://github.com/WolffsRoom/DeltaruneVita)
- [PortMaster: GameMaker](https://jantrueno.github.io/PortMaster-Wiki/contribute/porting/engines/gamemaker-studio)
- Los datos del juego salen de `tools/datos.py`, `tools/detalle.py` y `tools/grupos.py`.

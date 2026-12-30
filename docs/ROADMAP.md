# Dead Estate en PS Vita: hoja de ruta

Leyenda: ✅ visto en la Vita · 🟡 hecho, sin verificar en la Vita · 🖥️ visto solo en PC o Vita3K · ⬜ sin empezar

**Estado (24-12-2026): publicada la [0.2.2-alpha](https://github.com/Botarguirix/DeadEstateVita/releases/tag/v0.2.2-alpha) como preliminar, solo con el motor: 42-49 fps en salas normales.** La compilación personal, con scripts del juego pasados a C++ (no se publican), va a 58-60 fps con los enemigos normales y sin parones de más de 50 ms entre salas, salvo al entrar en la primera (~75 ms, t38). Con muchos enemigos acumulados baja (35,7 fps de media en la prueba de la t53). Empezar la partida cuesta ~210 ms. Solo se han medido las primeras salas, con partida automática.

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
| Rendimiento a 60 fps | ⬜ | Medido: ver tabla. El menú va a 57-60; la segunda sala, a 58-60 (t29), combate incluido |
| Descartar lo que cae fuera de la superficie y recortes inútiles | 🖥️ | De 322 a 103 lotes por fotograma en la primera sala (contado en PC). En la Vita (t06) también unos 105, sin medida aislada de lo que ahorra |
| Contorno del HUD con 8 lecturas en vez de los bucles | ✅ | Era lo que más pesaba en la GPU: con el anterior, apagarlo bajaba el fotograma de unos 62 a 35 ms. 137 huellas iguales al shader original en PC |
| Intérprete: superinstrucciones, búsqueda por objeto padre, letras y choques | ✅ | Lógica de 16-18 ms (t04) a 10-13 ms (t06) en la segunda sala; 137 huellas iguales en PC con sonido y 126 sin él |
| Choques por filas, reserva propia de memoria y atajo de botones | ✅ | t08: lógica de la segunda sala de 10-13 ms (t06) a 8-11 ms. 281 huellas iguales en PC |
| OpenGL en otro núcleo (`glcola.h`) | ✅ | t09: el dibujo en el hilo del juego baja de unos 17-23 a 13-14 ms. Los fps casi no suben porque entonces espera a la GPU. 281 huellas iguales en PC |
| Intérprete con saltos directos | 🟡 | En la Vita desde la t11, sin medida aislada de lo que ahorra. 281 huellas iguales en PC |
| Dibujar solo las casillas pintadas de cada superficie | ✅ | Rejilla de 16×16 por superficie. En la t15 ahorra 1-1,5 ms de GPU; después se extendió al contorno del HUD. 281 huellas iguales en PC |
| Cadena final en una sola pasada | ✅ | En la t15, quitar dos pasadas ahorró 2-3 ms; desde la t18 es una sola. Con filtro CRT, grano o cambio de color activos se usa el camino completo. 281 huellas iguales en PC, comparadas sin el grano de película, que cambia de sitio |
| Tramado de sombras con menos cuentas y borrado de pantalla diferido | ✅ | En la Vita desde la t18, sin medida aislada. 281 huellas iguales en PC |
| Choques: máscaras macizas, filas de 24 píxeles y objetos girados | ✅ | Los objetos girados eran lo caro: unos 25 µs por comparación. En la t24 `bullet_Step` baja de 1,55 a 0,73 ms. 281 huellas iguales en PC |
| Pantalla completa mal informada | ✅ | Error del motor: contestaba siempre «en ventana» y el juego vaciaba la caché de textos en cada fotograma. Además el texto del tutorial no se veía. Corregido en la t21: dibujo de 13 a 10 ms |
| Scripts del juego en C++ (`work/nativo/nativas.cpp`) | ✅ | `wave`, inventario, choques 3D, dibujo de objetos, restos quietos y HUD. Fuera del repo porque reproducen código del juego: sin ese archivo el motor usa el bytecode y va más lento. 281 huellas iguales en PC |
| Medidas de los textos recordadas | ✅ | t22: el texto del tutorial baja de 2,2 a 1,2 ms. 281 huellas iguales en PC |
| La imagen final se pinta junto con el HUD | ✅ | t23: la pantalla se abre una sola vez por fotograma. 281 huellas iguales en PC |
| Capas preparadas antes de la escena principal | ✅ | Sombras, luz, polvo y sangre se componen antes, y el arma se pinta directamente: de 16 a 7 pasadas de GPU y de 22,6 a 11,8 ms (suma con el sobrecoste del medidor, un solo fotograma de cada build). Lógica igual en las 281 huellas; la imagen cambia un poco |
| Física común de los objetos en C++ | ✅ | Camino corto si no hay pared; si la hay, el código del juego. 281 huellas iguales en PC |
| Texturas leídas por adelantado (`motor/vita_calientes.txt`) | ✅ | 75 páginas durante el título y los menús, y los sprites de cada sala al entrar. Antes cada página se leía al dibujarla (~90 ms). La lista solo cubre las primeras salas: ampliarla al probar otros pisos |
| Superficies huérfanas | ✅ | El juego no libera las de muchos objetos y la Vita admite unas 48. Desde la t21 (como mínimo) fallaba alguna en la primera sala y habría ido a más. Al cambiar de sala se liberan las de objetos que ya no existen: 0 errores en la t31 y la t32, 43 vivas como máximo en la t32 |
| Color del suelo por tabla (`work/nativo/suelos.inc`, fuera del repo) | ✅ | El juego leía dos píxeles de la GPU en cada sala, unos 38 ms. 281 huellas iguales en PC |
| Código del juego preparado en los ratos libres | ✅ | Antes la primera vez que se usaba un evento costaba 10-40 ms. Termina en el menú principal; gasta unos 10 MB de RAM |
| Recortes de efectos | ✅ | Ver «Cambios respecto al original». Con ellos la lógica es igual en las 281 huellas; la imagen cambia |
| Intérprete: leer `x`, `y`, `sprite_index`… directamente y mover los argumentos en vez de copiarlos | ✅ | En la Vita desde la t15, sin medida aislada. 281 huellas iguales en PC |
| Intérprete compilado en modo ARM | ✅ | Probado en la t16: sin mejora apreciable, descartado |
| Cierre al entrar en la primera sala | ✅ | Causa encontrada y corregida (ver «Cierre −1,0»); no ha vuelto en las pruebas de la t06 a la t12, una de ellas (t09) de unos 25 minutos |
| Sonido en la Vita | ✅ | Corregido en la 0.9.2 y comprobado de oído (29-12, t164). 58 WAV grandes pasados a OGG: de 357 a 185 MB |
| Recorrido de todas las salas | 🖥️ | 24-12: se entra en las 1284 salas en PC (partida nueva, jugador inmortal, unos 900 fotogramas cada una). Repetido con los arreglos de galería y memoria: las 1284 aguantan, sin ningún aviso nuevo; antes del arreglo había cierres al cargar pisos y 25 salas de Anya colgadas. No prueba que jefes, tiendas o pisos se puedan jugar |
| Cierre al cargar pisos (lista de salas movida en memoria) | ✅ | El motor guardaba punteros a la lista de salas y los generadores de pisos duplican salas. Corregido en la 0.2.1-alpha; en la Vita (t73, VPK publicado) carga el tercer piso y sigue jugando. Allí, con muchos enemigos, 18-30 fps |
| `json_stringify` con referencias circulares | 🖥️ | Congelaba el modo de Anya al crear contenedores. Corregido en la 0.2.1-alpha; comprobado solo en PC |
| Assignment Anya | 🖥️ | En PC (24-12): título, partida nueva, introducción, tres pasos entre dos salas con bot y **Continue** con un guardado preparado a mano, sin cuelgues. No se ha guardado desde dentro ni se ha jugado entero |
| Guardado y carga de partida | 🖥️ | Se escriben y se releen `save.sav`, `settings.sav` y `currentrun.sav`; **Continue** retoma en el piso 2 sin errores |
| Combates de jefe | 🖥️ | Las 48 salas de jefe aguantan unos 7.000 fotogramas cada una en PC (bot inmortal), sin cierres, cuelgues ni avisos. No prueba que se puedan ganar |
| Tienda, jefes y otros pisos en la Vita | ✅ | Recorrido t76 sin cuelgues ni errores de GPU (saltando a cada sala): tienda 57-58 fps, jefes de los pisos 1 y 2 a 37-49, pisos 2 y 4 a 44-50, piso 3 a 59,9 con sus enemigos (18-30 con 20 añadidos). Sin jugarlos |
| Jugar jefes, tienda, pisos 2 en adelante y Assignment Anya | ⬜ | Solo se ha entrado en sus salas, sin jugarlas |
| Vídeos y secuencias | 🟡 | La intro se ha visto en la Vita a 60 fps; el sonido y los demás vídeos, sin comprobar. Sin los vídeos convertidos, se omiten y el juego sigue |
| Menú MODS (L+R+SELECT) | ✅ | Fuente del texto (la original, cuatro del sistema de la Vita y 15 libres, más las `.ttf` de `ux0:data/deadestate/fuentes/`) e interruptores solo visuales: partículas, sangre, restos, luces, sombras y polvo. Visto en la Vita: el menú, Press Start 2P en partida y todo apagado a 60 fps (partida ligera). Todo apagado, la lógica es igual en las 281 huellas; sin tocar nada, el juego sale idéntico. Las del sistema: vistas la de remates en el menú y la negrita en partida. Publicado en la 0.2.0-alpha |
| Paquete para otras personas (convertidor + VPK) | ✅ | Publicado como v0.2.0-alpha: VPK solo con el motor, probado en la Vita, y `deconv.exe`, probado solo en este PC. Nadie ajeno ha seguido la instalación |
| Imagen de controles (`docs/controls.png`) | 🖥️ | Sale de `tools/make_controls.py`, con el mapeo del código y los botones por defecto del juego. Los controles no se han probado uno a uno a mano |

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

Build t09, con sonido: segunda sala a 27-29 fps, lógica 7,7-11 ms, dibujo 12,9-14,4 ms y 10-15 ms esperando al hilo de OpenGL.

Build t11, midiendo la GPU (el medidor espera a que termine, así que quita algo de solape): el hilo de OpenGL tarda unos 36-38 ms, de los que 5 son órdenes y 30-33 son GPU. En el menú de personajes la GPU ya gasta unos 15 ms.

Build t12, cada escena por separado (con unos 0,6 ms de sobrecoste por escena): 33 escenas en la segunda sala. Lo más caro es el contorno del HUD (5,0 y 3,7 ms) y las pasadas finales a pantalla completa (1,1-1,9 ms cada una).

Build t15, midiendo la GPU: segunda sala a 30-31,7 fps, lógica 8-10,5 ms, dibujo 13-15,6 ms, hilo de OpenGL 31,5 ms.

Build t17, midiendo la GPU: 38-40,5 fps, hilo de OpenGL 19-23 ms. Es orientativa: esa versión aún tenía un error de color en la pasada final, corregido en la t18.

Build t18, sin medidor de GPU: segunda sala a 38-43 fps, lógica 8,7-10,4 ms, dibujo 10-15 ms. En el último tramo, con más carga, 34 fps.

De la t20 a la t26, misma partida automática, sin medidor de GPU (segunda sala; desde la t25 incluye combate):

| Build | Cambio | fps | Lógica | Dibujo |
|---|---|---|---|---|
| t20 | scripts en C++ y minimapa | 42-44 | 7,4-9,7 ms | 10,3-13,0 ms |
| t21 | pantalla completa bien informada | 46-49 | 7,7-9,1 ms | 8,7-10,4 ms |
| t23 | medidas recordadas, HUD alterno e imagen final única | 50-57 | 7,4-9,1 ms | 7,7-10,3 ms |
| t24 | choques de objetos girados | 54-56 | 7,1-7,7 ms | 7,8-9,1 ms |
| t25 | HUD solo cuando se usa, restos quietos | 57-59 en calma, 48-53 en combate | 6,3-8,5 ms | 7,1-10,9 ms |
| t26 | capa de sangre uno de cada cuatro | 56-59 en calma, 53-58 en combate | 7,0-7,7 ms | 7,2-9,8 ms |
| t28 | capas preparadas antes de la escena y física en C++ | 59-60 en calma, 55-58 en combate | 6,5-7,2 ms | 7,7-9,5 ms |
| t29 | sin medidores, como se juega | 58-60, combate incluido | 4,8-5,6 ms | 5,1-6,4 ms |
| t32 | cambios de sala y superficies huérfanas | 59-60, combate incluido | 4,0-5,5 ms | 3,6-5,9 ms |

Prueba dura (orden `creaN` e `inmortal` del guion): diez enemigos fuertes de golpe cada diez segundos en la misma sala, con el jugador inmortal y sin quitar los que siguen vivos. Es más de lo visto en las primeras salas. Fotogramas por segundo:

| Build | Cambio | 1.ª oleada | 2.ª y 3.ª | De la 4.ª en adelante |
|---|---|---|---|---|
| t33 | mapa del piso en C++ | 44-46 | 38-43 | 28-37 |
| t34 | pasos pequeños en C++ (charcos, sangre, choques) | 44-51 | 42-43 | 30-39 |
| t35 | entrada, enemigos y trozos en C++; partículas agrupadas por página | 47-52 | 44-46 | 34-42 |
| t37 | como mucho 96 partículas por sistema | 49-57 | 51-54 | 34-45 |
| t38 | líneas de visión, dibujo común y rutas de los enemigos | 50-57 | 52-57 | 28-48 |

**t53, tope de restos** (recorte): como mucho 48 trozos quietos en el suelo; los demás se borran. En la partida de muchos enemigos, de 32,8 a 35,7 fps de media (t50 frente a t53, una partida cada una). En PC, sin contar los restos, la lógica es idéntica en las 281 comparaciones; con los recortes desactivados, todo es idéntico. Publicado en la 0.2.0-alpha.

Perfil de la t50 con muchos enemigos, en ms por fotograma: dibujo común de los objetos 3,9 · `pimple` 1,3 (solo 2-3 a la vez) · HUD 1,2 · restos 1,2 · fin de paso de enemigo 1,0 · textos flotantes 1,0.

La t36 es la t35 con el medidor encendido y no se compara. Lo que más pesaba en ella: dibujo común de los objetos 3,3 ms, enemigo fuera de la sala 2,3 ms, `pimple` 1,4 ms y HUD 1,2 ms por fotograma.

Hasta la t28 se medía con el medidor de eventos encendido, que él solo gasta unos 4-5 ms por fotograma: la t29 no se puede comparar directamente con las anteriores. En la t26, la tercera sala iba a 47-57 fps; en la t29, a 60 tras un parón de 0,27 s al entrar, aunque con poca carga. Las partidas en la consola no son idénticas entre sí, así que las diferencias pequeñas no cuentan.

Peor fotograma al cambiar de sala (ms; la t30 con el medidor encendido). De la t21 a la t30 las medidas tienen alguna superficie sin crear:

| Cambio | t29 | t30 | t31 | t32 |
|---|---|---|---|---|
| A la primera sala | 817 | 276 | 86 | 76 |
| A la segunda | 310 | 149 | 96 | menos de 40 |
| A la tercera | 269 | 113 | menos de 40 | menos de 40 |

Lo que más pesa en la segunda sala (t06): texto del tutorial 5,9 ms, HUD del jugador 4,0 ms, paredes 2,3 ms y el enemigo 2,2 ms por fotograma.

En la t01: heap 23 MB y texturas 47 MB en juego; 149 MB de memoria de vitaGL libres. Arranque hasta el primer fotograma: 6,1 s.

### Versión pública (solo el motor, sin los scripts pasados a C++)

Compilada desde una copia limpia del repo. Publicada como v0.1.0-alpha (preliminar); el VPK es el de las pruebas t42-t46.

**v0.2.0-alpha** (menú MODS), también desde una copia limpia: en PC, lógica idéntica en 281 comparaciones; en la Vita (t67-t69), sin errores de GPU ni congelamientos, 42-49 fps en salas normales y 32-39 de media en el combate grande.

**v0.2.2-alpha** (polvo apagado de serie), copia limpia: en PC, lógica idéntica en 281 comparaciones; en la Vita (t82), sin errores ni cuelgues, 30-32 fps en el jefe del piso 1 y unos 39 en el piso 3.

| Build | Fps en salas normales | Empezar la partida | Nota |
|---|---|---|---|
| t39 | 47-49 (42 en combate) | ~540 ms | sin errores GXM |
| t40 | 45-49 | - | **se quedó congelada** |
| t41 | 42-49 | - | sin errores GXM |

En PC su lógica es idéntica en las 281 comparaciones y el conversor genera los mismos datos. En la consola, el hilo de OpenGL tarda ~19-22 ms por fotograma.

## Qué pesa cada efecto (Vita, jefe del piso 1, t80)

Partiendo de 43 fps, apagando en este orden: partículas +1, luces +2, sombras +5, polvo +3 a +5; con sangre y restos también, 55-56. Manda la GPU: la sala de jefe usa 14 pasadas frente a unas 7 de una normal. En el combate con enemigos del piso 1, todo apagado sube de 49,3 a 53,1 fps de media (t77 y t78, una tanda cada una).

**Jefes (t83):** la entrada del jefe se seguía calculando todo el combate con un recorte que ya la borraba entera; ahora se salta (en el motor, misma imagen en PC). Jefe del piso 1: de 44-47 a **56-59 fps**; piso 2: de 47-48 a **58-59**. Componer además el fondo y la pared del paso norte antes de la escena principal no dio mejora medible (t84) y se quitó.

**Parones (t85 y t86):** los shaders se compilan al arrancar (6 s la primera vez, 0,1 s después; antes `shWave` paraba 564 ms al entrar al piso 2) y se precargan las cinco páginas de textura de la tienda y los pisos. Entrar al piso 2: de 736 a unos 156 ms; tienda: de 318-340 a 138 ms. Lo que queda (70-200 ms al entrar en un piso) es la generación, en la lógica.

**Vídeos (t97-t99):** `tools/videos.py` convierte los 17 a 640x368 (51 MB) y se reproducen con `sceAvPlayer`; la intro se ha visto en la Vita a 60 fps. El sonido y el resto de vídeos están sin comprobar. Para el decodificador, vitaGL deja libre la memoria contigua y 16 MB de la de vídeo.

**Fallos del motor corregidos, presentes en la 0.2.2:** las máscaras de colisión se leían sin tener en cuenta que están recortadas a la caja (200 sprites chocaban con una forma deformada) y `instance_create_depth`/`layer` ignoraban las variables iniciales (28 llamadas, entre ellas los controladores de piso). Recorrido tras el arreglo: 1283 de 1284 salas; la que faltaba, `rmGallery`, se corrigió después (ver «Problemas conocidos»). La 0.2.3 pública coincide con la personal en las 281 huellas, imagen incluida, con los recortes apagados.

**Memoria que no se devolvía (24-12, sin probar en la Vita):** cada piso duplica 600-800 salas y el motor las copiaba enteras; además, el juego apunta cada pantalla en `global.allScreens` y no la lee ni la vacía nunca. En la t100 el heap subió de 36 a 42 MB en tres pisos, sobre 120 MB. Ahora la copia se rellena al visitarla y el recolector vacía esa lista. En PC, cuatro partidas seguidas pasando por los pisos 1 a 4 retienen 4,5 MB en vez de 23,3, con la misma lógica e imagen (281 huellas de la partida de siempre y 214 de esa sesión). El recolector paraba unos 45 ms en la Vita sin liberar casi nada; falta ver cuánto tarda ahora.

## Problemas conocidos

- **Guardar y continuar: comprobado en la Vita ✅ (29-12, t165).** Paquete de pruebas: guardar al pasar al piso 2, cerrar, continuar, guardar en el siguiente y continuar otra vez. Se recuperan piso, vida, dinero, fuerza, objetos y armas; solo cambian los pisos visitados y el tiempo, que es lo esperado. Sin volcados nuevos.
- **Sin sonido, o saturado: corregido en la 0.9.2 ✅ (29-12, t164).** `data.cpp` leía como tono el campo `SOND` +24, que en este juego vale 0 en los 543 sonidos: las voces no avanzaban ni terminaban (hasta 64 a la vez, 44 % de la onda recortada). Contar voces en el registro no bastaba para verlo: ahora `[sonido]` incluye `onda`, el recorrido de la salida (cerca de 0 = no se oye). En PC, la música del título y del piso 1 coincide con el archivo original (parecido 1,000) y las 281 huellas son iguales. En PC se graba la mezcla con `DE_WAV=archivo.raw` y `--turbo`.
- **v0.9 (27-12), visto solo en PC 🖥️:** `string_height("\n")` medía dos líneas y los menús salían con filas al doble (corregido: un salto final no abre línea); escala de ventana fija en 2 y sin las tres opciones de PC en «Video settings»; sonido con interpolación lineal. El «todo sale movido» y el mal sonido que se vio al jugar no se han reproducido ni confirmado corregidos.
- **Textos flotantes repintados en cada fotograma: corregido en la 0.2.8 ✅ (27-12, t160 a t162).** Fallo del juego: no apunta el color pintado. Cada texto partía la escena y costaba ~1,4 ms. La sala del jefe del piso 1 pasa de 15 pasadas a 9; 281 huellas iguales, imagen incluida. Jefes después, compilación personal: piso 1 ~60, piso 2 50-54, piso 4 47-57 (t161). Pública: 38-46, 34-40 y 33-39 (t162): los 60 fps no se alcanzan.
- **Cielo del jefe Leviathan con franjas (0.2.5 y 0.2.6): corregido en la 0.2.7 ✅ (visto en la Vita, 27-12).** Venían de dibujarlo a media resolución saltándose píxeles; ahora se promedian. La media resolución se queda: en la compilación personal, 50 fps con ella y 32 sin ella (t142 y t143); la compilación pública da 33-38 en la pelea (t151). El bosque se ve más ralo que en el original por el tope de partículas.
- **Menú MODS:** contador de la fuente elegida y Cuadrado para volver a la original (27-12, vistos en la Vita el contador y la ayuda; Cuadrado solo probado en PC).
- **Diavola colgaba el juego dos veces: corregido en la 0.2.5 (25-12, t120).** 1) `distance_to_object` daba -1 si solo existía la propia instancia; el original parte de 1.000.000, y el juego buscaba sitio a cada estrella mientras la distancia fuera menor que 96. 2) En la segunda fase, `enemy_Step_2` empuja al enemigo hacia el centro mientras toque un muro, y la cabeza siempre toca: si vuelve a una posición ya vista, se corta. No se sabe por qué el original no se atasca ahí. Vita: la segunda fase va a 41-60 fps. Sin probar: matarla en esa fase.
- **Dos paquetes para la Vita (25-12).** El de jugar (`DEST00001`) se compila sin guiones, bot ni órdenes de prueba. El de pruebas (`cmake -DDE_PRUEBAS=ON`, `DEST00002`, «Dead Estate PRUEBAS», icono con banda roja) lee `save_pruebas/guion.txt` y guarda en `ux0:data/deadestate/save_pruebas/`, así que las pruebas ya no tocan las partidas. Los dos comparten los datos. La versión pública es siempre la de jugar.
- **Guardar y continuar, comprobado en PC (25-12).** El juego solo guarda la partida (`currentrun.sav`) al cambiar de piso; «Continue» vuelve al principio de ese piso. Tras cerrar y abrir se recuperan piso, dinero, vida, fuerza, jarrones, objetos y armas (dos semillas). `runTime` crece porque sigue contando.
- **Palancas descentradas: corregido en la 0.2.6 (25-12, t132).** En la .76, sin tocar nada, la 0.2.5 arrastra al jugador unos 80 puntos hasta el muro y la 0.2.6 lo deja quieto. El jugador corre a toda velocidad con cualquier valor distinto de cero y el motor solo quitaba el 15 %; la palanca izquierda de la .76 marca 87 en reposo (32 %). Ahora se respeta el margen que pide el juego (40 %, opción «Stick deadzones» de sus ajustes, que antes no hacía nada). En la palanca derecha cuenta la inclinación total, para no perder precisión al apuntar; no se ha comprobado cómo lo hace el original.
- **VPK público 0.2.5 en la Vita (t131, 25-12):** Leviathan a 33-44 fps y Diavola a 43-53, sin cierres. Al saltar con `ve` de `rmEmptySpace_2` a `rmNoSpillBlood_Diavola`, el jugador puede aparecer fuera de la plataforma y Diavola se queda en el borde (también en PC con la semilla 3): es del salto de la prueba; entrar a Diavola desde una sala normal.
- **Pisos 3 a 6 en la Vita (25-12, t118 y t119, versión 0.2.4):** terminan sin errores gráficos ni volcados. Piso 3 a 48-51 fps (jefes 41-50), piso 4 a 39-40 (32-39), piso 5 a 37-40, piso 6 a 38-41, jefes alternativos a 31-52, finales a 54-60. Parones de hasta 0,46 s al generar un piso.
- **Jefe del piso 5 en PC:** hay que romper el candado para que empiece (`pon FRAME finalLock:hp:0`). Al ganar salen la escena final, los créditos y el menú; si se acaba el tiempo, el fin de partida. Poner `finalBossEvent:state` a mano repite la introducción y deja la pantalla roja: es la prueba, no el juego. Vita (t130): la pelea corre entera con el candado roto, a 35-52 fps, sin cierres; allí no se llegó a ganar. Leviathan en combate: 32-43 fps.
- **Sala previa al jefe final a 6 fps: corregido en la 0.2.5 (25-12, t128).** `oLeviathanBackground` calculaba cada fotograma dos superficies de 960×960, dos desenfoques gaussianos y doce capas con opacidad 0, incluso sin verse. Ahora no se dibuja mientras es invisible (de 6 a 44-51 fps), y las capas de opacidad 0 se saltan en todo el juego (misma imagen y lógica en las 281 huellas). Recortes: cuando se ve, va a media resolución y sin desenfoque (`DE_COMPLETO=1` lo quita). **Sin comprobar:** forzando el fondo a visible, el cielo no aparece en PC, ni con recortes ni sin ellos; puede faltar estado de la pelea o ser un fallo del motor. La sala del jefe del piso 5 va a 60 fps saltando con el guion, pero no hay prueba de que el combate estuviera activo.
- **Cierre brusco en partida (versión pública: t104, t107 y t109; seguramente también t40): corregido (25-12).** La t110 y la t112, con el arreglo, terminan los 9.000 fotogramas sin volcados. La imagen se queda fija y el registro se corta. Los tres volcados (24 y 25-12, `work/lee_volcado.py`) acaban al reservar o liberar memoria de vitaGL, con las cabeceras pisadas por un dibujo (blanco con contorno `#0D0B2D`). vitaGL marca una textura como usada al leerla, no al dibujar dentro de ella: al borrar una superficie recién pintada soltaba su memoria al momento y la GPU acababa de pintar sobre lo que ya era de otro. Ahora esas texturas se borran 5 fotogramas después. En PC, 281 huellas iguales.
- **Carrera de memoria en el sonido, corregida (24-12).** El hilo que descomprime escribía dos señales seguidas; si el mezclador pedía el trozo siguiente entre ambas, la voz se podía borrar mientras otro hilo la usaba. En PC, con 3 ms de pausa entre las dos, el código viejo revienta y el nuevo aguanta 750 sonidos. Era un fallo real, pero no la causa del cierre de arriba: las t107 y t109 ya llevaban este arreglo.
- **Tope de 48 destinos de dibujo en partida (t110, piso 4): corregido en la 0.2.4 (25-12).** El juego deja superficies vivas sin liberarlas (enemigos muertos, controladores de pisos): hasta 43 a la vez en PC. Ahora la imagen se conserva y solo tienen destino las 38 usadas mas recientemente (`daFbo` y `enlaza` en `gfx.cpp`). PC: huellas identicas, tambien con 12 destinos (`DE_DESTINOS=12`). Vita: t113 y t114 terminan el recorrido y t115 la galeria, sin errores graficos; t116, con 12 destinos forzados (`destinos 1 12` en el guion), hace 14.800 cambios hasta el piso 2 sin errores (a 12-33 fps: es solo una prueba de esfuerzo).
- **Galería sin agotar los destinos de dibujo, corregido y comprobado en la Vita (t108, 25-12).** Creaba unos 180 cuadros en un fotograma y la consola admite unos 48 destinos: a partir de ahí fallaban. Ahora se le hace a vitaGL soltar los usados cada 6 superficies nuevas. Entra en 1,5 s (antes 3,3), va a 59 fps (antes 52) y no hay errores gráficos.
- **Galería congelada con el stick derecho, corregido y comprobado en la Vita (24-12, t105).** Empujarlo hacia arriba, a la izquierda o a la derecha dejaba el juego colgado para siempre; pasa también en la 0.2.2 y en la compilación t101. Es un fallo del propio juego: `input` guarda un número donde había una lista y la llamada siguiente no sale del bucle que la rellena. El motor la repone. 281 huellas iguales. `rmFloor4_Main54`, la otra sala que se atascaba, ya no lo hace desde el arreglo de las máscaras de colisión.
- **Congelamiento sin causa conocida (versión pública, t40).** La imagen se quedó fija en una sala normal hacia el fotograma 2.400-2.650, con el registro cortado y sin aviso de bucle largo en los scripts. No se repitió en t39, t41 ni en 24 partidas de PC. No se sabe si afecta también a la versión con scripts en C++. Con un vigilante que anota dónde se para cada hilo se jugaron cinco partidas más (t42-t46) sin que volviera a pasar: una vez en ocho partidas de consola.
- **Escenario en negro, corregido en la t33.** Con los recortes puestos, a veces solo se veía el HUD: la imagen final aplazada se perdía si se pedía mientras el HUD descansaba. En la partida de PC afectaba a 92 de 281 fotogramas comparados. Las comprobaciones no lo delataban porque daban por normales las diferencias de imagen de los recortes. No se sabe cuánto se veía en la Vita en las versiones anteriores.
- `DE_TRAZA` (solo PC) altera la imagen del fotograma que traza: no usarla junto con `--shot`.
- Las huellas necesitan una carpeta de partida nueva: con una ya usada salen 18 distintas.

- Vita3K: el modo de pruebas `rapido` (avanzar sin dibujar) hizo caer el programa una vez con una escritura inválida y al emulador dos. En modo normal no ha pasado. La causa no está demostrada: vigilarlo en la Vita.
- En una partida de PC de siete mil fotogramas la imagen salió vacía entre los fotogramas 5.550 y 5.675, con la lógica intacta. No se ha repetido en las cinco siguientes y no se sabe la causa.
- Sin implementar: `buffer_get_surface`, `buffer_set_surface`, `sprite_save`, `sprite_save_strip`, `is_debug_overlay_open`. El juego solo las usa para el perfil y el taller de Steam, una herramienta interna y la depuración: no afectan a quien juega.
- Las huellas con sonido pueden variar entre dos ejecuciones en PC, porque el juego pregunta si un sonido sigue sonando y eso depende del hilo que carga los archivos (sospecha, no demostrado). Para comparar versiones se usa una copia de los datos sin sonido, que sí es estable.
- La primera vez que se entra a una sala se compila `sh_outline` y hay una pausa de unos 5,4 s; después queda en caché.

## Cierre −1,0 (t02, t03 y t05)

- Síntoma: la Vita cerraba el juego al entrar en la primera sala, dentro de `malloc`, con el valor −1,0 (`0xBF800000`) en un registro.
- Causa, vista en el volcado de la t05: vitaGL escribe los arrays `uniform float X[4]` cada 8 bytes, pero el bloque del shader los tiene cada 4. Con 8 arrays seguidos (el cambio de colores de los personajes) cada uno pisaba al siguiente y el último se salía 16 bytes del bloque.
- Arreglo: el motor convierte esos arrays en `vec4` antes de compilar el shader y no deja enviar más valores de los que caben.
- También se vigilan los errores de GXM que vitaGL no mira (`[gxm]` en el registro).

## Cambios respecto al original

- Botones en pantalla: el juego de PC pinta los de Xbox. En la Vita salen ✕ ○ □ △, L y R, con los dibujos de PlayStation y Switch que ya trae el juego; las dos mitades del táctil («LB» y «RB» para el juego) son un rectángulo con su mitad rellena. En PC solo cambia el icono y la lógica es igual en las 281 huellas; comprobado en la Vita el de saltar (t107); `DE_ICONOS=1` lo activa en PC.
- Contorno del HUD (`sh_outline`): el shader original salía en blanco al compilarse para la Vita. Se usa uno equivalente sin bucles; en PC la imagen es idéntica en las 56 huellas comparadas.

Recortes para llegar a 60 fps (`DE_COMPLETO=1` los apaga en PC):

- Polvo en suspensión: apagado de serie (se enciende en el menú MODS). En los jefes da unos 2-3 fps (t81: 44-47 y 47-48 fps).
- Textos animados con contorno: la ondulación se refresca cada 8 fotogramas; si cambian las letras visibles, al momento.
- HUD (vida, arma, mapa y dinero): se refresca a 30 por segundo y puede ir un fotograma por detrás. La mirilla va siempre a ritmo completo.
- Sin las partículas del frasco de vida.
- Capa de manchas de sangre: se recompone uno de cada cuatro fotogramas; una mancha nueva puede tardar hasta 50 ms en verse.
- Charcos de sangre que crecen: se repintan en fotogramas alternos. El brillo del suelo sobre la sangre ya no ondula.
- Partículas (humo, fuego, chispas): con más de 32 en un sistema nace una de cada dos, con más de 64 una de cada cuatro y nunca hay más de 96. Se pintan agrupadas por página de textura, así que cambia cuál tapa a cuál.
- Hueco de las puertas: se rehace cada 30 fotogramas, o al momento si la puerta se mueve.

## Controles

![Mapa de controles](controls.png)

Cruz disparar/aceptar · Círculo saltar · Cuadrado o Select mapa · Triángulo o mitad derecha táctil reciclar · L saltar · R disparar · mitad izquierda táctil especial · Start pausa · cruceta y stick izquierdo mover · stick derecho apuntar. El táctil vale en la pantalla o en el panel trasero.

## VPK personal

`python tools/vpk_personal.py "<carpeta del juego>"` (opciones: `--arte`, `--videos`, `--deconv`, `--sin-datos`) hace el VPK desde la copia de cada persona: comprueba el SHA-256 de `data.win`, compila el conversor, convierte y compila.

- 🖥️ 28-12: ejecutado entero en este PC con los atajos presentes; termina y genera el VPK. **No instalado ni probado en una Vita.** Desde una copia limpia y sin atajos también termina: de ahí salen el `devita.vpk` y el `deconv.exe` de la 0.9.1. **Ese VPK tampoco se ha probado en una Vita.**
- 28-12: la 0.9.1 lleva el VPK público, `deconv.exe` y la herramienta adjunta en zip (probada en PC desde una carpeta vacía). Regla: `_VitaComun/conocimiento/36_RELEASE_VPK_PUBLICO_HERRAMIENTA_Y_README.md`.
- Se publica solo la herramienta. `work/nativo/nativas.cpp` y `suelos.inc` siguen fuera del repositorio porque reescriben código del juego: quien no los tenga obtiene un VPK como el público.
- Regla para todos los ports (usuario, 28-12): cada uno sube su herramienta de VPK personal; ver `_VitaComun/conocimiento/35_HERRAMIENTA_DEL_VPK_PERSONAL.md`.

## Próximos pasos

Diavola ya no cuelga el juego (corregido en la 0.2.5).

Se pueden hacer sin el usuario:

1. Jefes: 56-59 fps en los dos primeros pisos; faltan los demás pisos y los momentos con caídas a 49.
2. Parones de 70-200 ms al empezar partida y al entrar en un piso (generación): el coste está repartido en unas 7.000 llamadas a scripts pequeños, sin ninguna que destaque. Medir en la Vita lo que ahorra no copiar las salas.
3. Jugar en la Vita los pisos que faltan (3 y del 5 en adelante) vigilando los destinos cambiados en el registro.
4. Comprobar los demás vídeos, con su sonido.

Necesitan a una persona con la consola:

5. Mirar la imagen, el HUD y los textos, y probar los controles uno a uno.
6. Escuchar el sonido: hecho en la 0.9.2 (falta el de los vídeos).
7. Jugar una partida: jefes, tienda, guardar y continuar, Assignment Anya.
8. Confirmar con partidas largas que el cierre corregido el 25-12 (seguramente el de la t40) no vuelve.

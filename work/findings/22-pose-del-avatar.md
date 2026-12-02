# 22 - Pose del esqueleto del otro jugador en el avatar

- Pregunta: ¿se puede dibujar el avatar con la animación exacta del otro jugador (caminar, correr, agacharse, girar, mirar) en vez de animarlo con órdenes de caminar (`MOVE_TOWARDS`, hallazgo 19) y poses sueltas (`PLAY_ANIMATION`, hallazgo 20), que se deslizan y no tienen agachado?
- Build y SHA-256 del binario: `AI.exe` PE32 i386, `dde66521798aae8c39ed4e7a3400f561fcecfff83619d1426b9e0cedf5819a90`.
- Origen de la idea: el mod **Gagen's Playable Alien** (KaratiNOZ, <https://github.com/KaratiNOZ/AI-Playable-Alien>, GPL v2), `puppet.cpp`: en su multijugador los cuerpos de los otros jugadores son NPC del nivel a los que se les reescribe la pose. Se leyó su código como referencia y se reimplementó en C (`mod/src/pose.c`); las direcciones de abajo salen de nuestro Ghidra y del runtime, no de su código.

## Direcciones (VA con base 0x400000; RVA = VA − 0x400000)

| Qué | VA | Evidencia |
|-----|----|-----------|
| Actualización por personaje (threads de trabajo) | `FUN_006a5040` | `push 7; mov ecx,esi; call 0x692210` en `0x6a5095`; después `FUN_006a2fb0(bone, 7, out)` para los adjuntos (`0x6a50ab`…) y `mov ecx,[esi+0x24c]; call 0xbba260` para la paleta del skinning (`0x6a51b9`, `0x6a51f4`). Corre en los threads de trabajo (`TlsGetValue` del alocador de scratch). |
| Mundo del modelo de este frame | `FUN_00692210` thiscall(anim, capa), `ret 4` | prólogo `55 8B EC 83 E4 F0 83 EC 44` (9 bytes, sin direcciones relativas); escribe la matriz `anim+0x10` (4x4 por filas, traslación en `+0x40`) y acumula en `+0xCE0`. Otro llamador: `FUN_006a9620` (`0x6a96ec`, capa en `edi`). |
| Pose de modelo sincronizada | `FUN_00bba260` = `hkaPose::getSyncedPoseModelSpace` | `E8 2B FE FF FF` (`call FUN_00bba090`: modelo = padre × local según los flags de `+0x1C`) + `E9 26 F9 FF FF` (`jmp FUN_00bb9b90`: pone `+0x28 = 1` y devuelve `pose+0x10`, `ret` simple). |
| Hueso por nombre | `FUN_006b3100` thiscall(anim, nombre, capa), `ret 8` | copia el nombre (64 bytes), `FUN_00a3d0b0` lo normaliza, la capa elige una tabla (`0x163d0a8`), `FUN_00676ea0` arma la clave y `FUN_00a2c000` la busca en `*(anim+0x328)`. 37 llamadores (adjuntos, cámaras, IK). |

Estructuras (Havok, verificadas en el decompilado de `FUN_00bba090`):
- `anim` = `Character+0x3F0` (`NPC_SetInvisible`: `lea ecx,[esi+0x3f0]`). Pose de la capa 7 en `*(anim+0x24C)` (= `anim+0x230 + 7*4`).
- `hkaPose`: `+0` esqueleto, `+4` pose local (datos), `+0x10` pose de modelo (datos), `+0x14` cantidad, `+0x1C` flags por hueso, `+0x28` "modelo sincronizado".
- `hkQsTransform` = 0x30 bytes: traslación (16), rotación (cuaternión x, y, z, w; 16), escala (16).
- `hkaSkeleton`: `+0xC` padres (`int16`), `+0x18` huesos (8 bytes, nombre con el bit 0 de marca), `+0x1C` cantidad, `+0x24` pose de referencia, `+0x28` cantidad. **En el juego los esqueletos vienen sin nombres y sin la pose de referencia útil** (corrida 206): los nombres se piden con `FUN_006b3100`.

## Cómo funciona `pose.c`

1. Hook de `FUN_00692210`: al volver, si la capa es 7:
   - si es la animación de la jugadora local: sincroniza la pose, lee la rotación de modelo de 62 huesos por nombre (cuerpo y dedos; 61 en los esqueletos del juego, falta `Neck1`), la traslación de la cadera y el mundo del modelo;
   - si es la del avatar: escribe sobre su pose de modelo las rotaciones del otro, conservando los largos de hueso propios (local = padre⁻¹ × modelo, recompuesto desde la raíz), la cadera a la altura del otro (escalada) y todo el cuerpo llevado al mundo del modelo del otro (`M' = conj(qw)·qs·M`, `t' = conj(qw)·(ts − tw)`). Como pasa antes de los adjuntos y del skinning, el engine dibuja esa pose; la animación propia del NPC sigue por debajo (pose local) y se pisa en cada frame.
2. Thread principal: arma la tabla nombre → índice cuando cambia el esqueleto (la función del juego no se llama desde los threads de trabajo), manda la pose propia (`AIMP_PKT_POSE`, tipo 6, ~500 bytes, 30 por segundo; las versiones viejas lo cuentan como malo y siguen), recibe la del otro e interpola entre las dos que rodean "ahora − 100 ms" (reloj del otro = mínimo de llegada − envío, con un relajamiento de 2 ms cada 500 ms).
3. `ghost.c`: mientras llegan poses (menos de 0,5 s), el avatar solo se ubica en cada frame en la posición del otro (títere), sin `MOVE_TOWARDS` ni las poses del mod. Si dejan de llegar, vuelven las órdenes de caminar. Con el otro caído no se aplica (queda la pose de caído del mod).
4. Escala: altura de la cadera parada de cada uno = la de la pose de referencia o, si no hay (siempre en el juego), la mayor vista en la jugadora y un promedio móvil de la animación propia del avatar; escala acotada a ±15 %. Corridas 210–211: jugadora 0,92 m; obrera 0,92 m; Dave 0,92–0,93 m.

## Verificado en runtime

- Corrida 206 (aeropuerto, espejo `AIMP_GHOST_POSE_MIRROR=250`): crash en el primer frame por una entrada nula de la lista de nombres (declarada con 63 y tenía 62; `_Static_assert` desde entonces). Después: 61 de 62 huesos por nombre con `FUN_006b3100`, el avatar (copia de `scared_civvie_03`) camina con el paso de Amanda (`tmp/screenshots/20261202-206-camina1.png`, `-camina2.png`), también hacia atrás; con el traje no se puede correr ni agacharse.
- Corrida 207 (`safezone`, obrera): agachada (RS en el mando) con la postura real (`20261202-207-rs.png`), caminando agachada (`-agachada-camina.png`), corriendo a 4 m/s. 75 fps (vsync), 2 capturas y 2 aplicaciones por frame (los dos llamadores), sin excepciones.
- Corrida 208 (`AIMP_GHOST_POSE_MIRROR_FACE=1`): de frente, cara y pose naturales; con el detector de movimiento (RB) levanta el brazo como la jugadora (`20261202-208-detector.png`).
- Corrida 209: **por red** con `aimp_peer.py --echo-pose` (el peer devuelve las poses del juego corridas 2,5 m, 80 ms después): 250 mandadas y 250 recibidas cada 10 s, 1328 aplicadas, reloj del otro +107 ms.
- Corridas 210–211: avatar hombre (Dave): parado y agachado bien; escala 1,0.

## Confianza

Alta para el mecanismo (visto en el juego en todos los casos). Media para lo que no se probó: escaleras, conductos, lockers, cinemáticas y muertes (la pose se copia igual; puede verse raro si el cuerpo físico del avatar queda lejos del dibujado), y con dos máquinas.

## Preguntas abiertas

- ¿Por qué el esqueleto no trae la pose de referencia (`+0x28` distinto de la cantidad o alturas fuera de rango)? No hace falta hoy.
- Con dos máquinas: latencia real de Tailscale (el retardo de 100 ms alcanza con 30 poses por segundo si la red no pierde ráfagas).
- Huesos de la cara: no se copian (el FP de Amanda no tiene cabeza); el avatar mantiene su animación facial.

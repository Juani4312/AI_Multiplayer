# AI_Multiplayer — coop experimental para Alien: Isolation

Mod de investigación e interoperabilidad, de uso personal, sobre una copia comprada del juego.
No contiene ni redistribuye binarios, assets ni código del juego.

**Estado (2026-11-30):** experimental, ya se jugó de verdad de a dos (del Torrens al aeropuerto de Sevastopol). Dos jugadores, uno en Linux (Proton) y otro en Windows, conectados por Tailscale, juegan la misma partida: se ven, comparten los "usar", el inventario y la munición, el cliente arranca con la partida del host y, si uno cae, el otro lo revive desde una terminal de guardado. El avatar del otro jugador es un "títere": un personaje propio del mod (una copia de una civil del nivel, donde se puede) que cada frame se pone en la posición exacta del otro, con animación de caminar, correr y agacharse. Todavía no es un coop completo: la IA y el Alien corren por separado en cada máquina, las armas de fuego no se ven del otro lado y solo algunas interacciones del mundo se sincronizan. **Dónde quedamos y qué sigue:** sección "Estado actual y siguiente paso", al final.

| Parte | Qué hace | Estado |
|-------|----------|--------|
| Proxy y hook | `winmm.dll` (o `xinput1_3.dll`) proxy, hook en el loop principal, lectura del estado y la posición del jugador | ✅ Proton, Windows 10; la variante `xinput1_3` falta en Windows 11 |
| Red | UDP propio (20 paquetes/s con el estado del jugador, eventos repetidos) | ✅ por Tailscale, 0 pérdidas |
| Avatar | **personaje propio**: el mod crea una copia de un civil del nivel (una mujer si hay) que ningún guion usa, y la mueve como títere de la posición exacta del otro: camina, corre, se agacha (pose), mira hacia donde mira el otro. Aparece cuando el compañero llega al nivel y se oculta si se va. Si no se puede copiar, toma un NPC del nivel como antes | ✅ títere con dos máquinas; personaje propio con el peer (corridas 193–198) |
| "Usar" compartido | botones, cajas e ítems: el uso del otro lo repite el avatar | ✅ botones del transit con dos máquinas |
| Pines compartidos | lo que el avatar no puede usar se replica reinyectando un pin de los scripts, en los dos sentidos: el robot barredor (el ícono del "usar"), **las puertas** (el desbloqueo del mecanismo, cualquiera sea la forma de abrirla; del otro lado queda desbloqueada y se abre al acercarse), **las cajas con botín** (el primero que la abre la sortea; para el otro queda saqueada), **los generadores y las demás estaciones de energía, las opciones de las terminales y las radios** (lo que activa uno queda activado para los dos) | ✅ en una máquina con el peer (corridas 152–156, 163–169, 187) |
| Inventario compartido | lo que uno agarra lo reciben los dos; lo que uno gasta se descuenta a los dos | ✅ dos máquinas (corrida 119) |
| Copia del save | el cliente arranca con la partida del host; guardar juntos; game over con el checkpoint del host | ✅ dos máquinas (corrida 119) |
| Muerte en coop | el que cae queda caído (invencible, el Alien lo ignora); el compañero lo revive con una terminal de guardado; si caen los dos, game over | ✅ en una máquina con el peer |
| Dificultad y menú Coop | menú "Coop" del juego (en Extras): dificultad del coop y "Opciones avanzadas" (Alien, caer y revivir, guardado exigente, inventario y cajas compartidos), que decide el host | ✅ en una máquina |
| Avisos | avisos sin pausa (cartel de consejos del HUD) y con el diálogo "Warning" del juego | ✅ en una máquina (corridas 149–151) |
| Arrojables | bengala, noisemaker, molotov, minas: aparecen en la otra máquina con la misma trayectoria y quedan donde cayó el original | 🟡 vuelo ✅ con dos máquinas; dónde cae, verificado en una |
| Disparadores de los scripts | las zonas y los volúmenes de la jugadora (diálogos, cinemáticas, terminales de misión) los dispara **el primero que llega**, en las dos máquinas; los de NPCs y del Alien los decide el host. Si un script necesita al NPC que hace de avatar, se lo suelta (la historia manda) | ✅ jugado de a dos (Torrens y aeropuerto); el primero que llega, con el peer (corrida 189) |
| Pausa compartida | si uno pone pausa, el otro también (con un aviso); se reanuda cuando salen los dos | 🟡 mecanismo verificado (corrida 190); el módulo, sin probar en el juego |

El detalle de cada paso está en `work/PROGRESS.md`. La evidencia de ingeniería inversa está en `work/findings/` (hallazgos 01–21).

## Para Claude Code

- **Para instalar el mod y jugar** (por ejemplo, en la PC de un amigo): seguí [`INSTALAR_CON_CLAUDE.md`](INSTALAR_CON_CLAUDE.md).

## Instalación

Todo el detalle está en **[`INSTALACION.md`](INSTALACION.md)** (empieza con una instalación rápida de 5 pasos); para que lo instale Claude Code, [`INSTALAR_CON_CLAUDE.md`](INSTALAR_CON_CLAUDE.md). La guía cubre: requisitos, instalar en Windows y en Linux (Proton), el archivo `aimp.cfg`, la red con Tailscale, las configuraciones recomendadas para host y para el que se une, cómo arrancar una partida de a dos, la referencia de todos los parámetros y problemas comunes.

Resumen: `winmm.dll` (de `mod/dist/`) al lado de `AI.exe` en las dos máquinas (si Windows no la carga, la variante `xinput1_3.dll`; en Proton, `work/scripts/runtime_setup.sh install --preset host|join`), un `aimp.cfg` con `AIMP_NET=host` en uno y `AIMP_NET=join` + `AIMP_NET_PEER=<IP del host>:47811` en el otro (`mod/dist/aimp-host.cfg` y `aimp-join.cfg`), y las dos máquinas en la misma red de Tailscale. Log: `%LOCALAPPDATA%\AI_Multiplayer\aimp.log`.

## Build soportada

| Campo | Valor |
|-------|-------|
| Ejecutable | `AI.exe` (Windows, PE32 i386); en Linux corre con Proton |
| SHA-256 | `dde66521798aae8c39ed4e7a3400f561fcecfff83619d1426b9e0cedf5819a90` |
| Steam buildid | 4940658 |
| PE timestamp | 0x54E3199D (2015-02-17) |

Los dos jugadores **tienen que tener exactamente este hash**, los mismos datos del juego y **la misma versión del mod**: el protocolo de red está en la v2 desde el 2026-11-15 y no habla con DLLs anteriores. Con otra build del juego, el mod queda como proxy y no hace nada más.

## Estructura

- `INSTALACION.md`: instalación, configuración y referencia de parámetros (para jugar). `INSTALAR_CON_CLAUDE.md`: lo mismo, como procedimiento para Claude Code.
- `mod/`: el mod. C sin CRT, CMake, cross-compilado con mingw-w64 (i686). `mod/README.md` tiene la referencia técnica: compilación, tests, variables y log.
- `mod/dist/`: las DLL compiladas (`winmm.dll` y la variante `xinput1_3.dll`) con su `SHA256SUMS` y las configuraciones recomendadas, para usar sin toolchain.
- `work/PROGRESS.md`: estado y siguiente paso. `work/NOTES.md` y `work/LOG.md` son la bitácora; `work/HISTORIAL.md`, el resumen de cada sesión.
- `work/CONTINGENCIAS.md`: limitaciones conocidas y lo que se probó sin éxito, con lo que haría falta para resolverlas.
- `work/DESIGN_*.md`: diseño de cada parte (sesión compartida, muerte, dificultad, Alien, menú de opciones, fase 6).
- `work/findings/`: un `.md` por hallazgo de ingeniería inversa, con direcciones, evidencia y verificación en runtime.
- `work/windows/`: instrucciones y script de PowerShell para instalar y probar en Windows (`instructions.md`, `aimp_check.ps1`) y los reportes de la laptop de pruebas.
- `work/scripts/`: `runtime_setup.sh` (instalar y revertir el mod en Proton), `aimp_peer.py` (peer de prueba del protocolo: hace de otro jugador), `memsrv.py` (lector de memoria y comandos de prueba del mod), análisis de logs y trazas, `use_names.py` y `female_spawns.py` (nombres y disparadores sacados de los scripts del juego) y scripts de Ghidra (`work/scripts/ghidra/`).
- `work/tools/`: `cathode-dump` (volcados de los formatos del juego con CathodeLib) y la descarga de JPEXS FFDec. Ver "Herramientas y librerías de terceros".

## Herramientas y librerías de terceros

El mod (`mod/`, la DLL) no incluye código de terceros: es C propio, sin CRT. Lo de abajo se usa para desarrollar o para leer los datos del juego, y no se redistribuye nada del juego.

**Ideas de otros mods (créditos):**
- La pose del avatar (`mod/src/pose.c`, hallazgo 22: el avatar copia hueso por hueso la animación del otro jugador) usa la técnica de **[Gagen's Playable Alien](https://github.com/KaratiNOZ/AI-Playable-Alien)** de **KaratiNOZ** (GPL v2; [Nexus](https://www.nexusmods.com/alienisolation/mods/181)): enganchar la actualización del mundo de la animación y reescribir la pose de modelo por nombre de hueso. Se reimplementó en C con las direcciones verificadas en nuestro Ghidra; no se copió su código.
- El personaje fijo del avatar (`mod/src/skin.c`, `AIMP_SKIN`) sigue el camino de **[alien-isolation-coop](https://github.com/phoenixd123/alien-isolation-coop)** de **phoenixd123** (MIT): agregarle el personaje de la historia a los niveles que no lo traen (su herramienta `skinprep`) y pedirlo por su `DisplayModel`. Los valores del pedido de spawn por `DisplayModel` y el código de importación de `skinprep` vienen de **AI-MP — originally created by Dropper7856** (<https://github.com/Dropper7856/AIMP>), bajo su licencia no comercial con atribución (`third_party/AIMP-LICENSE.txt`). Cambios de este proyecto: la DLL no modifica los archivos del juego (sirve los niveles armados desde otra carpeta y saltea el chequeo de integridad solo para ellos) y el pedido va por el spawn de autoridad que usa el avatar propio.

| Qué | Para qué | Cómo se obtiene | Licencia |
|-----|----------|-----------------|----------|
| [CathodeLib](https://github.com/OpenCAGE/CathodeLib) (OpenCAGE, Matt Filer) | leer los formatos de CATHODE: scripts de los niveles (`COMMANDS.PAK`), personajes, UI, BML. La usa `work/tools/cathode-dump` | submódulo `work/tools/third_party/CathodeLib` (`git submodule update --init --recursive`) | MIT; sus dependencias (AlienBML, DotRecast, NanoRT…) en su `THIRD-PARTY-NOTICES.md` |
| [JPEXS Free Flash Decompiler](https://github.com/jindrapetrik/jpexs-decompiler) 26.5.0 | leer el ActionScript de la UI del juego (`.GFX`) | `work/tools/get-ffdec.sh` lo baja y verifica el SHA-256 | GPL-3 |
| [Ghidra](https://github.com/NationalSecurityAgency/ghidra) y REA | ingeniería inversa de `AI.exe` (hallazgos en `work/findings/`) | se instalan aparte | Apache 2.0 (Ghidra) |
| mingw-w64 (GCC), CMake, Wine | compilar la DLL y correr los tests | paquetes del sistema | GPL / BSD / LGPL |
| .NET SDK | compilar `cathode-dump` | paquete del sistema | MIT |
| Tailscale | red entre los dos jugadores | se instala aparte (opcional) | — |

Las herramientas sirven para orientarse y ponerle nombre a lo que ve el mod; los offsets salen siempre de Ghidra/REA o del runtime. Detalle y verificaciones: `work/tools/README.md`. Los mods de terceros del juego (UI, IA, audio) no son parte del proyecto: para probar el coop se apagan los que tocan la UI o la IA.

## Limitaciones conocidas

- No hay modelo de Amanda en tercera persona: el avatar es una copia de un civil del nivel (nunca un NPC del nivel), así que su aspecto cambia de nivel a nivel; con `AIMP_SKIN=SAMUELS` y los niveles armados con `work/tools/skinprep` es siempre Samuels (TECH_COMMS no se puede armar). En niveles sin humanos cargados no hay avatar. Desde el 2026-12-02 se mueve con la animación exacta del otro (camina, corre, se agacha, gira y mira como él: `pose.c`); si el otro tiene una versión anterior del mod, vuelve la caminata vieja, que se desliza.
- Arrojables: la réplica vuela igual; cuando el original se asienta, la réplica se borra y aparece quieta en ese punto (un "salto" corto).
- La IA de los NPCs y el Alien corren por separado en cada máquina: el Alien persigue a cada jugador en su propia máquina.
- Las armas de fuego no se ven del otro lado (el disparo ni el lanzallamas). De las interacciones del mundo, se sincronizan los botones del transit, los disparadores de zona, el robot barredor, el desbloqueo de las puertas, los generadores, las opciones de las terminales y las radios; otras interacciones en primera persona todavía hay que hacerlas en las dos máquinas.
- Los ítems sueltos quedan en el mundo de cada máquina: con el inventario compartido, lo que uno levanta lo reciben los dos, pero el otro todavía ve el ítem. Las cajas con botín, en cambio, las sortea el primero que las abre y para el otro quedan cerradas (la tapa no se ve abierta).
- Los lockers y la terminal de guardado no se replican a propósito: son acciones de cada jugador.
- Crear personajes nuevos por el camino de `SpawnCharacter` hace caer el juego; por el de autoridad funciona: la jugadora clonada es invisible (no hay modelo), pero la copia de un civil se ve y es el avatar propio (hallazgo 12 y `work/NOTES.md`, 2026-11-30).
- Mientras el compañero está en pausa no se puede abrir el menú de pausa propio (el juego no atiende START/ESC en pausa; el mod lo avisa).

Detalle y lo que haría falta para resolverlas: `work/CONTINGENCIAS.md`.

## Lo que se sabe del engine (resumen)

- El engine trae restos de un modo red: colas de RPC que en retail se ejecutan en local (hallazgos 10 y 11), replicadores de personajes con 11 tipos de mensaje cuya capa de canales quedó vacía (hallazgo 18) y un comando de control `CLIENT_PLAYERS_LOGIC_CHARACTER_RUNNING_ON_THE_HOST` sin constructor (hallazgo 19).
- Los scripts de los niveles (CATHODE) se pueden observar y reinyectar pin por pin, con una identidad estable entre máquinas, el pid (hallazgos 15 y 16). El pid se reproduce desde los archivos con CathodeLib en el 83–96 % de los casos.
- Los ids de 8 bytes que usa el juego para objetos y personajes (por ejemplo, en el RPC del "usar") son el `EntityHandle` de CathodeLib: el id de la entidad y el de la instancia de su composite. Con eso, cada objeto y cada personaje de un log tiene nombre.
- Los objetos arrojados son composites de los scripts que el mod puede instanciar con la misma posición y velocidad (hallazgo 17). Las armas de fuego también son composites.
- A los NPCs los maneja un sistema de comandos (`GOTO`, `MOVE_TOWARDS`, `FOLLOW`…) con dos controladores por personaje: uno de tareas (su IA) y uno de scripts, que su árbol de comportamiento solo ejecuta en la rama cinemática. Al jugador lo mueve un comando que lee el mando (hallazgo 19).

## Tests

`mod/test/run_tests.sh` corre con Wine, sin el juego: `test_core`, `test_probe`, `test_net`, `test_savesync`, `test_ghost`, `test_walk`, `test_own`, `test_pose`, `test_sync`, `test_throw`, `test_ctrl`, `test_pins`, `test_autopad`, `test_host` y `test_host_xinput`. Los de las partes que tocan el juego usan stubs de código máquina con los prólogos y el `ret N` reales, para validar las convenciones de llamada.

## Pruebas en una máquina

Las corridas se pueden hacer sin nadie al teclado y sin otra máquina (Linux, Proton):

1. Instalar con la config de la prueba: `work/scripts/runtime_setup.sh install --cfg "...;AIMP_AUTOPAD_FILE=C:\users\steamuser\AppData\Local\AI_Multiplayer\pad.txt"` y abrir el juego (`steam -applaunch 214490`).
2. **Mando virtual** (`mod/src/autopad.c`): lee un guion de `pad.txt`, una línea por acción, por ejemplo `P8000-10000:LY=32000` (adelante 2 s), `P12000-13260:RX=24000` (girar unos 180°) o `0-150:A` (apretar A ya). Los tiempos con `P` son relativos a la aparición del jugador. Sirve también para recorrer el menú paso a paso, con una captura en cada uno.
3. **Otro jugador:** el juego con `AIMP_NET=host` y `python3 -I work/scripts/aimp_peer.py --join 127.0.0.1:47811 --replay 3 --offset 0,0,2`: el peer repite el recorrido del jugador 3 s después, corrido 2 m. Con `--event T:tipo:hex` manda eventos (caído, pin, "usar"…) y con `--record-events` graba los que manda el juego. Al revés (`--host`), el juego hace de cliente.
4. **Comandos de prueba** (`AIMP_MEMSRV_FILE` + `AIMP_MEMSRV_TEST=1`, con `work/scripts/memsrv.py`): teletransportar al jugador (`TP`), avisos (`TIP`, `MSG`), matar (`KILL`, para el modo caído), guardar (`SAVE`). Con `AIMP_PINS_FILE`, `FIRE <pid> <pin>` reinyecta un pin de los scripts.
5. Al terminar: cerrar el juego (`pkill -x AI.exe`) y guardar el log.

## Estado actual y siguiente paso

- **Último (2026-12-02):** **el avatar copia la pose del esqueleto del otro jugador** (`pose.c`, técnica de Gagen's Playable Alien): camina, corre y se agacha con la animación real de Amanda, sin deslizarse, verificado con el peer (espejo y por red). **Personaje fijo opcional** (`AIMP_SKIN=SAMUELS`, `skin.c` + `work/tools/skinprep`): Samuels en todos los niveles sin modificar los archivos del juego, verificado en el aeropuerto. `mod/dist` al día (protocolo v3; el amigo tiene que actualizar para verlo).
- **Antes (2026-11-30, tarde):** pausa compartida verificada en el juego; **avatar propio** (copia de un civil del nivel que ningún guion maneja; aparece cuando llega el compañero y se oculta si se va) probado con el peer en el aeropuerto, `safezone` y el Torrens, y activado por defecto; sin falsas alarmas de "partidas distintas". `mod/dist` al día (protocolo v3; el amigo tiene que actualizar).
- **Antes (2026-11-29/30):** primera partida de verdad con el amigo, del Torrens al aeropuerto, y los arreglos que salieron de ahí (la historia manda sobre el avatar, zonas por el primero que llega, fps en Sevastopol, generador/terminal/radio compartidos, medikit, pausa).
- **Siguiente:** otra partida de a dos desde `saves/airport-coop.tar.gz` para ver el avatar (propio y con la pose) en las dos máquinas, y el medikit en la mano (lo tiene que probar una persona). Decidir si se copia un personaje fijo a los niveles para que el avatar sea siempre el mismo.
- Detalle y pendientes: `work/PROGRESS.md`. Historial de sesiones: `work/HISTORIAL.md`.

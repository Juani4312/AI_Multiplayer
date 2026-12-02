# Bitácora

## 2026-11-05 — Identificación de build (sección 3)

### Hechos verificados (`file`, `sha256sum`, `objdump -p/-h`)
- Instalación: `/mnt/1,8TB/SteamLibrary/steamapps/common/Alien Isolation` (Steam appid 214490, buildid 4940658).
- Ejecutable principal: `AI.exe` — `PE32 executable for MS Windows 5.01 (GUI), Intel i386`. **32 bits.**
  - SHA-256: `dde66521798aae8c39ed4e7a3400f561fcecfff83619d1426b9e0cedf5819a90`
  - PE timestamp 0x54E3199D (2015-02-17 10:36:13 UTC), ImageBase 0x00400000, SizeOfImage 0x01F81000. *(Corregido el 2026-11-05: antes decía 0x54E3199B, que es el timestamp del export directory.)*
  - DllCharacteristics 0x8140: DYNAMIC_BASE, NX_COMPAT, TS_AWARE. Tiene `.reloc` (0x21A0CA bytes).
  - Secciones: `.text .rdata .data .rsrc .reloc` — no hay sección `.bind` (no se ve wrapper SteamStub). Hipótesis, no verificado a fondo.
  - Imports: steam_api, KERNEL32, USER32, WS2_32, PSAPI, WSOCK32, imagehlp, SETUPAPI, dxgi, d3d11, XINPUT1_3, GDI32, SHELL32, ole32, WINMM, ADVAPI32, WLDAP32.
- No hay build nativa Linux (ELF) instalada.
- Proton: prefijo en `/mnt/1,8TB/SteamLibrary/steamapps/compatdata/214490`, versión `9.0-203` (Proton 9.0 Beta).

### Mods/DLLs de terceros ya presentes en la instalación (afectan la carga del mod)
| Archivo | SHA-256 | Qué es |
|---------|---------|--------|
| `d3d11.dll` | 71a8b86d…fac42 | AlienIsolationMovieFix v1.1.0.0 (emoose), proxy |
| `xinput1_3.dll` | 71a8b86d…fac42 (idéntico) | mismo MovieFix |
| `dxgi.dll` | b63df921…0658b | ReShade 6.7.3 (32-bit) |
- `aimoviefix.log` reporta EXE base 0x400000 bajo Wine (la exe se carga en su ImageBase preferida en esa corrida; no asumir que siempre es así → usar RVAs).
- Consecuencia: los slots proxy `dxgi`, `d3d11`, `xinput1_3` están ocupados. `dinput8.dll` **no** está en la tabla de imports de AI.exe (no se cargaría como proxy salvo carga dinámica, sin verificar). Candidatos estáticos libres: `WINMM.dll`, `PSAPI.DLL`, `imagehlp.dll`, `WSOCK32.dll`, `SETUPAPI.dll`, `WLDAP32.dll`.

### Entorno
- Node v26.12.1 (OK, ≥26.12.1). `ps` de procps-ng 4.0.7 (OK).
- Disponibles: git, gh (sin login), cmake, objdump. mingw-w64: pendiente verificar.

### Preguntas abiertas
- ¿Con qué build/SO juega el amigo? ¿Tiene el mismo hash de AI.exe?
- ¿El amigo tiene también MovieFix/ReShade? (no es requisito, pero cambia qué proxy usar en su máquina).
- ¿Hay carga dinámica de dinput8/version.dll? (verificar con REA, strings de LoadLibrary).

## 2026-11-05 — Setup de REA (sección 4)

REA local: `/home/juano/Documents/clones/rea`, versión 6.8.0 (commit 71f680d7c). **Sin build**: no hay `node_modules/` ni `dist/`.
Docs leídas: README, AGENTS, DISCLAIMER, installation (setup, local scope, readiness, Linux ps, Ghidra, heap), CONTRIBUTING (source build).

Requisitos según la doc:
- Ghidra 12.x (>=12.1), verificado por REA con 12.1.4 + JDK 21. Variables: `GHIDRA_INSTALL_DIR`, opcional `JAVA_HOME`, `GHIDRA_HEADLESS_MAXMEM` (default 2G), `REA_GHIDRA_STARTUP_TIMEOUT_MS`.
- Build desde el código fuente: `npm ci && npm run build:cached`. El toolchain de desarrollo fijado es Node 24.22.1 (`.nvmrc`) y npm 11.16.0. Acá hay Node 26.12.1 y npm 12.2.1: el runtime está soportado, pero el build de dev con esa versión no está verificado.
- Registro solo para este proyecto (sin `--scope project`, para no commitear `.mcp.json`):
  `claude mcp add --scope local rea --env ... -- /usr/bin/node /home/juano/Documents/clones/rea/scripts/rea.mjs mcp`

### Checklist 4.4
- [x] Node v26.12.1 (>=26.12.1)
- [x] `ps` procps-ng 4.0.7
- [ ] REA responde (falta el build)
- [ ] Ghidra arranca y abre `game/AI.exe` (Ghidra no está instalado; hay JDK 21 en /usr/bin/java)
- [x] Hash registrado: dde66521…19a90 (copia en `game/AI.exe`, verificada)

Falta también mingw-w64 (i686) para compilar el mod: el paquete `mingw-w64-gcc` 16.2.0 está en extra.

## 2026-11-05 — Decisión de plataforma y mods instalados

**Decisión (usuario):** los dos usan la build de Windows. El usuario la corre con Proton y el amigo en Windows nativo, así que hay un solo set de offsets (PE32 i386).
- La carga del mod sería la misma DLL proxy para los dos. En Windows no hace falta override si la DLL elegida no está en KnownDLLs (hipótesis, verificar para winmm). En Proton hace falta `WINEDLLOVERRIDES="<dll>=n,b" %command%`.
- Compatibilidad con ReShade: deseable, no obligatoria.
- Pendiente: el hash de `AI.exe` del amigo. Si coincide con dde66521…, también es buena evidencia de que el exe es vanilla.

**Mods detectados en la instalación del usuario** (por mtime distinto de la fecha de instalación 2026-06-06, y por `.backup/`). Ninguno toca `AI.exe`:
| Fecha | Archivos | Tipo |
|-------|----------|------|
| 2026-07-14 | `DATA/ALIENCONFIGS/*.BML`, `DATA/BEHAVIOR/*.XML` (~100 árboles de IA), `DATA/CHR_INFO/ATTRIBUTES/*.BML` (incluye ALIEN, THE_PLAYER), `BINARY_BEHAVIOR/_DIRECTORY_CONTENTS.BML` | **Gameplay/IA** (no visual) |
| 2026-07-03 | ~118 copias sueltas de esos mismos XML/BML en la raíz de `DATA/` | Probablemente extraídas por error. No verificado si el juego las lee |
| 2026-01-11 / 2026-10-05 | `BSP_LV426_PT01/WORLD/COMMANDS.PAK`, `TECH_COMMS/WORLD/COMMANDS.PAK` | **Scripts Cathode** (¿el skip de misión?) |
| 2026-10-04/05 | `LEVEL_TEXTURES*.PAK`, headers, `UI/MOVIES/*.USM`, `FONT_CONFIG`, `LENS_FLARE_CONFIG` | Visual |
| varias | `UI.PAK` (con backup), `ENGINE_SETTINGS.XML`, ReShade, MovieFix | Visual/UI |

Implicaciones:
- Análisis estático (hallazgos 01–09): solo importa `AI.exe` → no hace falta copia limpia.
- Runtime y coop: los dos tienen que tener **los mismos** COMMANDS.PAK, BEHAVIOR, ALIENCONFIGS y ATTRIBUTES. Si no, los scripts y la IA divergen. Los mods visuales dan igual.
- Para depurar el hallazgo 08 (IA del Alien) conviene tener la IA vanilla, para no confundir cambios del mod con comportamiento del engine.

## 2026-11-05 — Instalación de herramientas y build de REA
- Instalados por el usuario: `ghidra 12.1.2-2` (`/opt/ghidra`; application.java.min=21, decompiler `linux_x86_64` presente) y `mingw-w64-gcc 16.2.0-2`.
- `npm ci` en el repo de REA: OK (739 paquetes). npm 12 bloqueó el postinstall de esbuild (allowScripts). No está claro si afecta.
- `npm run build:cached`: **FALLA** con Node 26.12.1:
  `TypeError [ERR_INVALID_ARG_VALUE]: The property 'options.mode' must be one of: 'strip'. Received 'transform'` en `scripts/lib/verifier-source-loader.mjs:98` (tarea `metadata:check`). Node 26 eliminó el modo `transform` de `stripTypeScriptTypes`. Hace falta Node 24.22.1 (`.nvmrc`).
- npm publicado: `rea-agents@latest` = 6.8.0 (2026-10-25), la misma versión que el repo local (commit 71f680d7c, posiblemente con cambios posteriores al release).
- Solución: Node 24.22.1 portable en `~/tools/node-v24.22.1-linux-x64` (tarball oficial, `sha256sum -c` OK). Con eso `npm ci && npm run build:cached` → 3/3 tareas OK.
- `rea doctor --provider ghidra --json` → healthy (node, ghidra, platform, architecture, installation, version, headless, native_decompiler, java).
- MCP registrado: `claude mcp add --scope local rea --env GHIDRA_INSTALL_DIR=/opt/ghidra --env GHIDRA_HEADLESS_MAXMEM=8G --env REA_GHIDRA_STARTUP_TIMEOUT_MS=900000 -- ~/tools/node-v24.22.1-linux-x64/bin/node /home/juano/Documents/clones/rea/scripts/rea.mjs mcp` → Connected. Backup de `~/.claude.json` hecho antes.

### Checklist 4.4 (actualizado)
- [x] Node (24.22.1 para REA)
- [x] `ps` procps-ng
- [x] REA responde (`--version` 6.8.0, doctor healthy, MCP connected)
- [ ] Ghidra abre `game/AI.exe` (siguiente sesión)
- [x] Hash registrado

## 2026-11-05 — Estado de la instalación después de "reinstalar/verificar"
- El usuario cree haber reinstalado y verificado la integridad. **La evidencia dice que no** (por lo menos no después de instalar los mods): `AI.exe` sigue con hash dde66521…, appmanifest `LastUpdated` 1780718329 (2026-06-06) y buildid 4940658, ningún archivo modificado hoy, y los ~330 archivos de mods (14/07, 05/10, etc.) siguen con sus fechas. Un "verificar integridad" habría restaurado los BEHAVIOR/COMMANDS.PAK modificados.
- El amigo desinstaló el juego. Cuando lo reinstale: hash de AI.exe con `certutil -hashfile AI.exe SHA256`. Esperado: dde66521…19a90 (mismo buildid 4940658).

## 2026-11-05 — CORRECCIÓN: los datos de IA están vanilla
El usuario usó "Insane AI" en algún momento y cree haber verificado la integridad después. Evidencia (`cmp` byte a byte contra `.backup/`, cuyos archivos tienen la fecha de instalación 2026-06-06):
- 3709 de 3710 archivos de `.backup/DATA` son **idénticos** a los actuales. Solo difiere `ENGINE_SETTINGS.XML` (gráficos).
- `ALIENCONFIGS/`, `BEHAVIOR/` y `CHR_INFO/ATTRIBUTES/` son idénticos a la backup. El mtime 2026-07-14 corresponde a la restauración (verificación de Steam o desinstalación del mod), no a un mod activo. **La tabla anterior que los marcaba como "mod de IA" estaba mal.**
- Quedan restos: 24 de los ~115 XML/BML sueltos en la raíz de `DATA/` (fecha 2026-07-03) **difieren** de sus equivalentes vanilla. Probablemente son de Insane AI. Hipótesis: el engine los lee desde `DATA/BEHAVIOR/` etc. y no desde la raíz. No verificado; se puede comprobar en el hallazgo 06/08 viendo qué rutas abre el exe.
- `COMMANDS.PAK` de `BSP_LV426_PT01` (mtime 2026-01-11) y de `TECH_COMMS` (2026-10-05) no tienen backup, así que no se pueden verificar. Son compatibles con el skip de misión.
- Steam "verify integrity" compara cada archivo con los hashes del manifiesto del depot y re-descarga los que no coinciden. **No borra** archivos extra (DLLs de ReShade/MovieFix, sueltos en DATA/, `.backup/`, el `.rar`).

## 2026-11-05 — Limpieza de la carpeta del juego (autorizada por el usuario)
Backup en `/mnt/1,8TB/SteamLibrary/AlienIsolation_backup_AI_Multiplayer/`, fuera de steamapps. Las instrucciones para recuperar están en `LEEME.txt`.
- **Movidos** fuera del juego: los 116 archivos sueltos de la raíz de `DATA/` con fecha 2026-07-03 (restos de Insane AI y el `.rar` de No HUD). Ninguno existe en `.backup/DATA`, así que no son originales. Verificados con sha256 después del `mv`.
- **Copiados** (siguen en su lugar): los dos `COMMANDS.PAK` modificados. Sirven por si se hace "verificar integridad" más adelante.
- Sin tocar: ReShade, MovieFix, texturas, UI.PAK, películas, ENGINE_SETTINGS.XML, `.backup/`, `AI.exe`.
- Estado de gameplay: la IA es vanilla. Lo único de gameplay no verificado son los 2 COMMANDS.PAK (skip de misión). **Pendiente antes de la fase 5:** decidir si se restauran los originales (verificar integridad + reinstalar mods visuales) o si el amigo usa los mismos COMMANDS.PAK.

## 2026-11-05 — Proyecto de Ghidra persistente y hallazgo 01

### Proyecto de Ghidra persistente (checklist 4.4 completo)
- Para no re-analizar en cada sesión (un import fresco de REA tarda ~10 min con este binario), se creó un proyecto persistente, siguiendo `docs/installation.md` → "Reuse an existing Ghidra project":
  `GHIDRA_HEADLESS_MAXMEM=10G /opt/ghidra/support/analyzeHeadless game/ghidra AI_Multiplayer -import game/AI.exe -max-cpu 12 -scriptPath <READir>/bridge/ghidra -postScript ReaGhidraNoReturnFix.java`
  Es el mismo import que hace REA (auto-análisis por defecto + su post-script de no-return). Auto-análisis: **583 s**. NoReturnFix: `cleared=5 sites=106 refit=102`. Proyecto: `game/ghidra/AI_Multiplayer.{gpr,rep}` (437 MB, gitignored). Log en `work/evidence/ghidra-import/`.
- Ghidra crea su config en `~/.config/ghidra` y su caché en `/var/tmp/juano-ghidra/` (normal al usarlo).
- **Uso por CLI** (sin tocar la config del agente), **~10 s por consulta**:
  ```
  export PATH="$HOME/tools/node-v24.22.1-linux-x64/bin:$PATH" GHIDRA_INSTALL_DIR=/opt/ghidra GHIDRA_HEADLESS_MAXMEM=8G \
    REA_GHIDRA_PROJECT_PATH=/home/juano/Documents/Claude/AI_Multiplayer/game/ghidra/AI_Multiplayer.gpr REA_GHIDRA_PROGRAM_NAME=AI.exe
  node /home/juano/Documents/clones/rea/scripts/rea.mjs decompile /home/juano/Documents/Claude/AI_Multiplayer/game/AI.exe 0x... --provider ghidra --format json
  ```
  REA copia el `.gpr`/`.rep` a su runtime y abre la copia en `-readOnly`: el proyecto original no se toca. Modo de solo lectura: no hay renames vía REA.
- **El MCP de REA actual NO usa el proyecto** (arrancó sin `REA_GHIDRA_PROJECT_PATH`). Un `open_binary` por MCP haría otro import fresco de ~10 min. Propuesta para el usuario: ver `PROGRESS.md` (requiere su confirmación porque cambia la config del agente).
- Scripts de Ghidra propios (Java, en `work/scripts/ghidra/`), se corren sobre el proyecto con `-process AI.exe -noanalysis -readOnly`.

### Checklist 4.4
- [x] Ghidra abre `game/AI.exe` (import + análisis OK; REA lo abre en modo proyecto: `rea analyze` → 67.334 procedimientos, 31.817 strings, 7 segmentos, base 0x400000).

### Hallazgo 01 (resumen; detalle en `findings/01-inventario.md`)
- Toolchain: linker 10.0 (VS2010), CRT estático, LARGE_ADDRESS_AWARE, ASLR + DEP + /GS + SafeSEH (2391), sin CFG, sin TLS, sin firma. PDB `E:\Console\Moon-Branches\BUILD\game\pc\AI.pdb` (no distribuido).
- No hay packer, SteamStub, anti-debug ni anti-tamper (`IsDebuggerPresent` solo para asserts/nombres de threads; breakpoints por hardware en código muerto; el único `VirtualProtect` parchea la DLL de la cámara del DK2).
- Exports: 57 de libcurl + 44 de LibOVR. Sirven como huella de build en runtime (`ovr_Initialize` RVA 0xBA83B0).
- Carga dinámica: solo middleware (AMD AGS, NVAPI, LibOVR/HID/OpenGL/D2D/cámara, Havok dbghelp, libcurl ws2_32, CRT). No hay `dinput8`/`version`. `CRASHREPORTER32`/`ATIAGS` no se nombran en el EXE.
- Proxy: **`winmm.dll`** (3 funciones usadas: `timeGetTime`, `timeBeginPeriod`, `timeEndPeriod`). Falta verificar KnownDLLs en el Windows del amigo.
- RTTI: 2077 tipos, 958 en `CATHODE`. 21 rutas `__FILE__` del juego (`menace_manager.cpp`, `character_playable.cpp`, `main.cpp`, …).
- **Restos de multiplayer en el sistema de scripts de Cathode** (`IsMultiplayerMode`, `HostOnlyTrigger`, `SyncOnAllPlayers`, `NetPlayerCounter`, `NetworkedTimer`, `RespawnConfig`, …) y un log que menciona "okay in multiplayer". Hipótesis a investigar en el hallazgo 06.
- Pistas para el hallazgo 02: `SteamAPI_RunCallbacks` se llama desde `FUN_00a58eb0`, que se referencia desde una vtable (`0x13E9B5C`). `timeBeginPeriod(1)` en `FUN_00d1a7d0`, llamado desde `0xD06F0D`.

### Preguntas abiertas nuevas
- KnownDLLs del amigo: `reg query "HKLM\SYSTEM\CurrentControlSet\Control\Session Manager\KnownDLLs"` (`winmm` no tiene que estar).
- ¿Se cargan `CRASHREPORTER32.DLL`/`ATIAGS.DLL` en runtime?
- ¿Qué CLSIDs crean los 4 `CoCreateInstance`?

## 2026-11-05 — Hallazgo 02 (game loop)
Detalle en `findings/02-game-loop.md`. Evidencia en `work/evidence/h02/` (salidas de `Dump.java`).
- Cadena: entry `0xA71E61` → `___tmainCRTStartup` → `WinMain` `0xA111A0` → main del engine `0x7DAE80` (`main/main.cpp`).
- Loop principal en `0x7DB220`–`0x7DB25E`: `GameFlow::Tick` (`0x7CAD10`, ECX=`[g_root+0x48]`) + `ModeManager::Run` (`0x7A8460`, ECX=`[g_root+0x3C]`, devuelve "seguir"). `g_root` = `[0x16F0C88]`.
- `ModeManager`: anillo de 16 modos (`+0x00`), actual `+0x40`, índice `+0x44`, estado `+0x4C` (5 = corriendo → `modo->vf[+0x14]`). El modo de nivel tiene la vtable `0x12F43E8` sin RTTI; su update es `FUN_00790000`.
- **Las clases núcleo del engine no tienen RTTI.** Las 958 clases RTTI de `CATHODE` son casi todas tipos de entidad de script.
- ⚠️ Chequeo de licencia de Steam en `FUN_007cad10` (casos 3/7: crash deliberado escribiendo en NULL). No tocar.
- Opciones dev desactivadas en retail (`FUN_00d0fb70` = `return 0`, plegada por ICF). Funcionan: `monitor`, `adapter`, `benchmark`, `engine_settings`.
- Hook recomendado para la fase 1: `ModeManager::Run` (RVA `0x3A8460`, prólogo `51 53 55 56 8B F1 83 7E 4C FF`).

## 2026-11-05 — Hallazgo 03 (jugador)
Detalle en `findings/03-jugador.md`. Evidencia en `work/evidence/h03/`.
- `GetPlayer()` = `FUN_0078baf0`: `[[g_root+0x08]+0x80][0]` si `[[g_root+0x08]+0x84] != 0`. Recibe un índice que no usa. **El engine tiene un array de jugadores con contador.**
- `Character`: vtable `0x12F4FC8` (sin RTTI), constructor `0x7B2390`. Posición `+0x70/+0x74/+0x78` (Y vertical). Yaw `+0x174` en radianes [-π, π] (normalizado en `SetTransform` `0x7C2710` con 1/2π y 2π). `+0x64` = definición (tipo en `+4`).
- Vínculo estático: después de `CALL GetPlayer` se lee `[EAX+0x70..0x78]` y `[EAX+0x174]` (ver `d31.txt`).
- Pendiente (hallazgo 05): quién llena el array de jugadores y asigna `g_root+0x08`.

## 2026-11-05 — Hallazgo 04 (cámara y frame)
Detalle en `findings/04-camara-y-frame.md`. Evidencia en `work/evidence/h04/`; copia de `DATA/TASKS.TXT` en `game/data/`.
- `DATA/TASKS.TXT` define el grafo de tareas por frame (thread principal + 3 workers en PC). `FUN_007d6370` registra cada nombre con su callback (`FUN_00a1a220`).
- Cámara del jugador: `[g_root+0x58]`; cámara activa `[+0x1DC]` con cuaternión en `+0x2C` y posición en `+0x3C` (por uso).
- Timer: dt real `0x16410D0` (double), dt escalado `0x16410C0`, tiempo de juego `0x16410A8`, contador de frames `0x16410DC`.
- Renderer singleton `[0x1766A00]` (array de POVs en `+0x08`). Matrices de vista/proyección: pendiente.
- **NETZ**: `NETZ_DISPATCH` → `[g_root+0x04]->FUN_007dde20()`; `NET_AI_UPDATE` → `FUN_007dfd70()` + `[0x17073FC].FUN_007dd970()`. Capa de red del engine → hallazgo 10.

## 2026-11-05 — Hallazgo 10 (NETZ, primera parte)
Detalle en `findings/10-netz-red-del-engine.md`. Evidencia en `work/evidence/h10/`.
- `Root::Init` = `FUN_007da540`. Campos de `g_root`: `+0x04` NETZ, `+0x08` gestor de personajes/jugadores (`FUN_007da2d0` → ctor `FUN_007d9260`, 0x9FF0 bytes, recibe NETZ), `+0x3C` ModeManager, `+0x48` GameFlow, `+0x4C` `FUN_007e10d0`, `+0x58` cámara, `+0x90` `script_readable_variables.xml`, entre otros.
- NETZ: ctor `0x7E1CB0`, vtable `0x12F74FC`, 32 canales de 0x30 bytes en `+0x18`, máscara de canales sucios en `+0x10/+0x14`, transporte en `+0x69C` (`vf[1]` = enviar). **Solo el ctor escribe `+0x69C` (en 0)**: no hay transporte en retail.
- Tabla de nombres de mensajes de red en `0x16413B0` (26 tipos; logic/display character, entity manager de cliente, física, disparos, release npc/player).
- "Server created … clients" = Havok Visual Debugger (no es multiplayer).

## 2026-11-05 — Hallazgo 05 (creación de personajes, parte 1)
Detalle en `findings/05-creacion-de-personajes.md`. Evidencia en `work/evidence/h05/`.
- **Corrección al hallazgo 03:** la vtable de un personaje en runtime es `0x12F5D80` (constructor derivado `0x7CEC20`); `0x12F4FC8` es la de la clase base, que se pisa.
- API del `CharacterManager` (nombres de los `strncpy` a `0x16F17F8`): `request_character` `0x7D0470`, `finish_spawning` `0x7B80C0`, `release_player` `0x7999B0`, `release_npc` `0x7997E0`, `release_dead_npc` `0x799B50`, `cleanup_all_deleted_characters` `0x799CE0`, `update1` `0x7CC080`, `update3` `0x7CC2E0`.
- `FinishSpawning`: el flag `def+0x1C` decide jugador (vector `+0x80/+0x84`) o NPC (`+0xD0/+0xD4`). No hay límite de 1 jugador.
- `SpawnCharacter` `0x7D3B50` = slot 1 de la vtable de interfaz `0x12F68E0` (subobjeto `gestor+0x04`). Llama a NETZ (`FUN_007ddc60`) antes de `RequestCharacter`. **Ghidra no desensambló esa zona** (solo se alcanza por vtable): ojo con conclusiones de "sin referencias".

## 2026-11-05 — Hallazgo 08 (IA y múltiples jugadores, parte 1)
Detalle en `findings/08-ia-y-multiples-jugadores.md`. Evidencia en `work/evidence/h08/`.
- IA en `0x6C0000`–`0x740000` (menace `0x6CF080`, alien_attack `0x6E3DB0`, visibility `0x6FCF80`–`0x725330`).
- 24 call sites de `GetPlayer()` en IA (13 funciones); ~70 `GetPlayer()` inlineados en todo el binario.
- Loops sobre todos los jugadores: `FUN_00725330` (visibilidad: jugadores + NPCs), `FUN_00734690`, y varios del `CharacterManager` (`update1` `0x7CC080`, `0x7D3DB0`, `0x7D41B0`…).

## 2026-11-05 — Hallazgo 09 (niveles, checkpoints, guardado; parte 1)
Detalle en `findings/09-niveles-checkpoints-guardado.md`. Evidencia en `work/evidence/h09/`.
- Lista de niveles: `*(0x1BE1C4C)`; nombre `i` en `+i*0x46`; cantidad `+0x2BC0`; índice actual `+0x2BC8`.
- Comandos de la UI de menús (`FUN_0084dbe0`): 75 nombres → IDs (de 3 en 3). Ejemplos: `load_level` 0x7E, `cache_level` 0x81, `load_checkpoint` 0x99, `request_load_checkpoint` 0xD5, `back_to_frontend` 0xC3.
- Guardados en Steam Cloud (`userdata/<id>/214490/remote/`): `CHSV00/01.ais`, `MSSV01-19.ais`, `PROGRESSION.ais`, `input.cfg`; `local/settings.bin`.
- `SHGetFolderPathW(CSIDL_LOCAL_APPDATA)` es de LibOVR, no del guardado.

## 2026-11-05 — Hallazgo 06 (scripts y entidades, parte 1)
Detalle en `findings/06-scripts-y-entidades.md`. Evidencia en `work/evidence/h06/`.
- Entity manager de Cathode: `[0x174EF40]`; `Tick` `0x932040` (estado `+0xA4`, activo `+0xB8 == 1`, lote `+0x80/+0x84`).
- Las vtables de entidades de script con comportamiento (Door, TriggerSimple, HostOnlyTrigger) son idénticas entre sí: el comportamiento está en datos/handlers por tipo.
- Vftables RTTI de tipos clave listadas en el hallazgo (para identificar entidades en runtime).
- `IsMultiplayerMode` = variable booleana (los overrides son get/set genéricos).

## 2026-11-05 — Hallazgo 07 (items, parte 1)
Detalle en `findings/07-items-e-inventario.md`. Evidencia en `work/evidence/h07/`.
- `PICKUP_MANAGER_TICK` = `0x7CA0B0` → `FUN_007c51e0(dt)`: pickups/interacción solo para el jugador 0; `g_root+0xA0` (de `FUN_007b0bb0`) tiene un temporizador en `+0x55B8/+0x55C4/+0x55C8`.
- `pickup_manager.cpp` `0x786300` (casts de física); `thrown_item_manager.cpp` `0x792E00`.
- (Hallazgo 08, parte 2) Árboles de comportamiento Legend en `DATA/BEHAVIOR` (copias en `game/data/BEHAVIOR/`). Fábrica de nodos `FUN_0072b950`. `CONDITION_TARGET_IS_PLAYER` = `0x6EFD10`: `[[ctx+0x34A8]+0x10]` (objetivo) → `+0x31C` (controlador de jugador) → `+0x48` (activo). No usa `GetPlayer()`.

## 2026-11-05 — Hallazgo 10 (parte 2) y seeding de funciones
- `work/scripts/ghidra/SeedVtables.java` creó 22.608 funciones (destinos de vtables no analizados). Backup del proyecto anterior en `game/ghidra_backup/`. El proyecto cambió: REA en modo proyecto va a ver otro fingerprint (es normal).
- `NETZ::AllocateChannel` = `0x7DDC60` (32 canales; id incremental `+0x698`; máscara de replicados `+0x10/+0x14`). Lo llama `SpawnCharacter` por cada personaje y asocia canal ↔ personaje.
- "Sesión de red" = `g_root+0x54` = `*DAT_01be1bd4` (ctor `0xA2A6B0`): `+0x00` proveedor (NULL en retail), `+0x2C`/`+0x2D` flags, `+0x28` int. `IsAuthority()` `0xA2A4F0`/`0xA2A4A0` (1 sin proveedor), `IsClient()` `0xA2A4C0` (0 en retail).

## 2026-11-05 (tarde) — Mod fase 1+2 implementado y probado fuera del juego
Código en `mod/` (README con build, instalación, variables y checklist de la primera prueba). Commit de este bloque.

### Verificaciones estáticas antes de escribir el hook (evidencia en `work/evidence/mod/hook1.txt`…`hook3.txt`)
- `ModeManager::Run` (`0x7A8460`, 564 bytes): **un solo caller** (`0x7DB240`, seguido de `MOV BL,AL`). Epílogos `MOV AL,1`/`XOR AL,AL` + `RET` simple (`0x7A868B`, `0x7A8693`): **sin argumentos de stack**. El `RET 0x4` de `0x7A86FF` es de la función siguiente.
- Nadie salta a `0x7A8461`…`0x7A8466` (xrefs vacías); el loop interno vuelve a `0x7A8471`. Los 6 bytes robados (`51 53 55 56 8B F1`) son 5 instrucciones completas sin direccionamiento relativo.
- En el archivo (`game/AI.exe`, parser propio `pecheck.py` en el scratchpad): bytes en RVA `0x3A8460` = `51 53 55 56 8b f1 83 7e 4c ff`; **ninguna relocation** toca el prólogo; TimeDateStamp `0x54E3199D`; exports `ovr_Initialize` RVA `0xBA83B0`, `curl_easy_init` RVA `0xCEAB20`; `AI.exe` importa de WINMM **solo por nombre** (`timeGetTime`, `timeEndPeriod`, `timeBeginPeriod`).
- **Corrección (hallazgo 09 y RUNTIME_PLAN):** la lista de niveles es `L = **(0x1BE1C4C)`. `FUN_00a2e800`/`FUN_00a2e810` = `MOV EAX,[0x1BE1C4C]; MOV EAX,[EAX]; RET`; `GetCurrentLevelName` (`0x78BBE0`) = `FUN_00a2e810() + modo->m_4·0x46`.
- El flush de la cola A (`FUN_007ddae0` vía el thunk `0x7DDC00`) lo llama `0x774FA0`, un callback de tarea: corre **dentro** de `ModeManager::Run`. Entonces el tamaño de la cola leído después de `Run` es lo producido en ese frame después del flush.

### Diseño del mod
- Proxy `winmm.dll` **sin CRT** (`-nostdlib`; único import `KERNEL32.dll`, 32 funciones). 205 exports: 202 por nombre (unión de la winmm de Proton 9 y de `libwinmm.a` de mingw-w64, que sale de la de Windows; 16 son solo de Windows) + ordinales 2–4. Cada export es `jmp [puntero]`; el puntero arranca en un thunk que, si se llama a algo que la real no tiene, loguea `FATAL` con el nombre, muestra un MessageBox y termina el proceso.
- La real se carga desde `GetSystemDirectoryW()\winmm.dll` en `DllMain` (como hacen los proxies habituales).
- Guardas: TimeDateStamp, SizeOfImage, RVAs de `ovr_Initialize`/`curl_easy_init` y los 10 bytes del prólogo. Si algo no coincide: proxy puro, sin hooks.
- Hook: JMP rel32 + NOP sobre los 6 bytes del prólogo; trampolín propio (sin MinHook). El detour (`fastcall`, `force_align_arg_pointer`) llama al original (`thiscall`) y después a la sonda, y devuelve el EAX completo del original.
- Sonda (`probe.c`, solo lectura con `ReadProcessMemory` sobre el propio proceso; los globales de `.data` se leen directo):
  - por frame: estado/modo del `ModeManager`, tamaño de la cola A, tecla F9;
  - cada 250 ms: foto completa y eventos `EV`;
  - cada 1 s: resumen `ST`;
  - volcados en crudo automáticos al aparecer el jugador y 5 s después, y con F9.
- Log: `%LOCALAPPDATA%\AI_Multiplayer\aimp.log` (o `AIMP_LOG`). No escribe nada en la carpeta del juego.

### Tests (con `wine` 11.20 del sistema, prefix descartable en el scratchpad; `mod/test/run_tests.sh`)
- `test_core`: hook sobre una función con el mismo prólogo que `ModeManager::Run` → instala, rechaza bytes distintos sin tocar nada, preserva EBX/ESI/EDI/EBP y ESP llamando con el stack desalineado, rama AL=0, remove. Formateador contra el CRT: OK. Nota: el `ucrtbase` de Wine imprime `%hhu` de 300 como "300"; C99 (y el mod) dan "44".
- `test_probe`: imagen de `AI.exe` simulada (32 MB, objetos en los offsets de `game.h`) → 36 verificaciones del log OK (posición/yaw, cámara−jugador = (0, 1,6, 0), lista y cambio de nivel, transiciones de estado por frame, volcados, cola A, transporte "INESPERADO").
- `test_host`: un .exe que importa `winmm.dll` por nombre carga el proxy y la real (`C:\windows\system32\winmm.dll`); `timeGetTime`, `timeBeginPeriod`/`timeEndPeriod` y `waveOutGetNumDevs` se reenvían; 189 exports resueltos, ausentes solo los 16 de Windows. La guarda rechaza el .exe de prueba ("build NO reconocida").
- Bugs encontrados por los tests y corregidos antes del commit: el resumen usaba una foto de hasta 15 frames de antigüedad (ahora fuerza una foto nueva) y los estados transitorios entre fotos se perdían (ahora el estado se lee por frame).

### Pendiente para la primera corrida (requiere al usuario)
- **El disco de 1,8 TB no está montado**: en el arranque de las 12:08, `ntfs3` rechazó `sda1` con "volume is dirty and force flag is not set" (lo mismo pasó con `nvme0n1p3`, la partición de Windows). Opciones del usuario (root):
  - (a) arrancar Windows y correr `chkdsk /f`, y desactivar el inicio rápido;
  - (b) `sudo ntfsfix -d /dev/sda1` y después `sudo mount /mnt/1,8TB`.
  Sin el disco no hay juego ni Steam library.
- Debajo del punto de montaje (en el disco raíz) hay un `COMMANDS.PAK` suelto: 3.572.520 bytes, mtime 2026-01-11 17:48, SHA-256 `dda19f70ab8abe5194fa7a372a680ed8c5aae6a30842101547da8f724f48a47f`. La fecha coincide con el `COMMANDS.PAK` modificado de `BSP_LV426_PT01`. Hay que compararlo con las copias del backup cuando el disco esté montado.
- Colocar `winmm.dll` en la carpeta del juego y la opción de lanzamiento (`WINEDLLOVERRIDES="winmm=n,b" %command%`): confirmación del usuario.

### Trazado de las colas (experimento 3.6) y hallazgo 10 parte 6
- Los dos wrappers de encolado (`FUN_00a2a290` → cola A `[0x1BE1BC8]`; `FUN_00a2a810` → sesión `[0x1BE1BD4]`) tienen el prólogo `55 8B EC 8B 45 10 8B 4D 0C 8B 55 08 50 51`, sin relocations (verificado en el archivo). El mod los hookea solo con `AIMP_TRACE_QUEUES=1`.
- `FUN_00a2a5c0` (update de la sesión): sin proveedor, el buffer B se vacía sin despacharse. Detalle en `findings/10-netz-red-del-engine.md`, parte 6.
- Tests: `test_probe` hookea dos wrappers falsos con el mismo prólogo; el original se ejecuta 462/462 veces a través del trampolín; el tipo se enmascara a u16; los informes por período y los totales salen bien.

### Analizador del log (`work/scripts/analyze_aimp_log.py`)
- Cruza `aimp.log` con cada chequeo de `RUNTIME_PLAN.md` (bloques 0–3) y marca OK / FALLA / sin datos / info, con la evidencia del log.
- Probado con el log sintético de `test_probe` (detecta el transporte "inesperado" simulado y la cámara desplazada) y con el log real del proxy en `test_host` (guardas rechazadas, como corresponde a un .exe que no es `AI.exe`).
- Ruta de log por defecto verificada bajo Wine: `C:\users\<usuario>\AppData\Local\AI_Multiplayer\aimp.log` (en Proton el usuario es `steamuser`).

## 2026-11-05 (tarde) — Primera corrida en el juego: cambios hechos en la instalación (todo reversible)
Autorizado por el usuario ("corré y modificá lo que necesites, siempre que lo anotes y lo puedas revertir"). Revertir todo: `work/scripts/runtime_setup.sh revert`.
- Estado previo: sin `winmm.dll` en la carpeta del juego, sin LaunchOptions para 214490 en `localconfig.vdf`, sin overrides propios en el prefix (ReShade/MovieFix cargan por los overrides `d3d11`/`dxgi` = nativa que pone Proton para DXVK). Steam cerrado.
- 13:18 `runtime_setup.sh install`:
  - backup `/mnt/1,8TB/SteamLibrary/AlienIsolation_backup_AI_Multiplayer/runtime/user.reg.20261105-131820`;
  - copia `winmm.dll` (sha256 `35ce4f18…`, commit 926f034) a la carpeta del juego;
  - agrega `[Software\\Wine\\AppDefaults\\AI.exe\\DllOverrides] "winmm"="native,builtin"` a `pfx/user.reg`.
- El COMMANDS.PAK modificado (BSP_LV426_PT01) es, según el usuario, un mod que muestra un cartel para saltear la misión 9; no cambia otra cosa. Para el coop, los dos jugadores tienen que tener el mismo.

### Resultados de la primera corrida, en el menú (13:22, `aimp.log` del prefix; evidencia del timer en `work/evidence/mod/t1.txt`…`t3.txt`)
- **Fase 1 verificada en runtime** (Proton 9.0-203, Wine 9.0; Windows 10.0.19043 reportado):
  - proxy cargado, 189 exports resueltos;
  - las 5 guardas de la build OK; hook instalado en `0x7A8460` (base 0x400000 también bajo Wine);
  - primer frame del hook a los 39,7 s (el primer `Run` tardó 35,7 s, la carga inicial); el menú corre a ~355–366 fps.
- **Verificado en runtime:**
  - `g_root` y `ModeManager` (estado 5, modo con vtable `0x12F43E8` = modo de nivel);
  - la lista de niveles con **doble indirección** (35 niveles; actual 0 = `Production\Frontend`);
  - el `dt` real (`0x16410D0`);
  - NETZ transporte = 0 y sesión proveedor = 0 (como predijo el estático);
  - el global de la cola A `[0x1BE1BC8]` == `g_root+0x50`;
  - colas A y B vacías en el menú.
- **Catálogo RPC (experimento 3.5):** la cola A tiene **44 endpoints** y la sesión **47**. El estático había visto 8 en la sesión: Ghidra no desensambla todos los inicializadores. El endpoint del spawn (`0x16361D8`) es el **tipo 0x29** de la cola A (handler RVA `0x14D10`). Lista completa en el log (líneas `RPC`).
- **Contador de frames `0x16410DC` = 0 en el menú.** No es un offset mal: `FUN_007ddae0` usa `FUN_00773050` (sube el contador, acumula el tiempo de juego `0x16410A8`, `dt` escalado) solo si `([DAT_016f194c+4] & DAT_012f3014) == 0`. Si no, usa `FUN_00773280`, que solo actualiza el `dt` real y los acumuladores de tiempo real (`0x16410B0`/`B8`). Entonces `0x16410DC` cuenta **frames de simulación**, no frames dibujados. Además `FUN_007d9810` (salida del nivel) pone en 0 el tiempo de juego.

## 2026-11-05 (tarde) — Fase 3: UDP mínimo (código, tests y prueba local en el juego)
- Código: `mod/src/net.c`/`net.h`.
  - Protocolo propio v1: paquete `AimpPkt` de 76 bytes con magia `AIMP`, versión, tipo (STATE/BYE), flags (bit 0 = hay jugador), seq, hora del emisor, nivel, contador de simulación, posición, yaw, cuaternión y posición de la cámara, e id de 8 bytes del personaje.
  - Host/join por `aimp.cfg`, 20 paquetes/s, sockets no bloqueantes en el hook del frame, Winsock resuelto en tiempo de ejecución.
  - El host aprende la dirección del cliente del primer paquete; al salir se manda BYE.
- Tests:
  - `test_net` (host + join por 127.0.0.1 en el mismo proceso): 60/60 paquetes en cada sentido, sin pérdidas, BYE procesado. El primer intento falló por un bug del test, no de la red: la macro evaluaba `net_init` dos veces y el segundo `bind` daba `WSAEADDRINUSE`.
  - Peer de prueba `work/scripts/aimp_peer.py` (Python, hace de otro jugador con una posición que da vueltas).
- **Prueba en el juego (Proton), juego = host, peer = cliente en la misma máquina (13:52–13:56):**
  - en el menú, el peer recibió 462 paquetes del juego ("nivel 0, sin jugador"), ~19/s, sin pérdidas; el juego recibió el estado del peer a 20/s, con 27–40 ms de antigüedad;
  - después el usuario cargó la partida (`Tech_Hub`), caminó (marcas F8 en t = 158,8 y 191,6) y guardó en una terminal de guardado (marca 3, t = 203,3); esa corrida fue sin trazado, así que el mensaje de la interacción no quedó registrado;
  - totales del juego: 2571 paquetes enviados, 2979 recibidos, **0 perdidos**.
  - del lado del peer (`work/evidence/runtime/run4-peer.log`): 2108 paquetes del juego, 0 perdidos. Con la partida cargada llega **el estado real del jugador**:
    - nivel 16, "con jugador";
    - la posición sigue la caminata y coincide con las marcas F8 (p. ej. (4,49, 13,28, 33,09) = marca 3);
    - el yaw cambia al girar y el contador de simulación avanza;
    - id `2ff722b2099d5b9b`, el mismo de los RPC 0x26 en Tech_Hub.
  - **Fase 3 verificada en local, en los dos sentidos.**
- Aprendido: un proceso lanzado en segundo plano desde un shell no interactivo ignora SIGINT, y Python con la salida redirigida guarda todo en buffer. `aimp_peer.py` ahora imprime con flush y maneja SIGTERM.
- **Pendiente para cerrar la fase 3:** prueba por Tailscale con el amigo. Tailscale no está instalado en la máquina del usuario: instalarlo requiere su confirmación.

## 2026-11-05 — Laptop de pruebas: el juego se copió desde papito por red local
- El usuario instaló el juego en la laptop (Windows 10) y Steam lo copió desde `papito` (transferencia por red local). Duda: ¿vinieron los mods?
- La FAQ oficial de Valve (help.steampowered.com, 46BD-6BA8-B012-CE43) vino sin cuerpo al leerla; según el resumen del buscador, se transfiere solo el contenido del juego (no saves, configuración, Workshop, Cloud ni shaders). Los archivos extra (DLLs de ReShade/MovieFix, `winmm.dll`, presets) no son parte del juego. **No confirmado** si la transferencia valida los archivos oficiales modificados.
- Plan: "Verificar integridad" en la laptop con Steam cerrado en `papito` (así lo que difiera baja de los servidores de Steam). No hace falta reinstalar. Verificar no borra extras: revisar la raíz del juego a mano.
- SHA-256 en `papito` de los dos `COMMANDS.PAK` modificados (para comparar con la laptop ya verificada):
  - `DATA/ENV/PRODUCTION/BSP_LV426_PT01/WORLD/COMMANDS.PAK`: `DDA19F70AB8ABE5194FA7A372A680ED8C5AAE6A30842101547DA8F724F48A47F`
  - `DATA/ENV/PRODUCTION/TECH_COMMS/WORLD/COMMANDS.PAK`: `42FD34D7FAF7EA9A22B961D7C6A0C12700FA90327CA1F796F445CC958ECBDD3A`
- Si en la laptop verificada difieren, los de la laptop son los vanilla y se confirma que los de `papito` son del mod. Si son iguales, los de `papito` ya eran vanilla. La comparación vuelve en `work/windows/report.md` (agregado al paso 1 de `work/windows/instructions.md`).

## 2026-11-05 — Pruebas en Windows 10 nativo (laptop), pasos 1 y 2
Evidencia: `work/windows/report.md` y `work/windows/logs/aimp-partida-20261105-110343.log` (commit c0d31b1, hecho por la sesión de Claude Code en la laptop, con el kit del commit 31fe898).
- Windows 10 Home 10.0.19045, 64-bit. `AI.exe` SHA-256 dde66521…19a90, buildid 4940658: **misma build**. En la carpeta del juego solo estaban las DLLs oficiales (AMD_AGS, ATIAGS, CRASHREPORTER32, STEAM_API): la copia por red local desde `papito` **no trajo** ReShade ni MovieFix.
- **winmm no está en KnownDLLs** (lista completa en el reporte). Instalar en `Program Files (x86)\Steam\…` no pidió administrador.
- `proxy: winmm real = C:\Windows\system32\winmm.dll`, **195 exports resueltos, 10 ausentes**: DrvClose DrvDefDriverProc DrvOpen DrvOpenA DrvSendMessage GetDriverFlags OpenDriverA mmioInstallIOProc16 winmmDbgOut winmmSetDebugLevel. El juego no llamó a ninguno: no hubo cartel del stub.
- `build reconocida`. Hook en `0x00d08460` → **base de `AI.exe` 0x00960000: ASLR la reubicó** (en Proton carga en 0x400000). El mod trabaja con RVAs y anduvo igual: confirma la decisión del hallazgo 01.
- `FASE 1` a los 35,1 s (Frontend). Carga de Tech_Hub (nivel 16): J0 `Character(ok)`, 41 resúmenes con movimiento, `MARCA 1` con la posición. fps promedio 58,1. Salida limpia (`ModeManager::Run devolvió 0`, `DLL_PROCESS_DETACH`), sin errores en el Visor de eventos.
- **Fases 1 y 2 verificadas también en Windows nativo.**
- Detalle del kit: PowerShell 5.1 lee el log UTF-8 como ANSI (`mÃ³dulos`) si no se le pasa `-Encoding UTF8`. Las líneas que copia `collect` al reporte salen bien.

## 2026-11-05 — Fase 3 por Tailscale: laptop (Windows 10, join) ↔ papito (Proton, host)
Evidencia del host: `work/evidence/runtime/run5-tailscale-host.log` (gitignored). La de la laptop vuelve en `work/windows/`.
- Tailscale: `papito` 100.126.161.126 (Linux), `papulaptop` 100.126.159.45 (Windows). Sin firewall en papito.
- Misma cuenta de Steam en las dos: el juego no puede correr en las dos a la vez con Steam online. Solución: **Steam en modo offline en la laptop**, papito online. (Cerré el juego de papito desde el menú, la laptop arrancó offline y después relancé papito.)
- Mientras papito estaba cerrado, un listener pasivo en UDP 47811 (Python, solo recibe) vio el primer paquete AIMP de `100.126.159.45:62046` (STATE, menú, sin jugador): la ida laptop → papito por Tailscale anda, y el firewall de Windows deja salir.
- Con papito en host: `NET: cliente conectado desde 100.126.159.45:62046` en el primer frame (35,3 s). Conexión ~290 s, hasta el BYE de la laptop (`el otro extremo se despidió`).
- Totales del host: enviados 5127, recibidos 4732, inválidos 0, **perdidos 361, todos en el primer segundo**. Es el backlog: el socket del host se abre al cargar la DLL (0,006 s), pero se lee desde el primer frame (35 s). En ese tiempo el buffer de recepción (rmem_default 212992) se llenó con ~238 paquetes viejos y el kernel descartó el resto. **Después: 0 perdidos.**
- Huecos sin pérdida durante la carga de nivel de la laptop (6,5 s y 3 s): mientras carga no corre el hook por frame, así que la laptop no manda nada y la secuencia sigue sin saltos.
- Estado remoto recibido: nivel 0 sin jugador (menú) → nivel 16 sin jugador → **nivel 16 con jugador** en (4,55, 13,62, 33,59), el mismo punto de guardado (la partida viene por Steam Cloud). La posición y el yaw cambian con la caminata de la laptop: x de 4,5 a 11,1, z de 31,7 a 34,6, yaw de −3,14 a −2,19.
- Edad del último paquete al momento del resumen: mediana 28 ms, p95 83 ms, máx. 278 ms. Incluye el intervalo entre paquetes (~60 ms), así que no es la latencia.
- **Ritmo real 15–19 paquetes/s en vez de 20:** `net_due` exige ≥ 50 ms desde el último envío y se envía una vez por frame, así que a 58–60 fps muchas veces se esperan 4 frames (66,7 ms). Arreglo simple: `last_send += send_ticks` (con tope si se atrasa mucho).
- Mejora pendiente: en el primer `net_poll`, vaciar el backlog sin contar huecos, o abrir el socket en el primer frame. Así no se toma un estado viejo de 35 s ni se cuentan pérdidas falsas.
- **Lado laptop** (`work/windows/logs/aimp-red-20261105-114132.log`, reporte en `work/windows/report.md`, paso 3):
  - Tailscale 1.104.5 (winget). `tailscale ping papito`: directo por LAN (192.168.1.6:41641). La interfaz de Tailscale queda como red Private y el Wi-Fi como Public. **Windows no preguntó por `AI.exe`**: en modo join el socket solo manda primero, y las respuestas entran por el estado de la conexión. Si el amigo hace de host en Windows, ahí sí puede aparecer el cartel del firewall.
  - `NET: cerrado (enviados 5503, recibidos 5141, perdidos 0 en total)`. 60 fps en partida. Salida limpia.
- **Los dos sentidos verificados con las marcas F8.** Cada máquina recibió exactamente la posición que la otra registró en sus marcas:
  - papito MARCA 1 (2,43, 13,28, 33,20) yaw 1,607 → la laptop recibió (2,431, 13,279, 33,195) yaw 1,607;
  - papito MARCA 2 (−0,15, 13,28, 34,04) → la laptop recibió (−0,146, 13,279, 34,038);
  - laptop MARCA 1 (7,59, 13,28, 33,34) yaw −1,728 → papito recibió (7,592, 13,278, 33,339) yaw −1,728;
  - laptop MARCA 2 (6,62, 13,28, 34,61) yaw −2,048 → papito recibió (6,617, 13,277, 34,610) yaw −2,048.
- **Fase 3 cerrada:** Windows 10 nativo ↔ Linux/Proton por Tailscale, en los dos sentidos.

## 2026-11-05 — COMMANDS.PAK: solo uno de papito es distinto del original
Dato de la laptop (`work/windows/report.md`, "COMMANDS.PAK en la laptop"):
| Archivo | laptop | papito |
|---------|--------|--------|
| `BSP_LV426_PT01/WORLD/COMMANDS.PAK` | `EB9FDBF197308941F6E43CDE7BD1712024011A16967A4819C71F2FB49076ED77` | `DDA19F70…A47F` (**distinto**) |
| `TECH_COMMS/WORLD/COMMANDS.PAK` | `42FD34D7…DD3A` | igual |
- **Confirmado por la laptop** (commit 5264a56): el usuario borró la copia por red, reinstaló desde Steam y verificó la integridad. Salió todo correcto y no se reemplazó nada; los hashes no cambiaron. **El original de `BSP_LV426_PT01` es `EB9FDBF1…ED77`.** La pregunta de si la copia por red trae archivos modificados quedó sin respuesta, porque esa copia se borró.
- Conclusión: **en papito solo `BSP_LV426_PT01/WORLD/COMMANDS.PAK` está modificado.** `TECH_COMMS` es el original (su mtime 2026-10-05 no indica un mod). El pendiente de PROGRESS pasa de "2 COMMANDS.PAK" a uno.

## 2026-11-05 — Fase 4: preparación estática y experimento del avatar (hallazgo 12)
- Spawn de autoridad `FUN_00797490` = `thiscall(this, pedido*, flag)`, `ret 8`: observadores antes → `this->vf[1](pedido)` → observadores después → copia de 0x130 bytes a la cola A (RPC 0x29). Prólogo `55 8B EC 53 56 57 8B F9`: hookeable con 6 bytes.
- Pedido de 0x130 bytes: `FUN_00787450` copia 0xE4 bytes de los parámetros del spawner (`FUN_00777010`: encabezado de 0x64 bytes, nombre en `+0x64` y composite en `+0xA4`, de 0x40 cada uno) y completa la cola (`+0xF0…+0x12F`: ids/refs con valores por defecto `[0x174E254]` y −1).
- Comparando los 8 payloads de 0x29 que ya había (run3): `+0x00` = clave (1…8), `+0x28…+0x2F` = id de 8 bytes (el del jugador `2ff722b2 b89a5172`), `+0x30` = tipo (0 jugador, 3/6 NPCs), `+0x1C` = 0 en la copia. No hay floats de posición en los primeros 64 bytes.
- Teleport: `FUN_007c6330(pj, pos*, yaw, p3)`, `ret 0xC` → `SetTransform(pj, pos, yaw, p3, 0)`.
- Código: `mod/src/ghost.c` (`AIMP_TRACE_SPAWN`, `AIMP_GHOST`, `AIMP_GHOST_DELAY_MS`, `AIMP_GHOST_FROM`), `mem_write` en `mem.c`. Test nuevo `test_ghost`: stubs de código máquina en las RVAs reales, con los prólogos y el `ret N` originales; verifica el balance del stack, la captura, la máquina de estados, el controlador, el teleport y el reinicio por nivel. **Todos los tests OK.**
- Falta: la corrida en el juego (requiere al usuario).

## 2026-11-05 — Corrida 6 (fase 4, `AIMP_GHOST=1`): el clon por el spawn de autoridad hizo caer el juego
Evidencia: `work/evidence/runtime/run6-ghost.log` (gitignored).
- Hook en `FUN_00797490` instalado en el juego real. Al cargar Tech_Hub, 6 pedidos con nombre:
  - 1 = `THE_PLAYER` (tipo 0, id `2ff722b2099d5b9b`);
  - 2–5 = `INNOCENT` (tipo 6);
  - 6 = `ALIEN` (tipo 1).

  **`+0xA4` es el nombre de la definición** (`CHR_INFO/ATTRIBUTES`), no el composite. `+0x64` (nombre) viene vacío.
- Pedidos completos: **posición en `+0x50…+0x5B`** y **yaw en `+0x60`** (el del jugador: (4,55, 13,62, 33,59) y −π, el punto de guardado).
  - `+0xF0` = la clave otra vez: 1, 2, 6.
  - El del jugador además trae tres refs en `+0x04…+0x0C` y `+0x4C` = 1.
  - Los INNOCENT traen bloques en `+0x100` (6 ShortGuids) y `+0x118` (0…5), con `+0xF4` = 1.
- `this` del spawn de autoridad = `0x07809f10`, vtable `0x12F6900`, igual al `ctx` del endpoint A 0x29. Su **`vf[1]` es `ret 4` (vacío)** y su `vf[2]` es `mov al,1; ret 4`. En retail ni el spawn de autoridad ni el handler del 0x29 (`FUN_00414d10`) crean el personaje: solo avisan a listas de observadores y reenvían a la cola B.
  - Las cuatro listas (`0x16F322C`/`0x16F3230`, `0x16A6728`/`0x16A672C`) tienen **una sola referencia cada una en todo el binario**, la lectura de su dispatcher. No hay escritores, ni con base cercana: casi seguro están vacías.
- `GHOST: clonando…` con clave 64 → el spawn volvió (1 jugador, 5 NPCs, 0 pendientes). **El juego se cerró en el frame siguiente**, sin `DLL_PROCESS_DETACH`. El log no tiene buffer (`WriteFile` por línea) y el mod solo hace lecturas seguras en ese estado, así que fue dentro del `Run` del juego. Sin evidencia de dónde: no había registro de excepciones.
- Sospecha concreta: en el clon quedó `+0xF0` = 1 (la clave original) con `+0x00` = 64.
- Cambios para la corrida 7:
  - `crash.c`: VEH que loguea excepciones de crash (código, módulo+RVA, acceso, registros, retornos a `.text`), probado en `test_ghost`;
  - hook también en `SpawnCharacter` (`0x7D3B50`, prólogo `51 53 55 56 57 8B 7C 24 18`, `ret 4`);
  - log de las cuatro listas de observadores;
  - clon por `SpawnCharacter` (no por la autoridad) con la clave en `+0x00` y en `+0xF0`;
  - modo `AIMP_GHOST=2`: primero mueve un INNOCENT existente 20 s (prueba del teleport) y después intenta el clon.

## 2026-11-05 — Corrida 7 (`AIMP_GHOST=2`): camino real del spawn y crash del teleport (alineación)
Evidencia: `work/evidence/runtime/run7-ghost-npc.log` (gitignored).
- Las cuatro listas de observadores, leídas en runtime: **vacías** (confirmado).
- **Camino real de creación:** `SpawnCharacter` (`0x7D3B50`) lo llama el **handler de sesión tipo 0x2E** (`FUN_00414a70`, retorno en `0x414AC0`).
  - `ctx` = `CM+0x04`; su vtable `0xEF68E0` tiene `vf[1]` = `SpawnCharacter`.
  - El handler copia un mensaje de **0xF0 bytes** a un buffer alineado a 16 y llama a `ctx->vf[1](copia)`.
  - Orden al cargar Tech_Hub: ALIEN, THE_PLAYER y los 4 INNOCENT, con las mismas claves, ids y posiciones que los pedidos de autoridad. El primer bloque de 0xE4 bytes difiere, así que no es una copia literal.
  - `this` del spawn de autoridad = `CM+0x10`. Los endpoints A 0x2B / 0x2A / 0x29 tienen `ctx` `CM+0x00` / `+0x08` / `+0x10`.
- La corrida 6 queda explicada a medias: el clon mandado por la autoridad (A 0x29 → B 0x2C → … → sesión 0x2E) llegó a `SpawnCharacter` en el frame siguiente y algo ahí se cayó. El encadenamiento B → sesión no está mapeado.
- **Modo NPC:** eligió `NPCs[1]` "CV5" (INNOCENT, tipo 6, sin controlador). **El primer teleport hizo caer el juego**: `EXCEPCIÓN 0xc0000005 en AI.exe+0x1414 … lectura en 0xffffffff`. Stack: `SetTransform` (`0x3C2796`) ← `FUN_007c6330` (`0x3C63A0`).
  - `FUN_00401410` copia la posición con **`MOVAPS`**: el vector tiene que ser de 16 bytes y estar alineado a 16. El acceso en `0xffffffff` es como Windows reporta un `MOVAPS` desalineado (#GP).
  - El mod pasaba un `float[3]` del stack. **Error del mod, no del juego.**
- Arreglo: vector estático `float[4]` alineado a 16, que conserva el cuarto componente del personaje (`+0x7C`). El buffer del clon también va alineado a 16. El clon ahora sale de lo que recibió `SpawnCharacter` (0xF0 bytes).
  - `test_ghost` verifica la alineación de cada posición y de cada pedido, y que se conserve `w`. El stub copia 16 bytes, como `MOVAPS`.
- Lección: el registro de excepciones dio la causa en una corrida. Cualquier puntero a vector que se pase al engine tiene que estar alineado a 16.

## 2026-11-05 — Corrida 8 (`AIMP_GHOST=2`): **el avatar con un NPC existente funciona**; el clon se cae en RequestCharacter
Evidencia: `work/evidence/runtime/run8-ghost-npc-ok.log` (gitignored).
- **Modo NPC: OK durante 20 s.**
  - Eligió `NPCs[1]` "CV5" (INNOCENT, tipo 6, sin controlador).
  - Primer teleport a (8,00, 13,28, 34,53; w 0) y después 19 resúmenes con el NPC en el objetivo, a 1 cm o menos. Entre 2 y 101 teleports por segundo (más mientras el jugador camina).
  - Sin excepciones. El usuario lo vio: "apareció un civil, toqué F8 … el civil estaba lockeado a mi posición relativa" (`MARCA 1` a los 64,6 s).
  - Es lo esperado del modo local: +1,5 m en x del mundo.
- **Clon por `SpawnCharacter`: se cae en el momento.**
  - `EXCEPCIÓN 0xc0000005 en AI.exe+0x62bc70 … lectura en 0x00000018`.
  - Stack: `SpawnCharacter` (`0x3d3c38`) → `RequestCharacter` (`0x3d06be`) → `FUN_006b51f0(pj+0x3F0)` → `FUN_006ad740` → getter `FUN_00a2bc70`.
  - El getter es `mov eax,[ecx+0x18]; mov al,[eax+0x94]` y recibió `this` NULL.
  - En `FUN_006ad740`, la búsqueda de un recurso (`FUN_00a2adc0()->vf[3]()`) devuelve 0 para el clon. Guarda 0 en `pj+0x338` y llama al getter sin chequear.
  - Hipótesis: el nivel precarga recursos por clave de spawn y la clave nueva (64) no tiene. Crear personajes **nuevos** requiere reutilizar la clave de uno liberado, o preparar esos recursos. Queda para más adelante.
- **Decisión para la fase 4 v1: el avatar del otro jugador es un NPC humano del nivel** (`AIMP_GHOST=3`). Sigue sin límite (`AIMP_GHOST_NPC_MS` ≤ 0) y, si el NPC desaparece, elige otro. Falta la prueba por red (laptop con `aimp_check.ps1 … -Ghost 3`).

## 2026-11-05 — Corrida 9: **avatar por red en los dos sentidos** (fase 4 v1)
Evidencia:
- papito (host, Proton): `work/evidence/runtime/run9-avatar-red-host.log` (gitignored);
- laptop (join, Windows 10): `work/windows/logs/aimp-avatar-20261105-125704.log` y `work/windows/report.md`, paso 6.

Ambas con `AIMP_GHOST=3` (DLL `c2f86d1`), en Tech_Hub, por Tailscale (directo por LAN).
- **Laptop:**
  - el INNOCENT "CV5" siguió al jugador de papito en 141 resúmenes `[red]`, con 640 teleports y 27 objetivos distintos;
  - distancia al objetivo: media 0,181 m, máxima 4,34 m (una sola muestra, justo después del primer teleport);
  - 3 marcas F8, ninguna excepción, salida limpia;
  - red: 3858 enviados, 3612 recibidos, 0 perdidos, ~20/s en cada sentido; 60 fps.
- **papito:**
  - el mismo NPC ("CV5", `NPCs[1]`) siguió al jugador de la laptop en 152 resúmenes `[red]`;
  - media 0,185 m, máxima 0,47 m;
  - 3553 recibidos, 0 perdidos, 0 excepciones.
  - Mientras la laptop estaba en el menú o cargando, el civil quedó en el modo local (+1,5 m). Pasó a `[red]` en cuanto llegó "nivel 16 con jugador". Después del BYE de la laptop volvió al modo local.
- **El usuario:** "ya estoy metido en ambos y nos vemos mutuamente". **La fase 4 v1 funciona entre Windows nativo y Linux/Proton.**
- La cadencia fija de la red se ve en la práctica: ~20/s de los dos lados (antes, ~16/s).
- El descarte del backlog también: `NET: descartados 221 paquetes que llegaron antes del primer frame`.
- Desvío del NPC con el objetivo quieto: 0,1 a 0,35 m, por su IA. Arreglado en `8bc1f7e` (se lo vuelve a poner si se aleja más de 2 cm), sin probar todavía.

## 2026-11-05 — Fase 5 (experimental): "usar" compartido (`mod/src/sync.c`)
- El "usar" sigue el mismo patrón que el spawn (`work/evidence/h12/f9.txt`, `f10.txt`, `f11.txt`):
  - `FUN_007a3110(this, personaje, usable)` arma `objetivo[8] | personaje[8] | flag[4]` (`FUN_00772840`) y llama al productor `FUN_00795d00(this, payload, 0)`.
  - El productor es `thiscall` con `ret 8` y prólogo `55 8B EC 56 57 8B F9`. Llama a `this->vf[1]` y encola A con el tipo de `[0x163652C]`, que vale 0 en el archivo.
  - El handler A `FUN_00418a10` (`cdecl`) reenvía a B con el tipo de `[0x1636540]`.
  - El handler de sesión `FUN_00418980` (`cdecl`) llama a `ctx->vf[1]`.
  - El `this` del productor es un objeto grande (campos hasta `+0x27084`) que llega desde `FUN_007c51e0` ← `FUN_007ca0b0`.
- Diseño v0 (`AIMP_SYNC_USE=1`):
  - hook en el productor: si el personaje del payload es el jugador local, el payload sale como evento `AIMP_EVT_USE`;
  - el receptor, en el mismo nivel, encola un A 0x26 (`FUN_00a2a290`) con ese objetivo y su propio jugador como personaje;
  - hooks de traza en los dos handlers (`AIMP_TRACE_USE=1`).

  Si el uso remoto no tiene efecto, las trazas dicen si el camino A → sesión corre en local, o si hay que llamar al productor con su `this`.
- Protocolo de eventos (`net.c`):
  - paquete `AimpEvt` de 76 bytes (tipo 4);
  - cada evento se manda 3 veces y el receptor descarta repetidos con una ventana de 64 bits, que acepta eventos fuera de orden;
  - si la secuencia retrocede más de 64, se toma como reinicio del otro lado; en un BYE o con un par nuevo, se reinicia la ventana.
- Tests:
  - `test_net`: entrega única, repetidos, fuera de orden, reinicio;
  - `test_sync` (nuevo): stubs con los prólogos reales del productor (`ret 8`), los dos handlers (`cdecl`) y el wrapper A. Verifica el balance del stack, que el uso del NPC no se mande, el payload y el nivel, el personaje sustituido, que no haya eco, y que se ignoren los usos de otro nivel o sin tipo asignado.

  **Todos los tests OK.**
- `aimp_check.ps1 -Extra AIMP_SYNC_USE=1` (claves extra para `aimp.cfg`).

## 2026-11-05 — Corrida 10: "usar" compartido OK en los dos sentidos (hallazgo 13)
- papito → laptop: locker `3e3ec35dbebfb3d2`. En la laptop, "el player de la laptop se metió conmigo al locker instantáneamente".
- laptop → papito: el mismo locker. papito aplicó el evento (1 recibido, 2 repetidos descartados) y el camino handler A → sesión → `FUN_00793FB0` corrió en 7 ms. "la PC se teletransporta dentro también".
- En runtime:
  - el `vf[1]` del productor es `ret 4`;
  - **los handlers de sesión se ejecutan en local en el mismo frame**;
  - la ejecución real es `ctx->vf[1]` = `FUN_00793FB0` (vtable `0xEF4EE4`).
- Siguiente: filtrar por tipo de objeto. Los lockers y terminales son acciones del jugador; las cajas, botones e ítems, estado del mundo.

## 2026-11-05 — Corrida 11: filtro de usos OK; un botón remoto teletransporta al jugador local
Evidencia: `work/evidence/runtime/run11-filtro-host.log` (gitignored), DLL `1c1d558`.
- **Locker** (`3e3ec35d…`), 3 usos, y **terminal de guardado** (`1e38b898 8722c94d`, otra instancia que la de la corrida 3, mismo prefijo), 2 usos: `SYNC   no se manda`. El otro jugador no se movió.
- Lo que se cambia adentro de una terminal no le llega al otro: las opciones de la terminal no generan RPCs (hallazgo 11).
- **Botón del transit** (`044106b1 eb7fc7c0`; en la corrida 3, `044106b1 6f529959`) → mandado (evento 1). Usuario: "me teletransportó y lo presionó en ambos juegos".
  - El transit se llama en los dos juegos: **el estado del mundo queda sincronizado**.
  - Pero el jugador que recibe va al anclaje del botón para la animación.
- **Los prefijos del id son tipos de objeto** (confirmado con terminal y botón).
- Cambio (`AIMP_SYNC_USE_ACTOR=1`, el valor por defecto): el uso remoto lo hace **el avatar** (el NPC de `AIMP_GHOST=3`, que ya está donde está el otro jugador). Si no hay avatar, lo hace el jugador local. Falta probar si el engine acepta que un NPC "use" un botón.
- Lado laptop de la corrida 11 (`work/windows/logs/aimp-usar-20261105-133059.log`, reporte "Paso 7b"):
  - su terminal de guardado (`1e38b898 8722c94d`) se filtró;
  - el botón remoto (`044106b1 eb7fc7c0`) se aplicó con el jugador local: **J0 saltó ~5,5 m al anclaje del botón (yaw −90° exacto) y quedó trabado 2 a 4 s** (animación de apretar);
  - 0 excepciones, salida limpia, 0 perdidos.
  - Conclusión de las dos sesiones: el filtro por tipo no alcanza, porque todo objeto con animación de uso arrastra al otro. Hace falta que el uso remoto lo haga el avatar (`cba2b2e`, sin probar).

## 2026-11-05 — Corrida 12: el avatar hace el uso remoto — botones OK en los dos sentidos
- DLL `cba2b2e`, con `AIMP_SYNC_USE_ACTOR=1` por defecto. En cada sentido, el botón del transit (dos instancias de `044106b1`) se aplicó con el id del NPC avatar. **El jugador que recibe no se movió** en ninguna de las dos máquinas, y el transit vino en las dos (usuario: "ambos funcionaron").
- El avatar quedó en el objetivo exacto: la corrección del desvío (`8bc1f7e`) funciona, con ~50 teleports por segundo mientras su IA lo empuja.
- El lanzallamas no se replica (no es un "usar"). El avatar civil reacciona al fuego local y quiere huir.
- 0 excepciones en las dos máquinas. Detalle en el hallazgo 13.

## 2026-11-05 — Apagar la IA del avatar: primera exploración (estática, sin terminar)
- En el binario hay entidades de script que harían falta para el avatar:
  - sentidos: `NPC_AllSensesLimiter`, `NPC_SetSenseSet`, `NPC_SenseLimiter`, `NPC_ResetSensesAndMemory`, `NPC_SetTotallyBlindInDark`;
  - `NPC_SetInvisible`, `CHR_SetInvincibility`, `CHR_SetAlliance`;
  - `CHR_SetShowInMotionTracker` (mostrar al otro jugador en el detector);
  - `NPC_ForceNextJob`, `NPC_SetLocomotionTargetSpeed`, `NPC_set_behaviour_tree_flags`.
- Cómo están armadas (`work/evidence/h12/f13.txt` … `f17.txt`):
  - las clases RTTI (`.?AV…@CATHODE@@`, vtables `0x132802C`, `0x133484C`, …) **tienen las 40 primeras entradas idénticas**: el comportamiento no está en la vtable (igual que en el hallazgo 06);
  - los inicializadores estáticos (`0x11597D0`, …) calculan el ShortGuid de cada nombre (`FUN_008bf7f0`) en un global (`0x1750DCC` = `NPC_AllSensesLimiter`, `0x1750DFC` = `NPC_SetSenseSet`, `0x1750BE4` = `CHR_SetInvincibility`);
  - `FUN_00968460` (25 KB) arma un mapa en `0x1757D80`: GUID del tipo → fábrica (`NPC_AllSensesLimiter` → `0x4D3500` → `FUN_004c9140`, que arma un handle con contador de referencias).
  - Falta seguir hasta el método que escribe en el personaje (el campo de sentidos o de invisibilidad).
- Alternativas más baratas para después:
  - experimento en runtime: poner el flag de autoridad del bloque del avatar (`bloque+0x4F`, hallazgo 10) en 0 y medir si bajan los teleports por segundo (hoy ~50 con la IA empujando, ~2 si se queda quieto);
  - buscar escrituras a campos de sentidos en `behavior_manager` (`0x6C0000`–`0x740000`).

## 2026-11-05 — Corrida 13: qué generan armas, arrojables e ítems (hallazgo 14); el experimento NOAUTH no se aplicó
- Lanzallamas: A 0x18 (56 bytes, daño o impacto con posición) y A 0x0C (16 bytes: jugador → NPC avatar, agresión). Alien: A 0x22. Bengala: nada. Balas del revólver: A 0x26, un "usar" con prefijo de ítem `f7fb2113`. Detalle en el hallazgo 14.
- `AIMP_GHOST_NOAUTH`: "no se encontró el bloque del avatar". Error de offset: los bloques están a `+0x22C` del `this` de `SpawnCharacter`, que es la interfaz en `CM+0x04`. O sea, en `CM+0x230`. Corregido (`CM_BLOCKS` = 0x230) y el test ajustado. Se prueba en la próxima corrida.
- El avatar se mantuvo en el objetivo todo el tiempo: entre ~70 y 110 teleports por segundo mientras el jugador camina, y 2 por segundo cuando los dos están quietos.

## 2026-11-05 — Corrida 14: el avatar no autoritativo no tiene IA; los ítems no se sincronizan; los scripts se repiten
Evidencia: `work/evidence/runtime/run14-items-noauth-host.log` (gitignored). papito host con `AIMP_GHOST=3`, `AIMP_GHOST_NOAUTH=1` (`CM_BLOCKS` corregido, DLL `dad2b69`) y `AIMP_SYNC_USE=1`. La laptop, con `cba2b2e` (sin NOAUTH).
- **NOAUTH:**
  - `GHOST: bloque del avatar = CM+0x400 (índice 1), autoridad 1; se pone en 0`. Sin excepciones.
  - Con el objetivo quieto, **2 teleports por segundo** (1 en 500 ms). En la corrida 12 eran ~50, porque la IA lo empujaba.
  - El usuario: con el lanzallamas en la PC, "el npc de la laptop no corrió": es el avatar de papito, no autoritativo. "Al revés sí": el avatar de la laptop, sin NOAUTH.
  - **Con autoridad 0, la IA del NPC deja de actuar.** Queda activado por defecto en el modo 3.
- **Ítems:** las balas (`f7fb2113 162bda8d`, el mismo id que en la corrida 13: estable entre sesiones) y una placa coleccionable (`cd567644 4cafe144`) se mandan y se aplican con el avatar. **No desaparecen en la otra máquina:** el NPC no puede levantar ítems.
  - Cada jugador se queda con su copia (botín por jugador). Si se quiere que desaparezcan para los dos, hay que sacarlos del mundo sin dárselos al otro. No investigado.
- **Scripts:** un evento (NPCs que hablan y se van) se disparó en cada máquina cuando entró su jugador. En la laptop se repitió; en la PC, no. Cada máquina corre sus propios scripts. Es el problema de la fase 6: disparadores decididos por el host.
- Lado laptop de la corrida 14 (`work/windows/logs/aimp-usar-20261105-140742.log`, reporte "Paso 7d"; DLL `cba2b2e`, sin NOAUTH):
  - las balas y la placa se usaron en las dos máquinas, con 4 a 5 s de diferencia: el uso del avatar no saca el ítem del mundo;
  - `NPCs 5 -> 4 -> 3` a los 137 s: los NPCs del diálogo que "se van";
  - **un uso de papito mientras la laptop estaba en el menú se descartó y no se reintenta** ("del nivel 16; acá el nivel es 0: se ignora");
  - 0 excepciones, salida limpia.
- Mejora pendiente: guardar los eventos de otro nivel en una cola hasta que el receptor llegue a ese nivel (con un tope de tiempo), en lugar de descartarlos.
- papito: salida limpia, 0 excepciones (`run14-items-noauth-host.log`).

## 2026-11-06 — Fase 6, pasos 1–3: despacho de pines, pid y reinyección (corridas 15–18, locales)
Hallazgo completo en `work/findings/15-pines-de-cathode.md`. Corridas sin nadie al teclado: mando virtual (`mod/src/autopad.c`, archivo de comandos `pad.txt`) y capturas con `grim -o DP-3`. El juego va en pantalla completa en DP-3, workspace 2.
- **Corrida 15** (Tech_Hub y después HAB_ShoppingCentre; el usuario se movió a una zona sin Alien): hook de `FUN_008be0d0` instalado sin problemas, unos 1000 disparos por segundo. La carga restaura el estado con ~6700 `on_restored`. `externo+0x0C` (id) y `+0x10` (tipo) aparecen siempre en el `COMMANDS.PAK` del nivel (copias en `game/data/pak/`).
  - La tabla de claves (16 384) se llenó en la carga; se agrandó a 65 536 y ahora se renueva por nivel.
- **Corrida 16:** el id no es único (prefabs). `externo+0x08` = handle al composite padre, de ahí el `pid`. Primera inyección (`FIRE` por id) sin problemas.
- **Corrida 17:**
  - pid único (9938, 0 colisiones);
  - 4 inyecciones de `LogicSwitch.on_true`: el `TriggerSequence` destino dispara en el frame siguiente con el mismo contador, así que la reinyección se propaga como un disparo natural;
  - **incidente:** el guion a ciegas del menú (tiempos fijos) llegó al diálogo "Start new game", con Cancel seleccionado. B no lo cerró. Se cerró el juego con `pkill` sin confirmar nada, y la partida no se tocó. Desde entonces el menú se recorre de a un paso, verificando con captura: título "Press A" → A, A, A, DOWN → captura (Continue Game resaltado) → A.
- **Corrida 18:** pid determinista entre procesos (9901/9901 iguales a la 17). El índice del caché coincide solo en 2201/9901: no sirve como identidad.

- **Corrida 19:** mando virtual con `GO=x/z` a lazo cerrado. Caminando recto, el rumbo es **igual** al yaw (diferencia 0,000). El desvío de π/4 que se dedujo de la corrida 14 salía de que el usuario caminaba en diagonal con WASD; corregido en `autopad.c`, con test cinemático. El primer `GO` terminó contra una puerta del transit, todavía con el modelo viejo.
  - **Raíces de los disparadores de zona** (8 m de caminata en HAB_ShoppingCentre, `run19-raices-zona.log`):
    - `PlayerTriggerBox` (`2f3efad3`): pines `on_entered` (`af66ad73`), `7a72fe57`, `90567435` y `00000000`; mensaje con `mfl 10100003`;
    - `Box` (`51be8134`) `event` → `TriggerVolumeFilter` (`f86133d4`) `on_event_entered` (`98678b2b`) / `triggered`;
    - diálogos: `NPC_Squad_DialogueMonitor` (`9b3cb8fa`) y `SpeechScript` (`bc82235a`) `started`/`on_script_ended`;
    - casi todos salen "desde 4bd944" (el wrapper `FUN_008bd920`).
  - **Problema para inyectar en el receptor:** los `PlayerTriggerBox` no disparan nada en la carga (0 de 6 pids antes de t=70). Si el jugador del receptor nunca entró, no hay handle ni mensaje guardados. Falta un índice pid → entidad armado en la carga (recorrer el caché `DAT_0174dfb0` o los composites) y un mensaje genérico.

## 2026-11-06 (tarde) — Fase 6, paso 4: índice pid → entidad y sincronización de pines (estático + tests; hallazgo 16)
- **El caché `DAT_0174dfb0` no es un registro de entidades:** es un caché de tablas de links. Entra quien las resolvió (`FUN_008bd720`, "CATHODE:update_cache") y se desaloja (`FUN_008bd3d0`). No sirve para el índice. Evidencia en `work/evidence/h16/c1.txt` y `c2.txt`.
- **Árbol de composites:** `CompositeInstance+0x2C` = arreglo de handles de los hijos (`{+8 n, +0xC handles}`). `FUN_00964d80` busca un hijo por ShortGuid con `FUN_00943bf0` / `FUN_009616f0`. La vtable primaria es `0x013E1D2C`. Detalle en `findings/16-arbol-de-composites.md`.
- **Mensaje de `on_entered`:** `FUN_00561c50` reenvía el mismo mensaje que trae al instigador. `msg+0x20 & 0x1000000` → entró, `& 0x2000000` → salió (coincide con los `11000000` / `12000000` de la corrida 19).
- **Código (`mod/src/pins.c`):**
  - índice armado recorriendo el árbol desde las raíces (subiendo desde las entidades que dispararon);
  - el subobjeto `EntityInterface` se busca por vtable con `FUN_008be0d0` en `+0x394`;
  - verificación contra lo visto (`PINIX`);
  - `FIRE` funciona sin disparo previo, con plantilla de mensaje;
  - volcado del primer mensaje natural de cada (tipo, pin);
  - `AIMP_SYNC_PINS`: el host manda `AIMP_EVT_PIN` y el cliente bloquea e inyecta. En el cliente pasa solo el disparo de arriba de la inyección: lo que dispare en cadena y cumpla una regla también se bloquea, porque el host lo manda aparte.
  - Los eventos pendientes se aplican en orden.
- **Tests:** `test_pins` con un árbol falso (composite con la vtable real y dos hijos) prueba el índice, `FIRE` por pid de una entidad que nunca disparó, el bloqueo, la aplicación, el anidado bloqueado, el pendiente de otro nivel y el envío del host. **Todos los tests OK.**
- **Falta runtime:**
  1. corrida local con `AIMP_TRACE_PINS=1`: que el `PINIX` automático dé "0 faltan", cuánto tarda, y el layout del mensaje;
  2. `FIRE` por índice de un `TriggerVolumeFilter` que no disparó;
  3. dos máquinas con `AIMP_SYNC_PINS=1`.

## 2026-11-15 — Arrojables: cadena del lanzamiento y `AIMP_SYNC_THROW` (estático + tests; hallazgo 17)
- El usuario no autorizó todavía la corrida 20: pidió seguir en estático y probar cuando haga falta.
- **Cadena (hallazgo 17):** el evento de animación `"spawn_projectile"` (`FUN_00666f90`) lleva a `FUN_007b9500`.
  - `FUN_0079c910` arma 64 bytes: matriz 3x4 de la mano (traslación en `m[3]`, `m[7]`, `m[11]`), velocidad = dirección al punto de impacto `[Character+0x1100]+0x90` × 20, y 9.81.
  - Después llama a `FUN_007b5050(pool [0x16F0DE4], &m, &vel, 15.0, def+0x58 "Thrown\X", def+0x70)`.
  - `FUN_007ade20` instancia el composite que **termina** con ese nombre (`REQUIRED_ASSETS\THROWN\FLARE`, etc., en los `COMMANDS.PAK`). Le pone posición, velocidad y duración 10, y le dispara `"spawn_explosive"`.
  - `ProjectileMotion` (`FUN_0060b740`) simula el vuelo con esos parámetros y la gravedad. No lee al jugador.
  - Las minas (`"place_ied"`) usan `FUN_007b5190` con velocidad 0 y `"place_item"`.
- **Las armas de fuego son composites de CATHODE** (`Weapons\Pistol_Standard`…, `FUN_0079c150`, con `starting_ammo`). El disparo se resuelve dentro del composite. No se siguió: queda para otro bloque.
- **Código:**
  - `mod/src/throw.c`: `AIMP_TRACE_THROW`, `AIMP_SYNC_THROW` y `AIMP_THROW_ECHO`, con hooks en las dos funciones (prólogo SEH, se pisan 6 bytes);
  - evento `AIMP_EVT_THROW` de 112 bytes. El **protocolo pasa a la v2** (`AIMP_EVT_DATA` 52 → 112 y `AimpEvt` 76 → 136); `net.c` valida el largo de los eventos;
  - el receptor llama por el trampolín, con buffers alineados a 16 y la plantilla interna;
  - los detours solo encolan y `throw_frame` (thread principal) loguea, manda y hace los ecos.
- **Tests:** `test_throw` (stubs con el prólogo SEH y `ret 0x14` / `ret 0xC` reales). Prueba el envío, el eco corrido, que no haya eco por red, la aplicación remota, otro nivel, sin pool y colocar. **Todos los tests OK.**
- `Dump.java`: comando nuevo `fstr:INICIO:FIN` (funciones de un rango con los strings que referencian).
- **Falta runtime** (cuando el usuario lo autorice):
  1. en una sola máquina, `AIMP_TRACE_THROW=1;AIMP_THROW_ECHO=1500`: tirar una bengala y ver si aparece la copia con la misma curva, y que no se caiga;
  2. con dos máquinas, `AIMP_SYNC_THROW=1`. La laptop necesita la DLL nueva (protocolo v2).

## 2026-11-15 — Armas de fuego (estático) y replicación de personajes de NETZ (hallazgo 18)
- **Disparo del jugador** (para un bloque futuro; detalle en `findings/17-arrojables.md`, "El equipo del jugador"):
  - `FUN_007c3b10` (por frame, desde `FUN_007ccfb0`) decide el disparo. Pone `equipo+0xA0 = 1` y encola un evento 0x13 en la lista `+0x3BAC` (zona de IA: ¿estímulo?). Avisa al arma: `FUN_00784a50`/`ac0` = eventos `0x100029`/`0x10002A` (empezar y parar), y `FUN_00784b30`/`ba0` = `0x10002F`/`0x100030` (fuego continuo, lanzallamas). Se mandan con `FUN_00930640` a `arma+0x14` y al listener de arriba del personaje.
  - La instancia del arma es la entidad `AIMED_WEAPON` (subobjeto `EntityInterface` en `+0x14`, dueño en `+0x28`).
  - `FUN_007c92e0` ejecuta el disparo: con `+0xA0 && +0xA4 && !+0xA8`, recorre los resultados de los rayos de cada perdigón (`+0xCC`…; los calcula `FUN_007c8510`) y aplica el daño. Los impactos sobre un personaje de tipo 1 tienen un tratamiento aparte.
  - `trigger_pulled` (`FUN_006647d0`) consume `+0xA8` (picana).
- **Hallazgo 18:** cada personaje tiene un replicador (pool `[g_root+0x4C]`, apilado como listener del personaje) que codifica 11 tipos de mensaje: acciones y animación, posición, armas, salud…
  - La capa de canales es un **stub** en retail: `FUN_00a2abb0` no escribe nada y `FUN_00a2ab80` devuelve vacío. Por eso el dispatch nunca llama a un transporte.
  - La opción C queda descartada como camino corto. La animación del avatar y del Alien títere va a mano; lo que codificaba el replicador sirve de guía.

## 2026-11-15 — Animación del avatar (fase 4b): pistas en estático, sin cerrar
- **Componente de acción:** `Character+0x36C` es la acción principal (animación).
  - `+0x0C` y `+0x10` son bloques de bytes con el largo en el primer byte (posición y acción continua); `+0x19` es el id o la secuencia de la acción.
  - En `Character+0x370 + (j + 2i)·4` (i < 6, j < 2) hay acciones secundarias (`FUN_00648b70(i)` dice si el slot i existe).
  - Es lo que codificaba el replicador (`FUN_007e2870`, `FUN_007e3a30`; hallazgo 18). Evidencia en `work/evidence/h18/a1.txt`.
- **Comandos de NPC (`CMD_MoveTowards`, tipo `DAT_017509c4`, parámetro `MoveTarget` `DAT_017509d0`):** los métodos `FUN_0054b7a0` (empezar) y `FUN_0054b840` (actualizar destino) arman los parámetros (`FUN_00531530`) y el destino 3x4 (`FUN_008e2a20`). Después llaman a:
  - `FUN_0067e980(ECX = controlador de comandos del personaje, a2, &id[8], &destino, &parámetros, flag)`: cancela el anterior (`+4`), construye el comando en el slot `+0x10` o `+0x160` (`FUN_0067e660`) y lo activa con `FUN_00678e20` (`"[SwitchCommand]"`);
  - `FUN_006797a0(a2, &id, &destino, &parámetros, flag)`: busca el comando activo (`FUN_00677990`) y le actualiza el destino (`FUN_006776f0`).
  - Hay hermanos para otros comandos (`FUN_0067ca60`, `cea0`, `d370`, `d7a0`, `db10`, `dea0`, `e3b0`, `b520`).
  - **Falta** saber de dónde sale el controlador (`a3`) a partir del `Character`: los métodos lo reciben del despachador genérico de entidades. Se podría encontrar en runtime, con un hook de traza en `FUN_0067e980` mientras un script mueve a un NPC.
- **Idea para la 4b:** en vez de teletransportar al avatar, darle un `MoveTowards` hacia la posición del otro y actualizarle el destino cada ~100 ms. Lo animaría el propio engine. Requiere que el avatar procese comandos, quizás con autoridad o IA. Hipótesis sin probar.

## 2026-11-15 — Hallazgo 19: control de personajes; trazas `AIMP_TRACE_CTRL` / `AIMP_TRACE_CMD`
- **Comandos:** los personajes los maneja un comando (`SwitchCommand` = `FUN_00678e20`) de uno de 20 tipos.
  - Entre ellos están `READ_GAMEPAD_1` (0x11, `FUN_0067ffb0`): el jugador se mueve con un comando que lee el mando, creado en `ctrl+0x560` si el personaje tiene controlador de jugador activo.
  - También está `CLIENT_PLAYERS_LOGIC_CHARACTER_RUNNING_ON_THE_HOST` (0x12), que no tiene constructor en retail.
- **`PLAYER_2`:** la inicialización del `Character` (`FUN_007cc400`) da índice de jugador 1 a un personaje cuyo nombre empieza con `"PLAYER_2"`. El controlador de jugador (`+0x31C`, 0x4C bytes) se crea para toda definición de jugador.
- **Plan candidato para la 4b:** un segundo personaje-jugador con la entrada del otro escrita en su controlador. La alternativa es `MOVE_TOWARDS` al NPC avatar. Detalle y riesgos en `findings/19-control-de-personajes.md`.
- **Código:** `mod/src/ctrl.c`, solo trazas:
  - `AIMP_TRACE_CTRL`: el controlador de jugador del jugador 0 y su acción, cuando cambian;
  - `AIMP_TRACE_CMD`: hook de `SwitchCommand` con el dueño del controlador de comandos.
  - `test_ctrl`, con stub de prólogo y `ret 4` reales. **Todos los tests OK.**

## 2026-11-15 — Corrida 20 (local, papito): arrojables OK, controlador de comandos, locomoción, índice de pines lleno
- **Montaje:** DLL `98bd0f5`, `aimp.cfg` = `AIMP_GHOST=0;AIMP_TRACE_PINS=1;AIMP_PINS_FILE=…\pins.txt;AIMP_TRACE_THROW=1;AIMP_THROW_ECHO=1500;AIMP_TRACE_CTRL=1;AIMP_TRACE_CMD=1`. HAB_ShoppingCentre; el usuario jugó. Log en `work/evidence/runtime/run20-arrojables-control.log`. Al final, `runtime_setup.sh revert`.
- **Arrojables: OK.** Una bengala real (`Thrown\flare`, `|v|` = 20, `time_left` 117,56) y el eco 1,52 s después, 75 cm al costado. **El usuario vio la segunda bengala con la misma trayectoria.** 0 excepciones (hallazgo 17).
- **Controlador de comandos = `Character+0x3820`** (`ctrl+0x34` = el personaje; 4 NPCs; `Character` cada 0x42D0). Los NPCs se dieron vuelta a mirar al jugador sin caminar, solo con `PLAY_ANIMATION`.
- **Controlador de jugador:** bit de movimiento y rumbo en `+4`; no tiene la entrada cruda.
- **Bloque de locomoción** de la acción principal: velocidades en mm/s (caminar 2457, correr 4403, agachado 1331) y rumbo en u8 = yaw·200/2π (hallazgo 19).
- **`+0x2E4` es la facción, no un índice de jugador** (el jugador 0 tiene 1). Corregido en el hallazgo 19.
- **Pines:** el índice se armó en 775 ms pero se llenó en 49.152 entradas (tope del 75 % de 65.536; el nivel tiene ~93 mil nodos). Por eso "6389 faltan" y "184 con otro subobjeto".
  - Arreglado: `IX_SLOTS` = 262.144 y contador "sin lugar" en la línea `PINIX`. Tests OK.
  - Quedan 684 volcados `PIN mensaje` para analizar (layout del instigador).
- **El `FIRE` por índice no se probó.** Con el índice lleno no era concluyente, y disparar un `TriggerVolumeFilter` real podía mover la misión del guardado del usuario.
- **Lección del monitor:** `cut` al final de un pipe no vacía por línea, así que los eventos no llegaron. Usar `awk '{print substr($0,1,260); fflush()}'`.

## 2026-11-15 — `AIMP_GHOST_WALK` (fase 4b, estático + tests)
- Con el controlador de comandos ubicado (`Character+0x3820`, corrida 20), el avatar NPC puede caminar en vez de teletransportarse:
  - `FUN_0067e980` (`MOVE_TOWARDS`: thiscall(ctrl, a[8], b[8], destino 3x4, parámetros 0x1C, never_succeed), ret 0x14) una vez;
  - después `FUN_006797a0` (misma firma) cada 200 ms, con el destino nuevo.
  - Ids del comando: `"AIMPWALK"` y el avatar + `"GH"`. Si el comando actual (`ctrl+4`) ya no es el del mod (tipo 5 con esos ids), se lo vuelve a dar, como mucho una vez por segundo.
  - Teletransporte solo la primera vez, a más de 6 m o en otro piso. Cerca y quieto, se le corrige el yaw en el lugar.
- **Parámetros:** `move_type` en `+0x00` (1, el valor por defecto de los scripts; no se encontró la tabla del enum MOVE), flags en 0 y `+0x18` = 0,1 (el valor por defecto del engine).
- Con la caminata, `AIMP_GHOST_NOAUTH` queda apagado por defecto: un NPC sin autoridad no procesa comandos (hipótesis).
- `test_walk`: stubs con los prólogos y el `ret 0x14` reales. Prueba el inicio, las actualizaciones, el reinicio si la IA cambia el comando, el teletransporte por distancia y el giro en el lugar. **Todos los tests OK.**
- **Falta runtime (corrida 21, local):** `AIMP_GHOST=3;AIMP_GHOST_WALK=1`. Sin red, el avatar sigue al jugador a 1,5 m en x: tiene que caminar animado detrás.

## 2026-11-15 — Corrida 21 (local): el avatar camina con `MOVE_TOWARDS`, pero su IA lo hace huir
- **Montaje:** DLL `e2e0858`, `aimp.cfg` = `AIMP_GHOST=3;AIMP_GHOST_WALK=1;AIMP_TRACE_PINS=1;AIMP_TRACE_CMD=1`. Log en `work/evidence/runtime/run21-caminata.log`. 0 excepciones. Al final, `runtime_setup.sh revert`.
- **Pines:** el índice entra completo: 92.897 entidades, 0 sin lugar, 2 colisiones de pid, 772 ms. Contra lo visto: 11.815 ok, 436 con otro subobjeto, 304 faltan. Falta investigar los dos últimos.
- **Caminata** (NPC "Dave", INNOCENT; controlador `Dave+0x3820`, confirmado):
  - el `MOVE_TOWARDS` del mod pasa por `SwitchCommand` sin crash;
  - **el usuario vio al NPC caminar hacia él con animación** (marcas 3 a 5);
  - antes estuvo 9 s quieto: el objetivo de prueba ("1,5 m en x") quedó al borde de un desnivel (al ponerlo ahí cayó 1,56 m), posiblemente fuera del navmesh;
  - después **"se volvió loco": quería correr alejándose** y el mod lo volvía a teletransportar a 6 m. Es su IA, con autoridad, huyendo del jugador.
- **Bug del mod:** el controlador tiene dos punteros, `+0` (en ejecución) y `+4` (pendiente); `FUN_00677990` revisa los dos. El mod miraba solo `+4`. Cuando el engine pasaba el comando a `+0`, el mod creía que se lo habían sacado y lo daba de nuevo cada segundo: caminata a tirones y slots ocupados.
- **Cambios (tests OK):**
  - "es mío" mira `+0` y `+4`;
  - filtro de `SwitchCommand` (`ctrl.c`, `AIMP_GHOST_WALK_BLOCK=1` por defecto): sobre el controlador del avatar solo pasan el `MOVE_TOWARDS` del mod y el cambio a "ninguno". Lo demás se bloquea y se cancela con `vt+0x24` (`FUN_00677ad0`, libera el slot);
  - sin red, el objetivo es 1,2 m detrás del jugador (adelante = (sin yaw, cos yaw), verificado con la corrida 20).
- **Siguiente:** corrida 22, igual que la 21. Tiene que caminar detrás del jugador sin huir ni teletransportarse.

## 2026-11-15 — Corrida 22 (local): caminata con bloqueo; el teletransporte no se pega mientras camina
- **Montaje:** DLL `beabd9c`, `AIMP_GHOST=3;AIMP_GHOST_WALK=1;AIMP_TRACE_CMD=1`. Log en `work/evidence/runtime/run22-caminata-bloqueo.log`. 0 excepciones. Al final quedó **instalado en modo pasivo** (`AIMP_GHOST=0`), porque el usuario pidió no desinstalarlo más.
- **Lo que vio el usuario:** "anda raro, se teletransporta o sale corriendo, y si me muevo con otras teclas aparte de W me teletransporta y buggea a mí".
- **Lo que dice el log:**
  - el filtro bloqueó **un solo** comando de la IA (`PLAY_ANIMATION`, al principio); la "huida" no venía de comandos nuevos de la IA;
  - **138 teletransportes**, muchos cada ~70 ms: 4 frames después de cada uno, el NPC ya estaba otra vez a ~6 m. Con un `MOVE_TOWARDS` activo, la locomoción tiene su propia posición y le pisa el teletransporte; el NPC "corre" hacia donde cree estar;
  - el objetivo a 1,2 m detrás del jugador hacía chocar al jugador contra el NPC al caminar hacia atrás o de costado.
- **El teleport (`FUN_007c6330`)** avisa al listener de arriba del personaje (`vt+0x20(pos, yaw, p3)`) y después llama a `SetTransform`. En los NPCs, el de arriba es el replicador del hallazgo 18. Hipótesis: no le llega a la locomoción.
- **Cambios (tests OK, 37 chequeos en `test_walk`):** la caminata es una máquina de estados:
  1. ubicar (teletransporte), esperar 400 ms y recién ahí mandar `MOVE_TOWARDS`;
  2. caminando, nunca se lo teletransporta;
  3. si queda a más de 12 m durante 1 s, `SwitchCommand(ctrl, NULL)`, esperar 300 ms y volver a ubicarlo;
  4. se sacó el giro en el lugar; sin red, el objetivo está 2,5 m detrás.
- **Si la próxima corrida sigue mal**, alternativas:
  1. un tipo de NPC que no huya;
  2. animar al avatar NOAUTH escribiéndole el bloque de locomoción (hallazgos 18 y 19);
  3. el segundo personaje-jugador `PLAYER_2`.
  Mientras tanto, el avatar estable sigue siendo el teletransportado sin IA (`AIMP_GHOST=3`, v1).

## 2026-11-15 — Corrida 23 (automática, mando virtual): crash al cancelar con `SwitchCommand(ctrl, NULL)`
- **Montaje:** `AIMP_GHOST=3;AIMP_GHOST_WALK=1;AIMP_TRACE_CMD=1;AIMP_TRACE_PINS=1;AIMP_AUTOPAD_FILE=…pad.txt`.
  - Entrada por el menú con `autoplay_continue.sh`; la captura confirmó "Continue Game" resaltado. El juego estaba en HDMI-A-1, no en DP-3: hay que buscar la ventana con `hyprctl clients`.
  - Guion de movimiento con tiempos `P` (adelante, giro, atrás, costado, correr). Log en `work/evidence/runtime/run23-caminata-auto.log`.
- **El mando virtual funciona aunque la ventana del juego no tenga el foco.**
- **Caminata:** la IA intentó 3 veces darle `PLAY_ANIMATION`, las 3 bloqueadas. Con el comando propio y **solo actualizaciones de destino** (`FUN_006797a0`), el NPC **no se movió** mientras el jugador caminaba. En la corrida 21, cuando el mod le daba la orden de nuevo cada segundo, sí caminó. Conclusión: actualizar no recalcula el camino; una orden nueva sí.
- **Crash:** a 14 m, el mod canceló con `SwitchCommand(ctrl, NULL)`: `EXCEPCIÓN 0xc0000005 en AI.exe+0x278e41, lectura en 0x00000028`. `SwitchCommand` arma un texto de debug con `cmd+0x28` sin chequear NULL. **Nunca pasarle NULL.**
- **Arreglo (tests OK):**
  - orden nueva (`FUN_0067e980`) cuando el objetivo se mueve más de 75 cm (`AIMP_GHOST_WALK_RESTART_CM`), como mucho cada 500 ms;
  - a más de 12 m durante 1 s, teletransporte y orden nueva en el mismo frame (como mucho cada 3 s).
- Las capturas de región no sirven si la ventana del juego está tapada. Las tomadas después del crash se borraron sin mirarlas.

## 2026-11-15 — Corrida 24 (automática): el NPC ignora el `MOVE_TOWARDS`; la causa es el árbol de comportamiento
- **Corrida 24** (`run24-caminata-auto.log`, 0 excepciones; mod en pasivo al final):
  - con órdenes nuevas cada 500 ms (11 inicios, comando propio), el NPC **no se movió**: quedó en (-108,89, -8,43) mientras el jugador caminaba;
  - al principio caminó 1,4 m hacia el jugador, no hacia el objetivo. Eso es una rama propia de su IA.
- **Árbol del civil** (`DATA/BEHAVIOR/NPC_INNOCENT_BEHAVE.XML`, copia en `game/data/BEHAVIOR/`): los comandos de script solo se ejecutan en `ConditionHasMotivation(CINEMATIC_MOTIVATION) → CINEMATIC_BRANCH → ConditionHasScript → ActionScript`. Esa rama va antes que las de huir, agredir y seguir.
  - `ConditionHasMotivation` = `FUN_006d3630` (thiscall(nodo, agente), ret 4): `nodo+0x14` = tipo (CINEMATIC = 1 según `FUN_006c9370`; FOLLOW = 5) y lee un byte por motivación en `[agente+0x31EC]+0x1B+tipo`.
  - `ConditionHasScript` = `FUN_006eaa80`: `agente+0x3570` o `+0x3574` no nulos. Si el agente es `Character+0x2B0`, son `ctrl+0` y `ctrl+4` del controlador de comandos (`Character+0x3820`). Hipótesis: se confirma con el log del hook.
  - Hay motivaciones `FOLLOW_MOTIVATION` y `MULTIPLAYER_MOTIVATION`.
- **Cambio (tests OK):** hook de `FUN_006d3630` (`AIMP_GHOST_WALK_CINEMATIC=1`, por defecto con la caminata). Para el agente del avatar (dentro de su `Character`, por rango) y el tipo 1 devuelve verdadero; loguea el offset del agente la primera vez.

## 2026-11-15 — Corrida 25 (automática): crash por un hook con el `ret` mal (lección)
- El juego se cayó a los 3,7 s de cargar el nivel, antes de elegir al NPC: `EXCEPCIÓN 0xc0000005 en 0x00000004`, retorno `AI.exe+0x2D02DF` (`FUN_006d0260`, que llama a los nodos del árbol). Log en `run25-crash-ret8.log`.
- **Causa:** `FUN_006d3630` termina con **`ret 8`** (dos argumentos; el segundo no se usa) y el detour lo había declarado con uno, porque el decompilador mostraba un solo parámetro. Corregido; el stub de `test_walk` ahora tiene el `ret 8` real.
- **Lección:** antes de hookear, verificar siempre el `ret N` en el asm, no la firma del decompilador.

## 2026-11-15 — Corrida 26 (automática): el agente es el `Character`; hay dos controladores de comandos
- Log `run26-cinematica.log` (0 excepciones). El hook de la motivación funciona: `motivación cinemática forzada para el avatar … (agente = personaje + 0x0)`, unas 75 evaluaciones por segundo. Pero el NPC no siguió al objetivo (se movió 1,3 m).
- **Causa:** el agente es el `Character` mismo, no `Character+0x2B0`. Entonces `ConditionHasScript` (`FUN_006eaa80`) mira `Character+0x3570`/`+0x3574`, y el mod daba la orden en `Character+0x3820`.
- **Dos controladores de comandos consecutivos** de `0x2B0` bytes (`0x10` + 2 slots de `0x150`; `FUN_0067e980` construye el comando en `ctrl+0x10` o `ctrl+0x160`):
  - `Character+0x3570` = **de scripts** (`[SCRIPT]` en la traza). `ActionScript` (`FUN_006d2830`) lo habilita al arrancar (`FUN_00679150(1)` con `ECX = Character+0x3570`) y ejecuta su comando; las entidades de comandos de los scripts (`FUN_007b58b0`, `FUN_007cec20`, `FUN_007cf2e0`…) también usan `LEA ECX,[X+0x3570]`.
  - `Character+0x3820` = **de tareas** (`[TASK]`): ahí la IA pone `PLAY_ANIMATION`, `GOTO_COVER`, `IDLE`.
  - Evidencia: `insn:\+ 0x357[04]\]` y `fn:0x006d2830` (Ghidra, scratchpad `hs1.txt`/`hs2.txt`).

## 2026-11-15 — Corrida 27 (automática): con el controlador de scripts, el avatar camina detrás del jugador
- Cambio: `CHR_SCRIPTCTRL 0x3570`; la caminata, el filtro y el chequeo usan ese controlador (`AIMP_GHOST_WALK_CTRL` permite volver a `0x3820`). El dueño (`+0x34`) del de scripts también es el personaje.
- Log `run27-controlador-scripts.log` (0 excepciones, 0 comandos bloqueados): **el NPC sigue al objetivo caminando, a 1,1–1,2 m/s**, y se detiene a ~1 m. Después de la orden la IA no le volvió a dar comandos en el de tareas: manda la rama cinemática.
- Se quedó quieto ~4 s (97–101 s) mientras el jugador se movía de costado; arrancó cuando el objetivo paró.
- Las capturas (primera persona) no muestran al NPC: está detrás.

## 2026-11-15 — Corrida 28 (automática): con solo actualizaciones del destino camina igual
- `AIMP_GHOST_WALK_RESTART_CM=100000` (sin órdenes nuevas). Log `run28-solo-actualizaciones.log` (0 excepciones): **2 órdenes en toda la corrida** y la misma trayectoria que la 27. En el controlador de scripts, `FUN_006797a0` (actualización) alcanza.
  - `FUN_006797a0`: `thiscall(ctrl, a, b, destino, params, flag)`, **`ret 0x14`**; busca el comando por sus ids en `ctrl+0`/`ctrl+4` (`FUN_00677990`, thiscall), pide `vt+0x64` (`FUN_004a4610` = `mov eax, ecx; ret` solo en `MOVE_TOWARDS`; el resto `FUN_00d0fb70` = 0) y `FUN_006776f0` escribe el destino en `cmd+0x60/+0x64/+0x68`, `+0x6c = 0` y los parámetros en `+0x80..+0x9C`.
- La pausa de 97–101 s se repitió en el mismo lugar (z ≈ -22,8): no la causaban los reinicios. El objetivo (2,5 m detrás del jugador) quedaba fuera del navmesh y el NPC esperó en el punto más cercano.
- **En las corridas 26–28, al ubicarlo por primera vez cayó del piso** (y de 20,5 a -31…-48) y a los ~3 s lo arregló la reubicación por "lejos".
- Cambios: por defecto **sin órdenes nuevas** (`AIMP_GHOST_WALK_RESTART_CM=0`; `AIMP_GHOST_WALK_RESTART_MS` si se activa); la ubicación va con la orden en el mismo frame.

## 2026-11-15 — Corrida 29 (automática): la caída al ubicarlo coincide con un `PLAY_ANIMATION`
- Log `run29-ubicacion-mismo-frame.log` (0 excepciones). Con la orden en el mismo frame **se cayó igual**. 17 ms después de la orden, la IA de Dave arrancó un `PLAY_ANIMATION` en su controlador de tareas; la reubicación (3 s después, ya sin animación) funcionó. Pasó igual en la 27 y la 28.
- Girando al jugador con el mando virtual (los tiempos `P` del guion son relativos a la aparición del jugador) se ve a Dave parado frente al jugador, con su animación normal (`shots/run29-avatar-de-frente.png`, local).
- Con el jugador girado, el punto "detrás" quedó del otro lado y el NPC se le pegó al jugador (0,13 m) al ir en línea recta.
- Cambios (tests OK):
  - **preparación:** primero la orden desde donde está; se lo ubica cuando su controlador de tareas no tiene un `PLAY_ANIMATION` (al menos 500 ms, como mucho `AIMP_GHOST_WALK_PREP_MS`, 4000). `CMD_TYPE_PLAY_ANIMATION 7` (orden de la tabla de nombres);
  - **seguimiento a distancia** en modo local (`AIMP_GHOST_WALK_FOLLOW_CM`, 200): el objetivo es el punto a esa distancia del jugador del lado donde está el NPC; la primera vez y si quedó lejos, detrás.

## 2026-11-15 — Corrida 30 (automática): sin caída al ubicarlo; seguimiento a distancia
- Log `run30-preparacion-y-distancia.log` (0 excepciones, 0 comandos bloqueados).
- **Preparación:** orden a las 71,667 con Dave en `PLAY_ANIMATION` (controlador de tareas); a los 1787 ms ya no había comando ahí y se lo ubicó. **No cayó** (y = 20,53 desde el primer segundo).
- **Seguimiento a distancia** (`local a distancia`): distancia al jugador entre 1,2 y 8,8 m. Cuando el jugador se movió de costado (93–98 s) el NPC lo siguió sin trabarse (en la 27 y la 28 se quedaba 4 s quieto). Al final quedó a 1,93 m y no se le acercó cuando el jugador giró.
- Captura después de girar 180°: Dave parado a ~2 m frente al jugador (`shots/run30-avatar-a-2m.png`, local).
- **Falta:** caminando a ~1,2 m/s queda hasta 8,8 m atrás del jugador (~2,2 m/s).

## 2026-11-15 — Enum `MOVE` y corrida 31 (automática): corre cuando queda lejos
- **Tabla de nombres de los enums de los scripts** en VA `0x0130FD18` (punteros a cadenas, leída del archivo): cada enum es su nombre seguido de los valores. `MOVE`: `SLOW_WALK`, `WALK`, `FAST_WALK`, `RUN`, `OBSOLETE_1`, `OBSOLETE_2`, `TELEPORT`. Con índices desde 0, `WALK` = 1 (el valor por defecto que se venía usando). Vecinos con el mismo formato: `CHARACTER_STANCE`, `DEATH_STYLE`, `LOCOMOTION_TARGET_SPEED` (`SLOWEST`, `SLOW`, `FAST`, `FASTEST`), `DOOR_STATE`.
- Cambio (tests OK): `MOVE_TYPE_RUN 3` si el NPC queda a más de `AIMP_GHOST_WALK_FAR_CM` (500) del objetivo y vuelta a `WALK` 2,5 m más cerca. El tipo va en `params+0x00` y se aplica con una orden nueva (como mucho una por segundo). Al ubicarlo o reubicarlo, `WALK`.
- Log `run31-corre.log` (0 excepciones). Guion: el jugador gira 180° y camina hacia atrás 8 s por el pasillo del inicio.
  - **`RUN` confirmado:** a 5,0 m del objetivo pasó a `move_type 3` y avanzó **4,79 m en 1 s**; a 2,5 m volvió a caminar. Distancia máxima al jugador: 9,3 m, y la recuperó en 2 s. Al final quedó a 2,1 m.
  - En las capturas se lo ve venir hacia la cámara por el pasillo, caminando y corriendo (`shots/run31-avatar-t16/18/20.png`, local).
  - Queda un retardo de ~3 s al arrancar: con el objetivo a menos de ~2,8 m, `MOVE_TOWARDS` lo da por llegado.
- Mod reinstalado en pasivo (`AIMP_GHOST=0`).

## 2026-11-15 — Corridas 32–34 (automáticas): caminata por red en una máquina y giro hacia el yaw del otro
- **`aimp_peer.py` pasa al protocolo v2** (el paquete de estado no cambió, 76 bytes; solo la versión) y gana `--replay S`: repite el recorrido del jugador del juego con S segundos de retraso, con `--offset dx,dy,dz`. Así se prueba el avatar por red en una sola máquina: el "otro jugador" pisa siempre lugares transitables. El juego va con `AIMP_NET=host` y el peer con `--join 127.0.0.1:47811`.
- **Corrida 32** (`run32-red-replay.log`, 0 excepciones; `--replay 3`): el avatar siguió el recorrido con el objetivo `[red]` (de z = -8,7 a -20,1), sin teletransportes extra, y terminó a 0,58 m del objetivo. En las capturas viene caminando por el pasillo hacia la cámara (`shots/run32-red-t13/t17.png`, locales). Que termine pegado al jugador es un artefacto de la prueba (el "otro" es el jugador de hace 3 s).
- **`MOVE_TOWARDS` no guarda la rotación del destino:** `FUN_0067e660` (constructor, thiscall(cmd, a, b, destino, params, flag)) copia los ids en `cmd+0x34`/`+0x3C`, la traslación del destino (`m[3]`, `m[7]`, `m[11]`) en `cmd+0x50..+0x58`, los parámetros en `cmd+0x80` (0x1C bytes) y el flag en `cmd+0x9C`. La actualización (`FUN_006776f0`) escribe el destino en `cmd+0x60..+0x68`. Guardar/cargar (`FUN_0067e720`/`FUN_0067e760`) serializa `+0x80`, `+0x50` y `+0x9C`.
- **Giro (`AIMP_GHOST_WALK_FACE=1`, tests OK):** con red, si el otro está quieto hace 1 s, el avatar se asentó (no se movió más de 10 cm en 1 s) a menos de 3 m y su yaw difiere más de 20°, se lo teletransporta en su lugar con el yaw del otro y se le da una orden nueva en el mismo frame (como mucho cada 2 s).
  - **Corrida 33** (`run33-giro-contra-pared.log`): con `--offset 1,5,0,0` el objetivo quedó contra la pared del pasillo; el avatar se detuvo a 2,08 m y el giro no se disparó (pedía menos de 1,5 m). De ahí la condición de "asentado".
  - **Corrida 34** (`run34-giro.log`, 0 excepciones; `--offset 0,0,2`): `gira de -3.11 a 0.05 rad, hacia donde mira el otro (1)`. El yaw quedó (0,07 durante los 9 s siguientes) y giró una sola vez. En la captura se lo ve de espaldas, mirando hacia donde mira el jugador (`shots/run34-giro-de-espaldas.png`, local).
- Mod reinstalado en pasivo (`AIMP_GHOST=0`).

## 2026-11-15 (tarde) — Parámetros de `MOVE_TOWARDS` (estático) y opciones para el re-arranque
- **Pregunta:** por qué el avatar no vuelve a arrancar con movimientos cortos del otro (objetivo a menos de ~2,8 m; corridas 31–34).
- **`params+0x18` = `arrived_radius`.** `"arrived_radius"` (0x013d65d4) → ShortGuid en el global 0x01750970 (inicializador `FUN_01158660`: `push 0x13d65d4; mov ecx,0x1750970; call FUN_008bf7f0`) → getter `FUN_008e2540` (por defecto `DAT_011c6824` = 0,6) → `FUN_0052d600`, que arma los parámetros de la entidad de script `CMD_MoveTowards` y lo guarda en `puVar4[6]` (+0x18).
- **Los 15 campos** salen de mapear cada getter a su global (`push 0x17509xx`) y cada global a su cadena (inicializadores en 0x01158400..0x01158900, `objdump`): tabla en el hallazgo 19, "Parámetros de `MOVE_TOWARDS`". Todos los bool valen 0 por defecto.
- Las funciones de la vtable de `MOVE_TOWARDS` (`PTR_FUN_012b18d8`) propias del comando son de guardado y carga (`FUN_0067e720`/`FUN_0067e760`: serializan `+0x80`, `+0x50` y `+0x9C`); la ejecución usa los slots genéricos (`vt+0x28` desde `FUN_00679150`). No encontré todavía el código que lee `start_instantly` (+0x8F del comando).
- **Mod (tests OK):** `AIMP_GHOST_WALK_FLAGS` (bitmask decimal sobre `+0x04..+0x0F`), `AIMP_GHOST_WALK_RADIUS_CM` (10) y `AIMP_GHOST_WALK_REARM_CM` (orden nueva si está quieto 1 s lejos del objetivo; como mucho cada 2 s). Por defecto no cambian nada.
- **Corrida 35** (local, mando virtual; autorizada por el usuario; `run35-start-instantly.log`, 0 excepciones, 0 comandos bloqueados). Config: `AIMP_GHOST=3;AIMP_GHOST_WALK=1;AIMP_GHOST_WALK_FLAGS=2048;AIMP_GHOST_WALK_REARM_CM=100`. Guion: girar 180° y 5 pasos cortos (0,5–0,7 s con `LY=-32000`, cada 5 s). En cada paso el objetivo se movió 1,1–1,6 m:
  | Paso | Objetivo a | Arranque | Terminó a |
  |---|---|---|---|
  | 1 (~86,5 s) | 0,81 m | solo, ~1 s después | 0,36 m |
  | 2 (~91,5 s) | 1,0 m | re-orden "quieto a 1.0 m" (91,9 s) | 0,18 m |
  | 3 (~96,5 s) | 1,14 m | solo, en el mismo segundo | 0,07 m |
  | 4 (~101,5 s) | 0,87 m | solo | 0,59 m |
  | 5 (~106,5 s) | 1,0 m | re-orden (106,8 s) | 0,21 m |
  - **Resultado:** con `start_instantly` el avatar siguió los 5 pasos cortos (3 solo, 2 con la re-orden), con un retardo de ≤1 s. En la corrida 31 (sin el flag) no arrancaba con el objetivo a menos de ~2,8 m. **Falta una corrida de control** (flags 0, sin re-orden) con el mismo guion para atribuir el cambio al flag y no a las condiciones.
  - La captura salió borrosa (desenfoque de pausa: la ventana sin foco), sin valor como evidencia.
  - **Por defecto desde ahora:** `AIMP_GHOST_WALK_FLAGS=2048` y `AIMP_GHOST_WALK_REARM_CM=100`. Mod en pasivo (`AIMP_GHOST=0`).

## 2026-11-15 (tarde) — Corrida 36: caminata y arrojables con dos máquinas (papito host, laptop join)
- Guardados: la laptop estaba en modo sin conexión y "Continue" cargó su guardado viejo (otro nivel). **El mod no sincroniza guardado ni nivel** (etapa 09): se alinearon por Steam Cloud (laptop en línea un momento). Después, las dos en `HAB_ShoppingCentre` (nivel 10).
- Red: 20/20 paquetes por segundo, 0 perdidos, 0 excepciones (`run36-dos-maquinas-host.log`, papito).
- **Lo que vio el usuario:**
  - el avatar camina y sigue normal, sin huir (bien);
  - **giro raro:** con el otro quieto moviendo la cámara, el avatar "gira raro, capaz camina". En el log de papito: giros 6–9 cada ~2,5 s al mismo yaw (2,38), sin que el yaw se quede. Causa probable: la orden del giro iba al objetivo (a 1–3 m) y la re-orden en quieto (nueva de la corrida 35) lo volvía a mover. **Arreglo (`98d3bd2`, tests OK, sin probar en el juego):** al girar queda "plantado" (orden y actualizaciones a donde está, sin re-orden ni cambio de paso) hasta que el otro se mueve más de 50 cm; el giro espera a que el yaw del otro esté quieto 500 ms;
  - **arrojables:** 2 bengalas y 1 noisemaker tirados en papito (eventos 1, 2, 3 = colocar y 5 = tirar). En la laptop, trayectorias iguales pero **caen distinto**: el noisemaker, unos centímetros al costado. Es física no determinista (rebotes). Arreglo posible: mandar la posición final cuando el objeto se asienta y corregir la réplica. Falta ubicar el objeto spawneado y su posición (hallazgo 17);
  - **muerte del avatar:** el usuario mató desde papito al avatar del jugador de la laptop. En papito murió (`el NPC 0x2bda2950 ya no está en los vectores; se elige otro`, 512 s), el mod eligió otro "Dave" al instante y el juego dio **game over por lastimar civiles**. En la laptop no pasó nada. Arreglo posible: avatar invulnerable (ubicar el camino de daño a un Character).

## 2026-11-15 (tarde) — Invencibilidad, plantado y sonda de arrojables (estático + corridas 37–38, locales)
- **Invencibilidad (estático):** las entidades de script salen del factory `FUN_00968460` (ShortGuid → función): `CHR_SetInvincibility` → `0x4cd4d0`, `CHR_TakeDamage` → `0x4cd5c0`, `PlayerKilledAllyMonitor` → `0x4ce6b0`. `CHR_SetInvincibility` aplica `damage_mode` en `FUN_004937b0` (enum `DAMAGE_MODE` de la tabla de enums: 0 `DAMAGED_BY_ALL`, 1 `DAMAGED_BY_PLAYER_ONLY`, 2 `INVINCIBLE`): `INVINCIBLE` pone `Character+0x2EA |= 8` y `+0x2E8 |= 8`. La función central de daño `FUN_007caac0` (thiscall sobre el componente de salud) sale si `(comp+0x24)->+0x2E8 != 0`; con `+0x2EA` solo deja pasar el daño del jugador (`FUN_007c44f0`). El componente está en `Character+0x320`: salud u16 en `+0x33C`, máxima en `+0x33E`, escala float en `+0x340` (`FUN_00493ea0`).
- **Mod:** `AIMP_GHOST_INVINCIBLE=1` (por defecto) le pone ese flag al avatar si `Character+0x344` apunta al personaje; lo revisa cada segundo. **Corrida 37:** `GHOST: invencible: avatar 0x2bd72950, +0x2e8 00 -> 08, +0x2ea 00 -> 08 (salud 100)`. Falta probar que no muere al dispararle (con el usuario).
- **Plantado** (arreglo del giro raro de la corrida 36): corrida 37 giró una sola vez por rotación sin caminar, pero no se soltaba cuando el otro caminaba (el ancla era `g_still_t`, que sigue al objetivo). Corregido con un ancla propia y orden nueva al soltarse. **Corrida 38:** `el otro se movió; deja de estar plantado` y caminó. Re-orden limitada a 3 por objetivo (en la 38 se repetía cada 2 s contra un objetivo inalcanzable).
- **Sonda de arrojables** (`AIMP_THROW_PROBE=1`, solo mira) + `aimp_peer.py --throw` (el peer tira bengalas y noisemakers sin nadie al teclado). El objeto del pool (`+4` → handle → `+0xC`) no es un `CompositeInstance` (vt rva `0xfc8024`); siguiendo punteros, la posición de la bengala aparece en el `CompositeInstance` del arrojable (vt `0xfe1d2c`, `+0xA4` y `+0x224`), en un objeto de física del heap (`+0x2C0`) y en copias en otras entidades; traza la parábola y se asienta a ~1,5 s (`run38-plantado-sonda.log`). El noisemaker remoto (`time_left` 0) no se movió en la sonda.
- **ProjectileMotion** (`FUN_0060b740`) integra con el dt del frame (`DAT_016410c0 * DAT_0163ba5c`): con fps distintos las trayectorias se separan; explica que caigan distinto (corrida 36).
- **Pendiente arrojables:** mandar la posición final del que tira y escribirla en la réplica. Falta saber qué campo manda (¿el cuerpo de física `+0x2C0`?) y el camino fijo desde la entrada del pool hasta él.
- Corridas 37–38 con el juego en el workspace 9 (pedido del usuario: pantalla dividida con el chat). Mod en pasivo.

## 2026-11-15 (noche) — "Dos Amandas" (corridas 39–45)
- **Corrida 39 (dos máquinas):** plantado e invencibilidad OK (sin muertes del avatar en el log de papito). El usuario: el giro todavía da un paso, no se agacha cuando el otro se agacha, camina cuando el otro corre una distancia corta, los arrojables siguen cayendo distinto. Pidió algo más responsivo ("¿no podías hacer dos Amandas?").
- **Slots de personaje (estático):** `SpawnCharacter` (`FUN_007d3b50`) toma con la clave un slot de 0x1D0 bytes en `CM+0x230 + i*0x1D0` (`FUN_007b1760`, busca o inserta); copia el pedido en `slot+0x30`, crea el personaje con `RequestCharacter(slot, pedido)` (`FUN_007d0470`) y lo guarda en `slot+0x160` (`+0x164` replicador, `+0x00` estado). Los recursos (`+0x18`, `+0x1C`, `+0x24`…) los prepara `FUN_007b7a10` a partir del **pedido de autoridad** de 0x130 bytes (instancia el composite con las referencias de `+0xFC..+0x114`). El crash de la corrida 8 (clon por `SpawnCharacter`) era ese paso salteado. Ojo: la "búsqueda de recursos" de `FUN_006ad740` es un `alloc(0x50, 8)`; el NULL era el handle `param_2+0x14`.
- **Corrida 40:** `AIMP_GHOST_CLONE_AUTH=1` clona el pedido de autoridad del jugador (clave 64, id nuevo) y lo manda por `FUN_00797490` → **segunda `THE_PLAYER` sin crash** (`jugadores[1]`, salud 1000, invencible). Pero se llevó la cámara: `pedido+0x4C != 0` hace que `RequestCharacter` llame a `FUN_007a37e0`, que ata el personaje a la plaza de jugador con id `+0x48` (entradas de 0x158; conecta el input `ctrl+0x44` y la cámara `FUN_00434670` si la plaza es local).
- **Corrida 41:** con `+0x4C = 0` queda como NPC y el juego se cae (árbol de IA, lectura en 0x10).
- **Corrida 42:** `+0x4C = 1` con un id de plaza que no existe → segunda Amanda en `jugadores[1]`, sin cámara ni input, sin crash. **Pero es invisible** (captura: nada a 2,5 m delante). **Corrida 43 (control):** un NPC en el mismo lugar se ve. Los niveles solo traen modelos de Ripley en primera persona (`CHARACTERS\RIPLEY_FP`, `RIPLEY_NAKED_FP`, `SPACESUIT_RIPLEY_FP` en `MODELS_LEVEL.BIN`); no hay Amanda de tercera persona en ningún nivel ni en `MODELS_GLOBAL.BIN` (las cinemáticas son videos). **Conclusión: "dos Amandas" funciona como lógica, pero no se puede ver con los assets del juego.**
- El comando 18 `CLIENT_PLAYERS_LOGIC_CHARACTER_RUNNING_ON_THE_HOST` está solo en el enum: ninguna clase llama a `FUN_00677a40(0x12)`.
- **Avatar NPC más responsivo (código):** `remote_motion` estima la velocidad del otro (media exponencial con `time_ms` del emisor), adelanta el objetivo `AIMP_GHOST_WALK_LEAD_MS` (400) y elige el paso por la velocidad real (`RUN` a más de `AIMP_GHOST_WALK_RUN_MMS`, 3000 mm/s, o si quedó a más de 5 m); el cambio de paso con red espera 0,5 s en vez de 1 s. Agachado del otro = cámara a menos de 1,25 m sobre los pies (parado 1,57; agachado 0,85; corrida 45), por ahora solo se loguea.
- **Corrida 44:** con `--offset 1.5,0,0` el objetivo pasaba por el marco de una puerta y el avatar quedó trabado: `MOVE_TOWARDS` va en línea recta (no busca camino). **Corrida 45** (sin offset, `--replay 1.5`): sigue el recorrido, corre cuando el otro corre ("el otro a 3,4/4,0 m/s"), vuelve a caminar, se planta y gira; 0 excepciones. En el mando virtual: correr = `LY+LS`, agacharse = `RS` (no `B`).
- **Agachar al NPC (pendiente):** `CHR_DeepCrouch` (`FUN_0048ff10` → `FUN_00679fc0`) actúa solo sobre el jugador local (`FUN_0078baf0(0)`). Para NPCs, la postura va en el comando `IDLE` de script (`FUN_0052e570` → `FUN_0067db10` thiscall(ctrl, ids, ids, desired_stance, f, should_face_target, should_raise_gun_while_turning, idle_style, lock_cameras, anchor, start_instantly)); `CHARACTER_STANCE` no está en la tabla de enums (sus valores parecen ShortGuids: `CROUCHED` 0x174BB78). Agachado en movimiento: sin ubicar.
- `autoplay_continue.sh`: pasos sueltos (`wait`, `key <BOTÓN>`, `shot`); la secuencia fija A,A,A,DOWN llegó a la dificultad de "Start Game" (corrida 42, cerrado con pkill sin tocar nada) porque la pantalla de título a veces no aparece. Camino: [título: A] → Play Game: A → Alien: Isolation: A → DOWN → verificar "Continue Game" → go. `game_window.sh <ws> <fullscreen>`. `aimp_peer.py --replay` repite también la cámara.

## 2026-11-15 (noche) — Títere: posición exacta por frame (corridas 46–51)
- **Pedido del usuario:** "no me gusta que el npc se mueva por su cuenta; quiero vernos en tiempo real, movimientos exactos". Decisión: no usar modelos de terceros ni extraídos (regla de no redistribuir assets) y no diseñar un modelo de Amanda (proyecto aparte, sin garantía de encajar en el esqueleto). Se va por el NPC títere.
- **`AIMP_GHOST_PUPPET` (1 por defecto):** con red, cada frame el avatar va con `SetTransform` (`FUN_007c6330`) a la posición del otro, extrapolada con su velocidad desde el último paquete (como mucho 150 ms), con yaw = dirección del movimiento (o el yaw del otro si está quieto). Su locomoción recibe un `MOVE_TOWARDS` hacia 0,6 s adelante, con `RUN` por encima de 3 m/s y `WALK` por debajo de 2,4 (histéresis), para que las piernas animen.
  - **Corrida 46 (modo 1):** a **0,00 m** del otro en la mayoría de las muestras (algunas a 0,4–0,6 m), 0 excepciones; en la captura camina con zancada (`shots/run46-titere-camina.png`, local).
  - **Corrida 47 (modo 2, escribir `Character+0x70`):** no se pega: el engine pisa la posición y el avatar queda 8 m atrás (el yaw sí queda). Descartado.
- **Agachado:** detectado por la altura de la cámara del paquete. **Corrida 49:** esa cámara alterna 1,0–1,2 y 1,57 m cuadro a cuadro aunque el jugador esté parado (otra cámara activa); con un filtro de 300 ms y histéresis (agachado < 1,25, parado > 1,40) queda limpio (**corrida 50:** un "se agachó" a 0,84 m y un "se paró"). En el mando virtual, agacharse = `RS`.
- **Agachar al NPC: no funcionó todavía.** El mod da `IDLE` con postura (`FUN_0067db10`, ret 0x28, mismo prólogo que `MOVE_TOWARDS`); el filtro de `SwitchCommand` lo deja pasar con una bandera. **Corrida 51** (`AIMP_TRACE_CMD=1`): `SwitchCommand … [SCRIPT] … tipo IDLE` entra, pero el NPC sigue parado con postura 2 y 3 (capturas). Hipótesis, sin verificar: el valor del enum (`CHARACTER_STANCE` no está en la tabla de enums), el `SetTransform` de cada frame o que el civil no tenga animación de agachado.
- Mod en pasivo; `mod/dist/winmm.dll` actualizada.

## 2026-11-15 (noche) — Títere con dos máquinas; agachado y arrojables (corridas 52–53)
- **Corrida 52 (dos máquinas, títere por defecto):** el usuario: "funciona perfecto… es responsivo y exacto el movimiento". Logs: papito `run52-titere-dos-maquinas-host.log` (122 muestras a 0,00 m, máx. 0,97 m), laptop `run52-titere-dos-maquinas-laptop.log` (256 a 0,00 m); 20 paquetes/s, 0 perdidos, 0 excepciones; bengalas en los dos sentidos. El usuario dijo que "no tiene animaciones" (sin confirmar si las piernas no se mueven en la laptop; en local camina con zancada, corrida 46).
- **IDLE con postura (estático):** `FUN_0052e570` (nodo de script) llama a `FUN_0067db10(ctrl, a*, b*, stance, float, …)`; la postura es un enum `CHARACTER_STANCE` (ShortGuid del enum en `0x174BB80`, por defecto 0) leído con `FUN_008e2240`, y queda en el comando en `+0x48` (`FUN_0067d880`; vtable del comando `0x12B1638`). No se ubicó quién lee `+0x48`.
- **Corrida 53 (local):** `AIMP_GHOST_CROUCH_CYCLE=1` (posturas 0→5 cada 4 s) + `AIMP_GHOST_IDLE_NOTP=1` (sin `SetTransform` durante el IDLE): **el civil queda parado con las 6 posturas** (`shots/run53-posturas-0a5-parado.png`). El camino del IDLE queda descartado. Pistas para seguir: nodos `ConditionIsCrouching` (`FUN_00700e90`, vtable `0x12DB680`), parámetro de animación `crouched_or_not` (`FUN_00668120`), `Crouched` (`FUN_006742b0`), `Can_Crouch`/`Must_Crouch`.
- **Arrojables (estático):** `ProjectileMotion` no integra paso a paso: calcula la posición en función del tiempo (`FUN_00775d80(t)` en `FUN_0060b740` y `FUN_0060b470`). La parábola es igual en las dos máquinas; la diferencia nace en el choque (el instante en que se detecta depende del frame) y en la física de Havok posterior (rebotes). Hay que corregir la posición final. El objeto del pool es un `CATHODE::TemporaryEntity` (vtable `0x13C8024`). La entidad de script `SetPosition` (fábrica `FUN_005d7a80`) pasa por envoltorios genéricos; no se siguió hasta el final.
- **Corrida 53, `AIMP_THROW_FIX_TEST=1`** (a los 3 s la sonda corre +1 m en x los campos que se movieron): bengala 1, 8 campos escritos y ninguno volvió (pueden ser copias que ya no se actualizan); bengala 2, 1 campo y el motor lo volvió a pisar; bengala 3, la sonda no encontró campos que se movieran. **La sonda no es confiable para corregir**: hace falta el camino fijo hasta el cuerpo de física. Sin captura útil del efecto.
- Pifié al principio de la 53: la laptop seguía conectada y el avatar alternaba entre dos "otros jugadores". Antes de una corrida local, confirmar que la laptop esté desconectada.
- `pkill -f 'AI.exe'` mata la propia shell (el comando contiene el texto): cerrar el juego con `pgrep -f "Alien Isolation/AI.exe"` y `kill` de los PID.
- Mod en pasivo.

## 2026-11-15 (noche) — Arrojables: que caigan donde cayó el del otro (corridas 54–64, locales)
- **Decisión del usuario:** que se vea el vuelo (para "calcular cosas y reaccionar") y que después la réplica quede donde cayó la del que tiró; si eso era mucho lío, que aparezca nomás.
- **Liberar una entrada del pool (estático):** el callback `0x7ADC00` (evento `kill_explosive` del composite) llama a `FUN_007a10f0` thiscall(pool, id_lo, id_hi), ret 8. Busca la entrada cuyo objeto da ese id con `FUN_008c3360` thiscall(obj, u32 out[2]), ret 4, la marca libre, pone `obj+0x2D |= 1` y suelta el handle. **Corrida 55:** llamada desde el mod, la bengala desaparece (humo incluido) y la nueva aparece quieta en el punto (capturas antes y después).
- **Posición del arrojable:** el camino `TemporaryEntity+0x80 → +0xC → +0x24` de la sonda (run54, 3 de 4) fue casualidad: en la run59 `+0x80` valía `0xaab30b8f` (no es un puntero). Lo que sirve es el `CompositeInstance` (vtable `0xFE1D2C`) con el mismo id (`+0xC`) que el `TemporaryEntity`, pero el id es el de la plantilla (hay varias instancias) y la posición está en un offset variable (`+0xA4`, `+0x164`, `+0xE4`, `+0x64`, `+0x124`, `+0x224`: es la tabla de parámetros). El mod busca por punteros desde el objeto (2048 nodos, 5 niveles, una lectura por nodo, cada 100 ms durante el primer segundo) un composite con esa vtable y ese id que tenga un triplete a menos de 1 m de la parábola prevista (`ProjectileMotion` es analítico), y guarda composite + offset.
- **Corrida 64:** se encontró en 3 de 4 lanzamientos (7–9 ms), 144 fps estables, 0 excepciones. Las 4 réplicas terminaron en el punto que mandó el peer (`--rest`): si no se puede leer la de la réplica, igual se borra y se crea en el punto.
- **Protocolo:** `AIMP_EVT_THROW_REST` (4) con `ThrowRest` {id, pos, ms}; el id va en `ThrowEvt.pad[0]` (tamaño sin cambios). `AIMP_THROW_FIX` (1 por defecto con `AIMP_SYNC_THROW`), `AIMP_THROW_FIX_CM` (15). `aimp_peer.py --rest T:id:dx,dy,dz`.
- **Falta:** probar el lado del que tira (se apoya en la misma búsqueda; si no la encuentra, no manda nada) con las dos máquinas. Pendiente: un camino determinista hasta el composite (o leer el parámetro por ShortGuid, como `FUN_008d6620`).
- El paso `menu` de `autoplay_continue.sh` cayó 6 veces seguidas en la dificultad de "Start Game"; se salió con `key B` + `key DOWN` y captura. `pkill -x AI.exe` cierra el juego sin matar la shell.

## 2026-11-16 — Agachado del NPC, paso intermedio y camino fijo del arrojable (estático + corridas 65–68, locales)
- **Agacharse (estático):** `FUN_007cae20` thiscall(Character), `ret` simple (prólogo `56 8B F1 80 BE 2E 3E 00 00 00`): si el personaje no tiene controlador de jugador activo (`+0x31C` nulo o su `+0x48` en 0) y `+0x2AF == 0`, pone `+0x2AF = 1` y agrega la etiqueta `CROUCHED` (`FUN_007e0400`, solo con autoridad). `FUN_007cae90` lo deshace. `ConditionIsCrouching` (`FUN_006eaf00`) lee `+0x2AF`. `Character+0x3E2C` es una tabla de 6 posturas (`FUN_00784df0` thiscall(tabla, i, v)): `[i]` puede, `[6+i]` forzada, `[0xC+i]` efectiva; i = 2 es agacharse (`+0x3E2E` puede, `+0x3E3A` efectiva). Las acciones de locomoción copian `+0x3E3A` a `acción+0xCC` al arrancar (`0x6604DD`, `0x674070`).
- **Corridas 65–67 (`AIMP_GHOST_CROUCH=1`):** `+0x2AF 0 -> 1` y `+0x3E3A = 1` (el civil ya "podía"), también con una orden `MOVE_TOWARDS` nueva al cambiar de postura (corrida 67). **El civil sigue parado, quieto y caminando** (`shots/run65-agachado-parado.png`, `run66-*`, `run67-*`). Junto con la corrida 53 (IDLE con posturas 0–5), lo más probable es que el civil no tenga animaciones de agachado. Pendiente: probar con otro tipo de NPC humano (seguridad) si hay en algún nivel. Queda `AIMP_GHOST_CROUCH=1` por defecto (inofensivo); `3` = funciones + IDLE.
- **Paso intermedio (`AIMP_GHOST_WALK_FAST_MMS`, 1800; `AIMP_GHOST_WALK_TYPE_MID`, 2 = `FAST_WALK`):** causa probable del "se desliza" de la corrida 52: el jugador camina a 2,46 m/s y el `WALK` del civil anima a ~1,2 m/s, y el títere usaba `WALK` hasta 3 m/s. Corrida 65: `FAST_WALK` con el otro a 2,1 m/s, `RUN` a 4,3, agachado `WALK`. El log de 1 s ahora trae `velocidad: avatar … el otro …`. Medir la velocidad natural de `FAST_WALK` sin títere (corrida 68) no salió (el jugador chocó con una pared). Falta verlo a ojo.
- **Arrojables:** la búsqueda ahora loguea el camino de punteros. Corrida 65: `obj +0x24 -> +0xC -> composite`. Camino fijo probado (corridas 66–68): da un composite con la vtable y el id de la plantilla, pero no siempre el vivo (corrida 68: 2 de 3 con todos los parámetros en 0, el tercero solo con la copia quieta del punto de salida, que el motor pone 0,62 m más arriba que la matriz del evento). Si el camino fijo no sirve, sigue la búsqueda. Con el composite seguro se elige el parámetro (`+0x24 + 0x40*k`) más cercano a la parábola hasta 3 m, sin las copias quietas. **La tasa no mejoró**; el arreglo de fondo es leer el cuerpo físico (Havok) o seguir `ProjectileMotion`. En la corrida 66 las bengalas del peer salían pegadas al avatar y chocaban enseguida (offset del peer).
- 0 excepciones en las corridas 65–68. Juego en el workspace 10 (pedido del usuario). Mod en pasivo; `mod/dist/winmm.dll` = `3d086a38…`.

## 2026-11-16 — Prueba conjunta 8c (corrida 69, dos máquinas) y `ProjectileMotion` (corridas 70–71, locales)
- **Corrida 69 (papito host, laptop join, DLL `3d086a38`):** el usuario: los dos avatares "se siguen deslizando" (no le molesta: es responsivo); no se ven agachados, pero al agacharse hay "cierto movimiento de costado" (el juego aplica el agachado y falta la animación del civil); los arrojables no quedan en la misma posición. Logs: `run69-conjunta-host.log` y `work/windows/logs/aimp-conjunta-20261115-210539.log`. Arrojables reales (20 m/s, contra paredes): el composite no se encontró en **0 de 5** en las dos máquinas, así que el que tira nunca mandó `THROW_REST`.
- **`ProjectileMotion` (estático):** `FUN_0060b6d0` (slot `+0x18` del vtable `0x01299EF0`, `ret 8`) y `FUN_0060b980` (slot `+0x1C` de `0x01299F80`, `ret 4`) llaman a `FUN_0060b470` (posición analítica en `estado+0x40`; salida `+0x0C`, velocidad `+0x18`, duración `+0x24`, tiempo `+0x28`). **Corridas 70–71:** con los dos enganchados (`AIMP_THROW_PM=1`), **ninguno se llamó** durante 4–5 bengalas. Conclusión: la bengala tirada no vuela con `ProjectileMotion` (lo del hallazgo 17 era estático, sin verificar); lo más probable es que vuele con la física (cuerpo rígido de Havok) desde la velocidad inicial. Hooks apagados por defecto.
- **Siguiente para los arrojables:** encontrar el cuerpo físico de la bengala (Havok) y leer su transformación, o decidir con el usuario aceptar la diferencia. Mod en pasivo, `mod/dist/winmm.dll` = `b906293a…`.

## 2026-11-16 — Fase 6 por red en una máquina (corridas 72–73): el cliente aplica los pines del host y bloquea los suyos
- `aimp_peer.py` nuevo: `--record-events F` graba los eventos del juego (segundos desde que aparece el jugador + paquete) y `--play-events F [--play-offset S]` los reproduce a otro juego.
- **Corrida 72 (juego host, `AIMP_SYNC_PINS=1;AIMP_TRACE_PINS=1`):** caminando cerca del punto de partida de HAB_ShoppingCentre, el host mandó 9 pines (`PlayerTriggerBox` `af66ad73`/`b357f479`, entró/salió `mfl 11/12`, y `TriggerVolumeFilter` `4dace76a`/`0ff02876`). Grabados en `run72-pines-del-host.txt`.
- **Corrida 73 (juego join, peer de host con `--play-events`):** **9 de 9 aplicados** (`PINSYNC aplicado`): los pid del host se encontraron en el índice del cliente (el pid es determinista entre procesos). Después, caminando el mismo recorrido, el cliente **bloqueó sus propios disparos** (`PINSYNC bloqueado (lo decide el host)`), incluido uno que el host no había disparado (`pid ae06d5a4`). 0 excepciones.
- Falta: la prueba con dos máquinas y una zona con efecto visible (diálogo o música) para ver que el resultado en pantalla sea el esperado. Riesgo abierto del diseño: el instigador del mensaje inyectado es local.
- **Lecciones:**
  - el juego se pausa sin foco: con el workspace 10 oculto avanza ~1 frame/s y el mando virtual no mueve al jugador;
  - el primer arranque de la 73 se colgó antes del primer frame (sin relación con el mod, que no hace nada antes de `ModeManager::Run`); el segundo anduvo.

## 2026-11-16 — Ítems compartidos: "pickup recogido" (estático + corridas 74–75), listo para dos máquinas
- **Estático:** al recoger un ítem, el composite dispara `pickup_collected`; el callback `0x7AFDC0` llama a `FUN_007a2b30` thiscall(gestor = `[0x016F0DE8]`, Handle **h), `ret 4`. Esta toma los ids de 8 bytes (`FUN_008c3360`) de la entidad `(*h)+0xC` y llama a `FUN_00795ee0` thiscall(`gestor+0x18`, ids*, 0), `ret 8` (prólogo `55 8B EC 56 57 8B F9`). Esa función aplica localmente (`vt+4(ids)`) y encola el RPC A 0x23 (8 bytes; hallazgo 11). Handler A `0x418D60` (valida con `vt+8` y pasa a la sesión B 0x26); handler de sesión `0x418CE0` (el de un cliente: `vt+4(ids)`). Si `[0x174EF40]+0x106`, aplica por `gestor+0x1C` `vt+4` sin RPC.
- **Mod (`AIMP_TRACE_PICKUP` / `AIMP_SYNC_PICKUP`, `throw.c`):** hook en `FUN_007a2b30` (prólogo `8B 44 24 04 8B 00 83 EC 08`, 9 bytes). Loguea la entidad, su ShortGuid, el tipo, el **pid** (`pins_path_id_of`) y los ids, y manda `AIMP_EVT_PICKUP` (5; `PickupEvt` de `throw.h`). El otro busca la entidad por pid en el índice de `pins.c` (`pins_lookup_outer`, rearma una vez), calcula sus ids locales y llama a `FUN_00795ee0(gestor+0x18, ids, 0)`. Si no la encuentra, usa los ids del otro. Para que el índice exista hace falta `AIMP_TRACE_PINS` o `AIMP_SYNC_PINS`.
- **`FUN_007afe00`** (crear un pickup desde un descriptor con matriz en `+0x04..+0x30`) no se llama al cargar HAB_ShoppingCentre (corrida 75): los ítems del mapa son entidades del nivel; esa función será para los que aparecen después. Hook de diagnóstico con `AIMP_TRACE_PICKUP`.
- **Sin probar en el juego:** no encontré un ítem cerca del punto de partida con el mando virtual. Queda para la prueba con dos máquinas (`instructions.md` 8d). Riesgo: si los ids del otro no coinciden y el pid no está en el índice, `FUN_00795ee0` recibe ids desconocidos (se espera que no haga nada).
- `aimp_peer.py --event T:tipo:hex` manda un evento crudo (para probar `AIMP_EVT_PICKUP` cuando se conozcan un pid y sus ids).
- dist `e8315c89`. Mod en pasivo.

## 2026-11-16 — Censo de personajes y avatar armado (corridas 76–77)
- **`AIMP_CENSUS=1`** (`ghost.c`): 10 s después de que aparece el jugador, una vez por nivel, describe a todos los personajes. **Corrida 76** (HAB_ShoppingCentre, sala del transit): jugador (tipo 0), un **"Riot Pistol" tipo 4** (humano armado con casco) y tres civiles "Dave" tipo 6. **No hay Alien** en esta parte: el Alien compartido necesita otra partida (no se cargan otras para no pisar el progreso del usuario).
- **Corrida 77 (`AIMP_GHOST_NPC_TYPE=4`):** el humano armado sirve como avatar (títere, IA bloqueada, sin problemas en 1 min; se ve con casco y en pose de arma). Con el agachado del juego (`AIMP_GHOST_CROUCH=1`) **queda con los brazos abiertos**, quieto y caminando, y al pararse vuelve a la normalidad (`shots/run77-*`). **El agachado por banderas queda apagado por defecto** (`AIMP_GHOST_CROUCH=0`).
- **Alien (estático, parcial):** el cerebro de IA está en `Character+0x34A8`; el objetivo actual en `cerebro+0x10`. Los registros de objetivo percibido los arma `FUN_006e2770` (personaje en `+0x42C`, handle `+0x430`, posición `+0x3E8`), llamada desde el sistema de percepción (`FUN_00730c30`). La visibilidad (`FUN_00725330`) recorre jugadores y NPCs, así que el avatar (un NPC) puede ser percibido por el Alien del host. Falta saber cómo se elige el objetivo actual entre los percibidos.
- dist `5476af66`. Mod en pasivo.
- **Corrida 78 (`AIMP_GHOST_NPC_TYPE=4;AIMP_GHOST_CROUCH=2;AIMP_GHOST_CROUCH_CYCLE=1;AIMP_GHOST_IDLE_NOTP=1`):** el `IDLE` con posturas 0 a 5 tampoco agacha al humano armado: queda parado con la pistola baja en las 6 (`shots/run78-armado-posturas-0a5.png`). Pendiente si se retoma: el valor de `desired_stance` podría no ser el índice (los vecinos del enum parecen ShortGuids).

## 2026-11-16 — Arrojables: búsqueda del `hkpRigidBody` (corrida 79)
- **RTTI de Havok en el binario:** `hkpRigidBody` vtable VA `0x01413974` (TypeDescriptor `0x016652E8`); `hkpEntity` `0x014132B0`; movimientos `hkpBoxMotion` `0x01413144`, `hkpSphereMotion` `0x014130D4`, `hkpKeyframedRigidMotion` `0x01412F64`; `CATHODE::PhysicsSystem` `0x013C40B4`.
- **Corrida 79:** BFS desde el objeto del pool (4096 nodos, 6 niveles) buscando esa vtable: **0 en 4 bengalas**. O el cuerpo no cuelga de esa cadena de punteros (lo registra la entidad física del composite en el mundo de Havok), o es de una subclase con otra vtable. El composite (camino fijo) se encontró en 2 de 4.
- Si se retoma: buscar quién crea el cuerpo de la bengala (constructor de `hkpRigidBody` llamado desde `CATHODE::PhysicsSystem` o desde la entidad del modelo dinámico) y enganchar ahí, en vez de recorrer punteros.
- dist `23dcb754`. Mod en pasivo.

## 2026-11-16 — Arrojables: el cuerpo de Havok por su constructor (corridas 80–81) ✅ en una máquina
- **Constructor de `hkpRigidBody`:** `FUN_00b49ea0` thiscall(this, cinfo*), `ret 4`, escribe la vtable `0x01413974` (25 callers; prólogo `55 8B EC 83 E4 F0 83 EC 14`). El mod (`AIMP_THROW_RB=1`, por defecto con `AIMP_SYNC_THROW`) registra cada cuerpo construido con su hora. A cada lanzamiento le asocia el creado entre 100 ms antes y 300 ms después que tenga un triplete a menos de 1,5 m de la parábola.
- **Corrida 80:** 4 de 4 bengalas con su cuerpo, siempre **un solo candidato**. La posición está en **`cuerpo+0x120`** y vale exactamente la salida del evento (sin los 0,62 m del composite).
- **Corrida 81:** `+0x120` sigue a la bengala:
  - bengala 1: (−109,69; 21,42; −14,26) a los 0,25 s, (−107,52; 21,42; −24,33) al segundo y quieta en el piso (y 20,56) a los 3 s;
  - bengala 2: chocó contra una pared a unos 2 m y cayó al piso (−107,95; 20,58; −9,65);
  - bengala 3: quedó en el piso a 1 m.
- **Cambio:** para detectar dónde se asentó, el que tira usa primero el cuerpo (`ent_pos` → `rb_pos`) y después el composite. No pude tirar una bengala propia con el mando virtual (RT, LT+RT): el ítem equipado no era la bengala. Falta la prueba del lado que tira, con dos máquinas.
- dist `072c93b7`. Mod en pasivo.

## 2026-11-17 — Modelos de personajes por nivel y animaciones de agachado (estático)
- **Modelos por nivel** (`strings` de `ENV/PRODUCTION/<NIVEL>/RENDERABLE/MODELS_LEVEL.BIN`): cada nivel trae solo sus modelos; no hay un paquete global de personajes (`ENV/GLOBAL` solo tiene `WORLD`). Personajes con nombre por nivel, por ejemplo: HAB_SHOPPINGCENTRE = MARLOW, RICARDO, SAMUELS, TAYLOR, WAIT (cada uno con su `_GP`), ANDROID y ALIEN; SCI_HUB = RICARDO, SAMUELS, TAYLOR, WAIT; BSP_TORRENS = CONNOR, SAMUELS, TAYLOR, VERLAINE. Ninguno trae una Ripley en tercera persona: solo `RIPLEY_FP`, `RIPLEY_NAKED_FP` y `SPACESUIT_RIPLEY_FP`.
- **NPCs armados por partes** (`CHARACTERS\NPC\{MALE,FEMALE}\STANDARD\{HEAD,TORSO,LEGS,SHOES,ARMS}\...`): hay partes de mujer en 12 niveles (el shopping: cabezas BECKY_W, CATHERINE y EMMA; HAB_AIRPORT: 8 cabezas). En los niveles de la Torrens, de LV426, del nido, de la plataforma de remolque, de la Solace y del penthouse corporativo no hay partes de mujer.
- Qué NPC sirve de avatar depende de quién esté vivo en la zona: el censo de la corrida 76 (sala del transit) dio solo tres "Dave" (civil, hombre) y un "Riot Pistol".
- **Animaciones** (`strings` de `GLOBAL/ANIMATION.PAK`):
  - Los humanos **no tienen ciclo de caminar agachado**: `HUMAN\BASE\MALE\LOCOMOTION\CROUCH\DEFAULT` solo tiene transiciones (`IDLE_TO_WALK_*`, `WALK_TO_IDLE_*`).
  - Sí hay poses quietas: `HUMAN\BASE\MALE\UNARMED\COWER\COWER_LOW_INTO`, `COWER_LOW_IDLE`, `COWER_LOW_EXIT` y fidgets (civil acurrucado), `HUMAN\IDLE_CROUCH_1`, cobertura baja `HUMAN\BASE\MALE\COVER\LOW\UNARMED\UNARMED_LOW_{L,R}_IDLE` y arrodillado `IDLES_AND_JOBS\IDLE\KNEEL\JB_KN_*`.
  - Los civiles las usan desde los árboles `NPC_cover` y `NPC_panic` (referenciados en `NPC_INNOCENT_BEHAVE.XML`; los nodos `ActionIdleInCover`, `ActionMoveToCover` y `ConditionIsInCover` están en `BINARY_BEHAVIOR/_DIRECTORY_CONTENTS.BML`).
- Siguiente paso posible: un `PLAY_ANIMATION` con `COWER_LOW_*` para el agachado quieto, y bajar el modelo con el títere para el agachado en movimiento. Falta el layout de los parámetros de `PLAY_ANIMATION`.

## 2026-11-17 — Avatar agachado con `PLAY_ANIMATION` (corridas 83–89, hallazgo 20)
- Pedido del usuario: que el avatar "se note agachado", aunque sea en una pose quieta que se desliza; mejor si hay animación de verdad.
- Estático: `PLAY_ANIMATION` = `FUN_0067e3b0` (la entidad `CMD_PlayAnimation` y las tareas de la IA). Los parámetros (0x58 bytes) los arma `FUN_0052fa10`; `AnimationSet` y `Animation` van en FNV-1a 32. Los ShortGuid de los parámetros están en `0x0175087c + 4*i`; los inicializadores, en `0x011581c0..`; `work/scripts/` no tiene el listador, se sacó con un script de objdump.
- **Corrida 83** (`AIMP_TRACE_ANIM=1`): las tareas de los civiles usan el set `"HUMAN"` (`0x1b92511a`, nombrado por la tabla de textos `FUN_00a35b90`) con `jb_kn_*`, `jb_scav_general_1m_*` y `jb_search_l_and_r_*`. La pose no se activó porque `anim_install` corría después de `ghost_install` (corregido).
- **Corridas 84–86:** el `PLAY_ANIMATION` del mod queda pendiente (`ctrl+4`) para siempre, también con `jb_kn_idlebase01`, que está cargada. El árbol de comportamiento del avatar deja de correr a los ~2 s ("0 cinemáticas"), y es el que hace el tick del controlador (`FUN_00679150`).
- **Corrida 87:** el mod llama al tick después de la orden y el avatar se arrodilla. Se desliza arrodillado mientras el otro avanza agachado, y vuelve a caminar al pararse.
- **Corridas 88–89:** `cower_low_idle` (acurrucado) e `idle_crouch` (agachado con una mano en el piso) también andan. Por defecto queda **`AIMP_GHOST_CROUCH=4` con `idle_crouch`**.
- Montaje de prueba: `aimp_peer.py --join 127.0.0.1:47811 --replay 6 --offset 0.8,0,0`. El guion: caminar, agacharse a los 1,5 s, seguir agachado, girar 180° (`RX=32000` 0,9 s) y mirar cómo viene el avatar. **Vaciar `pad.txt` antes de lanzar el juego**: si no, el guion anterior mueve el menú (corrida 86 quedó en "Quit Game").
- Tropiezo: `pkill -f "aimp_peer.py --join"` mató la propia shell; usar `pkill -f "[a]imp_peer.py"`.

## 2026-11-17 — Avatar mujer, lector de memoria y muerte en coop (corridas 90–92)
- **Lector de memoria** (`AIMP_MEMSRV_FILE`, `mod/src/memsrv.c`, `work/scripts/memsrv.py`): el mod responde pedidos de lectura escritos en un archivo (`C` personajes, `R addr len`, `H hash`). Desde Linux no se puede leer `/proc/<pid>/mem` del juego (`ptrace_scope=1`). Al arrancar ignora lo que ya tenga el archivo: en la corrida 91, un `KILL` viejo hizo caer el juego.
- **Esqueleto por personaje:** `Character+0x600 → +0x1C → +0x60` = nombre. El jugador da `FEMALEFP`; los 3 civiles y el guardia de la sala del transit, `MALE`. `pick_npc` prefiere a una civil con esqueleto `FEMALE` (`AIMP_GHOST_PREFER_FEMALE=1`, por defecto). Verificado solo el caso sin mujeres (corrida 90: `[1]=MALE [2]=MALE [3]=MALE ... (no hay mujeres)`). Falta una zona con civiles mujeres.
- **Muerte (corridas 90–91):** `FUN_007d0c10` mata (la llama `ACT_PLAYER_DEATH`). La cámara cae y a los ~4 s el juego se pausa con `game_over_menu`. No lo dispara un pin; con un hook en `FUN_0081f8f0` no se vio la apertura. Disparador sin ubicar. Detalle en `work/DESIGN_DEATH.md`.
- **Caído en vez de muerto (corrida 92):** `Character+0x4253 != 0` hace que `FUN_007caac0` recorte el golpe a salud − 1. `AIMP_COOP_DOWNED=1` lo usa: salud 1, invencible, sin game over, sigue moviéndose. Revivir con `AIMP_COOP_REVIVE_FILE` también funcionó. Falta lo de red, cuándo revivir y probar el remate del Alien.
- Tropiezo de privacidad: una captura durante el game over agarró parte de otra ventana del usuario (cambió la geometría del juego). Se borró sin mirarla en detalle y sin guardarla.

## 2026-11-17 — Inventario compartido (corridas 93–94, hallazgo 21)
- `mode.sh` (pedido del usuario): su partida (run sin morir) queda en `saves/current.tar.gz` y las pruebas van sobre `safezone`. Al cerrar, `mode.sh play`.
- Inventario = `[g_root+0x44]`: 34 slots de 0x14 (`+0` def, `+8` cantidad). Base de ítems = `[g_root+0x40]`, con la lista de las 45 definiciones en `+0x04`. Identidad entre máquinas: ShortGuid del nombre (`def+0x14`).
- `AIMP_SYNC_INV=1` (`inv.c`, evento 6): compara los slots cada 100 ms y manda deltas; aplica los del otro con `FUN_0079bb20` (sumar) y `FUN_0078ddf0` (vaciar), sin eco.
- Corrida 93: todo aplicado bien; error: las armas se mandaban como "+1" al cargar. Arreglado con 3 s de asentamiento.
- Corrida 94: sin eventos espurios.
- Montaje: `aimp_peer.py --join 127.0.0.1:47811 --event "T:6:<hex InvEvt>" --record-events f`.
- No encontré con el mando virtual el botón de la rueda de ítems para verlo en pantalla (BACK abre el mapa; LB, el detector).
- **Corrida 95 (muerte en coop por red, una máquina con el peer):** todo el flujo anduvo: avatar caído y revivido, caído local con aviso, revivir con teletransporte junto al que guardó, y caen los dos → game over. Detalle en DESIGN_DEATH.md, "Por red".
- **Armas de a una (corridas 96–97):** `weapons.c` lee el arma en mano por el equipo (`Character+0x1100`: `+0x150C` índice, `+0x1510` en mano), guarda con `FUN_007c3980` y avisa con `AIMP_EVT_WEAPON` (8). Recepción verificada; el bloqueo local queda sin probar (el mando virtual no saca armas).
- **Inventario completo del host (corridas 98–99):** `AIMP_EVT_INV_FULL` (9) al conectar y después de cada carga; el cliente fija sus cantidades a las del host. Verificado en los dos sentidos con el peer.
- **Huella de la partida (corrida 100):** `session.c` (evento 10) compara el nivel y la posición de aparición; avisa "PARTIDAS DISTINTAS" en el log.

## 2026-11-17 (tarde) — Copia del save del host (`savesync.c`) y avatar oculto del caído
- **Cómo guarda el juego (estático):** importa `SteamRemoteStorage` de `STEAM_API.DLL`, interfaz `STEAMREMOTESTORAGE_INTERFACE_VERSION012`. Llama por la vtable con **thiscall** (`mov ecx, edi; call [edx+…]`, p. ej. `0xa54c62`):
  - `vt+0x04` `FileRead(nombre, buf, tamaño)` en `FUN_00a54c10` (lee un save en un buffer de 1 MB);
  - `vt+0x3C` `GetFileCount` y `vt+0x40` `GetFileNameAndSize` en `FUN_00a61860` (lista de archivos al arrancar);
  - `vt+0x44` `GetQuota(&total, &disponible)`, `vt+0x60` `UGCRead`.
  - Los índices coinciden con la v012 del SDK (0 `FileWrite`, 1 `FileRead`, 12 `GetFileSize`, 15 `GetFileCount`, 16 `GetFileNameAndSize`, 17 `GetQuota`). `FileWrite` (vt+0) no lo vi llamado en esta revisión; es el índice 0 en todas las versiones.
  - `"*.ais"` (`0x13e9580`) lo usa `FUN_00a599f0`/`FUN_00a623a0` con `FUN_008628b0` sobre `data/dev` (saves de desarrollo, no los de Steam).
- **Encabezado de un `.ais`:** `"IAAC"`, versión `0x12`, en `+0x10` un tiempo Unix (el más nuevo es el que carga "Continue"), en `+0x20` el nivel (`Production\HAB_Airport`) y en `+0xA0` el título en UTF-16 (`Save 1 M11 - Spaceflight Terminal`). En `safezone`: `CHSV00` = HAB_Airport, `CHSV01` = HAB_ShoppingCentre (102 s más nuevo, el que carga "Continue").
- **Tamaños:** los saves son de tamaño fijo con relleno (CHSV 2 MB, MSSV 1 MB, PROGRESSION 10 KB). Todo `safezone` (22 `.ais`): 24 MB, 2,9 MB con zlib.
- **LZNT1 de Wine no comprime:** `RtlCompressBuffer(COMPRESSION_FORMAT_LZNT1)` en wine 11.22 devuelve 1 MB → 1.049.088 bytes (bloques guardados crudos). `RtlDecompressBuffer` sí anda. Como el usuario hostea con Proton, el mod usa un **compresor LZ propio** (formato de bloque de LZ4, `savesync_lz_compress`): saves reales 24 MB → 3,5 MB (CHSV 2 MB → ~335 KB en 5 ms).
- **`savesync.c`** (`AIMP_PKT_XFER` = 5, protocolo v2 sin cambios: un par viejo lo cuenta como inválido):
  1. el cliente (`AIMP_NET=join` + `AIMP_SAVE_SYNC=1`), **solo en el menú principal** (nivel 0), pide el manifiesto;
  2. el host manda nombre, tamaño y FNV-1a de cada `.ais` (hasta 32);
  3. el cliente pide los distintos;
  4. el host los manda comprimidos en fragmentos de 1 KB: ventana de 256, ACK con bitmap de toda la ventana, reenvío a los 250 ms y reenvío rápido de los huecos (40 ms);
  5. el cliente verifica el hash de todo antes de tocar nada, hace backup de sus archivos en `%LOCALAPPDATA%\AI_Multiplayer\save_backup\<fecha>\` y escribe con `FileWrite`.
  - El host siempre sirve (solo lee); el cliente solo escribe con `AIMP_SAVE_SYNC=1`.
- **`net.c`:** buffer de recepción de 1500 bytes (antes 272), `net_send_raw` y el receptor `xfer_rx` (solo del par conocido).
- **Tests (wine):** `test_savesync` con saves en memoria: manifiesto (viajan solo los distintos), pérdida de 1 de cada 7 fragmentos (1,0 s, 74 reenvíos para 447 fragmentos), backup, segunda conexión sin transferir nada y cliente en un nivel que no pide. Con `AIMP_TEST_SAVE_DIR`, ida y vuelta del LZ sobre los saves reales. Toda la suite OK.
- **`aimp_peer.py`:** `--serve-save DIR` (el peer hace de host: le pasa al juego los `.ais` de DIR, crudos) y `--fetch-save DIR` (el peer pide los saves al juego host; descomprime el LZ del mod). Verificado Python contra Python y el decodificador de Python contra el compresor del mod (CHSV01 real).
- **Avatar del caído oculto:** `AIMP_GHOST_DOWNED_HIDE=1` (apagado por defecto) llama a `NPC_SetInvisible` = `FUN_0078b100` thiscall(personaje, bool), `ret 4` (prólogo `53 8B 5C 24 08 56 8B F1 8D 8E F0 03 00 00`) cuando el compañero cae y al revivir. Sin probar en el juego.
- **Resultados en el juego (el usuario autorizó lanzarlo, 14:30):**
  - **Corrida 102 (juego host, peer `--fetch-save`):** "Steam Cloud: 23 archivos (interfaz OK)"; el peer pidió los 22 `.ais`: 24.127.488 bytes → 3.468.028 comprimidos, 3387 fragmentos, 5,9 s, 0 reenvíos. El peer descomprimió todo con hash OK y los 22 archivos son **idénticos byte a byte** a los de `userdata/…/remote/`. Armar el manifiesto (leer y hashear 24 MB por Steam) tardó ~160 ms, una sola vez.
  - **Corrida 103 (juego cliente, peer `--serve-save` con CHSV00 = CHSV01 = el checkpoint de HAB_Airport):** en la pantalla de título (nivel 0) el mod pidió el manifiesto, detectó que solo difería `CHSV01`, hizo el backup (`save_backup\20261117-143444\`) y lo escribió con `FileWrite`: el archivo en disco quedó igual al de Airport. **"Continue" cargó `HAB_Airport` (nivel 8)** en vez de `HAB_ShoppingCentre`: el juego no tiene la lista de saves en caché; copiar en el título o en el menú alcanza. 509 reenvíos del peer (manda en ráfagas de 64 por vuelta; el juego lee una vez por frame); del lado del mod, 0.
  - **Corrida 104 (`AIMP_GHOST_DOWNED_HIDE=1`):** con el peer quieto a 2,5 m delante del jugador (`--radius 0`, nuevo), "caído" → `NPC_SetInvisible`, `+0x2D9 = 1`, el avatar desaparece; "revivido" → `+0x2D9 = 0`, vuelve (capturas `shots/run104-oculto-al-caer.png`). Primer intento fallido por un error mío: el evento de 17 bytes en vez de 20 (`CoopEvt.kind` es u32) y `death.c` lo descartó por tamaño.
  - Visto en la 104: **al revivir, el avatar quedaba acurrucado** si el otro estaba quieto. Dos causas: `ghost_set_remote_downed` ponía `g_pose_on = 0` también al revivir (no pasaba por "se paró, deja la pose") y un `MOVE_TOWARDS` de 0 m deja al civil en la última pose. Arreglo: `g_pose_on` solo se resetea al caer, y al dejar la pose estando quieto el títere recibe un `PLAY_ANIMATION` de parado, `AIMP_GHOST_STAND_ANIM` (por defecto `npc_neutral_idle_base`, set HUMAN; está en `GLOBAL/ANIMATION.PAK`). Sirve también para pararse después de agacharse quieto.
  - **Corrida 105:** parado → acurrucado al caer → **parado al revivir** (4 capturas, `shots/run105-revivir-parado.png`); el `MOVE_TOWARDS` vuelve 1 s después y lo mantiene parado. Posición exacta (0,00 m); gira en el lugar porque el peer manda un yaw que cambia con el tiempo.
  - Tropiezos: `autoplay_continue.sh wait` se adelantó porque miró el log de la corrida anterior (conviene borrar `aimp.log` antes de lanzar); `pkill -f "[a]imp_peer.py"` en el mismo comando que lanza el peer mató la propia shell (el patrón aparece en su línea de comandos): pkill en un comando aparte.
  - **Guardar juntos** (escrito después de la 105): el host consulta cada 2 s la firma de las fechas de sus `.ais` (`GetFileTimestamp`, vt índice 13 = `+0x34`, devuelve int64; en el juego da tiempo Unix, p. ej. `1794768974`); si cambia y queda quieta 3 s, manda `XFER_NOTIFY` (id único por reloj: con un contador, un host que reinicia el juego repetía el 1 y el cliente lo descartaba, visto con el peer en la 106). El cliente con `AIMP_SAVE_SYNC=1` vuelve a sincronizar, también dentro del nivel.
  - **Corrida 106 (juego cliente; peer `--serve-save sz --serve-after "40:airport"`):** al conectar, "ya tenés los mismos saves"; a los 40 s, aviso → copia de `CHSV01` (Airport) dentro del nivel en 1,7 s. KILL de prueba → game over → "Load Current Save" **recargó HAB_ShoppingCentre**: el menú del game over muestra la descripción en caché ("Save 2 M11 - Solomons Galleria") y **la recarga usa una copia en memoria, no el archivo**. Lo confirmé copiando Airport *después* de la escritura del juego, con el game over en pantalla: igual recargó ShoppingCentre (en la aparición original, −109,69; −9,64).
  - **El juego reescribe su save actual:** ~4 s después de morir (entre el KILL a 137,3 s y 142,8 s cambió `CHSV01` y `PROGRESSION`) y a veces ~9 s después de cargar un nivel (en la 106 sí, en la 107 no). Eso pisa la copia del host.
  - **Lectura del save (estático):** `FUN_00a54c10` (FileRead) lo llama solo el trabajador asíncrono `FUN_00a644f0` (`call` en `0xa6453a`): `obj+0x2F4` es el tipo de pedido (1 → `FUN_00a63bd0`, 2 → leer), el archivo se lee en `obj+0x300` y se copia a `obj+0x298` (tamaño `obj+0x294`). Hipótesis: `obj+0x298` es la copia en memoria que usa "Load Current Save". Sin verificar: hace falta ubicar el objeto (no hay punteros directos a estas funciones en `.rdata`).
  - Arreglos: el cliente también vuelve a sincronizar cuando **su propio juego** reescribe los saves (las fechas cambian y no fue el mod: después de escribir, el mod toma la base de nuevo); el backup se hace solo en la primera copia de la sesión. Tests: "el juego del cliente pisó su CHSV00 y el mod lo volvió a igualar, sin bucle".
  - **Corrida 107 (flujo completo, juego cliente):** aviso → copia de Airport dentro del nivel; KILL → el juego pisó `CHSV01` y `PROGRESSION` (130,7 s) → el mod los volvió a igualar (133,7 a 136,0 s, sin backup nuevo); game over → "Load Current Save" recargó ShoppingCentre (copia en memoria); pausa → "Quit to Main Menu" → "Yes" → "Continue Game" → **HAB_Airport** (nivel 8). O sea: con `AIMP_SAVE_SYNC=1`, después de un game over el cliente juega el save del host saliendo al menú y con "Continue".
  - Menú de pausa (para el mando virtual): START → Resume Game / Load Game / Options / **Quit to Main Menu** (3 abajo) / Quit Game; la confirmación arranca en "Cancel": RIGHT → "Yes".
  - **Corrida 108 (juego host, peer `--fetch-save`):** KILL a 92,7 s → el juego del host escribió `CHSV01` y `PROGRESSION` → el mod lo detectó (98,4 s), avisó (101,4 s) y el peer trajo los dos archivos en 0,4 s. **El lado host de guardar juntos queda verificado con un guardado real del juego.** El peer ahora maneja el aviso (`X_NOTIFY`) y cachea los hashes por (mtime, tamaño).
  - `memsrv.py`: la respuesta de una corrida anterior tenía el mismo número de pedido ("# 1") que la primera de la nueva y el cliente daba timeout aunque el KILL se ejecutaba. Ahora borra la respuesta vieja antes de pedir.
  - **Corrida 109 (revivir en checkpoint, juego host con `AIMP_COOP_DOWNED=1` + traza de pines, peer "caído" al aparecer):** en 40 s no hubo guardado ni pin `finished_saving` (`5bacef5d`). El guardado de entrada al nivel no siempre ocurre (106 sí; 107–109 no). Revivir en checkpoint sigue sin probar: hace falta caminar hasta un checkpoint (alguien al mando).
  - **Copia en memoria del save (corridas 110–111):** `memsrv` suma `V <rva>` (objetos por vtable), `F <hex>` (busca bytes en la memoria escribible, alineado a 4) y `LOADF <addr> <ruta>` (solo con `AIMP_MEMSRV_TEST=1`). Con el `CHSV01` de `safezone` cargado (corrida 110, exe en `0x00400000`):
    - `F` con sus primeros 32 bytes da **dos copias**: `0x46840024` = los **2 MB completos idénticos al archivo**, y `0x1A5222C8` = el primer MB (un lector: en `0x0174F794` hay {inicio `0x1A5222C8`, cursor `0x1A53C41A`, fin `0x1A6222C8`}; también lo apuntan los globales `0x0174EF80/84`);
    - a la copia de 2 MB la apunta, entre otros, `0x04CCFE40`, con `0x200000` en `0x04CCFE3C` (tamaño y puntero juntos);
    - `V 0xFE9A28` (la vtable con la máquina de estados del guardado) no aparece en el heap: esa no es la base de la vtable del objeto. (El resultado en la pila, p. ej. `0x0268FC90`, es la variable de búsqueda del propio mod.)
    - **Corrida 111 (repetida con el HDMI libre):** las direcciones se repiten entre corridas (`0x1A5222C8`, `0x46840024`; en la 112 la de 2 MB estuvo en `0x46540024`: hay que buscarla siempre). Pisar la **copia de 2 MB** con Airport (antes de morir, y también después de la escritura de la muerte, con el game over en pantalla) **no cambió nada**: recargó ShoppingCentre. Al morir, el juego re-serializa su estado en esa copia (32/32 bloques iguales al archivo nuevo) y escribe el archivo desde ahí.
    - Lectura corregida: z = −11,77 es dónde queda el cuerpo **después de morir** (la cámara cae); toda recarga aparece en −9,64. "Recargó en −11,77" en las notas de la 106 era la última línea de estado antes de la recarga.
    - **Corrida 112:** se cayó el juego (`EXCEPCIÓN 0xc0000005` en `AI.exe+0x602ccb`) porque escribí 2 MB con `LOADF` en `0x46840024` cuando esa corrida la copia estaba en `0x46540024`: error mío, pisé otra memoria. `memsrv` suma `LOADN <addr> <largo> <ruta>`.
    - **Corrida 113:** con **la primera mitad (1 MB) del `CHSV01` de Airport en el lector** (`[0x174F794]` = `0x1A5222C8`, fin `+0x100000`), "Load Current Save" **cargó HAB_Airport (nivel 8)**. Esa es la fuente del game over.
    - **Estático:** `FUN_009337c0` reserva ese buffer de 1 MB (`FUN_00a6c130(…, 0, 0x100000)` o lo pone en cero), copia un encabezado de 0xB0 dwords, pone `+0x18 = 0x11DFC` (offset de los datos) y `+0x14 = 0xEE204`, y guarda `[0x174EF80]` (base) = `[0x174EF84]` (encabezado) = `[0x174F794]` (inicio del lector) y `[0x174F79C]` = base + 0x100000 (fin). `FUN_00933890` rebobina el cursor: `[0x174F798] = inicio + [inicio+0x18]`. Son globales de la imagen: RVA `0x134EF80` (con ASLR, base + RVA).
- **Game over con el checkpoint del host (`AIMP_SAVE_SYNC_MEM`, por defecto con `AIMP_SAVE_SYNC=1`):** después de cada copia, el cliente guarda la primera mitad del `CHSV` más nuevo (tiempo Unix del encabezado, `+0x10`). Dentro del nivel, cada 250 ms compara el buffer `[exe+0x134EF80]` (si `== [exe+0x134EF84]`, empieza con `IAAC` y es 1 MB escribible) y, si difiere, lo pisa. Test con buffer simulado OK (la pisa, la repone cuando "el juego" la cambia, y no toca nada en el menú).
  - **Corrida 114 (juego cliente, peer `--serve-after 30:airport`):** copia de Airport dentro del nivel → "checkpoint en memoria (ShoppingCentre) reemplazado por el del host (CHSV00)" → KILL → **"Load Current Save" cargó HAB_Airport**, sin intervención manual (`shots/run114-gameover-carga-host.png`). Esta vez, al morir, el juego solo reescribió `PROGRESSION` (no re-serializó el checkpoint).
  - **Corrida 115 (coop completo: `AIMP_COOP_DOWNED=1` + `AIMP_SAVE_SYNC=1`):** el host guarda Airport, el peer avisa "caído", KILL local → caído → "los dos jugadores están caídos: game over" → "Load Current Save" → **HAB_Airport**.
  - **Bug de `death.c` visto en la 115:** `both_down` apagaba el modo caído (`g_downed_mode = 0`) y nadie lo volvía a prender; además `g_remote_downed` quedaba en 1. Después de recargar, el jugador moría normal (o un caído daba game over al instante). Arreglo: con un jugador nuevo (carga), se reinicia el estado de caídos y se reactiva el modo. **Corrida 116:** game over de los dos → recarga → "carga nueva: se reinicia el estado de caídos" → KILL → **caído, sin game over**.
- **Corridas 117–118 (saves nuevos):** `airport` (el checkpoint de Airport de `safezone` como el más nuevo) no tiene NPCs (censo: 0), así que el avatar mujer sigue sin probar. Desde ahí, Load Game → Load Mission Save → Mission 6 cargó SCI_HospitalLower con el **Alien** (`BackstageAlien`, tipo 1) y el juego escribió su checkpoint: save `alien`. Con el jugador quieto, el Alien recorre el nivel 5 m más arriba y a los ~74 s queda justo encima del jugador (DESIGN_ALIEN, "Datos de runtime").
- **Montaje usado (referencia):**
  - **Corrida 102 (juego host):** `mode.sh test safezone --cfg 'AIMP_GHOST=0;AIMP_NET=host;AIMP_AUTOPAD_FILE=…pad.txt'`, y `aimp_peer.py --join 127.0.0.1:47811 --fetch-save <dir vacío>`. En el menú alcanza. Esperado: el peer recibe los 22 `.ais` y quedan iguales (sha256) a los de `userdata/…/remote/`.
  - **Corrida 103 (juego cliente):** `--cfg 'AIMP_GHOST=0;AIMP_NET=join;AIMP_NET_PEER=127.0.0.1:47811;AIMP_SAVE_SYNC=1;AIMP_AUTOPAD_FILE=…'` y `aimp_peer.py --host 47811 --serve-save <dir>` con `CHSV00` y `CHSV01` = el `CHSV00` de `safezone` (HAB_Airport) más su `PROGRESSION`. Esperado: el mod pide solo `CHSV01`, lo escribe (el archivo en `remote/` cambia) y "Continue" carga **HAB_Airport** (nivel 8) en vez de HAB_ShoppingCentre (10). Si "Continue" sigue cargando el 10, el menú tiene la lista de saves en caché y hay que copiar antes de que se arme (o recargar la lista).
  - El juego tiene que estar visible (workspace 10 en el HDMI): sin foco va a ~1 frame/s y la transferencia (24 fragmentos por frame) se arrastra.


## 2026-11-17 (noche) — Primera prueba con dos máquinas de lo nuevo (corrida 119) y seguimiento local (120)
- **Montaje:** papito host (`safezone`, DLL `f6b9beca`), laptop join con `AIMP_SAVE_SYNC=1`. Logs: `work/evidence/runtime/run119-dos-maquinas-host.log` (local) y `work/windows/logs/aimp-coop8e8f-20261117-210443.log`; informe en `work/windows/report.md`.
- **Anduvo:** copia del save (la laptop pidió solo `PROGRESSION.ais`, 0,1 s), `SESSION: misma partida` (0,00 m), inventario compartido (el usuario: "agarré un charge pack y apareció en ambos", "pude consumir un medikit"), munición compartida, objetivos en los dos, red sin pérdidas (~30–40 ms).
- **Problemas que vio el usuario:**
  1. *Agachado:* "pocas veces se vuelve a parar". Causa: al pararse caminando, el títere solo recibía un `MOVE_TOWARDS`; si el otro frenaba enseguida, el civil quedaba en la pose agachada (como en la 104). El log no lo mostraba porque `walk_start` deja de loguear después de 20 arranques. Arreglo: al salir de la pose, siempre `PLAY_ANIMATION` de parado; caminando, la caminata vuelve a los ~300 ms.
  2. *Armas de a una:* el bloqueo se trababa ("intentaba sacarlo y se cancelaba, repetidamente"): ráfagas de 19 s de "no está disponible; se guarda". En la laptop además no podía guardar el arma: `el prólogo de FUN_007c3980 no coincide`. **Causa:** ASLR. En Windows el exe se cargó en `0x620000` y el prólogo tiene un `push 0x0112FEC8` (dirección absoluta) que el loader reubica. Arreglo general: `aimp_code_cmp` (`mem.c`) acepta valores de 4 bytes dentro de la imagen iguales a lo esperado + (base − 0x400000); se usa en las 22 comparaciones y en `hook_install`. Con test. Otros prólogos afectados: `STRDB` (nombres de animaciones) y el de la traza de UI. **Decisión del usuario (propuesta):** dejar de usar armas de a una; los dos tienen todas las armas y la reserva de munición es compartida (instrucciones 8g, sin `AIMP_SYNC_WEAPONS`).
  3. *Interacciones:* "los objetivos se actualizan para ambos, pero no las interacciones". El robot que abre una compuerta se movió solo en la máquina que lo activó, y en la laptop no aparecía el prompt de una escotilla. Hechos:
     - la sincronización de pines solo cubre `TriggerVolumeFilter` (`f86133d4`) y `PlayerTriggerBox` (`2f3efad3`): `triggered`, `on_entered`, `on_exited`, `on_event_*` (nombres con `pin_names.py`). Por eso los objetivos sí se actualizan;
     - los 13 "usar" del host llegaron a la laptop y se aplicaron (`SYNC: aplicando uso remoto`, mismos ids) con el avatar como actor; no produjeron el efecto;
     - 64 pines del host vencieron en la laptop porque "el pid no está en el índice" (casi todos `pid 8fb66ef3`); fue entre 1080 y 1477 s del host, no al activar el robot;
     - corrida 120 (local, `memsrv TP` nuevo): en los lugares de los "usar" del host hay un depósito con mesa de trabajo (`a5826a04`), un pasillo (`26e377dd`), una compuerta verde (`26e377dd`) y **una boca de conducto redonda (`087f97b5`)**, la escotilla. Corrección (el usuario lo vio en pantalla): la escotilla **sí** da "usar E" en la partida local; depende del ángulo con que se apunta (mis capturas no apuntaban bien). Entonces la causa más probable en la laptop es otra: el "usar" del host (entrar al conducto) se replicó con el avatar como actor, un NPC no puede entrar, y la escotilla quedó ocupada. Arreglo: `087f97b5` (boca de conducto) se suma a los prefijos que no se replican (`AIMP_SYNC_USE_SKIP`, junto con locker y terminal de guardado).
     - Pendiente: identificar la entidad del robot y su lógica (posible interacción que necesita al jugador como actor), y sincronizar ese estado.
  4. *Muerte con pantalla negra en la PC:* a 2165,4 s el host quedó caído (salud 1, de vida llena en 1 s), 1 s después de que los scripts hicieran aparecer un `RIOT_GUARD` y un `INNOCENT` a ~3 m. El juego siguió a 50 fps y el jugador se movió unos centímetros, pero el usuario vio negro y la laptop siguió normal. La traza detallada de pines se había llenado (20.000 líneas, a 1164 s): no hay datos de qué disparó el fundido. Hipótesis: la muerte por un golpe letal arranca la secuencia de muerte (fundido a negro) aunque la salud quede en 1. Falta saber qué lo mató.
  5. *Saves:* 17 avisos "guardé" en 23 min, todos sin cambios (el `CHSV01` siguió siendo el de `safezone`: no pasaron por un checkpoint). Arreglo: caché de hashes por fecha y aviso solo si cambió el contenido (test).
- **memsrv:** `TP x y z yaw` (solo con `AIMP_MEMSRV_TEST=1`), con `FUN_007c6330`.

- **Mensajes del coop en el menú (`ui.c`, corridas 121–122; pedido del usuario):** la UI (Scaleform) pide los textos con `TranslateString` (registrado en `0x8410b1`; manejador `FUN_00810270`), que llama a `FUN_00990b60` thiscall(base de textos VA `0x1766A48`, `const char *clave`) → `const wchar_t *` (NULL: muestra la clave). Si hay texto, lo pasa como `StringW` (tipo 7); si no, la clave (tipo 6). Claves en `DATA/TEXT/<idioma>/UI.TXT` (UTF-16, `[CLAVE]` y `{texto}`). Se engancha `FUN_00990b60` (prólogo `51 8B 54 24 08 8D 44 24 03 50 52`, se roban 5 bytes).
  - El título ("Press any key") y la descripción del menú principal se piden **una sola vez**, al armar el frontend, antes de la red: quedan viejos y no se usan.
  - `AI_UI_FRONTEND_CAMPAIGN_DESC` (línea de abajo en Play Game) y `AI_UI_FRONTEND_CONTINUE_GAME` (etiqueta y descripción) se piden cada vez que se entra o se resalta: muestran el estado del momento. Corrida 122 (sin host, después con el peer): "Coop: esperando al host... no entres todavía" / "Continue Game - esperá…", y después de la copia "Coop: partida del host copiada. Ya podés entrar (Continue Game)" / "Continue Game - partida del host" (`shots/run122-ui-*.png`). Los acentos salen bien.
  - `savesync_ui()` da el estado (host esperando o conectado; cliente esperando, copiando, copiado, ya igual o error). `AIMP_UI_TEXT=0` lo apaga.
  - **Idea del usuario a futuro:** un menú de configuración del mod en el juego (dificultad, opciones). Caminos posibles: overlay propio (gancho de `Present` de D3D11 y una UI como ImGui; el mod hoy no tiene CRT ni C++) o usar menús del juego reemplazando textos y acciones, como acá (limitado).


## 2026-11-18 — Guardar desde el mod (corrida 126, `gamesave.c`)
- **Cómo guarda el `Checkpoint` de los scripts (estático):** su manejador de métodos (`0x5A2590`, método `0x57` del mensaje) dispara `on_captured`, lee `checkpoint_type` (`FUN_008eaa20`), chequea si se puede guardar (`FUN_005a24a0`, `FUN_00772b00` sobre `[g_root+0x78]`) y llama a **`FUN_007a90b0(checkpoint_type, 1, 0, 0)`** sobre `[g_root+0x78]`; después dispara `on_saved` y `finished_saving`. Las salidas se disparan con funciones chicas por pin (`0x8CCDD0..0x8CCF00` → `FUN_008bd920`). `FUN_009337c0` prepara el buffer del checkpoint (10 llamadores).
- **`FUN_007a90b0`** (thiscall, `ret 0x10`; prólogo `6A FF 68 98 E4 12 01 64 A1 00 00 00 00`): lock en `0x16F1910`, chequea `+0x824` (guardar habilitado); el primer argumento elige el modo (0, 1, 2; el 2 usa `FUN_009339c0()+0x280`) y el tercero es "pisar el actual". Llamadores: el Checkpoint, `0x7A9B17` `(0,0,0,1)`, `0x7A9B50`, `0x7B29F8`, `0x7B2C2B` `(0,x,0,1)`.
- **Runtime (corrida 126, `AIMP_TRACE_SAVE=1`):**
  - al cargar el nivel no hubo guardado; **al morir**: `FUN_007a90b0(0, 0, 1, 0)` desde `0x7A9B50`, que escribe `CHSV01` y `PROGRESSION`;
  - `memsrv SAVE 0 0 1 0` (llamado desde el mod) también escribe `CHSV01`, pero **con el checkpoint que ya estaba en memoria**: después de teletransportarse y guardar, menú → Continue apareció en el punto original;
  - `memsrv SAVE 1 1 0 0` abre el diálogo de la terminal ("Overwrite save data?"); con "Yes" escribió `CHSV00`, que es idéntico al checkpoint anterior salvo 9 bytes del encabezado. Después del "Yes" el jugador apareció en el punto del checkpoint (el usuario vio que se había caído del mapa por el teletransporte de prueba a (−100; 20,55; −9,6), fuera del nivel, y que "al tocar yes volvió").
  - **Conclusión:** `FUN_007a90b0` escribe a disco el checkpoint en memoria; la **captura del estado vivo** pasa antes, en el `Checkpoint` (sin ubicar: candidatos `FUN_00926ff0` sobre `[0x174EF40]` y `FUN_009337c0`).
- **Decisión de implementación para "host caído: guarda el cliente":** en vez de que el host guarde solo, el cliente guarda en la terminal (captura real del juego), el mod le manda ese save al host (savesync al revés) y el host lo escribe en disco y en su checkpoint en memoria (como `AIMP_SAVE_SYNC_MEM` del cliente); el host revive a su lado. Todo con piezas ya probadas.
- `memsrv`: `SAVE a1 a2 a3 a4` (solo con `AIMP_MEMSRV_TEST=1`). Ojo: los teletransportes de prueba tienen que ir a lugares conocidos del nivel.

## 2026-11-18 — Menú del mod en Extras y dificultad del coop (corridas 127–129)
- **Corrida 127 (`AIMP_TRACE_UI_CALLBACKS=1`):** moverse por el menú principal, entrar a Extras y apretar Credits **no** llama a `GenericCallback` (`FUN_0080d080`), `GenericCallbackInt` (`FUN_0080d0a0`) ni `ActivateLayer` (`FUN_0082cd60`). En PC Extras tiene un solo botón (Credits). Registro de manejadores de la UI en `0x840c00..0x842400` (nombre en `.rdata` + manejador; lista en `work/evidence/runtime/run127-ui-callbacks.log` y DESIGN_CONFIG_MENU).
- **Acción de Credits (estático):** el frontend registra acciones por nombre en `0x852500..`: `show_attract_screen` → `FUN_0082aa50`, **`show_credits_screen` → `FUN_0082aa60`** (`8B 44 24 04 8B 08 E9 ..`: toma `[params]` y salta a `FUN_00823310`, que abre `credits_screen` vía `FUN_00810420`). `close_credits_screen` se referencia en `0x815838`.
- **Corrida 128:** `ui.c` cambia `AI_UI_FRONTEND_EXTRAS` → "Coop", `AI_UI_FRONTEND_EXTRAS_DESC`, `AI_UI_FRONTEND_CREDITS` → "Dificultad del coop: X" y su descripción; el hook de `FUN_0082aa60` cambia el valor sin abrir los créditos. La etiqueta se actualiza al instante; el valor queda en `%LOCALAPPDATA%\AI_Multiplayer\opciones.txt` (capturas `shots/run128-menu-coop*.png`).
- **Corrida 129 (`diff.c`):** el cargador de dificultades guarda los 5 punteros y copias base; con "Difícil" en el menú, cada estructura recibe un escalón más (Nightmare: radio −5/0 → −10/−5, menace −3 → −6, amenazas +1 → +2, conductos −10/−20 → −20/−40, backstage −5/−10 → −10/−20). Leído con `memsrv R` sobre los punteros del log. El host manda la elección (`AIMP_EVT_OPTIONS` = 11).

## 2026-11-18 — Host caído: el save del cliente pasa al host (corridas 130–133)
- **Diseño:** DESIGN_DIFFICULTY ("Host caído", opción b). `savesync` en sentido inverso con una segunda instancia (`XFER_REV` = 0x80 en el `op`); `aimp_peer.py --push-save T:DIR` (el peer cliente le manda DIR al juego host) y `--accept-push DIR` (el peer host recibe el save del juego cliente); `memsrv PUSH` (prueba) hace lo mismo que la terminal del cliente con el host caído.
- **Corrida 130:** falló por el peer: los DATA salían sin el bit inverso y el host los descartaba (la instancia normal no tenía esa transferencia) → "la transferencia se cortó". Arreglado en el peer. También: la instancia inversa del host consultaba las fechas y llenaba el log ("cambiaron los saves [inverso]"); ya no consulta.
- **Corrida 131 (juego host):** `KILL` → caído (salud 1 de 1000); el peer avisa a los 20 s → "el cliente guardó con el host caído" → `CHSV01` en 1,7 s (2457 envíos, 408 reenvíos), backup de 1 save propio, "checkpoint del cliente para el game over: CHSV00 (HAB_Airport)". Aviso "caído" del peer → game over; la pantalla mostró "Save 2 M11 - Solomons Galleria", pero "Load Current Save" cargó **HAB_Airport** (`EV nivel actual 10 -> 8`). Capturas `shots/run131-*.png`.
- **Corrida 132 (juego cliente):** en `safezone` no hay terminal de guardado cerca del inicio (sala del transit; se giró 360°): `safezone` es un checkpoint automático.
- **Corrida 133 (juego cliente, peer host con `--accept-push`):** host caído (evento del peer) → `PUSH` → `SAVE 1 1 0 0` → "Overwrite save data?" (viene con "No" resaltado; RIGHT + A) → el juego escribió `CHSV00` y `PROGRESSION` (13,5 s después del pedido, incluido el diálogo) → "el juego guardó con el host caído: no se iguala al host" → aviso → el peer pidió los 22 saves (carpeta vacía) → 4,4 s, 0 reenvíos → "el host tiene mi save: se vuelve a seguir al host". `CHSV00`, `CHSV01` y `PROGRESSION` recibidos = disco del cliente (sha1).

## 2026-11-18 (tarde) — Pantalla negra al caer por un remate (corridas 134–137, save `alien`)
- **Herramientas:** Ghidra pasó a 12.2 y pide JDK ≥ 25: REA anda con `JAVA_HOME=/usr/lib/jvm/java-27-openjdk` (y su `bin` primero en el `PATH`). `AIMP_TRACE_DMG=1` (`death.c`): hook de `FUN_007caac0` (daño; thiscall(componente de salud = `Character+0x320`, 9 args), `ret 0x24`: a1 daño s16, a2 atacante, a5 "letal"; personaje `[comp+0x24]`, salud `comp+0x1C`) y de `FUN_007d0c10` (matar).
- **Corrida 134:** modo caído, dificultad del coop en Pesadilla, el jugador corre ida y vuelta (mando virtual) para hacer ruido. A los ~55 s el Alien baja y lo remata: `matar` desde rva `0x27631b` (dentro de `FUN_00675f10`), daño 1000, salud 1000 → 1, atacante `BackstageAlien`. Pantalla negra, cámara congelada en la posición del remate, juego a 75 fps: **reproduce la corrida 119**. Las pantallas de UI no cambian y los pines no muestran ninguna entidad de fundido.
- **Estático:**
  - `FUN_0065c450` thiscall(acción, a, b, c), `ret 0xC` = "pasar a la acción de muerte": `vt[0](1)` destruye la acción en curso, `FUN_0065b4c0` construye la de muerte en el mismo lugar (vtable `0x12AE690`) y `vt+0x60` = `FUN_00675f10` la arranca. La llama `FUN_00778ef0` (manejador de un mensaje sobre el personaje).
  - `FUN_00675f10`: `Start_Death`, `Start_Grapple`, `CHARACTER_KILLED`; saca `+0x2E8/+0x2EA` y llama a `FUN_007d0c10`; para el jugador, guarda el arma (`FUN_007d4e40`/`FUN_007d5c10` → `FUN_007c3980`), `+0x2BC = 1`, `FUN_00433540`, y con controlador activo `+0x298/+0x299/+0x29C = 1`; `[0x1766A2C]+0xA8 = 0`.
  - `FUN_0065b630` (destructor de la acción de muerte) deshace eso (flags a 0, `[0x1766A2C]+0xA8 = 1`, `FUN_00689190` sobre `+0x3F0`).
  - **`FUN_00658080`** thiscall(acción), `ret` (prólogo `56 8B F1 8A 46 1A 8B 4E 04 88 46 1B`) = "pasar a la locomoción del jugador" (vtable `0x12ADC18`, la que tiene el jugador vivo en runtime). La usa `FUN_0065bdd0` (acción por defecto) si el personaje tiene controlador de jugador.
  - **Fundido de pantalla:** singleton `0x019D0970` (`FUN_009f19c0`): `+0x1B44` estado (0 nada, 1 negro sostenido, 2/3 transición; `FUN_009f2360`/`FUN_009f2390`), `+0x1B48` opacidad [0, 1], `+0x1B54`/`+0x1B58` contadores de tomas, `+0x1B5C` dueño. Lo usan las entidades `ScreenFade*` (`0x611xxx`), el `Checkpoint` (`0x5A24xx`) y las acciones de muerte (`0x64A0xx`, `0x64B2xx`). Después del remate: estado 1, opacidad 1,0.
- **Corrida 135:** `FUN_00658080` 4 s después del remate: sin crash, la acción pasa a la locomoción, el jugador camina y la cámara lo sigue, **pero sigue negro** (capturas `run135-remate-sigue-negro.png`).
- **Corrida 136:** además, opacidad del fundido a 0 → **vuelve la imagen** (`run136-remate-y-vuelve-la-imagen.png`). El Alien quedó a 2,5 m y no volvió a rematar en más de un minuto.
- **Corrida 137 (config normal, sin la traza de daño):** regla general: con el modo caído siempre se engancha matar; si matan al jugador local en una acción que no es la locomoción, a los `AIMP_COOP_DEATH_ACT_MS` (4000) locomoción + fundido a 0. OK; el desenfoque de la secuencia de muerte se va solo en unos segundos (`run137-caido-despues-del-remate.png`).
- `memsrv`: `LOCO` (prueba) y `W` también sobre páginas copy-on-write (la `.data` de la imagen en Wine). DLL `df452eb1`.
- Pendiente: remates de humanos y androides (la regla los cubre si pasan por `FUN_007d0c10`; probar en la próxima prueba de a dos o con un save con enemigos humanos).

## 2026-11-18 (tarde) — Avisos dentro del juego con el diálogo "Warning" (corrida 138)
- **Estático:** el `Checkpoint` (`FUN_005a2590`, método `0x57`) decide con `FUN_005a24a0` (no se puede guardar ahora: jugador ocupado, `+0x29A`, peligro `FUN_00785b00(0x1E)`) y `FUN_00772b00`; con el guardado deshabilitado muestra `AI_UI_DLG_WCONFIRM_CHECKPOINT_SAVES_DISABLED` (o `…_IRON_MAN`) con **`FUN_0077c9e0` thiscall(`[g_root+0x78]`, clave), `ret 4`**: diálogo con título `AI_UI_DLG_WARNING_TITLE` y botón `AI_UI_DLG_BTN_OK` (`FUN_0077b4e0`, el armador genérico de diálogos, 21 llamadores). Un solo diálogo a la vez (`[mgr+0x4010/0x4014]`), y prende `[0x16F194C] |= 0x4000`.
- `PopupMessage` (`header_text`, `main_text`, `display`): su vtable de runtime es `0x12030D0` (manejador de métodos `0x50F7C0`, slot `0x280`, como el `0x5A2590` del `Checkpoint` en `0x12514E8`); solo acepta mensajes "en conjunto con la UI": la maneja Flash. Las vtables con RTTI de las entidades (`0x138EE44`…) son otras, sin los métodos.
- **`ui_message(utf8)`** (`ui.c`): guarda el texto, y en el próximo frame con jugador llama a `FUN_0077c9e0` con la clave propia `AI_AIMP_COOP_MSG`, que el hook de textos (`FUN_00990b60`) traduce al mensaje. `memsrv MSG <texto>` para probar.
- **Corrida 138 (`safezone`):** el aviso sale con la UI del juego y los acentos bien (`run138-aviso-terminal.png`); A lo cierra y un segundo aviso también sale (`run138-ok-y-segundo-aviso.png`). **Pausa el juego local** mientras está abierto (contador del juego quieto 14 s). Uso: la terminal bloqueada por el guardado exigente (`sync.c`). No sirve para avisos sueltos durante el coop (pausaría a uno solo).
- DLL `ceea5bb5`.
- **Aviso no modal, intento 1 (corrida 139, descartado):** el cartel de recogidas: `FUN_00810420` thiscall(`[VA 0x174A78C]`, nombre) busca una pantalla por nombre (con lock); `FUN_00805d90` thiscall(pantalla, texto1, texto2, float), `ret 0xC`, guarda `+0x3EC/+0x3F0/+0x3F4` y marca `+0x3F8`, y el HUD llama a `display_audio_pickup_message` en Flash (`0x84BDB6`). Con la pantalla `pickupOverlay` encontrada y claves propias, el HUD procesó el pedido (`+0x3F8` volvió a 0) pero **no se dibujó nada** (ni la clave en crudo). Código sacado. Otros candidatos: `show_objective_message` (`0x91BE8C`, despacho por tipo de mensaje con `[0x174DCC0]`), `set_tutorial_overlay_message` (`0x8338B2`), subtítulos (`SUBTITLES.GFX`, `set_subtitles`).

## 2026-11-18 (tarde) — Remate: el Alien queda trabado; retenerlo mientras dura el caído (corridas 140–142)
- **Corrida 140:** después del remate (jugador ya en locomoción), el Alien quedó a 0,5 m sin moverse 45 s: su acción es la mitad del remate (vtable rva `0xEAE5D0`, la hermana cuyo `vt[0]` = `0x65FB10` → `FUN_0065b190`), esperando que el jugador termine de morir. Captura `run140-alien-trabado.png`. La retirada (`WD`) no lo movió.
- **`FUN_0065bdd0`** thiscall(acción), `ret` (prólogo `6A FF 68 32 D9 12 01 64 A1 00 00 00 00`): acción por defecto del personaje (`vt[0](1)` y, con controlador de jugador, `FUN_00658080`; si no, la de su tipo). `memsrv ACT <chr>`.
- **Corrida 141:** soltando al Alien con `FUN_0065bdd0` (su acción pasa a rva `0xEAD858`) y mandándolo a retirarse, **vuelve a rematar al caído cada ~4,5 s** (bucle; un remate llegó desde otro thread, `T516`). Captura `run141-remate-en-bucle.png`.
- **`NPC_WithdrawAlien`** (estático): vtable de runtime `0x11D5220`; arranque `FUN_00496da0` (slot `0x284`), fin `FUN_00496f80` (slot `0x398`). Sin posición: `c = [[Alien+0x34F0]+0x18]` (`c+0x14` = el Alien, `[c]` = modo); `FUN_007349d0(c)` (bandera 0x13 del árbol en 0 con `FUN_00785b10`), `FUN_006c5ef0(c, flag)` (bandera 0x13), `FUN_0072fc20(c, 1)` (modo 1: toca el director `[Alien+0x34D0]`, `+0x1F3/+0x1F5/+0x1F7`, `FUN_006f42d0`), `FUN_00821d10/20(w)` (`[w+0xC]`). Con posición, `FUN_006d0620(x, y, z, flag)`. `memsrv WD <chr>`.
- Otras entidades que pueden servir para que la IA ignore al caído: `NPC_SenseLimiter` (rt `0x11E5228`), `NPC_AllSensesLimiter` (`0x11E5710`), `NPC_ResetSensesAndMemory` (`0x11E5BF8`, arranque `0x4AA820`).
- **Regla (`death.c`):** al final del remate, el atacante queda retenido en su acción mientras el jugador esté caído; al revivir, `FUN_0065bdd0` sobre el atacante (y la retirada si `AIMP_COOP_ALIEN_WITHDRAW=1`). **Corrida 142:** caído → el jugador se aleja 4,5 m y el Alien no se mueve (21 s); revivir (archivo) → el Alien se suelta, lo caza en 1,5 s y vuelve a quedar retenido. Imagen bien en los dos remates. DLL `9454e2a9`.
- **Corrida 143 (red con el peer, `AIMP_NET=host`):** el peer avisa "caído" a los 20 s; a los ~56 s el Alien remata al jugador local → `los dos jugadores están caídos: game over` → secuencia de muerte del juego y menú de game over (`run143-game-over.png`). El modo caído se apaga antes de la segunda muerte, así que el mod no corta esa secuencia.

## 2026-11-18 (tarde) — ¿Que el Alien ignore al caído? (corridas 144–145, sin solución todavía)
- `memsrv CALL <rva> <ecx> <n> [args]` (prueba): thiscall con n argumentos. Corrección: el comando `C` capturaba cualquier línea que empezara con C (en la 144 el `CALL` no se ejecutó).
- **`FUN_0072f910`** thiscall(`Character+0x33E0`, a, b), `ret 8` = lo que hace `NPC_ResetSensesAndMemory` (arranque `FUN_004aa820`): reinicia sentidos y memoria (bandera del árbol con `FUN_00785b10(1, 1)`, umbrales en `[+0x128]+0x4234`…).
- **Corrida 145:** con el Alien retenido junto al caído, `FUN_0072f910(1, 0)` y después soltarlo (`ACT`): lo vuelve a rematar en 0,5 s (y entre medio hubo un `matar` con el jugador en otra acción, rva `0xEAC9D0`). Reiniciar la memoria no alcanza: lo tiene pegado y lo ve.
- Candidatas en el árbol del Alien: `ConditionAllowedToAttackTarget` (fábrica `FUN_00716840`), `ConditionPlayerIsAnEnemy` (`FUN_006ffa30`; alianzas: `CHR_SetAlliance`, facción `Character+0x2E4` y máscara en `[g_root+0x34]`), `ConditionCheckHealthState` (`FUN_007022c0`), `ConditionTargetLogicCharacterFlags`. Los nodos se arman desde el XML con la fábrica genérica (`FUN_0072b950`, `FUN_006c3d00`); falta ubicar sus funciones de evaluación. Con la facción del caído cambiada a una no enemiga, `ConditionPlayerIsAnEnemy` podría dar falso: es lo próximo a probar (con `CALL` o escribiendo `+0x2E4`).
- Mientras tanto queda la regla de retener al atacante (corrida 142).

## 2026-11-18 (tarde) — El Alien ignora al caído: facción del Alien mientras dura el caído (corridas 146–147)
- **Corrida 146:** con el Alien retenido junto al caído, `W` de la facción del jugador (`Character+0x2E4`: jugador 1, Alien 3) a 3 y `ACT` sobre el Alien: **se fue** (2 s a 3 m, 6 s a 14 m y arriba, y = −7,2: conductos) y no volvió a rematar.
- **`death.c`:** al quedar caído, facción → `AIMP_COOP_DOWNED_FACTION` (3); al revivir (terminal del compañero, checkpoint, archivo) y antes del game over de los dos caídos, se restaura; en una carga nueva se olvida. Con la facción cambiada, el atacante se suelta al final del remate.
- **Corrida 147:** remate → 4 s → locomoción, fundido 0, el Alien se suelta y se va a 14 m (conductos) y se queda ahí 33 s con el caído corriendo ida y vuelta; revivir → facción 1 → el Alien baja a los 13 s y lo vuelve a rematar → caído, facción 3, se va otra vez. Captura `run147-caido-sin-alien.png`. DLL `b4de9984`.
- Efecto colateral posible: los humanos hostiles también usan la facción (no probado; el caído es invencible igual).

## 2026-11-20 — Variante `xinput1_3.dll` del mod (plan B para Windows 11; corrida 148)
- Contexto: en la PC del amigo (Windows 11 25H2, 26200) `AI.exe` carga `SysWOW64\winmm.dll` y no la del juego; no hay log. El 2026-11-18 a la noche papito quedó 72 min de host en el menú sin datos del otro (`aimp.log` de las 19:29: `NET host: enviados 0, recibidos 0`): la prueba con el amigo no llegó a hacerse.
- `xinput1_3` de Proton 9 (`pfx/.../syswow64/xinput1_3.dll`, sha256 `8d540d48…`): ordinales 1 `DllMain`, 2 `XInputGetState`, 3 `XInputSetState`, 4 `XInputGetCapabilities`, 5 `XInputEnable`, 6 `XInputGetDSoundAudioDeviceGuids`, 7 `XInputGetBatteryInformation`, 8 `XInputGetKeystroke`, 100–103 sin nombre (objdump -p). `AI.exe` importa 3, 4 y 2 por ordinal (IAT `0xD9F4D8`, `0xD9F4DC`, `0xD9F4E0`). El proxy no reexporta el 1 (DllMain).
- Mod: `proxy.c` elige la tabla por `AIMP_PROXY_XINPUT`; CMake arma `aimp_core` (objetos) y dos DLL. `AIMP_PROXY_REAL` = DLL real alternativa (encadenar). Guarda contra la carga doble: mutex `Local\AIMP_mod_<pid>`; la segunda DLL hace `proxy_init` sin log y no llama a `game_init`. Log nuevo: `proxy: el mod entró por <dll>`.
- `test_host_xinput` (wine, prefix descartable): por nombre y por ordinal → 1167 (sin mando), dos módulos `xinput1_3.dll` (proxy + real), carga después la `winmm.dll` del mod: reenvía (`timeGetTime` 50 ms) y el log tiene **un** encabezado. En el wine del sistema faltan los ordinales 101–103 (en Proton 9 están los 4).
- MovieFix en papito: `xinput1_3.dll` = `d3d11.dll` (sha256 `71a8b86d…`), exporta también nombres de winmm/dxgi/dinput8 (proxy universal). En el prefix, `AppDefaults\AI.exe\DllOverrides` solo tenía `winmm`: Proton no carga esa copia de xinput1_3 (MovieFix arranca por `d3d11.dll`).
- `runtime_setup.sh install --proxy xinput1_3 [--apartar-ajena]`: una sola variante a la vez; la DLL ajena va a `AlienIsolation_backup_AI_Multiplayer/runtime/xinput1_3.dll.ajena` y `revert` la devuelve; el override del registro pasa a ser por valor (`"winmm"` o `"xinput1_3"`). Probado en un prefix y una carpeta falsos (copia de `user.reg`): ida, vuelta a winmm y `revert` dejan MovieFix igual (hash) y la sección del registro afuera. `mode.sh test … --proxy xinput1_3`.
- **Corrida 148 (Proton, safezone, `AIMP_GHOST=0`, mando virtual):** `DLL: …\XINPUT1_3.dll`, `proxy: el mod entró por xinput1_3.dll`, `11 exports resueltos, 0 ausentes`, build reconocida, hooks (Run, dificultad, Coop, textos), `AUTOPAD … 2 slots de la IAT reemplazados`; menú → Continue → HAB_ShoppingCentre, jugador encontrado; `LY=32000` 2,5 s → el jugador se mueve 5,5 m. Sin errores. Log: `work/evidence/runtime/run148-proxy-xinput.log`.
- `aimp_check.ps1 -Proxy xinput1_3` (install/verify/revert por variante; verify sugiere la variante si la winmm no cargó; install exige `SysWOW64\xinput1_3.dll`). **No se pudo ejecutar acá (sin PowerShell):** revisado a mano.
- `mod/dist`: `winmm.dll` `cf1e7575…`, `xinput1_3.dll` `7eb96b3e…` (mismo commit y protocolo que `b4de9984`).

## 2026-11-20 — Aviso que no pausa: el cartel de consejos del HUD (estático; sin probar en el juego)
- Strings de Flash (`dump.sh str:`): `set_tutorial_overlay_message` (`0x12FE530`, en `FUN_00833860`), `display_tutorial_overlay`/`hide_tutorial_overlay` (`FUN_008335a0`, `FUN_00833a00`), `show_objective_message`/`hide_objective_message` (`FUN_0091bd70`: despachador de mensajes de script de una entidad de UI, cada método a un slot de su vtable `+0x39C…`), `set_subtitles` (`FUN_0084dbe0`, 18 KB).
- **El consejo con duración:** `FUN_0079bb20` (al agarrar un componente por primera vez) hace `FUN_0041e170()` = `FUN_00810420("pickupOverlay")` sobre `[0x174A78C]` (si `[0x1640F27]`) y llama **`FUN_00833a20` thiscall(pantalla, clave, float ms), `ret 8`** con `"AI_UI_TIP_COMPONENTS"` y `[0x12F4818]` = 6000.0 (asm `0x79BBA0`–`0x79BBB5`). `FUN_00833a20`: `FUN_00833860(clave)` (Flash `set_tutorial_overlay_message` con la clave y, si existe, `<clave>_KB`), `+0x404` = ms, y si `+0x3D2 == 0` prende `+0x3E2`/`+0x3DF` (mostrar); si no, `+0x3E3` (ocultar). El HUD (`FUN_0084bbe0`, vtable `0x12FCAC4`) descuenta `+0x404 -= dt * [0x11C71E4]` y al llegar a 0 lo oculta; `FUN_008335a0` manda `display_tutorial_overlay` (con el sonido `Play_Tooltip`).
- `FUN_00810420` thiscall(mgr, nombre), `ret 4` (objdump: 3 `ret $0x4`), prólogo `83 EC 08 53 55 56 8B F1 57`. `FUN_00833a20` prólogo `8B 44 24 04 56 50 8B F1`.
- El script entity que muestra consejos sin tiempo (`FUN_005107a0`, vtable `0x1204CC4`) usa la misma pantalla con `FUN_0080b030` (`+0x404` = 0: queda hasta que lo oculten).
- **Mod:** `ui_toast(utf8, ms)` (`ui.c`), clave propia `AI_AIMP_COOP_TIP` traducida por el hook de textos; se muestra en el próximo frame con jugador. `memsrv TIP <ms> <texto>`. `death.c` lo usa al caer/revivir (uno o el compañero), `AIMP_COOP_TOASTS` (1).

## 2026-11-20 — Mods de terceros en `<juego>/mods/` y cuáles interfieren
- Pedido del usuario: 4 comprimidos en `<juego>/mods/`, extraer cada uno en su subcarpeta, ver cuáles interfieren con el desarrollo y scripts para activarlos y desactivarlos (backups en `<mod>/bak/`). Copia de los scripts en `work/scripts/mods-terceros/`.
- **NoHUD-crosshair** (README: `UI.PAK` → `DATA/UI.PAK`): **interfiere** (UI entera en Flash: HUD del aviso sin pausa, diálogo Warning, textos y menú Coop).
- **QuietXeno** (readme: `DATA/SOUND/ALIEN.BNK`): no interfiere (audio).
- **SmartAI** ("Alien_Isolation_Insane_Mod_FIX", sin README): 121 archivos de IA; 115 coinciden con rutas de `DATA/{ALIENCONFIGS,BEHAVIOR,BINARY_BEHAVIOR,CHR_INFO/ATTRIBUTES}`. **Interfiere mucho** (IA del Alien, base de `diff.c`; los dos jugadores tienen que tener la misma IA). Instalación pendiente (sin README).
- **AIMovieFix** (sin README): `xinput1_3.dll` = la `d3d11.dll` ya instalada (sha256 `71a8b86d…`, proxy universal). Choca solo con la variante `xinput1_3` del coop. Pendiente.
- Ninguno de los 4 está instalado hoy (MovieFix sí, por su cuenta como `d3d11.dll`).
- Scripts: `toggle-mod.sh <carpeta> [on|off|status]`, `mods-desarrollo.sh desactivar|reactivar|status`, `<mod>/toggle.sh` sobre `_lib/toggle-lib.sh` (originales en `bak/orig` con hashes en `bak/manifiesto`; no toca archivos cambiados por fuera; deshace una instalación fallida). Probados en una copia falsa del juego: on/off/toggle, cambio externo (se niega), desactivar/reactivar, falla a mitad (deshace, sin restos). `mode.sh test` llama a `desactivar` y `play` a `reactivar` (`runtime_setup.sh gamedir`).
- Texturas: el usuario extrajo `Upscaled-51-4…7z` dentro de `DATA/ENV`, y quedaron en `DATA/ENV/DATA/ENV/…` (el 7z trae la ruta `DATA/ENV`): así el juego no las usa. Avisado; no se tocó.
- **Verificación en la instalación real (03:00):** NoHUD y QuietXeno on → archivos = los del mod; off → hashes originales (`UI.PAK` `a8a0a68a…`, `ALIEN.BNK` `fb1698f0…`), `bak/` sin restos. SmartAI con `toggle.sh` deducido (115 pares): on/off deja los 115 originales idénticos.
- **Backup del instalador borrado:** `/mnt/1,8TB/SteamLibrary/AlienIsolation_backup_AI_Multiplayer/` desapareció (~02:47, el usuario limpiando). Tenía la `xinput1_3.dll` de MovieFix apartada en la corrida 148 y los backups de `user.reg`. `mode.sh play` no pudo devolverla; se repuso desde `mods/AIMovieFix/xinput1_3.dll` (mismo hash `71a8b86d…`). El registro quedó sin la sección del mod (bien).
- Estado al cerrar: modo juego (partida del usuario, sin el mod coop); activos NoHUD, QuietXeno, SmartAI y MovieFix (`d3d11.dll` + `xinput1_3.dll`). Para volver a desarrollar: `mode.sh test …` (los apaga solo).
- **Instrucciones que faltaban (capturas del usuario, 03:07):** Smart AI = "solo la IA del Insane Mod de Nightek1", "Extract files inside DATA directory": lo deducido era correcto salvo que excluía las 6 variantes; se desactivó y se reinstaló con los 121 archivos (115 pisan, 6 nuevos). Cutscene Remaster v4: videos a `DATA/UI/MOVIES` (ya estaban: 15 `.USM` del 2026-10-05, sin comprimido ni backup) + la DLL de AIMovieFix a la raíz → `AIMovieFix/toggle.sh` (`xinput1_3.dll`, no existía en el juego original; `d3d11.dll`, la misma DLL, queda como estaba y es la que carga en Proton). Activos: los cuatro.

## 2026-11-20 03:15 — El juego no abre (después de mods de terceros, texturas x2 y save vacío)
- Síntoma: Steam lo lanza y a los ~3 s se cierra, durante el video de intro (`console-linux.txt`: procesos de 214490 removidos a las 03:13:35; MovieFix alcanzó a enganchar el H264).
- Con el mod coop en pasivo (solo la sonda y el VEH, `runtime_setup install` sin `mode.sh`): **no hay excepción**. `ModeManager::Run devolvió 0` en el **primer frame**, en estado 3 (cargar) del nivel 0 `Production\Frontend`: el juego sale solo, típico de un recurso que no pudo cargar.
- Descarte, una corrida cada uno: sin NoHUD ni SmartAI → se cierra; también sin QuietXeno → se cierra; con el save `safezone` en vez del vacío → se cierra. **No son los mods ni el save.** Queda el pack de texturas x2 de `DATA/ENV/PRODUCTION` (15 GB; el usuario está restaurando las originales en `DATA/ENV/PRODUCTION - OLD` para alternar). MovieFix (`d3d11.dll`) ya estaba en las corridas que andaban.
- Se dejó todo como estaba: save vacío, los 4 mods activos, mod coop desinstalado.
- **Causa (03:25):** el pack x2 trae solo 70 archivos (`LEVEL_TEXTURES.ALL.PAK` + `LEVEL_TEXTURE_HEADERS.ALL.BIN` por nivel); al arreglar el anidado, el usuario reemplazó `DATA/ENV/PRODUCTION` entera en vez de combinarla y se perdieron los ~3800 archivos restantes de los niveles (WORLD, modelos, shaders): el Frontend no carga y el juego sale. El usuario lo arregló él (el pack va combinado sobre las originales) y pidió que las texturas las maneje solo él, salvo que interfieran con el coop. No interfieren (solo imágenes); vigilar memoria (proceso de 32 bits).

## 2026-11-21 — Herramientas de formatos: CathodeLib + `cathode-dump`, JPEXS FFDec
- Pedido del usuario: ver qué sirve de ModDB "Alien Isolation Extractors" y sumarlo al repo. ModDB bloquea la descarga automática (403); lo de 2014 (texturas, audio, modelos, UI Mod Tool, BML) lo reemplaza **CathodeLib** (OpenCAGE, MIT, mismo autor). Se agregó como submódulo (`work/tools/third_party/CathodeLib`, `69ef3a8`) con un volcador propio (`work/tools/cathode-dump/`, .NET 10) y **JPEXS FFDec 26.5.0** en `~/tools` (`work/tools/get-ffdec.sh`, SHA-256 `8d00c271…6d33`). Detalle en `work/tools/README.md`.
- CathodeLib en Linux: `Level`/`Global` arman rutas con `\` y en mayúsculas (no sirven). `Commands` se carga solo si se le pasan `RenderableElements`/`CollisionMaps`/`EnvironmentAnimations`: van vacíos (índice fuera de rango → null) y no se resuelven modelos/colisiones, que no hacen falta.
- **pid del mod vs. el árbol del archivo** (`path_id` de `pins.c`: `hash2` desde la entidad hacia arriba con el id de `outer+0xC` de cada ancestro):
  - la regla ingenua (ids de los ancestros + guid de la raíz) solo da 196 de 14 055 en HAB_ShoppingCentre;
  - fuerza bruta de 32 bits sobre `ZoneLink_99` (d3, pid `df17407d`): con `A = ENVIRONMENT_ShoppingCentre_1` (`0681c1fa`) el terminal es **`0x4AF05BFE` = `ShortGuid.InstanceGuid` de CathodeLib** ("base GUID for composite instance IDs within a level's root"), no `9c5ba733` (guid del composite raíz);
  - regla: `pid = hash(entidad, composites intermedios…, terminal)`, con terminal `InstanceGuid` bajo la raíz del nivel y el guid del propio composite bajo Global y PauseMenu (160 + 33 pids de Global; en el juego la raíz de PauseMenu es d1 con id == tipo);
  - resultado: id + tipo + profundidad iguales en **11 726 / 14 055** (HAB_ShoppingCentre, 83 %) y **10 178 / 10 582** (SCI_HospitalLower, 96 %). Lo que falta: ~1 400 entidades que no están en el archivo (creadas al vuelo: arrojables, armas de NPCs, personajes) y composites compartidos (`*_SharedScript`, impactos de armas, `Hiding_logic_shared`) que el juego instancia más arriba (p. ej. d3 en el juego y d10 en el archivo).
- **UI:** `UI.PAK` (el original, de `mods/NoHUD-crosshair/bak/orig/`, sha `a8a0a68a…`; el de `DATA/` es el de NoHUD mientras esté activo) → 158 `.GFX`. `POPUPOVERLAY.GFX` (`enum/PopupType.as`): tipos `DIALOG_*` 100–104 (`dialog = true`) e `INGAME_NEW_ITEM` 1000, `INGAME_LOG_TEXT` 1001, `INGAME_LOG_AUDIO` 1002, `INGAME_MAP_ELEMENT` 1003 con `dialog = false`; `PopupOverlay.show(tipo, título, texto, …)`, `hide(tipo)`, `modify(tipo, …)`. El mod usa el "Warning" (101). **Pista para el aviso sin pausa: 1001**; falta ver desde dónde el engine llama a `show` con ese tipo (Ghidra) y probarlo.
- Los árboles de comportamiento ya están en XML en `DATA/BEHAVIOR/` (Brainiac no hace falta). SmartAI los reemplaza cuando está activo: los originales están en `game/data/BEHAVIOR` y en `mods/SmartAI/bak/orig/`.

## 2026-11-21 — Mods de terceros: fuera QuietXeno y SmartAI; entran StalkerAlien y MildlyInsaneAI
- Pedido del usuario: borrar completamente QuietXeno y SmartAI e instalar los dos `.zip` de `mods/Downloads/` con el mismo formato que el resto.
- Antes de borrar: `toggle.sh off` de los dos. `DATA/SOUND/ALIEN.BNK` volvió a `fb1698f0…` (el original de las notas del 2026-11-20). SmartAI: con el mod apagado, 91 de 121 archivos dan "la del mod" en `status` **porque el mod los trae idénticos al original**: los 30 de `DATA/BEHAVIOR` que tienen copia en `game/data/BEHAVIOR` (vanilla, 2026-11-05) son iguales a ella, y 28 de esos 30 el mod los trae sin cambios. `bak/` sin restos. Después, `rm -rf` de las dos carpetas (y su copia en `work/scripts/mods-terceros/`).
- **StalkerAlien** (`Stalker_Alien_V1.2.zip`, `READ ME.txt`: "copy the DATA folder to your Alien Isolation directory"): 4 variantes (`Default`, `+Tail Dragging`, `Alternative Vent Sounds`, `… with Tail Dragging`). En todas, 28 `.WEM` idénticos y un `ALIEN.bnk` distinto; los 29 pisan originales de `DATA/SOUND`. El `.bnk` viene en minúscula: el destino es `ALIEN.BNK` (si no, en Linux quedan dos archivos). `toggle.sh` arma la lista según `VARIANTE` (activa: `Default`). No interfiere (audio).
- **MildlyInsaneAI** (`Mildly Insane Alien AI 183 2 …zip`, Nexus 183 v2): **sin README**, trae solo `DATA/CHR_INFO/ATTRIBUTES/ALIEN.BML`; instalación deducida (`DATA/` → `DATA/`, `INSTALACION.md`). **Interfiere** (atributos del Alien): `mods-desarrollo.sh desactivar` / `mode.sh test` lo apaga.
- Estado: activos NoHUD, StalkerAlien, MildlyInsaneAI y AIMovieFix; juego cerrado, modo juego.

## 2026-11-21 — Aviso sin pausa verificado en el juego (corridas 149–151)
- Todos los mods de terceros apagados (pedido del usuario); siguen sueltos ReShade (`dxgi.dll`) y MovieFix (`d3d11.dll`), con los que siempre se probó. `mode.sh test safezone`.
- **Corrida 149** (`AIMP_MEMSRV_TEST=1`, `memsrv TIP 8000 …`): el texto aparece en el cartel de consejos del HUD (centro, abajo, en mayúsculas, con tildes y eñe) y se va solo a los 8 s. El juego no se pausa: el contador de frames sube +75/s todo el tiempo (`ST frames`, 129–137 s). Captura en `tmp/screenshots/`.
- **Corrida 150** (host + `aimp_peer.py --event 20:7:01…/32:7:02…/60:7:03…`, `AIMP_COOP_DOWNED=1`):
  - "tu compañero cayó" OK, pero el texto largo pasaba a un segundo renglón que se pisaba con los subtítulos;
  - **bug:** el segundo aviso ("se levantó", 114 s) mostró el texto del primero: el juego guarda el texto traducido por clave y, con la misma clave (`AI_AIMP_COOP_TIP`), no lo vuelve a pedir;
  - **bug de herramientas:** `memsrv KILL` respondía "NO (prólogo)" con `AIMP_COOP_DOWNED=1` (desde la corrida 134 `death.c` engancha `FUN_007d0c10`).
- Arreglos (`ui.c`, `death.c`, `memsrv.c`): una clave por aviso (`AI_AIMP_COOP_TIP<n>`, el hook reconoce el prefijo; 16 buffers rotando), textos de un renglón ("Coop: caíste. Cuando tu compañero guarde, revivís.", "Coop: tu compañero cayó. Guardá para revivirlo."), `death_kill_entry()` para que `KILL` acepte la función enganchada. Tests OK.
- **Corrida 151:** los 4 avisos con su texto, un renglón cada uno (claves `TIP0`–`TIP3`): cayó (113 s), se levantó (125 s), caíste (`KILL`, 132 s; el peer recibe `AIMP_EVT_COOP` kind 1 con la posición), te revivió (143 s, al lado del peer; el peer recibe kind 2). Logs `run149`–`run151` en `work/evidence/runtime/`.
- Pendiente: verificar si `ui_message` (diálogo "Warning", clave fija `MSG_KEY`) tiene el mismo problema con dos avisos distintos seguidos.

## 2026-11-21 — El robot barredor (corridas 152–156): "usar" del arquetipo `Use` sincronizado por pin
- **Identidad de los objetivos del "usar"** (`cathode-dump`, columna nueva `inst`): el id de 8 bytes del RPC 0x26 (`objetivo eed179bb11699aac`) es el `EntityHandle` de CathodeLib: 4 bytes del ShortGuid de la entidad (`UI_Icon`/`UI_Interact`) + 4 del id de instancia del composite (`PathUtils.GenerateCompositeInstanceID` de la ruta, terminal `InstanceGuid`), cada uno en orden de memoria. 6 de 6 objetivos de la corrida 119 con nombre exacto; `work/scripts/use_names.py` nombra los 13:
  - cajas y cadáveres (`Container_SCRIPT*/UI_Icon_1`, id `eed179bb`), el conducto `Iris_2/vent_y_2/UI_Interact` (`a5826a04`), rejillas de piso (`Door_FloorVent_TCH_*/…/FLOOR_VENT_UI_ICON`, `26e377dd`), paneles de puertas (`Door_SML_*/Door_Package_1/USE_PanelIcon`), `ID_Tag_MP005/Use_1`, `Wall_Generator01/Use_PowerGenerator`;
  - **el robot: `Shopping_Center_1/Use_ActivateSweeper/UI_Icon_1`** (`cd567644d7f08617`, pid `44be5383`);
  - `087f97b5a06f4840` (en `AIMP_SYNC_USE_SKIP` desde el 2026-11-17 como "boca de conducto") es en realidad `Blueprint_EMP_Tier2_1/UI_Icon_Pickup`, el plano de la EMP (único en el nivel). La exclusión queda; se corrigió el comentario de `sync.c`.
- El arquetipo `Archetypes\Gameplay\Use` (su `UI_Icon_1` tiene id `447656cd` en todas las instancias; 260 en HAB) es el que el avatar no puede usar: su `UI_Icon_1.start` → variable `used` → la lógica. En el robot, `used` dispara `CAGEAnimation_1.start`, `Zone_Sweeper1.request_load`, `[m16]Sweeper` (PlayerTriggerBox) `.enable`, `CAGEAnimation_2.enable`, `Sweeper_2`/`Sweeper_OnCharge`, `MotionTrackerPing_1` y `LogicDelay_3`. Otros del mismo arquetipo mueven al jugador (`USE_cut` → intro del soplete; `Use_PowerGenerator` → palanca; `Microview` → mapa): no se pueden reinyectar en general.
- **Corrida 152** (local, `TP` al lugar del uso de la 119, sin usar nada): `FIRE 44be5383 830c2104` (`start`) → el robot arranca solo; se disparan toda la cadena y 24 entidades de `Sweeper_2`.
- **`AIMP_SYNC_PINS_SHARED`** (`pins.c`; por defecto `44be5383:830c2104`): pines compartidos en los dos sentidos. El disparo natural de un (pid, pin) de la lista lo manda el que lo hizo (host o cliente) y el otro lo reinyecta por índice; no se bloquea nada y lo reinyectado no se vuelve a mandar. El host aplica solo los compartidos. Tests en `test_pins` ("[compartidos]").
- **Corrida 153** (juego cliente, peer host con `--event 28:2:<PinEvt>`): "PINSYNC aplicado" → el robot arranca en el cliente.
- **Corrida 155** (juego host, uso natural): el "usar" del robot está deshabilitado en `safezone` hasta más adelante en la misión; lo habilita el proxy `[M16]Harold Switch ON.on_delay_finished` (`FIRE 2f4253f0 1c80983a`). Apuntando al robot aparece "Ⓐ ACTIVATE"; con A salen el "usar" de siempre (evento 1) **y** `PINSYNC al cliente: tipo 5669dd46 id 447656cd pid 44be5383 pin 830c2104 mfl 10200003`.
- **Corrida 156** (juego cliente, el peer repite exactamente los dos eventos de la 155): el "usar" con el avatar no hace nada (como en la 119) y el pin se reinyecta (`mfl 10200021` sobre la plantilla vista): el robot arranca. Logs `run152`–`run156`, capturas en `tmp/screenshots/`.
- Pendiente: probarlo con dos máquinas; decidir qué otros "usar" del arquetipo van a la lista (paneles de puertas `USE_PanelIcon`, grabadores), viendo en el volcado que su `used` no toque al jugador.
- **Corrida 157:** dos `MSG` seguidos con textos distintos: el diálogo "Warning" muestra el segundo bien aunque la clave (`MSG_KEY`) sea la misma; solo el cartel de consejos guarda el texto por clave. Quedó en modo juego (`mode.sh play`), con todos los mods de terceros apagados (pedido del usuario).

## 2026-11-21 — Contingencias vs. las herramientas nuevas (verificaciones rápidas)
- **Los ids de personaje (8 bytes, `personaje` del RPC 0x26 = `pj+0x54`) también son `EntityHandle`:** `2ff722b2c3cbeb74` = `MISSIONS_ShoppingCentre_1/Spawn_FromAirport/PlayerCharacter_1` (el jugador) y `1c3460b3929d011f` = `M16_Part_02_1/[M16]Worker_NPC_3/NPC_Logic_1/NPC_LOGIC_DUDE`: **el avatar de la corrida 119 era un NPC de misión con lógica propia** (riesgo de la contingencia 2, "otros NPCs y scripts"). `CHARACTERACCESSORYSETS.BIN` (CathodeLib `CharacterAccessorySets`) da por `EntityHandle` el género, la contextura, el esqueleto y la ropa de cada personaje: con eso el mod puede elegir el avatar (mujer, sin lógica de misión) por su id.
- **Agachado caminando de los humanos:** `ANIMATION.PAK` tiene un set `HUMAN_CROUCHED` con transiciones (`IDLE_TO_WALK_SLOW*`, `IDLE_TO_JOG*`, `WALK_SLOW_*_TO_IDLE_TURN_0`, `JOG_*_TO_IDLE_TURN_0`) pero sin ciclo con nombre propio; sí hay `HUMAN\LOCOMOTIONCYCLE` (y `ALIEN\CROUCHEDLOCOMOTIONCYCLE`). Hipótesis: la caminata agachada está dentro del árbol de mezcla de la locomoción (CathodeLib `AnimTreeDB`). Sin verificar.
- **pid `8fb66ef3`** (64 pines de la 119 vencidos en la laptop, `TriggerVolumeFilter` d4, id `ab0f4297`): no está en el volcado de HAB_ShoppingCentre → es de un composite compartido o creado al vuelo, el mismo caso del ~17 % de pids que el volcado no reproduce.

## 2026-11-21 — Avatar mujer (corridas 158–159)
- `cathode-dump chars` (CathodeLib `CharacterAccessorySets`): por personaje, `EntityHandle` (el mismo id de 8 bytes que el mod), género, etnia, contextura, esqueletos, ropa. Mujeres por nivel: ENG_ReactorCore 7/40, HAB_Airport 11/34, HAB_ShoppingCentre 4/34, SCI_AndroidLab 7/34, SCI_HospitalLower 4/22, SCI_HospitalUpper 6/21, SCI_Hub 3/22, Tech_Comms 5/27, Tech_Hub 11/46, Tech_MuthrCore 3/8, Tech_RnD 5/15, Tech_RnD_HzdLab 2/15 (los demás niveles, 0 personajes).
- En `safezone` hay 4 NPCs cargados: `[M16]Worker_NPC_1/2/3` y `Civilian_Riot_NPC_Pistol_Adam`, todos hombres. **Bug:** `pick_npc` comparaba 7 bytes con `"FEMALE"` y el esqueleto de las NPC es `FEMALENPC`: la preferencia por mujer (2026-11-17) nunca podía elegir a una. Arreglado (prefijo de 6).
- `[M16]Worker_NPC_7` (mujer, civil) aparece por `CHR_DeathMonitor_3.killed` (pid `232725ed`, pin `9653cab3`), que vigila a `Worker_NPC_2` y no tiene otra salida. **Corrida 158:** `FIRE 232725ed 9653cab3` → aparece un 5.º NPC con esqueleto `FEMALENPC` y el avatar la elige; capturas en `tmp/screenshots/` (`run158-avatar-frente.png`: obrera con gorra).
- `work/scripts/female_spawns.py`: por cada mujer de un nivel, entidades del composite padre de sus ancestros que mandan un pin a `spawn*`; "limpio" si ese pin no va a otro lado. Civiles sin arma (`Worker_NPC`) con disparador limpio: HAB_Airport (4, `AIRLOCK_Human_Encounter*.npc6_spawn` → `AIRLOCK_Worker_Unarmed`), HAB_ShoppingCentre (1) y SCI_HospitalLower (4, `RECEPTION_Worker_Unarmed`). En el resto, las mujeres son obreras armadas (`Worker_NPC_Pistol`/`Shotgun`).
- **`AIMP_GHOST_FEMALE_SPAWN`** (`ghost.c`, por defecto esa tabla con los niveles 8, 10 y 12): si al elegir no hay mujeres, `pins_fire` del primer disparador del nivel que se pueda, una vez por nivel, y se elige 3 s después. **Corrida 159** (config de host normal, sin tocar nada): "no hay mujeres cargadas: se hace aparecer una (FIRE 232725ed 9653cab3, nivel 10)" → `[4]=FEMALENPC; se elige NPCs[4] (mujer)`.
- Pendiente: Airport y HospitalLower sin probar en el juego (solo con el volcado); ver qué hace el script de la M16 si después muere `Worker_NPC_2` con la obrera ya presente.

## 2026-11-21 — Avatar mujer en el aeropuerto y el hospital (corridas 160–161)
- **Corrida 160** (save `airport`, HAB_Airport): **0 NPCs cargados** → no hay avatar (como en la corrida 117). `pick_npc` solo intentaba hacer aparecer a la mujer si había algún candidato: ahora también sin ninguno.
- El disparador `AIRLOCK_Human_Encounter2.npc6_spawn` (pid `00b4018b`) es la salida de una instancia de composite: `FIRE` responde "sin subobjeto EntityInterface" (el mod reinyecta pines de entidades). `female_spawns.py` ahora baja a la entidad de adentro que dispara esa variable si ese pin no va a otro lado: `npc_random_spawner.Random_6` (`TriggerRandomSequence`, pin `78820881`).
- `FIRE 96ab519a 78820881` se dispara, pero no aparece nadie: en el juego la entidad tiene **índice `0xFFFFFF` y 0 enlaces** (la de HAB, `232725ed`, tenía índice 12381 y 1 enlace). El encuentro ambiental está inactivo en este punto de la misión; el ~65 % de las líneas de la traza tienen ese índice.
- **Corrida 161** (save `alien`, SCI_HospitalLower; se carga con Load Game → Load Current Save): el automático dispara `dd2c132f 78820881` (RECEPTION_Human_Encounter4) → mismo caso (índice `0xFFFFFF`, 0 enlaces), no aparece nadie; el único NPC es el Alien.
- Decisión: por defecto solo el de HAB (verificado, reemplazo aislado). Los de los encuentros ambientales quedan como candidatos en `ghost.c`: activos, podrían adelantar el encuentro.

## 2026-11-21 — Paneles de puertas por pin (corrida 162): no alcanza con el `start` del panel
- `FIRE ef89bbdb 830c2104` (`Door_SML_22/Door_Package_1/USE_PanelIcon/UI_Icon_1.start`, la puerta que el host abrió en la corrida 119) con el jugador lejos: el jugador **no se mueve ni se anima** (posición igual, sin cámara fija), pero la cadena se corta en la lógica del panel: `USE_PanelIcon` (5 salidas), `LogicGate_5/6` y el de adentro, `LogicOnce_1`, `RefreshIcon`, `CanInteractFront` (`LogicSwitch`), el ícono `Locked_1` (`MapItem`) y `BOOL_PersistantDoorMap`. No se dispara nada del mecanismo ni de las 48 `CMD_PlayAnimation`/74 `CMD_HolsterWeapon`/92 `VariableThePlayer` del `Door_Package`.
- Lectura: las compuertas (`CanInteractFront`: de qué lado está el jugador) y la animación del jugador apretando el panel están antes de la apertura. Para sincronizar puertas hay que reinyectar más abajo (el mecanismo o la puerta), no el panel. Falta una traza de una apertura natural con un panel usable: la puerta con panel verde al lado del punto de aparición de `safezone` no se puede usar.
- Quedó en modo juego (`mode.sh play`).

## 2026-11-21 — Puertas sincronizadas por el desbloqueo del mecanismo (corridas 163–166)
- **Corrida 163** (apertura natural, `TP` adonde el host abrió `Door_SML_22` en la 119): es una puerta de **palanca**. "Ⓐ USE LEVER" → el jugador queda enganchado (yaw exacto 90°: lo que se veía en el log de la 119) → "HOLD LT" → "LS DOWN" (mando virtual: `LT` sin valor + `LY=-32000`). Traza: `UI_Icon.start` → `LogicGate_5.on_allowed` → `Door_Mechanism_Back/RotateLever/Grab_and_pull_1` (`CMD_PlayAnimation`, cámara `1st_person_animated`, `MonitorActionMap` del LT) → al terminar la animación (167,03 s) `Door_Mechanism_Back/IsLocked.true_now_false` → `Door_Package_1/IsLocked` (`set_to_false` → `true_now_false`, 8 enlaces) → los dos mecanismos, luces, navegación, `Door.requested_unlock`/`waiting_to_open` → se abre.
- **Corrida 164:** `FIRE <IsLocked> set_to_false` (nombre de una entrada) no hace nada: `FIRE` dispara pines de salida. `FIRE ae7b8899 052a6840` (`Door_Mechanism_Back/IsLocked.true_now_false`, una salida) recorre toda la cadena de desbloqueo (incluido `Door_Package_1/IsLocked` por su enlace, con su estado) **sin animar al jugador**: el panel queda verde y el ícono se oculta; la puerta se abre cuando el jugador se acerca (`Door`: `waiting_to_open` → `started_opening` → `finished_opening` a los 153,8 s).
- El `IsLocked` de `Archetypes\Misc_Subarchetypes\Door_Mechanism` tiene el id `09de34ae` en todas sus instancias (157 en HAB, 118 en Tech_Hub, 77 en el hospital) y ese id no aparece en ningún otro lado de ningún nivel. Toda forma de abrir (palanca, tarjeta, hackeo, soplete) termina ahí.
- **`AIMP_SYNC_PINS_SHARED_IDS`** (`pins.c`; por defecto `09de34ae:052a6840`): compartidos por id de entidad (cualquier pid). **Sin eco:** al aplicar un compartido del otro, 2 s sin mandar compartidos propios (la cascada local también desbloquea el mecanismo del otro lado). Tests en `test_pins` ("[compartidos por id y eco]").
- **Corrida 165** (juego cliente, peer host con el evento de la 164): "PINSYNC aplicado … id 09de34ae pid ae7b8899" → panel verde, caminé y pasé al otro lado; el juego no devolvió ningún pin (sin eco).
- **Corrida 166** (juego host, palanca natural con el mando virtual): salen dos eventos `AIMP_EVT_PIN` con id `09de34ae` y pin `052a6840`: `ae7b8899` (atrás) y `b3ca651e` (adelante).
- Pendiente: con dos máquinas; puertas que se vuelven a bloquear por script (el bloqueo no se comparte: solo `true_now_false`).

## 2026-11-21 — Cajas con botín (corrida 167): cada máquina sortea su contenido
- `Archetypes\Gameplay\Container_SCRIPT`: `UI_Icon_1` ("Ⓐ SEARCH"), `UI_Container_1` (id `e10e7b26` en todas las cajas de todos los niveles, y solo ahí: 64 en HAB, 78 en Tech_RnD…) con hasta 3 ítems (`Item1..3_Name/Quantity`), y un `TriggerRandom_1` que **sortea el contenido al cargar** (sus `Random_N` van a `emptied`, `opened`, `container_suspended` del composite): cada máquina puede tener otro botín en la misma caja.
- `UI_Container_1.emptied` (`5d29c014`) → `stop`, oculta y desactiva el ícono y avisa `emptied` afuera: compartido por id, haría que una caja vaciada por uno ya no se pueda abrir en la otra máquina. Candidato: `AIMP_SYNC_PINS_SHARED_IDS=09de34ae:052a6840,e10e7b26:5d29c014`; **no queda por defecto** porque no se pudo ver un `emptied` real.
- Corrida 167 (host, `TP` adonde el host abrió `PackagingBoxLRG_INT_2` en la 119): "Search" → `UI_Container_1` `started` → `closed` → `refreshed`, sin `emptied` y sin pantalla de botín (en esta máquina la caja salió vacía, o el buscar no la vació).
- Pendiente: sincronizar el sorteo (`TriggerRandom` de cada caja: que el cliente use el del host) o compartir `emptied`; junto con `AIMP_SYNC_PICKUP` (ítems sueltos), para que el botín no se pueda juntar dos veces.

## 2026-11-21 — Cajas: el primero que la abre la sortea (corridas 168–169)
- Pedido del usuario: que las dos máquinas vean lo mismo en una caja; si no, que el primero que la abre la sortee y el otro la vea saqueada.
- `Container_SCRIPT` por dentro: `UI_Icon_1.start` → `LogicGate_11` (permite si ya se usó: `UI_Container.start`); la primera vez (`on_disallowed`) → `AllocateGCItemsFromPool_1.trigger` + `BooleanUsed.set_true`. **El contenido sale del pool de ítems del nivel al abrir por primera vez** (`AllocateGCItemsFromPool`, `items` → las 3 ranuras; `on_success` → muestra el botín; `on_failure` → vacía: así salió en la corrida 167). El `TriggerRandom` de la carga solo decide si la caja arranca vacía o suspendida. Cada máquina tiene su pool: copiar los ítems sorteados exigiría ingeniería inversa del pool y de cómo la caja guarda sus ítems.
- **`AIMP_SYNC_PINS_SHARED_MAP`** (`pins.c`): "id:pin>id2:pin2": el disparo natural se manda como el pin2 de la entidad hermana id2 (pid calculado con la cadena de ancestros de la que disparó, cambiando el primer id: `sibling_pid`). Por defecto `AllocateGCItemsFromPool` (`c30b5218`, `on_success` `de4f553f` y `on_failure` `7c9ec1c7`; mismo id en todas las cajas de todos los niveles) → `UI_Container_1.emptied` (`e10e7b26:5d29c014`, sumado a los compartidos por id). Test en `test_pins` ("[mapeo a una hermana]").
- **Corrida 168** (host, abro la caja de la 119 con "Search"): `PINSYNC al cliente: … id e10e7b26 pid ae491409 pin 5d29c014`: el pid calculado es el del `UI_Container` de esa caja en el volcado.
- **Corrida 169** (cliente; el peer manda ese evento a los 20 s, con el jugador lejos): se aplica por el índice (`PIN FIRE ae491409 5d29c014 … por índice`); al llegar a la caja no aparece "Search" y A no hace nada. La tapa se ve cerrada.

## 2026-11-23 — Menú Coop con "Opciones avanzadas" armado desde el mod con Scaleform (corridas 170–174)
- Pedido del usuario (2026-11-21): selector de dificultad + submenú (escala del Alien, humanos y androides, caer y revivir, guardado exigente, inventario y cajas compartidos). Diseño en `DESIGN_DIFFICULTY.md` ("Decisiones del usuario") y `DESIGN_CONFIG_MENU.md`.
- **Evidencia estática (Ghidra, `work/scripts/ghidra/dump.sh`):**
  - `FUN_0082b450` (llamar ActionScript desde el motor): `EnterCriticalSection([0x174A78C]+4)`, `Movie vt+0x6C(GetCurrentThreadId())` (thiscall, ret 4), `heap = Movie vt+0xC0()`, `FUN_00ce5b30(heap)` (`heap+0x14` = hilo actual), `FUN_0081c1a0([pantalla+0x68], …)`.
  - `FUN_0081c1a0`: arma 2 `GFx::Value` de 0x18 (tipo 6 = texto en +8) y llama `[[Value]]+0x18` = Invoke con `(obj=[Value+8], res=NULL, nombre, args, 2, isdobj=(tipo&0x8F)==0xA)`; el release de un valor gestionado es `vt+8(Value*, obj)`.
  - vtable del `ObjectInterface` de AS3 = `0x1485500` (la escribe `FUN_00ecf3f0`): `+0x14` = `FUN_00ee14f0`, que usa el texto "Property '{0}' already exists as a DisplayObject. SetMember aborted." → **SetMember**; `+0x10` `FUN_00ee68a0` (GetMember: interna el nombre con `FUN_00d1c5d0`), `+0x18` `FUN_00ee6ba0` (Invoke). Retornos: GetMember y SetMember `ret 0x10`, Invoke `ret 0x18`, Release (`FUN_00ea60a0`) `ret 8`.
  - GetMember e Invoke leen la VM como `[[[OI+4]+0xC]+0x28]`; `CreateObject` (`FUN_00ee1e60`, `ret 0x10`) usa `[this+0x28]`: el `this` de `CreateObject` es `[[OI+4]+0xC]` (el MovieRoot de AS3).
  - Nombre de la pantalla del menú principal: **`NEW_FRONTEND_MENU`** (`FUN_00813410`, que carga `DATA/UI/NEWFRONTENDMENU.GFX`). `FUN_00810420` busca por nombre en la lista `mgr+0x38`/`+0x3C` (nombre en `pantalla+0x34`).
- **Corrida 170** (menú principal, `safezone`): `gfx_begin` fallaba en silencio. **Corrida 171** (con diagnóstico): `[[OI+4]+0xC]` tiene vtable **`0x14872E8`**, no `0x14872CC` (Ghidra mostraba `0x14872E8` como etiqueta dentro del bloque). `memsrv read 0x14872e8`: entrada `+0xB8` = `0x00EE1E60` (CreateObject) y `+0xBC` = `0x00EE21B0` (CreateArray). Proton carga `AI.exe` en `0x400000`.
- **Corrida 172:** `GFX: pantalla lista` → `MENU: página de Extras encontrada (6 ítems en la raíz)` → `submenú Opciones avanzadas con 6 de 6 opciones (agregado)`. Navegación: `GameMenu.menu.rootPage.items` (Vector: el elemento i se lee con GetMember("i")), ítem de nombre `AI_UI_FRONTEND_EXTRAS` → `.page`; ítems nuevos con `CreateObject("frontend.menu.MenuItemOptionOptionStepper"/"MenuItemOptionCheckBox"/"MenuItemExpandable", …)`, arreglos con `CreateObject("Array")` + Invoke `push`, y `page.addItem`. El botón viejo (`AI_UI_FRONTEND_CREDITS`) queda con `visible = false`.
  - En pantalla (capturas `tmp/screenshots/20261123-1645*` a `-1649*`): "Coop" → "Dificultad del coop ‹ Normal ›" y "Opciones avanzadas"; el submenú muestra las 6 opciones con los selectores y casillas del juego ("On/Off"). Cambiar con DERECHA → `MENU: … (opciones.txt)` y `DIFF: dificultad del coop N aplicada a 5 estructuras`. Con una dificultad fija, las tres que dependen de ella quedan en gris y no cambian (DERECHA no hace nada).
  - Entrar a `safezone` (Continue) y salir con "Quit to Main Menu": la pantalla del menú se recrea y el mod vuelve a armar el submenú; los valores se conservan. Al volver de una partida, el juego abre directo en el menú principal (sin "Press A").
  - Descripciones: entran en un renglón (~75 caracteres); se acortaron y los selectores tienen una por valor (`descriptions`).
- **Corrida 173** (juego cliente, peer host con `--event m40:11:<MenuOptsEvt>`): `MENU: opciones del host: …` → `el menú muestra las opciones del host (bloqueadas)` (todas en gris con los valores del host), `INV: inventario compartido apagado (menú Coop)`, `PINS: cajas compartidas apagadas`. Peer cortado → `se fue el host: vuelven las opciones propias` y se rehabilitan.
- **Corrida 174** (juego host, peer join): al conectarse, `MENU: opciones del coop mandadas al cliente` (evento 11, tipo 2, 24 bytes) + la dificultad de siempre (tipo 1); al cambiar la dificultad en el menú se reenvían las dos.
- `aimp_peer.py --event mT:…`: eventos a T segundos del arranque del peer (en el menú, sin jugador).
- `game_window.sh launch` (pedido del usuario 2026-11-23): anota la ventana con foco, lanza, mueve el juego al workspace de la terminal y devuelve el foco. **El juego corre a 75 fps y el mando virtual anda sin foco**, siempre que el workspace esté visible.

## 2026-11-23 — Humanos y androides en la dificultad del coop (corridas 175–176)
- BML de `DIFFICULTYSETTINGS` (volcados por `cathode-dump`): de Hard a Nightmare, para ANDROID, CIVILIAN, SECURITY_GUARD, RIOT_GUARD y ANDROID_HEAVY solo cambia `damage_dealt_scalar` 1 → 1,25; de Medium a Hard bajan a 0 los modificadores de sentidos (oído −5, vista −0,1/−0,15, linterna −0,3, pasos −0,1/−0,15, armas −0,4/−0,15) y a 1 `suspicious_item_loop` y `damage_received`.
- `FUN_006f8b00` (cargador): `param_3[0x1b]` (+0x6C) = arreglo de punteros, `param_3[0x1c]` (+0x70) = cantidad; bloque de 0x40 reservado con `vt+0xC(0x40, 4)` y defaults 1,0 en +0x24/+0x28/+0x38/+0x3C; orden de los campos verificado (`max_hearing_distance` +0x00 … `suspicious_item_loop_scalar` +0x3C).
- **Corrida 175:** con `+0x68`/`+0x6C` como inicio/fin, el "bloque" del androide salió en `0x00010000`; el mod lo escribió y el juego se colgó a los 0,4 s (el log se cortó). Cerrado con `pkill`. Ahora se valida puntero y valores.
- **Corrida 176:** captura correcta en las 5 estructuras (valores = BML), +2 aplicado a 30 bloques; `memsrv read` del androide de Nightmare (`03a4d7fc`): `10 0.8 0.3 0.3 0.3 0.6 0.6 0.3 0.3 1.953 1 1 3 0 1 1`; con el menú a +0: `0 … 0 1.25 1 1 3 0 1 1` (la base).

## 2026-11-23 — Caer y revivir "Normal": desangrado y levantar en persona (corridas 177–178)
- Decisión del usuario (2026-11-21, DESIGN_DIFFICULTY): Normal = el caído se desangra y el compañero lo levanta en persona; si se desangra, como Difícil (solo terminal); el Alien mata de una. **Duración y tecla: valores provisorios, a confirmar** (`AIMP_COOP_BLEED_S`=90, `AIMP_COOP_REVIVE_KEY`=0x52 'R', `AIMP_COOP_REVIVE_PAD`=0x8000 Y, `AIMP_COOP_REVIVE_HOLD_MS`=3000, `AIMP_COOP_REVIVE_DIST_CM`=200).
- `death.c`: con `menu_opt(OPT_DOWNED) == 0`, al caer manda `COOP_DOWNED` y además `COOP_BLEEDING` (4, segundos en `pos[0]`); aviso a los 30 s del final; al terminar, `COOP_BLED_OUT` (5). El compañero, a menos de 2 m (posición del paquete de red) ve "mantené R para levantar…" y, manteniendo la tecla (`GetAsyncKeyState` resuelto de user32 sin importarla) o el botón (lo que leyó el juego, `g_aimp_pad_buttons`, con el mando virtual o `AIMP_PAD_MONITOR=1`), manda `COOP_REVIVE_HERE` (6): revive donde está, sin teletransporte. Remate del Alien (atacante con `[[chr+0x64]+4] == 1`, en los 3 s alrededor de caer): afuera al instante.
- **Corrida 177** (`safezone`, juego host, peer join; `AIMP_COOP_BLEED_S=40`):
  - el peer cae y avisa que se desangra → `DEATH: el otro se desangra (60 s)` y el aviso "tu compañero cayó. Mantené R a su lado". Con `--replay 0` el peer no sigue al jugador (da vueltas en el origen): no hubo "mantené R" (correcto: lejos);
  - `memsrv KILL 0x2c16b780` → `caer y revivir Normal: se desangra en 40 s`, eventos tipo 7 `01…` y `04…`; el peer manda `06…` a los 5 s → `el compañero me levantó en persona (salud 1000), donde estaba` (misma posición);
  - otra caída sin ayuda: aviso a los 10 s ("COOP: TE DESANGRÁS: QUEDAN 30 S.", captura `tmp/screenshots/20261123-171921-shot.png`) y a los 40 s `se desangró: solo lo revive una terminal o un checkpoint` + evento `05…`;
  - peer nuevo con `--replay 0.2 --offset 1,0,0` (sigue al jugador a 1 m): revive al juego con `COOP_REVIVE` y cae desangrándose; aparece "mantené R para levantar a tu compañero", el mando virtual mantiene Y → `levanté al compañero en persona (3094 ms manteniendo)` y el peer recibe `06…`.
- **Corrida 178** (save `alien`, sin red): corriendo ida y vuelta, el Alien remata a los ~55 s → `remate … (muerte por el Alien)` → `lo remató el Alien: solo lo revive una terminal` (sin desangrado).

## 2026-11-23 — Botín de las cajas: el pool de ítems y un multiplicador (corridas 179–182)
- Pedido del usuario (a futuro, 2026-11-21): investigar el pool de botín (`AllocateGCItemsFromPool`) para un multiplicador de botín y para que las dos máquinas vean lo mismo.
- **Entidades** (RTTI y nombres en `AI.exe`): `AddItemsToGCPool`, `AllocateGCItemsFromPool`, `AllocateGCItemFromPoolBySubset`, `QueryGCItemPool`, `RemoveFromGCItemPool`; tipos (CathodeLib) `f0aec57b` = AllocateGCItemsFromPool. El pool es `[g_root+0xA0]` (lo carga `FUN_005761b0`/`FUN_00576070` con `MOV ECX,[0x16F0C88]; MOV ECX,[ECX+0xA0]`); "global_container_item_pool" lo usan `FUN_005a3f80`/`FUN_005a44c0` (posible guardado/carga del pool).
- **Runtime (corrida 179, `safezone`):** `memsrv F 18520bc37bc5aef0` (id `c30b5218` + tipo) encuentra 32 entidades. **Corrida 181** (save `alien`, traza de pines con detalle): la entidad de la caja tiene **vtable `0x1230448`** y, al dispararle `LogicGate_11.on_disallowed` (hash `e99b26f6`, calculado con el algoritmo de CathodeLib: SHA1 → hex → SHA1; da bien `start` = `830c2104`, `on_success` = `de4f553f`), responde `on_failure` (`7c9ec1c7`) y `0ff02876`.
- **Manejadores** (slot `0x284`, como el arranque de `NPC_WithdrawAlien`):
  - `AllocateGCItemsFromPool` (cajas) = **`FUN_00576070`**: lee un entero (máximo) y el `bias` (`"The bias has to be >= 0.0f"`), toma la lista de ítems (`FUN_00906a70`) y llama a **`FUN_007a4a70`**(lista, bias, máx), que devuelve cuántos puso (≥1 → `on_success`). Recorre las ranuras de la lista (`[*lista+8]` cantidad, `[*lista+0xC]` arreglo); en cada una vacía sortea con `FUN_00794960` (bias; LCG del pool en `+0x5C18`, contador en `+0x55B8`) o, con cantidad fija, directo con **`FUN_00786aa0`** thiscall(pool, salida*, n), `ret 8`; `FUN_00794960` también termina en `FUN_00786aa0` con la misma salida. Salida: `+0` u32 id del ítem, `+6` u16 cantidad; después busca la definición en la lista de `[g_root+0x40]+4` (campo `+0x14` = id) y escribe en la ranura `{definición, u16 cantidad}`. Si la lista tiene 0 ranuras, sale sin sortear.
  - `AllocateGCItemFromPoolBySubset` (un ítem) = `FUN_005761b0` → `FUN_007a4de0` thiscall(pool, ítems, float bias, char forzar, salida*), `ret 0x10`, misma salida; escribe ítem y cantidad en la entidad (`FUN_00906aa0`/`FUN_00906b70`).
  - Primero había tomado `0x12307E0` por la vtable (la búsqueda por bytes caía en el objeto vecino; en estas entidades el id está en `+0x18`): por eso el primer enganche (`FUN_007a4de0`) no se llamaba en las cajas.
- **`mod/src/loot.c`:** engancha `FUN_00786aa0` y `FUN_007a4de0` y escala la cantidad (redondeo al azar; si da 0, ese sorteo falla). Opción **"Botín"** en Opciones avanzadas (x0,5 / x0,75 / Normal / x1,5 / x2; la decide el host); `AIMP_COOP_LOOT_PCT`, `AIMP_TRACE_LOOT`. Con Normal no escribe nada.
- **Sin verificar en el juego:** disparando `LogicGate_11.on_disallowed` de 25 cajas del hospital (y 4 de HAB) no hubo ningún sorteo: la lista de ítems llega vacía (cajas ya saqueadas en estos saves, o la lista depende del contexto del mensaje). Hace falta abrir una caja intacta a mano (instrucciones 8g).
- Para "ver lo mismo en las dos máquinas": con el inventario compartido no hace falta (lo que saca uno lo reciben los dos y la caja le queda saqueada al otro); si algún día se juega sin inventario compartido, el camino sería que el host mande la salida de `FUN_00786aa0` por caja y el cliente la use en vez de sortear.

## 2026-11-23 — Decisiones del usuario sobre el menú y revivir; textos en inglés y español (corridas 183–184)
- Decisiones: R se queda para levantar, pero **solo mirando al compañero, y entonces no recarga**; escalas del Alien y de humanos/androides con **Normal / Difícil / Pesadilla** (Normal = sin cambios respecto de la dificultad de la partida); botín **Normal / Reducido / Escaso**; **todo en inglés o español**.
- **Teclado del juego:** Raw Input (`AI.exe` importa `USER32!GetRawInputData` y `RegisterRawInputDevices`; también `GetAsyncKeyState`). `death.c` reemplaza `GetRawInputData` en la IAT (`hook_iat_name`, nuevo en `hook.c`): mientras el jugador mira de cerca al compañero que se desangra, la pulsación de R le llega al juego como F24 (scancode 0x76); las soltadas pasan siempre. La detección propia usa `GetAsyncKeyState`. Test con una `GetRawInputData` falsa en `test_sync`. Sin probar con un teclado de verdad (las corridas no usan el foco).
- **Mirarlo:** ángulo horizontal entre el yaw del jugador (adelante = (sen, cos)) y el compañero ≤ 35° (`AIMP_COOP_REVIVE_AIM_DEG`), o a menos de 0,4 m.
- **Idioma:** `ui_lang_es()`: la opción "Idioma del mod" (Automático / Español / English, en la página Coop, de cada jugador: no la decide el host) o, en Automático, el del juego, deducido de `AI_UI_FRONTEND_PLAY_GAME` ("Jugar" en `DATA/TEXT/SPANISH/UI.TXT`, "Play Game" en inglés). Traducidos: el menú (tabla de opciones con los dos idiomas), los carteles del menú principal, los avisos de caer y revivir y el del guardado exigente. Al cambiar el idioma, el mod llama a `Menu.refresh()`.
- **Corrida 183** (menú, juego en inglés): en Automático todo en inglés ("Coop difficulty", "Advanced options", "Mod language", "The save's own difficulty, unchanged…"); al pasar a Español, las etiquetas cambian al instante. La descripción del valor recién elegido se tradujo antes del cambio (quedó en inglés): las del idioma ahora son fijas por valor. Escalas y botín con los valores nuevos (Pesadilla, Escaso → `LOOT: botín de las cajas al 50 %`).
- **Corrida 184** (`safezone`, juego host; peer `--replay 0.2 --offset 0,0,-1.2`, delante del jugador): el peer cae desangrándose; el mando gira 73° (`RX`) y mantiene Y 4 s → **no lo levanta**; vuelve a mirarlo y mantiene Y → `levanté al compañero en persona (3095 ms manteniendo; 0 pulsaciones de la tecla no llegaron al juego)`.
- Cuando la ventana anterior es la terminal del mismo workspace, al devolverle el foco Hyprland le saca la pantalla completa al juego (queda en mosaico al lado): sigue visible y corriendo.

## 2026-11-30 — Primera partida de verdad con el amigo (Torrens, partida nueva): sin avatar y sin "usar" remotos
- Montaje: papito host (`mode.sh test safezone`, cfg `mod/dist/aimp-host.cfg`, winmm `36e5539f`); el amigo en join por Tailscale (`100.124.210.65`). Arrancaron una partida nueva: nivel 4 `BSP_Torrens`.
- **Red y saves OK** (`aimp.log` de papito): cliente conectado a los 991 s, 0 perdidos; copia del save en 3,7 s (1873 fragmentos, 0 reenvíos); "guardar juntos" en 1110 s y 1265 s; `SESSION: misma partida` a los 1162 s.
- **No se ven: no hay avatar.** `AIMP_GHOST=3` busca un NPC de tipo `AIMP_GHOST_NPC_TYPE` (6 = INNOCENT) y en el Torrens no hay ninguno: aparecen 3 `CIVILIAN` de **tipo 3** y 1 `ANDROID` de tipo 2 (pedidos de spawn 2–5, 1114–1116 s). Log: `GHOST: no hay NPC de tipo 6 en el nivel (0 NPCs); se reintenta cada 1 s` (se reintenta, pero ninguno es de tipo 6).
- **Los "usar" del amigo no se aplicaron:** con `AIMP_SYNC_USE_ACTOR=1` el uso remoto lo hace el avatar; sin avatar queda `en espera: todavía no hay avatar` y a los 60 s `vencido sin aplicar`. Fueron 5 (`use_names.py` contra `BSP_TORRENS.tsv.gz`): `Bunk_Room_1/Wall_Storage_1/Middle_S_2` y `Upper_S_2_1/Container_SCRIPT_1`, `Terminal_Interaction_1`, `Use_2` y `Canteen/Dining_Kitchen_1/Wall_StorageUnit01/Container_SCRIPT_1`. El container de la pared no es un tipo distinto: es un "usar" como los otros.
- El saqueo sí llegó para los dos del Bunk_Room: `PINSYNC aplicado (eventos 6, 8, 11): id e10e7b26 pin 5d29c014` (`UI_Container.emptied`, por `AIMP_SYNC_PINS_SHARED_MAP`) a los 1292–1294 s, junto con los usos 5 y 10. Para el de la cantina no hubo `emptied`.
- `SESSION: PARTIDAS DISTINTAS` a los 1251 s y 1283 s: falsa alarma. En el Torrens, después de `USE_GetChanged`, el juego cambia la entidad del jugador (`GHOST: cambió el jugador local`, nuevo `THE_PLAYER` en (30,14; 7,62; 10,04)), y el control compara el punto de aparición.
- **Arreglo rápido (sin compilar):** `AIMP_GHOST_NPC_TYPE=3` en los dos `aimp.cfg`, y reiniciar los dos juegos. Riesgo: el avatar es un tripulante del Torrens con la IA bloqueada (puede trabar una escena). **De fondo:** elegir entre varios tipos (6, 3, 4…) y avatar en niveles sin NPC humanos (gran parte del juego): pendiente.
- **Zonas de misión solo del host (lo que vio el usuario con Samuels y con la terminal de "loggearse como Ripley"):** `AIMP_SYNC_PINS=1` manda los `PlayerTriggerBox` (`on_entered`/`on_exited`) y `TriggerVolumeFilter` del host y **bloquea en el cliente** los suyos (`pins.c`, reglas `k_default_rules`). En el Torrens:
  - la terminal `M01_Pt01/USE_SignIn` (pid `7709eaa6`) la habilita `PTB_InteractTutorial` (pid `1da6e1c5`): `on_entered>USE_SignIn.enable_use`, `on_exited>USE_SignIn.disable_use` (`links_out` del volcado). En el cliente solo se habilita mientras el **host** está en esa zona: papito mandó 5 pares entrar/salir de esa caja (1145–1210 s) y usó la terminal a los 1210,8 s;
  - el diálogo de Samuels (androide, tipo 2) lo disparan `PTB_MeetSamuels` (pid `18423f98`) y `PTB_PauseSamuelsDialogue*` (pids `d3e942d8`, `ea563a3f`, `24b22c4b`, `97e7df46`): papito los mandó (1412–1453 s); los del amigo, bloqueados;
  - los tripulantes del Torrens tienen `NPC_Logic`: Taylor, Samuels, Connor y Verlaine. Los 3 de tipo 3 serían Taylor, Connor y Verlaine (hipótesis: falta cruzar los pedidos de spawn con los nombres). Con `AIMP_GHOST_NPC_TYPE=3`, el avatar es uno de ellos (`PTB_MeetTaylor` podría trabarse si es Taylor).
- **Decisión del usuario (2026-11-30):** "si están vivos varios, deben estar todos; si hay uno solo, avanza solo". Hecho en `pins.c` (`AIMP_SYNC_PINS_ZONES=1`, por defecto): los `PlayerTriggerBox` (`on_entered`/`on_exited`) se disparan en las dos máquinas cuando están adentro todos los que cuentan (jugador en el mismo nivel, datos de hace menos de 3 s, no caído según `death.c`). Cada máquina bloquea su disparo natural y anota la presencia por pid; el cliente la manda (`AIMP_EVT_ZONE`, nuevo; **protocolo v3**); el host combina y dispara (inyectado, con la cola de pendientes) y manda `AIMP_EVT_PIN`. Sin compañero que cuente, el natural del host pasa y se manda (como antes). Si alguien deja de contar, se recalculan todas; si vuelve a contar, no. Los `TriggerVolumeFilter` siguen solo del host (filtran personajes: NPCs, Alien, escondites). `test_pins` cubre: espera, entran los dos, sale uno, otro nivel, cae el compañero, cae el host. **Sin probar en el juego.**
- **Avatar:** `AIMP_GHOST_NPC_TYPE` acepta una lista en orden de preferencia (por defecto `6,3`): con eso el Torrens tiene avatar sin cambiar la config. `test_ghost` OK (sigue eligiendo el tipo 6 si hay).
- **Prueba en el juego (corrida 185, Torrens, papito host + `aimp_peer.py --join --level 4 --replay 0.2`, DLL `f7454a57`):**
  - avatar sin `AIMP_GHOST_NPC_TYPE` en la config: `GHOST: candidatos de tipo 3 (de 6,3) por esqueleto: [0]=FEMALENPC [1]=MALE [2]=FEMALENPC; se elige NPCs[0] (mujer)`;
  - `TP` del host a la zona de Samuels (13,15; 7,61; −15,39): `PINSYNC bloqueado (zona: espera a todos los vivos)` en `PTB_MeetSamuels` (18423f98) y `PlayerTriggerBox_2` (8e6efb38) y `ZONA ... espera a todos (el host entró; host adentro, cliente afuera)`. Al bloquear el `on_entered`, tampoco corre su link `fda2ecce.disable` (la zona se apaga sola al entrar), así que la zona sigue activa esperando al otro;
  - a los 45 s el peer manda `AIMP_EVT_ZONE` (entró a 18423f98): `ENTRARON en las dos máquinas (el cliente entró; host adentro, cliente adentro)`, `PINSYNC aplicado (evento 0)` y `PINSYNC al cliente`; enseguida el `disable` de la zona dispara su `on_exited` natural, que pasa igual por las zonas (`SALIERON en las dos máquinas`). El peer recibió los dos;
  - **el diálogo de Samuels arrancó recién ahí** (subtítulo "Well, I don't really need as much sleep as the rest of you…", `tmp/screenshots/20261130-zona-samuels.png`).
- `mod/dist` (2026-11-30): `winmm.dll` `f7454a57…`, `xinput1_3.dll` `9603adba…`, **protocolo v3**: el amigo tiene que actualizar (INSTALAR_CON_CLAUDE, "Actualizar").

## 2026-11-30 — Torrens con el amigo: el briefing de Verlaine no arrancaba porque el avatar era Taylor

Síntoma (usuario): "llegamos al frente de la nave a hablar con Verlaine, pero no triggerea el avance"; "estamos usando el modelo del NPC de Taylor, y no spawneó en la mesa". Tampoco avanzó cuando el amigo se desconectó. Log del host (`aimp.log`, DLL `f7454a57`, sesión de 00:52 a 01:13):
- el avatar era `NPCs[0] = 0x2ade2c60 "Andy"` (tipo 3, `FEMALENPC`; candidatos `[0]=FEMALENPC [1]=MALE [2]=FEMALENPC`): Taylor (los nombres de `Character+0x10` no son los del guion: "Dave", "CV5", "Andy");
- cadena del briefing (volcado `BSP_TORRENS.tsv.gz`, `M01_Pt01`): `PTB_PlayerBriefing` (pid `fdc6e2ea`) `on_entered>LogicCounter_1.Up` / `on_exited>.Down`; la otra entrada del contador es `IDLE_TaylorSamuelsAtMeeting` (`CMD_Idle`, pid `5d8c4d75`) `command_started>LogicCounter_1.Up`; `LogicCounter_1` (pid `91853572`) `on_limit>Convo_3.start` (Verlaine, Taylor, Samuels) y apaga la zona. Al IDLE se llega por `GOTO_Taylor_ToBridge_*` / `GOTO_*_TeleportToBridge`. Qué rama toma Taylor lo decide `Logic_MultiGate_1` con `LastObjectiveCompleted` (orden de los objetivos): `Pin_2>BIND_GoToTaylorBriefing>OUTRO_2.apply_start` (`CMD_PlayAnimation`, pid `c819d166`, marcador `POSM_ToBridgeCentral_1`) `finished>CMD_Idle_4>GOTO_Taylor_ToBridge_1>…`; `Pin_1`/`Pin_3>BIND_TeleportTaylorBriefing>CMD_Idle_1>GOTO_Taylor_TeleportToBridge`;
- a los **1028,031 s** la traza tiene el `apply_start` de `OUTRO_2` (pid `c819d166`, pin `77f04f36`) y en la misma marca de tiempo `GHOST: caminata: bloqueado el comando PLAY_ANIMATION (0x2ade61e0) que la IA le quería dar al avatar (1 bloqueados)`. Después no aparece ningún pin de `GOTO_Taylor_ToBridge_1/_4` ni de `GOTO_Taylor_TeleportToBridge`. `ToBridge_5` (waypoint de Samuels) sí corrió (1059 s) y el IDLE de Samuels se aplicó (1060 s);
- `PTB_PlayerBriefing` sí entró en las dos máquinas (`ENTRARON` a los 1031, 1053, 1085 y 1104 s) y el contador recibió los `Up`/`Down`: **las zonas de todos los vivos no eran la causa**; faltaba el `Up` de Taylor.

Era el filtro de `SwitchCommand` del avatar (`AIMP_GHOST_WALK_BLOCK=1`): desde la corrida 28 la orden va al controlador de scripts (`+0x3570`), así que lo que bloquea ahí son comandos de los scripts del nivel, no de la IA (en esta sesión, 1 solo bloqueo en ~470 s de avatar: el `OUTRO_2`).

**Arreglo (pedido del usuario: "que no se bloquee"), `AIMP_GHOST_SCRIPT_RELEASE=1` por defecto (`ghost.c`):** el filtro deja pasar el comando de script y anota el NPC; en el frame siguiente el thread principal lo suelta (no más órdenes ni títere, visible si estaba oculto por el caído, los bits 8 de `+0x2E8`/`+0x2EA` como estaban antes del mod) y no lo vuelve a elegir en ese nivel (lista que se vacía al cambiar el jugador local: nivel nuevo o recarga); se busca otro candidato a 1 s. No se lo teletransporta a donde estaba (corrida 29: teletransportar durante un `PLAY_ANIMATION` lo hace caer del piso): el script lo lleva desde donde lo dejó el avatar. En el controlador de tareas (`AIMP_GHOST_WALK_CTRL=0x3820`) se sigue bloqueando. `test_walk`: el GOTO del script pasa, el NPC soltado no recibe órdenes ni teletransportes aunque el otro se aleje, invencibilidad restaurada, el avatar pasa a otro NPC del mismo tipo y no al soltado. **Sin probar en el juego.** Riesgo: en el Torrens los tres de tipo 3 son tripulantes; después de Taylor el avatar pasa a la otra `FEMALENPC` (probablemente Verlaine), que también se suelta si un script le da un comando.

**Zonas: alcanza con que pasen todos (`pins.c`).** En el mismo log, las zonas de luces del pasillo (`ENVIRONMENT_Torrens_1/PlayerTriggerBox_1/_2/_8`, pids `93876128`, `c7ededc3`, `62dbb8ab`: `on_entered>…lgt_all_ON`) quedaron en "espera a todos" y nunca se dispararon: el host y el cliente pasaron con 4–5 s de diferencia y nunca estuvieron adentro a la vez. Ahora la zona entra cuando pasaron todos los que cuentan (el que entra queda anotado aunque salga; en el log, "host pasó") y, ya disparada, sale cuando no queda nadie adentro (antes salía en cuanto salía uno). Con alguien caído o fuera del nivel, igual que antes. `test_pins` cubre los dos casos nuevos (sale uno con el otro adentro: sigue adentro; pasan en momentos distintos: entra al pasar el segundo). **Sin probar en el juego.**

- Partida del Torrens con el amigo guardada en `saves/torrens-coop.tar.gz` (01:29; último checkpoint del juego 00:22, `CHSV01`, anterior al bloqueo de Taylor de las 01:09: al recargar, el script le vuelve a dar la orden).
- `mod/dist` (2026-11-30, commit `e6e01a5`): `winmm.dll` `31fb79ff…`, `xinput1_3.dll` `664ff3ac…`; mismo protocolo (v3). Hace falta en **las dos** máquinas: cada una tiene su avatar (Taylor) y su contador.

## 2026-11-30 (02:00) — Torrens → aeropuerto con el amigo: lo que funcionó y lo que no (DLL `31fb79ff`)

- **Briefing de Verlaine: anduvo.** `AIMP_GHOST_SCRIPT_RELEASE` soltó a Taylor a los 547,0 s (`PLAY_ANIMATION`: el `OUTRO_2`), a Verlaine a los 548,9 s (`IDLE`) y el avatar quedó en Connor (`MALE`). Llegaron al final del Torrens y al aeropuerto (`HAB_Airport`, nivel 8); ahí el avatar fue `scared_civvie_03` (tipo 6).
- **Bajón de fps en el aeropuerto: era el mod.** fps por ventana de 30 s contra disparos de pines: 15.000–22.000/s → 39–50 fps; ~2.300/s → 135–144. En el aeropuerto ~400 entidades disparan `8fecea29` en cada frame (247 veces en 5 s cada una). El hook (`note()` en `pins.c`) hacía ~25 `mem_read` por disparo (vtable, índice, ctx → handle → padre, id y tipo, `path_id` subiendo por los composites, mensaje y flags), y cada `mem_read` es un `ReadProcessMemory`. Micro-prueba en `test_pins` (20.000 disparos, entidad con 6 composites padre): **39,73 µs por disparo con el Wine de Proton 9.0** (`.../Proton 9.0 (Beta)/files/bin/wine`, prefix aparte en `tmp/aimp-tests/proton9prefix`) y 4,6 µs con el Wine 11.23 del sistema: ~800 ms por segundo a 20.000/s. **Arreglo:** el pin y `*ctx` se leen directo (decompilado de `FUN_008be0d0`: hace `*param_1` y `handle+0xC` al entrar, sin chequear), la identidad (vtable, índice, padre, id, tipo, pid y profundidad) se cachea en la `PKey` de (entidad, pin) mientras `*ctx` sea el mismo handle, y el mensaje se lee solo si hace falta (mandar, bloquear, zona, log o plantilla, esta como mucho 3 veces por clave). Ahora **0,31 µs por disparo con Proton 9** (0,15 con Wine 11). En el Windows del amigo `ReadProcessMemory` es una llamada al kernel: también pesaba.
- **El juego se cayó a los 1284 s** (`EXCEPCIÓN 0xc0000005 en AI.exe+0x286604`, escritura en `0x00000190`): a los 1282,96 s un script le dio un `GOTO` a la civil del avatar, se la soltó y el avatar nuevo fue **`crowbar_corpse`** (`NPCs[0]`, esqueleto ilegible: `[0]=?` en la lista), el cadáver de la palanca; 28 ms después de su primer `MOVE_TOWARDS`, la excepción. En ningún log del juego se había elegido antes un candidato `?`. **Arreglo:** solo sirven de avatar los NPC con esqueleto legible y salud > 0 (`Character+0x33C`); los descartados se avisan en la línea de candidatos.
- **Zonas, decisión nueva del usuario:** "mejor que el primero que llegue o interactúe con algo lo triggeree". Un NPC del aeropuerto que tenía que pasar corriendo se quedaba quieto hasta que llegaban los dos, y al amigo la vent `Iris_1/vent_y_2` (pid `099118ed`) no se le habilitaba hasta que se acercaba el host. `AIMP_SYNC_PINS_ZONES=1` (por defecto) = la dispara el primero que entra, en las dos máquinas, y sale cuando no queda nadie adentro; `2` = cuando pasaron todos; `0` = solo el host. El cliente sigue bloqueando su disparo natural y se lo avisa al host, que es el que dispara (así no se dispara dos veces). `test_pins` cubre los dos modos.
- **"Usar" del amigo que en el host no hacen efecto** (`use_names.py` sobre el log; el script no reconoce las líneas `SYNC: aplicando uso remoto`, hay que adaptarlas): el generador `Entrance_Area_Section_1/Wall_Generator01/Use_PowerGenerator` (remoto a los 1064,7 s; el host lo tuvo que usar a los 1157,6 s), la terminal `Entrance_Area_Section_1/Terminal_Interaction_1` (remoto 1077,1 s; host 1273,2 s) y la radio `Entrance_Area_Section_1/Boombox_1/Use_1` (remoto 1049,9 s: no se prendió ni se escuchó). En el host los aplicó el avatar (RPC 0x26 con el avatar de personaje) sin efecto: el generador es una interacción de la jugadora en primera persona (`CAGEAnimation` `Pushbutton`, `ButtonMashPrompt`, `VariableThePlayer`; `Pushbutton.animation_finished>complete.complete`, `power_on>…unlock`). **Siguiente:** compartir el resultado y no el "usar": ver en la traza qué pines del composite disparan al terminar (`complete`, `IsComplete.set_true`, `power_on`) y sumarlos a `AIMP_SYNC_PINS_SHARED_IDS` (por id de entidad, como `Door_Mechanism/IsLocked`), uno por arquetipo (`Wall_Generator01`, `Terminal_Interaction`, `Boombox`).
- **Medikit duplicado:** el amigo fabricó un `small_medikit` (1116–1118 s: `sharp_blade`, `gel`, `adhesive` −1, `scrap` −10, `small_medikit` +1 en el host por el inventario compartido) y lo tenía en la mano; el host lo consumió (1142,8 s: `INV: local: ítem 0x09e770e9 -1`) y el −1 llegó al amigo, pero como lo tenía equipado lo pudo usar igual: un medikit, dos curaciones. **Siguiente:** cuando llega un consumo remoto de un ítem que el jugador local tiene en la mano y la cantidad queda en 0, guardarlo/sacarlo de la mano (falta encontrar el ítem equipado y cómo lo guarda el juego: hallazgos 14 y 21).
- **A futuro (pedido del usuario): un modelo fijo para el otro jugador**, que no se pise con los NPC de la historia y tenga animaciones propias (hoy el avatar toma un NPC del nivel). Ya se sabe (hallazgo 12, parte 2; memoria "avatar responsivo") que clonar personajes hace caer el juego y que la `THE_PLAYER` clonada es invisible (sin modelo de tercera persona). Caminos: hacer aparecer un NPC propio con un pedido de spawn de NPC (`AIMP_GHOST_FEMALE_SPAWN` ya reinyecta disparadores de NPC del nivel) que no esté en ningún script; o buscar cómo el juego arma los personajes de las cinemáticas (Amanda en tercera persona) para tener su modelo.
- `mod/dist` (commit `63ee729`): `winmm.dll` `e96b30ee…`, `xinput1_3.dll` `92b9ebe9…`; mismo protocolo (v3).
- **Prueba en el juego (corrida 186, DLL `e96b30ee`, commit `63ee729`)**, partida del aeropuerto (`saves/airport-coop.tar.gz`), papito host + `aimp_peer.py --join 127.0.0.1:47811 --level 8 --replay 0.2`, juego en el workspace 10 (monitor HDMI-A-1 de 75 Hz): carga sin excepciones; en la llegada al aeropuerto el juego dispara **~32.000 pines/s** (160.000 cada 5 s, más que en la partida con el amigo) y anda a **75 fps clavados** (Run 13,1 ms = el vsync del monitor), contra 39–50 fps con 15.000–22.000/s y la DLL anterior en el monitor de 144 Hz. Avatar: `[0]=MALE [2]=MALE [4]=FEMALENPC; se elige NPCs[4]` (`scared_civvie_03`). La partida no cambió (último guardado 01:44:59, anterior a la copia y a la prueba). Log en `tmp/aimp-prueba-63ee729.log`.

## 2026-11-30 (02:50) — Generador, terminal y radio: se comparte el resultado (corrida 187, DLL `1f38944b`, commit `c3617a8`)

Pedido del usuario: "que uno solo pueda avanzarlo". Lo que hay que compartir, sacado de la traza de la partida del aeropuerto (`tmp/aimp-airport-coop.log`) y del volcado (`HAB_AIRPORT.tsv.gz`; nombres de pines con el hash de CathodeLib, `female_spawns.py: shortguid`):
- **Generador** (`AYZ\Controls\Wall_Generator`, tipo `a493a82b`): al terminar la animación `Pushbutton` el composite dispara `complete` (`80170d7d`; 1166,848 s, pid `8c77921d`) y en el mismo instante lo repite el `PROXY` de `M04_Pt01` (`b276a301`), que sigue con `LogicDelay_142` → `power_on`/`light_switch_on` de la terminal, etc. **La terminal no le andaba al host porque en su máquina el generador estaba apagado.**
- **Terminal**: las opciones son entidades `TerminalContent` (tipo `ff945a1e`) con `selected` (`ec54919a`) enganchado a la acción (`power_on: selected>LogicOnce_15.trigger, selected>pillbox.cancel`). En la partida: 1278,779 s `selected` (2 links) → `LogicOnce_15.on_success` → `lights_on`, `ClearSubObjective_1`, música `PowerUpReception`, energía de `Door_Shopping_Wide_3/4/5`. `cancel`/`cancelled`/`closed` (`7008e988`/`d0e77772`/`42ea7e45`) son salir de la terminal.
- **Radio** (`AYZ\_Props_\Dynamic\Habitation\Boombox`): `Use_1.used>IsOn.trigger`; `IsOn` (LogicGate, id `47dc65c3`, el mismo en los 15 Boombox de 10 niveles y en nada más) sale por `on_allowed` (`2bff4de1`: apaga) u `on_disallowed` (`e99b26f6`: prende sonido, luz y el ítem sospechoso para los NPC).
- El "usar" genérico (`Archetypes\Gameplay\Use.used`, `06d322fb`) **no** se puede compartir: en el generador arrancaría la animación en primera persona en la otra máquina.

**Hecho:** `AIMP_SYNC_PINS_SHARED_TYPES` (nuevo; `a493a82b:80170d7d`, `ff945a1e:ec54919a`) y la radio en `AIMP_SYNC_PINS_SHARED_IDS`. Los `PROXY` no se mandan (vtable rva `0xF1271C`: los 88 disparos de PROXY de la traza y solo ellos), si no la misión recibiría el `complete` dos veces. Tres arreglos que salieron de la prueba:
1. **Composites:** el índice dejaba sin `EntityInterface` a los `CompositeInstance` (`PINSYNC pendiente ... sin subobjeto EntityInterface`): su vtable (`fe196c`, objeto completo `+0x1C`) tiene en `+0x394` **`FUN_00965920`** (leído en runtime con memsrv; decompilado: reparte el pin a la lista interna del composite, `FUN_00924110` + `FUN_00930490`, y llama a `FUN_008be0d0`; las trazas de composites dicen "desde `5659b0`", adentro de esa función). Ahora el índice los acepta y la inyección llama por la vtable.
2. **Opciones de terminal:** el `selected` inyectado salía con `links 0` la primera vez (la entidad todavía no tenía los links armados: índice `0xFFFFFF`; después del primer disparo, 2 destinos) y aun con los links no llegaba a `LogicOnce_15`, que el motor entrega en diferido (en la partida, "desde `4bd944`"). Con los slots de contexto y mensaje en el heap (antes en el stack de `inject`) y, sin plantilla, el mensaje con la clase `6575ca9b` en `+0` (los 1313 mensajes volcados la tienen) y el handle de la entidad en `+8`, **el primer `selected` ya dispara la cadena entera** (106,13 s: `LogicOnce_15.on_success`, `lights_on`, `ClearSubObjective_1`, `PowerUpReception`, `Door_Shopping_Wide_3/4/5`); el segundo da `on_failure` (una sola vez).
3. **Cola de pendientes:** era estricta en orden y el generador trabado frenó 60 s a los otros dos; ahora un pendiente frena como mucho 2 s.

Verificado en el juego (papito host con la partida del aeropuerto, `aimp_peer.py` de cliente mandando los eventos con `--event T:2:<pid pin tipo id flags>`): generador → `PROXY` de la misión; terminal → lo de arriba; radio → `Sound_Radio_Emitter` arranca, luz del modelo, `IsOn` verdadero, `NPC_SuspiciousItem`. Falta: el sentido contrario con dos máquinas (que el envío natural salga; `test_pins` lo cubre) y otras terminales y generadores de otros niveles (mismos tipos). La partida del amigo no cambió (último guardado 01:44:59). Logs: `tmp/aimp-prueba-187{a,b,c}.log`.
- Herramientas: en zsh, `$VAR` sin comillas no se parte en palabras (los `--event` de una variable llegaron como un solo argumento); `pkill -f`/`pgrep -f` con un patrón que está en la propia línea de comando mata al shell (usar `pgrep -x python3` y mirar `/proc/<pid>/cmdline`).

## 2026-11-30 (03:10) — Medikit duplicado: guardar lo que hay en la mano (commit `b31e1b8`, DLL `16b06646`)

- Corrida 188 (partida del aeropuerto, memsrv): los consumibles no tienen instancia en el slot (`small_medikit`: `+4 = 0`, agregado con `FUN_0079bb20` por `CALL`); las armas sí (hallazgo 21, `weapons.c: held`). No se pudo poner un medikit en la mano: la partida arranca con la jugadora en el traje (esclusa del aeropuerto), `hyprctl send_shortcut` de la tecla `6` (`select_item_1`) no le llega al juego (lee el teclado por raw input) y la cruceta del mando virtual no cambió el equipo.
- **Arreglo:** cuando un consumo del otro deja en 0 un ítem de categoría `Health` u `Holdable` (`def+0x30`; hallazgo 21: medikit, arrojables), si en la mano hay algo (`equipo+0x1510`) que no es un arma del inventario, se guarda con `FUN_007c3980` (`weapons_put_away_consumable`; la función ahora se resuelve aunque `AIMP_SYNC_WEAPONS` esté apagado). Puede guardar el detector de movimiento si era eso lo que había en la mano. Línea `WEAPONS: el otro gastó el último ...` con el equipo, el índice y la instancia: **falta verlo en una partida** (que el medikit en la mano use `equipo+0x1510`).

## 2026-11-30 (03:30) — Volúmenes de jugadora por el primero que llega (corrida 189, commit `8593fdf`, DLL `ba75a394`)

- Pedido del usuario: "las interacciones con npcs y todo también quiero que las triggeree el primero en llegar". Los `TriggerVolumeFilter` (`f86133d4`) eran solo del host (el cliente bloqueaba los suyos). En los 20 volcados hay 8713 volúmenes pero solo **163 ids distintos** (están en arquetipos): **67 exigen a la jugadora** (`FilterIsAPlayer`, o un `FilterAnd` con una rama que lo exige; `FilterOr` solo si todas; `FilterNot` no; ningún id aparece con filtros distintos). Tabla en `mod/src/tvf_player.h`, generada por `work/scripts/gen_tvf_player.py`. Esos van por las zonas (`on_event_entered` `98678b2b` / `on_event_exited` `4dace76a`); los de NPCs o del Alien siguen siendo del host, porque su mensaje lleva el personaje que entró (la radio: `on_event_entered>NPC_SuspiciousItem.enter`) y reinyectado con una plantilla sería otro.
- El `triggered` (`0ff02876`) de los volúmenes no tiene links en ninguno de los 8713: salió de las reglas (era la mayor parte del tráfico de `PINSYNC al cliente`).
- Modo 1: si el host es el primero que entra (o el último que sale) su disparo natural **pasa tal cual**, con su mensaje (antes se bloqueaba y se reinyectaba con una plantilla); se manda al cliente. Línea `ZONA pid ...: ENTRÓ EL PRIMERO en las dos máquinas, natural del host`.
- Corrida 189 (aeropuerto, peer de cliente, la jugadora camina 12 s): el sensor de la puerta `Door_SML02/.../Door_Mechanism_Front/TriggerVolumeFilter_1` (id `34d4e394`, en la tabla) entró y salió con el natural del host y se mandó; los volúmenes de NPC (`d1e7c9c5`) como antes; sin `triggered` en la red; sin excepciones, 75 fps (vsync). Partida intacta.

## 2026-11-30 (03:40) — Pausa compartida (corrida 190; commit `61fac77`, DLL `f811817f`)

- Pedido del usuario: "al pausar el juego mi flujo de conversación se atrasaba con respecto al juego de mi amigo (en mi juego los NPC no hablan por la pausa y en el de él sí)".
- **Corrida 190** (memsrv, partida del aeropuerto): la palabra de pausa es `*[0x016F194C]` en `+0` (`+4` es una copia; el hallazgo 04 hablaba de `+4 & 0x179FF`): jugando `0`, con el menú de pausa (START) `0x401` y el contador de frames congelado (993), al volver (B) `0`. Estático: `FUN_00790000` (al empezar cada frame) atiende pedidos en el byte `+0xD`: bit 0 → `+0 |= 0x401`; bit 1 → `+0 &= ~0x8401` (`0x8000` es otra causa de pausa). **Escribir `+0xD = 1` pausó** (desenfoque, sin menú: `tmp/screenshots/20261130-032939-pausa-pedido.png`) y **`+0xD = 2` reanudó**. `DAT_016F0DDA` es otro pedido de tres estados que no se usó.
- **Hecho** (`pause.c`, `AIMP_COOP_PAUSE=1` por defecto con red, evento nuevo `AIMP_EVT_PAUSE` = 13): si la pausa local (`0x401`) no la puso el mod, se le avisa al compañero (y cada 2 s mientras dure); mientras el compañero esté en pausa con datos de hace menos de 3 s, se pide la pausa (aviso "Tu compañero puso pausa") y, si el jugador sale con el menú, se vuelve a pedir; cuando el compañero vuelve, se reanuda. Si los dos pausan, siguen hasta que salen los dos. Fuera de un nivel no hace nada (y suelta la pausa del mod). `test_sync` cubre todo eso.
- **Sin probar en el juego:** la corrida 191 no pasó del arranque porque el workspace 10 quedó oculto (el usuario puso el 9 en el monitor HDMI) y con la ventana oculta el juego no avanza (0 % de CPU, sin pasar de los videos). Falta: que la pausa del otro congele y que el aviso se vea con el juego en pausa.

## 2026-11-30 (03:50) — Modelo fijo para el otro jugador: por dónde seguir (estático)

Pedido del usuario: "investigar lo de los modelos 3D para tener uno fijo en el jugador, que no se pise con otros NPC, y que tenga animaciones". Hoy el avatar toma un NPC del nivel (hoy mismo: Taylor, Verlaine y un cadáver; ver arriba).
- Lo que ya se sabe (hallazgo 12, parte 2): un personaje se crea por `SpawnCharacter` (`0x7D3B50`) → `RequestCharacter` (`0x7D0470`) → `FinishSpawning`. Clonar el pedido del jugador hace caer el juego (corrida 6) y la `THE_PLAYER` clonada no tiene modelo de tercera persona; clonar un pedido con una **clave nueva** (64) cae en `RequestCharacter` → `FUN_006ad740`, porque el recurso que se busca por esa clave es nulo (`FUN_00a2bc70` lo usa sin chequear).
- Decompilado de hoy: `RequestCharacter` saca un `Character` libre de un pool circular (`DAT_016f334c`, índice `DAT_016f3354 % DAT_016f3350`; si el slot está vacío devuelve nulo), le copia el nombre (`+0x10`, o `"Character: %d"`) y arma el modelo con `FUN_006ad740`, que pide el recurso por la interfaz de `FUN_00a2adc0()` (`vf+0xC`) y crea 8 componentes (`+0x210..+0x22C`). O sea: hacen falta **un slot libre en el pool** y **el recurso de la clave** ya cargado.
- **Experimento propuesto** (corrida en el juego, workspace 10 visible): pedir por `SpawnCharacter` un personaje con la **clave de un NPC que ya existe** (su recurso está cargado), en un lugar fuera de la vista, con la definición `INNOCENT` y sin composite de script (que ningún script lo maneje). Si aparece: es el avatar propio (se puede preferir el esqueleto `FEMALENPC` eligiendo la clave de una mujer). Mirar antes cuántos slots tiene el pool (`DAT_016f3350`) y cuántos hay libres, para no dejar al nivel sin lugar para sus NPC.
- Para que tenga animaciones propias (correr, agacharse) ya hay piezas: `MOVE_TOWARDS` en el controlador de scripts, `PLAY_ANIMATION` de poses (hallazgo 20).

## 2026-11-30 (13:20) — Pausa compartida verificada en el juego (corrida 192, DLL `4b77a253`)

- Montaje: `mode.sh test airport-coop` con la cfg de host de `mod/dist` + memsrv y mando virtual; juego en el workspace 10 (HDMI, 75 Hz); `aimp_peer.py --join 127.0.0.1:47811 --level 8 --replay 0.2 --event 20:13:01000000 --event 30:13:00000000 --record-events`.
- **Pausa del compañero:** a los 95,68 s (20 s después de aparecer la jugadora) `PAUSA: el compañero puso pausa (pedido +0xD |= 1)`; el juego se congela con el desenfoque y el aviso **"YOUR PARTNER PAUSED THE GAME"** (`tmp/screenshots/20261130-192-pausa-remota.png`; el aviso se ve con el juego en pausa). El contador de simulación que recibe el peer (`sim`) quedó en 1402 de los 35,5 s a los 45,5 s del peer: 10 s exactos. A los 105,67 s `el compañero volvió: se reanuda (pedido +0xD |= 2)`.
- **Pausa local:** START del mando virtual a los 115,70 s → `pausa local (palabra 0x00000401): se le avisa al compañero`; el peer recibió `tipo 13` = `01000000` a los 40,04 s, 42,05, 44,05 y 46,05 (cada 2 s) y `00000000` a los 47,04 s al salir con B (122,69 s). Menú de pausa normal (`20261130-192-start-host.png`).
- La palabra de pausa jugando vale `0x00000008` al principio (otro bit, no es pausa) y `0` después: el mod solo mira `0x401`.
- **Limitación (corrida 192b):** con la pausa del compañero puesta, START no abre el menú de pausa propio (el juego lo ignora mientras está en pausa): el que no pausó no puede entrar a su menú hasta que el otro vuelva. Menor; no se toca.
- Logs: `tmp/aimp-192.log`, `tmp/peer192.log`, `tmp/peer192b.log`.

## 2026-11-30 (13:25) — Modelo propio para el avatar: el clon de un civil se ve (corrida 193)

- Cfg: `AIMP_NET=host`, `AIMP_GHOST=1`, `AIMP_GHOST_CLONE_AUTH=1`, `AIMP_GHOST_FROM_TYPE=6` (commit `c15be57`), partida del aeropuerto, peer con `--replay 0.2 --offset=-2.17,0,-1.25`.
- A los 71,57 s (8 s después de aparecer la jugadora) se clonó el **pedido de autoridad** de `scared_civvie_02` (clave 4 → 64, id `1c3460b3f932d4d5` → `1c3460b341494d50`, `+0x4C = 0`, `+0x48 = 0x4149`): el juego lo pasó solo por `SpawnCharacter` (71,61 s, `clave 64/0 tipo 6`) y a los 71,62 s **apareció `NPCs[5] = "Character: 6"`** (tipo 6, sin controlador de jugador). Invencible, teletransportado cada frame al compañero. **Sin excepciones** en 90 s.
- **Se ve**, con el modelo completo del civil: `tmp/screenshots/20261130-193-hall.png` (la cara, de cerca) y `20261130-193-hall2.png` (los tres civiles y el clon, el del centro, igual a `scared_civvie_02`). Para verlo hubo que sacar a la jugadora de la esclusa (`memsrv TP -89.19 15.78 27.86`): en la esclusa el clon quedaba detrás de la pared.
- Personajes después: `scared_civvie_01` (mujer), `crowbar_corpse`, `scared_civvie_03`, `scared_civvie_02`, `AXEL`, `Character: 6`. El pedido 2 (`CUTSCENE`, tipo 6) es el del cadáver.
- El nombre sale vacío en el pedido (`""`): `RequestCharacter` le pone `"Character: %d"`. `+0x48` del pedido original es 0.
- **Mapa de claves** (asm de `SpawnCharacter`, `0x7d3b89`–`0x7d3b96`: `lea ebp,[ebx+0x22c]`, `lea ecx,[ebp+0x4140]`, `call 0x7b1760`): `FUN_007b1760` es un mapa ordenado (clave, índice de bloque) con la cantidad en `interfaz+0x436C` y los pares desde `+0x4370`; una clave nueva toma el índice que sigue al último par **sin chequear el límite** (36 bloques de 0x1D0 entre `+0x22C` y `+0x436C`). Cada clon ocupa un lugar; con 36 se corrompería memoria.
- `do_spawn_auth` leía las plazas de jugador en `this+0x34` y salía basura (`0xcdcdcdcd`): en `SpawnCharacter` es `**(this+0x30)` (`+0xAC0`/`+0xAC4`); la nota de la corrida 41 era relativa al CharacterManager. Solo afecta al log del clon de la jugadora.

**Hecho: `AIMP_GHOST_OWN=1` (modo 3; `ghost.c`, `test_own`).** El avatar pasa a ser un clon propio en vez de un NPC del nivel:
- se crea recién cuando el compañero está en el mismo nivel (datos de hace menos de 3 s); mientras tanto no se toma ningún NPC;
- se clona el pedido de autoridad (anillo de los últimos 32) de un NPC **cargado y vivo** (esqueleto y salud; no `CUTSCENE`) de `AIMP_GHOST_NPC_TYPE`, mujer si hay; misma vía que la corrida 193 pero con `+0x48`/`+0x4C` como estaban (0);
- clave: la menor libre desde `0x40` según el mapa; solo si después quedan `AIMP_GHOST_OWN_RESERVE` (8) lugares libres para el nivel;
- el clon pasa por la caminata y el títere como cualquier avatar (invencible, `MOVE_TOWARDS`, poses);
- si el compañero se va del nivel o deja de mandar datos: oculto (`NPC_SetInvisible`) y quieto; al volver, visible y desde cero;
- si no se puede (sin pedido, sin lugar, no aparece en 5 s, o lo toma un script): un NPC del nivel como antes.

## 2026-11-30 (13:50) — Avatar propio en el juego (corrida 194, DLL `89cfdd1b`)

- Cfg de host de `mod/dist` + `AIMP_GHOST_OWN=1`, partida del aeropuerto, juego en el ws 10. Sin compañero: `GHOST: avatar propio: se crea cuando el compañero esté en este nivel` y ningún NPC del nivel se tocó.
- Con el peer (`--replay 0.2 --offset=-2.17,0,-1.25`) a los 410,36 s: `se clona el pedido de NPCs[4] "scared_civvie_03" (tipo 6, FEMALENPC) con la clave 64 (antes 3; mapa: 6 de 36 [1,2,3,4,5,6])`; `SpawnCharacter` a los 410,40 s y `apareció el avatar propio: NPCs[5] "Character: 6"` a los 410,41 s; invencible. Se ve (la mujer del centro en `tmp/screenshots/20261130-194-propio.png`; la original, a la izquierda).
- Camina con el títere: la jugadora retrocede 4 s y el avatar va a 1,33 m/s (el otro 1,41), girado hacia donde va (`20261130-194-camina.png`, de frente a la cámara).
- Peer cortado: a los ~3 s `oculto: el compañero no está en el nivel (NPC_SetInvisible, +0x2D9 = 1)` y quieto; peer de vuelta: `visible` y `volvió el compañero` (`20261130-194-oculto-visible.png`: arriba sin ella, abajo de vuelta).
- **Salir al menú y continuar:** en el menú el mapa de claves de la interfaz tiene **cantidad 0** (memsrv): el juego libera todos los personajes con `FUN_007d0860(clave)` (decompilado: suelta el personaje del bloque `+0x160`, el recurso `+0x164`, `FUN_007b1b50` saca la clave del mapa y devuelve el índice al final, y reinicia el bloque). Al volver: claves 7–12 para los del nivel y el clon otra vez con la **64** (`Character: 13`). Sin excepciones; 75 fps (vsync).
- El constructor del arreglo de bloques (`0x7cbee0`) arma 36 (`push 0x24`, `push 0x1d0`), pone la cantidad en 0 y llena los índices libres: el límite de 36 es real.
- **`AIMP_GHOST_OWN=1` pasa a ser el valor por defecto** (con `AIMP_GHOST=3`); `test_walk` lo apaga (prueba los NPC del nivel). `mod/dist`: `winmm.dll` `ae1d252d…`, `xinput1_3.dll` `e23b235d…`; mismo protocolo (v3). Log: `tmp/aimp-194.log`.

## 2026-11-30 (14:00) — Medikit en la mano: el mando virtual no saca ítems (corrida 196)

- Montaje: cfg de host + `AIMP_TRACE_INV=1`; el peer le da un `small_medikit` por el inventario compartido (`--event 5:6:01000000e970e70901000000`: `n=1`, guid `0x09e770e9`, `+1`) y después lo gasta (`...ffffffff`). Estado del equipo con memsrv (`tmp/eq.py`: `Character+0x1100` → equipo, `+0x150C` índice, `+0x1510` en la mano).
- **`safezone`:** el avatar propio fue un clon de "Dave" (no hay mujeres). Con el mando virtual: arriba/abajo/derecha no cambian nada; **izquierda** cambia el índice (0 → 1) pero no saca nada (en ese lugar no se puede); **RB** saca el detector de movimiento mientras se mantiene; **BACK** abre el mapa (LB/RB, pestañas); LB e Y, nada.
- **`alien`** (hospital, misión 6; "Load Game → Load Current Save"): tampoco saca armas ni ítems con la cruceta. Ahí no hay civiles: `avatar propio: no hay ningún NPC cargado y vivo de tipo 6,3...` y tampoco hay NPC del nivel (como antes).
- **Lo que sí se probó:** con el detector en la mano (RB, índice 6, instancia `0x2b760dd8`, `+0x1510 = 1`), el `−1` del último medikit (`INV: remoto: small_medikit -1: 1 -> 0`) disparó `WEAPONS: el otro gastó el último small_medikit y en la mano hay algo que no es un arma del inventario (equipo 0x3face960, índice 6, instancia 0x2b760dd8): se guarda (FUN_007c3980)`, sin excepciones. Con RB sostenido el juego lo vuelve a sacar; al soltar, índice 1 y nada en la mano. El caso del medikit en la mano sigue sin verse: **lo tiene que probar una persona** (teclado `6`/`select_item_1`, o la rueda del mando).
- Tabla de acciones del juego en `0x164F198` (nombre, id): `select_weapon_1..5` = 0x13–0x17, `prev/next_weapon` 0x18/0x19, `select_motion_tracker` 0x1C, `select_torch` 0x1D, `select_item_1..6` = 0x1F–0x24, `hud_menu` 0x26. Para equipar sin teclado habría que encontrar quién consume esas acciones.
- Logs: `tmp/aimp-196.log` (safezone), `tmp/aimp-196b.log` (hospital).

## 2026-11-30 (14:15) — Huella de la partida sin falsas alarmas (`session.c`)

- En el `aimp.log` de la partida con el amigo hubo dos `SESSION: PARTIDAS DISTINTAS` falsos: a los 702 s el amigo terminó de cargar el aeropuerto (nivel 8) con papito todavía en el Torrens (nivel 4), y a los 763 s papito recargó y su huella nueva se comparó con la vieja del amigo, que mandó la suya 0,7 s después (`misma partida (nivel 8, aparición a 0.20 m)`). Además, la nota de la primera partida: en el Torrens `USE_GetChanged` (el traje) cambia la entidad de la jugadora sin carga y la huella se rehacía en otro lugar.
- **Arreglo:** en niveles distintos se espera (`SESSION: el otro está en el nivel N y acá en el M (uno está cargando)`), `PARTIDAS DISTINTAS` sale solo si la diferencia en el mismo nivel dura 10 s, y un cambio directo de la entidad (sin pasar por 0, mismo nivel) no rehace la huella. `session_match()` no la usa nadie (solo log). `test_sync` cubre los cuatro casos.
- `mod/dist`: `winmm.dll` `14b60899…`, `xinput1_3.dll` `0165dc7a…` (protocolo v3); `mods/AI_Multiplayer` actualizado.

## 2026-11-30 (14:10) — "Usar" remoto con el avatar propio y pausa con el bit 0x1 (corrida 197, `safezone`, DLL `14b60899`)

- Avatar propio: clon de "Dave" (`NPCs[3]`, tipo 6, `MALE`; en `safezone` no hay mujeres), clave 64, mapa 5 de 36.
- **"Usar" remoto:** el peer mandó el botón del transit (`--event 15:1:044106b16f5299590000000000000000007c5801`: objetivo, personaje vacío, flag). `SYNC: aplicando uso remoto (evento 1): objetivo 044106b16f529959, RPC A 0x26, personaje = el avatar (1c3460b341494d50)`; los dos handlers del juego (A y sesión) lo procesaron con el id del clon; la jugadora no se movió; sin excepciones. En este save ese botón no llamó al transit (ningún pin del transit en los 8 s siguientes: solo ambiente y los trabajos de los civiles de `M16_Part_02_1`); en la corrida 12 sí, con el botón `eb7fc7c0`/`071fbb9e` de dos máquinas. El camino con el clon como actor es el mismo que con un NPC del nivel.
- **Pausa con solo el bit 0x1** (memsrv `W` sobre `*[0x016F194C]`): congela la simulación (contador +0) **sin** el desenfoque (el desenfoque es `0x400`); el juego copia la palabra a `+4`. START tampoco abre el menú así: con cualquier bit de pausa el juego no atiende START (la lógica del menú corre con la simulación). La limitación de la corrida 192b queda: mientras el compañero está en pausa no se puede abrir el menú propio. Escribir 0 reanudó.

## 2026-11-30 (14:20) — Avatar propio en el Torrens (corrida 198, partida `torrens-coop`)

- Cfg de host de `mod/dist` (DLL `14b60899`, avatar propio por defecto), peer en el nivel 4. A los 78,53 s: `se clona el pedido de NPCs[3] "Andy" (tipo 3, FEMALENPC) con la clave 64 (antes 5; mapa: 5 de 36 [1,2,3,4,5])`; aparece `NPCs[4] "Character: 5"` (tipo 3). Se ve con el uniforme de la tripulación (`tmp/screenshots/20261130-198-torrens4.png`, de espaldas, 2,5 m delante).
- En ~70 s ningún script le dio un comando al clon (sin `un script del nivel...`), ningún comando bloqueado y sin excepciones. Los cuatro tripulantes siguen en sus lugares (`memsrv C`: los nombres de `Character+0x10` son todos "Andy" en este nivel; el clon, `Character: 5`).
- Hipótesis (estático, `FUN_007b7a10`): el pedido de autoridad instancia el composite **del cuerpo** del personaje (referencias desde `+0xFC`, `FUN_00930950` + `FUN_00924b60`); la lógica de misión (`NPC_Logic`, `JOB_*`) vive en los composites del nivel y apunta al personaje original, así que no se duplica. Falta verlo en una escena con guion (el briefing de Verlaine) jugando de a dos.
- Log: `tmp/aimp-198.log`.

## 2026-11-30 (14:25) — Botín verificado abriendo una caja intacta; corte por caja (corridas 199–200)

- Partida `torrens-coop`: el armario detrás del teléfono de emergencia (yaw ≈ −0,65 desde la aparición) está intacto en el save; con el mando virtual (A) se abre. Opción "Botín" del menú Coop en "Reducido" (75 %, `opciones.txt` `botin_nivel=1`).
- **Corrida 199 (DLL `14b60899`):** `LOOT: sorteo de caja #1: ítem 5a848994 x1 -> x0 (botín 75 %)` y la caja quedó vacía (sin interfaz). Es el redondeo al azar (x1 al 75 % → 0 con prob. 0,25), pero **`FUN_007a4a70` (decompilado) deja de llenar la caja en el primer sorteo que falla** (`LAB_007a4c92`: `return local_38`), así que poner en 0 un ítem de cantidad 1 vaciaba también las ranuras siguientes: con 3 ranuras de 1 ítem, "Escaso" (50 %) daba ~29 % y "Reducido" ~58 %.
- **Arreglo (`loot.c`):** hook de `FUN_007a4a70` (thiscall(pool, ranuras*, bias, máx), `ret 0xC`; prólogo SEH `6A FF 68 <imm32 reubicable> 64 A1 00 00 00 00`, 7 bytes robados). Con menos del 100 %, por caja: se llenan como mucho `round(ranuras × %)` (redondeo al azar; cantidad de ranuras en `*(*ranuras + 8)`) y el primer sorteo que sobra se corta, sin escalar cantidades. Con 100 % o más, como antes (escala la cantidad). `test_sync`: 3 ranuras al 50 % llenan 1,5 en promedio.
- **Corrida 200 (75 %):** `caja con 3 ranuras: 3 sorteos, se llena con hasta 3` (Bonding agent ×1, SCJ injector ×1, Scrap ×5; interfaz de la caja con los tres, `tmp/screenshots/20261130-200-abierto.png`). **Corrida 200b (50 %, "Escaso"):** `2 sorteos, se llena con hasta 2` (Scrap ×5, Compound B ×1; la tercera ranura `EMPTY`: el juego no la sorteó). El corte en sí (devolver "sin ítem") es el mismo camino que la corrida 199. `opciones.txt` restaurado (`botin_nivel=1`).
- `mod/dist`: `winmm.dll` `dfa4b04c…`, `xinput1_3.dll` `3074ecff…` (protocolo v3). Logs: `tmp/aimp-199.log`, `tmp/aimp-200.log`, `tmp/aimp-200b.log`.

## 2026-11-30 (14:30) — Avatar propio mujer donde no hay mujeres cargadas (corrida 201, `safezone`)

- Con el avatar propio, `HAB_ShoppingCentre` daba una copia de Dave (no hay mujeres cargadas): el disparador de la obrera (`AIMP_GHOST_FEMALE_SPAWN`, corridas 158–159) solo corría en la elección de un NPC del nivel. Ahora `own_step`, si no hay ninguna candidata mujer (`own_clone` en modo de prueba), primero dispara ese pin (una vez por nivel), espera 3 s y copia a la que aparece. La obrera original queda en el nivel con su guion (es el reemplazo que el script trae cuando muere `Worker_NPC_2`).
- Corrida 201 (DLL nueva, peer delante a 2,5 m): `FIRE 232725ed 9653cab3 ... hecho; se elige en 3 s` a los 90,22 s y a los 93,22 s `se clona el pedido de NPCs[4] "Dave" (tipo 6, FEMALENPC) con la clave 64` (el nombre de `Character+0x10` es "Dave" para todos los civiles de este nivel); se ve la obrera de gorra (`tmp/screenshots/20261130-201-obrera.png`). Sin excepciones.
- `mod/dist`: `winmm.dll` y `xinput1_3.dll` nuevas (ver `SHA256SUMS`).

## 2026-11-30 (14:35) — Pausa: aviso al apretar START/ESC con el compañero en pausa (corrida 202)

- Como el juego no atiende START/ESC en pausa (corridas 192b y 197), `pause.c` avisa por qué: mientras la pausa es del compañero, al apretar ESC (`GetAsyncKeyState`, resuelta sin importar user32) o START del mando (`g_aimp_pad_buttons & 0x10`), cartel "Tu compañero está en pausa: el menú se abre cuando vuelva" (como mucho cada 2 s).
- Corrida 202 (`safezone`, peer `--event 8:13:01000000 --event 25:13:00000000`, START del mando virtual a los 13 s): `PAUSA: START/ESC con el compañero en pausa: se avisa...` a los 85,63 s y el cartel se ve sobre el juego en pausa (`tmp/screenshots/20261130-202-aviso-menu.png`); se reanudó al volver el compañero. Sin excepciones.

## 2026-11-30 (14:45) — Avatar propio y saves: reusar un clon que ya esté (corrida 203 + `test_own`)

- Duda: si el juego guardara el personaje clonado en el checkpoint, al cargar habría uno de más y se acumularían. Corrida 203 (aeropuerto, peer): con el clon presente (`NPCs[5] "Character: 6"`), `FIRE 2834832b d9d0ca29` (`AUTORUN_CHECKPOINT_1.trigger`; hash de `trigger` = `d9d0ca29`) se inyectó pero **no guardó** (los `CHSV` no cambiaron; ese checkpoint no recibe `trigger` en el guion: los que sí, por ejemplo `e055a7ef`/`Checkpoint_camp_mish`, tienen un link de entrada). Queda sin verificar en el juego.
- Hipótesis: no se guarda (el save guarda el estado de las entidades de los scripts y los NPC los vuelven a crear sus scripts; el clon no es de ningún script). **Defensa igual:** antes de clonar, si en el nivel ya hay un NPC vivo con el segundo dword del id `AIMP…` (`0x504D49xx`), se lo reusa (`avatar propio: se reusa un clon del mod que ya estaba en el nivel`). `test_own` lo cubre (recarga con un clon ya presente: no se clona otro).
- Para verificarlo jugando: guardar en una terminal con el avatar propio presente, recargar y mirar en el log si aparece "se reusa" (el save lo trajo) o "se clona" (no lo trajo); en los dos casos tiene que haber un solo `Character: N` con id `…AIMP`.

## 2026-11-30 (14:50) — Censo de interacciones con "usar" y estaciones de energía compartidas (corrida 205)

- **Censo** (los 20 volcados: composites que contienen un `Archetypes\Gameplay\Use`, por tipo del padre): `Cutting` 1261 (17 niveles), `Door_Package` 593, `Save_Terminal` 63, `ID_Tag` 50, `AudioLog_Recorder` 27, `NostromoLog_Terminal` 21, `Boombox` 19, `Electric_Junction` 18, `Microview` ~43 (varias variantes), `Power_Generator_Control` 5, `Wall_Generator` 5, `Self_Destruct_Module_01` 5…
- **`Cutting`:** 1322 de 1329 están en `Door_Mechanism_Front/Back/CuttingPanel_Small` (paneles de las puertas); el corte termina en `finish_cut` (`d45fcbe3`) → `…finished_cutting` del paquete de la puerta, que la desbloquea: eso ya se comparte por `Door_Mechanism/IsLocked`. La diferencia que queda es visual (el panel cortado en una máquina y entero en la otra). Los 7 restantes son rejillas (`Cutting_VentDoor_*`), raras.
- **Estaciones de energía:** `Power_Generator_Control` (tipo `1a410713`: `SCI_HospitalLower` `Power_Generator_LEFT/RIGHT`, `ENG_ReactorCore`, `HAB_CorporatePent`) y `Electric_Junction` (`4229846f`: `ENG_ReactorCore`, `SCI_AndroidLab`, `Solace`, `TECH_Hub`) terminan con la misma salida `complete` (`80170d7d`) que el `Wall_Generator`. Se suman a `AIMP_SYNC_PINS_SHARED_TYPES` por defecto.
- **Corrida 205** (save `alien`, hospital; peer con `--event 10:2:4024dffe7d0d17801307411a0a37bc8b00000040` = pid `fedf2440`, pin `80170d7d`, tipo `1a410713`, id `8bbc370a`, flags `0x40000000`): `PINSYNC aplicado (evento 1): tipo 1a410713 id 8bbc370a pid fedf2440 pin 80170d7d` y en los 3 s siguientes la cadena del guion de `Emergency_Section_1`: `TriggerSequence_8`, `LogicDelay_1/_8`, `End_W_Door_1/Em_Buttons_01`, `StartSparks_1`, las chispas de `M10_E3` y el `UI_Icon` del generador. Sin excepciones. La `Electric_Junction` queda sin probar (no hay una en los saves de prueba).
- `mod/dist` actualizado (ver `SHA256SUMS`). Log: `tmp/aimp-205.log`.

## 2026-12-02 (01:15–02:00) — Avatar con la pose del esqueleto del otro (corridas 206–211, hallazgo 22, `pose.c`)

Pedido del usuario: "mejorar la experiencia de avatar, con animaciones fluidas de personaje, un NPC o avatar fijo en vez de ir cambiando y rompiéndose; si necesitás investigá si hay un mod de avatares público para usar, dando crédito".

**Mods públicos encontrados** (las páginas de Nexus y de las notas dan 403 a la lectura automática; se leyó el código de GitHub, clonado en el scratchpad):
- **Gagen's Playable Alien** (KaratiNOZ, <https://github.com/KaratiNOZ/AI-Playable-Alien>, GPL v2; Nexus 181): manejar al Alien, facehuggers y androides con sus animaciones; en su multijugador los cuerpos de los otros jugadores son NPC del nivel a los que se les reescribe la pose del esqueleto (`puppet.cpp`). De ahí la técnica de `pose.c` (reimplementada, direcciones verificadas acá). Confirma también que no hay Amanda en tercera persona: `RIPLEY_FP` no tiene cabeza.
- **alien-isolation-coop** (phoenixd123, <https://github.com/phoenixd123/alien-isolation-coop>, MIT, v0.5.0 del 2026-11-27; usa partes de **AI-MP** de Dropper7856, <https://github.com/Dropper7856/AIMP>, licencia no comercial con atribución): "skins" = un personaje de la historia (Taylor, Samuels, Axel...) pedido con un pedido de spawn armado a mano con su `DisplayModel`. Cada nivel solo trae los modelos que usa (la mayoría de los personajes están en 1–4 niveles; el androide en 13), así que su `tools/skinprep` (.NET 8 + CathodeLib + un `ModelAppend.cs` propio) **copia 5 personajes a los archivos de 19 niveles** (304 archivos con backup, ~132 s) y el mod anula en memoria `FILE_HASHES::verify_integrity` (RVA `0x374CA0`, según sus notas: compara tamaños y hashes de algunos archivos de datos, entre ellos `MODELS_LEVEL.BIN`, y pide salir sin aviso si difieren; OpenCAGE parchea sus dos llamadas en el `AI.exe`). Su cuerpo del compañero "camina por ser movido, no con animaciones". Sin verificar acá.

**Por qué el avatar cambiaba y se rompía:** en la partida con el amigo (2026-11-30) el avatar era un NPC del nivel (Taylor, Verlaine, un cadáver), que los guiones necesitaban; el avatar propio (copia de un civil cargado, 2026-11-30 tarde) arregló eso dentro de cada nivel pero no se probó de a dos, y su modelo depende de qué civiles carga cada nivel. Uno fijo en todos los niveles exige agregar el modelo a los archivos de cada nivel (lo de skinprep). La animación se hacía con órdenes de caminar (tres pasos discretos) y poses sueltas, por eso se deslizaba y no tenía agachado.

**Hecho: `pose.c` (hallazgo 22).** Hook de `FUN_00692210` (mundo del modelo, capa 7): se captura la pose de modelo de la jugadora y se escribe en el avatar antes de los adjuntos y el skinning, corrida al mundo del modelo del otro; paquete `AIMP_PKT_POSE` (tipo 6) a 30/s con interpolación de 100 ms; mientras llega, `ghost.c` solo ubica al avatar. Espejo de prueba `AIMP_GHOST_POSE_MIRROR=cm` (+ `_FACE=1`) y `aimp_peer.py --echo-pose dx,dz[:ms]`. `test_pose` (esqueletos armados en memoria: misma rotación en el mundo, largos propios, cadera escalada, huesos sin nombre).
- Corrida 206 (aeropuerto): crash en el primer frame (`k_names` con 62 entradas declarado de 63: la última nula; `test_pose` lo reprodujo; ahora `_Static_assert`). Los esqueletos del juego vienen **sin nombres**: 0 de 62; con `FUN_006b3100` (hueso por nombre, desde el thread principal) 61 de 62 (falta `Neck1`). Camina con el paso de Amanda, también hacia atrás; con el traje no se corre ni se agacha.
- Corrida 207 (`safezone`, obrera): **agachado de verdad** (RS del mando agacha; B no), caminando agachada, corriendo a 4 m/s; 75 fps, sin excepciones.
- Corrida 208: de frente (espejo girado), cara y pose naturales; con el detector (RB) levanta el brazo.
- Corrida 209: **por red** con el eco del peer: 250/250 poses cada 10 s, 1328 aplicadas, reloj +107 ms.
- Corridas 210–211: avatar hombre (Dave) bien parado y agachado. La altura de la cadera en reposo no viene en el esqueleto: se usa la mayor vista en la jugadora (0,92 m) y un promedio móvil de la animación propia del avatar (el máximo daba 1,33 m por un pico al aparecer); escala acotada a ±15 %.
- Logs: `tmp/aimp-206*.log` … `tmp/aimp-211.log`; capturas `tmp/screenshots/20261202-20[6-9]-*.png`, `20261202-21[01]-*.png`.
- `mod/dist`: `winmm.dll` `792228f8…`, `xinput1_3.dll` `612a5270…` (protocolo v3; las versiones sin `pose.c` descartan las poses y su avatar sigue con la caminata vieja).

**Pendiente:** con dos máquinas; escaleras, conductos, lockers y cinemáticas; decisión del usuario sobre el modelo fijo (copiar personajes a los niveles, como skinprep) — toca la instalación del juego y los dos tienen que hacerlo.

## 2026-12-02 (02:10–02:30) — Personaje fijo por la DLL: Samuels en el aeropuerto sin tocar el juego (corridas 212–213, `skin.c`)

Pedido del usuario (respuesta a la pregunta del avatar fijo): "¿no se puede hacer que el nivel traiga un modelo extra? Hay niveles (por ejemplo en la primera misión) en que todos los NPC son importantes. Además quiero que el mod sea aplicable por la DLL [...] me gustaría que haya un personaje fijo en todos los niveles, que cargue bien y no se reemplace". Personaje elegido: **Samuels**.

- Aclarado: el avatar propio (desde el 2026-11-30) ya es un personaje **nuevo**, no le saca nada a un nivel. Lo único que tomaba un NPC del nivel era el respaldo si la copia fallaba: **ahora no** (`AIMP_GHOST_OWN_ONLY=1` por defecto: sin avatar, reintento en 10 s, como mucho 3 por nivel; `test_own` actualizado).
- **Dónde viven los modelos:** cada nivel trae los suyos en `RENDERABLE` (`LEVEL_MODELS.PAK`, `MODELS_LEVEL.BIN`, materiales `.MTL/.CST`, texturas `LEVEL_TEXTURES.ALL.PAK`, shaders) y los scripts en `WORLD/COMMANDS.PAK`; hay un set global (`DATA/ENV/GLOBAL/WORLD/GLOBAL_MODELS.PAK`, texturas globales) que no se exploró. `PRODUCTION` pesa 23 GB.
- **Chequeo de integridad (estático):** `FUN_00774ca0(ruta, tabla, n)`, cdecl, devuelve byte; mayúsculas, hash de la ruta, entrada de 32 bytes en la tabla, abre el archivo, compara tamaño, 8 bytes en un offset del hash y un hash de 64 bits. Llamadores `FUN_007db4b0` (0x22 entradas) y `FUN_009e88c0`; si da 0 llaman a `FUN_00a14770` = `mov byte [0x1BDA920],1; ret` (pedir salir: cierre sin aviso). En runtime lo pasan `DATA\Packages\*.pkg` y `DATA\ENV\PRODUCTION\<NIVEL>\RENDERABLE\MODELS_LEVEL.BIN` (ruta relativa). El juego abre los archivos con `CreateFileW/A` (IAT).
- **Laboratorio `tmp/skinlab`** (fuera del repo): copia de `skinprep` (phoenixd123, MIT; partes de AI-MP) con `--out` (escribe el nivel armado en otra carpeta y nunca publica en el juego), compilada contra nuestro CathodeLib (69ef3a8: `Global(path)` y el ID de las animaciones cambiaron; en Linux las rutas globales con `\` se arman a mano). Aeropuerto + Samuels en 12 s, ningún archivo del juego cambiado (verificado con `find -newer`). `DisplayModel:SAMUELS` = GUID `0xC03257C5` en SCI_HUB, BSP_TORRENS y el aeropuerto armado (leído con CathodeLib; en el original no está).
- **Qué cambia en el nivel armado** (`tmp/skinlab/diff.py`): casi todo se reescribe con datos corridos e índices nuevos (no es "original + agregado al final"): texturas 583→605 MB, modelos 222→224 MB, `COMMANDS.PAK` 6,6→7,8 MB, `.MTL` con 11.892 tramos distintos... Servir deltas exigiría emular en la DLL las lecturas (incluidas las asíncronas `ReadFileEx`); por ahora, archivos completos (~0,9 GB por nivel).
- **`skin.c`:** IAT de `CreateFileW/A` → si existe `AIMP_SKIN_DIR\<NIVEL>\{WORLD,RENDERABLE}\<archivo>` y el nivel no trae al personaje, se abre ese; hook de `FUN_00774ca0` → 1 para los archivos que se redirigen (o se van a redirigir: el chequeo corre antes de la apertura); `skin_request` arma el pedido por `DisplayModel` (valores de AI-MP vía phoenixd123) con la clave y el id del mod, y `ghost.c` lo manda por el spawn de autoridad. Si no aparece en 5 s, la próxima vez se copia un civil.
- **Corrida 212** (aeropuerto, `AIMP_SKIN=SAMUELS`, `AIMP_SKIN_DIR=Z:\...\tmp\skinlab\out`): 16 archivos redirigidos, chequeo de `MODELS_LEVEL.BIN` salteado, el nivel cargó; `se pide a SAMUELS en HAB_AIRPORT (nivel armado) con la clave 64` y a los 80 ms `apareció el avatar propio: NPCs[5] ... tipo 3`, esqueleto de 158 huesos (61 de 62 por nombre). Sin excepciones.
- **Corrida 213** (lo mismo + `AIMP_MEMSRV_TEST=1`, jugadora llevada al hall con `TP`; el primer `TP` a los 5 s de aparecer no se pegó, el segundo sí; peer con `--echo-pose ... --echo-face`): **Samuels en el aeropuerto, de frente, con texturas y mi pose** (`tmp/screenshots/20261202-213-samuels-frente.png`; de espaldas `-samuels2.png`). Poses 250/250, 1500 aplicadas cada 10 s.
- `aimp_peer.py --echo-face`: la pose devuelta girada 180° (para ver al avatar de frente).
- **Pendiente:** armar todos los niveles (los que no traen a Samuels) y decidir dónde (AppData de cada máquina; ~0,9 GB por nivel); un manifiesto con el tamaño y la fecha de los originales para no redirigir si cambiaron (texturas del usuario) y redirigir todo el nivel o nada; cómo se arma en la máquina del amigo (la herramienta es .NET); probar SCI_HUB/Torrens (lo traen) y que un save cargado no choque; deltas si el disco pesa.

## 2026-12-02 (02:35–02:50) — Manifiesto de los niveles armados y `skinprep` en el repo (corrida 214)

- `work/tools/skinprep` (adaptado de phoenixd123/AI-MP, licencias en el repo): `--out` obligatorio, deja solo los archivos que cambian (borra el `COMMANDS.BIN` que escribe CathodeLib: el juego no lo abre) y `manifest.txt` (`SUB\ARCHIVO<tab>tamaño<tab>fecha Unix` del original). Aeropuerto 829 MB (15 archivos), hospital de abajo 681 MB.
- `skin.c`: la primera apertura de un archivo de un nivel armado valida el manifiesto contra los originales instalados (`GetFileAttributesExW`, tamaño y fecha ±2 s, y que exista el armado); si algo no coincide, el nivel entero se carga original y el avatar es un civil (`SKIN: ... cambió desde que se armó el nivel`). La decisión se guarda por nivel; `skin_request` también la mira.
- **Corrida 214** (aeropuerto, carpeta por defecto `C:\users\steamuser\AppData\Local\AI_Multiplayer\skins`): `HAB_AIRPORT armado con SAMUELS: 15 archivos coinciden con los instalados`, chequeo salteado, Samuels aparece (`tmp/screenshots/20261202-214-samuels-manifiesto.png`). El índice de pines da lo mismo que con el nivel original (8 faltantes y 6 colisiones de pid también en la corrida 206c): el nivel armado no cambia los pid, así que la sincronización de pines con un compañero que no lo tenga sigue igual. Sin excepciones. El caso "original cambiado" no se probó en el juego.
- Armando en segundo plano los demás niveles de campaña sin Samuels (log `tmp/skinprep-all.log`). No se arman: BSP_TORRENS, HAB_SHOPPINGCENTRE, SCI_ANDROIDLAB, SCI_HUB (lo traen), TECH_COMMS (CathodeLib no lo lee, según phoenixd123), FRONTEND y los DLC.
- `mod/dist`: `winmm.dll` `918978cc…`, `xinput1_3.dll` `1c46dc38…` (pose + `AIMP_SKIN` opcional + `AIMP_GHOST_OWN_ONLY`; protocolo v3).

## 2026-12-02 (02:45–03:00) — Samuels en el hospital y los 14 niveles armados (corrida 215); cierre

- `skinprep` armó en segundo plano los 12 niveles de campaña que faltaban (BSP_LV426_PT01/02, ENG_ALIEN_NEST, ENG_REACTORCORE, ENG_TOWPLATFORM, HAB_CORPORATEPENT, SCI_HOSPITALUPPER, SOLACE, TECH_HUB, TECH_MUTHRCORE, TECH_RND, TECH_RND_HZDLAB): 0 fallas, 15 archivos cada uno. Con el aeropuerto y el hospital de abajo, 14 armados + 4 que ya lo traen = **18 de 19 niveles de campaña con Samuels** (falta TECH_COMMS, sin intentar). Total **8,3 GB** en `%LOCALAPPDATA%\AI_Multiplayer\skins` del prefix de Proton (`compatdata/214490/pfx/...`; borrar esa carpeta lo deshace). Ningún archivo del juego cambió (`find -newer`).
- **Corrida 215** (save `alien`, SCI_HOSPITALLOWER, nivel 12): manifiesto OK (15 archivos), chequeo salteado, `se pide a SAMUELS en SCI_HOSPITALLOWER (nivel armado)` y aparece; **antes no había avatar en este nivel** (sin civiles cargados). De frente con la pose (peer `--echo-face`): `tmp/screenshots/20261202-215-hospital-samuels3.png`. Sin excepciones.
- Problema de montaje (no del mod): quedaron vivos dos peers del aeropuerto (nivel 8) además del nuevo: el host alternaba la dirección del compañero ("cliente conectado" repetido) y se perdía la mitad de los paquetes (48 de 230 poses); muertos los viejos, 229 de 250. Al cambiar de corrida, matar los peers por pid (`ps -eo pid,args | grep "python3 work/scripts/aimp_pe"`).
- Cierre: `mode.sh play` (partida del usuario, mod desinstalado, MildlyInsaneAI y NoHUD reactivados).

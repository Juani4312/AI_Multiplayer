cmake_minimum_required(VERSION 3.20)
project(aimp C)

# Uso:
#   cmake -S mod -B mod/build -DCMAKE_TOOLCHAIN_FILE=$PWD/mod/cmake/toolchain-i686-w64-mingw32.cmake
#   (la ruta del toolchain tiene que ser absoluta: CMake la resuelve desde el directorio de build)
#   cmake --build mod/build
# Salida: mod/build/winmm.dll y mod/build/xinput1_3.dll (el proxy, en sus dos variantes) y los tests en mod/build/test/.

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Windows" OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "Hay que compilar para Windows i686 (usar cmake/toolchain-i686-w64-mingw32.cmake)")
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Commit de git para el log, recalculado en cada build (ver cmake/githash.cmake).
add_custom_target(aimp_githash
  COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_CURRENT_SOURCE_DIR} -DOUT=${CMAKE_CURRENT_BINARY_DIR}/githash.h
          -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/githash.cmake
  BYPRODUCTS ${CMAKE_CURRENT_BINARY_DIR}/githash.h
  COMMENT "commit de git -> githash.h")

# Opciones comunes. Sin CRT: el proxy solo importa kernel32.
set(AIMP_C_FLAGS
  -std=gnu11 -O2 -Wall -Wextra -Wno-unused-parameter
  -ffreestanding -fno-stack-protector -fno-builtin
  -fno-asynchronous-unwind-tables -fno-unwind-tables
  -fno-tree-loop-distribute-patterns
  # MSVC solo garantiza 4 bytes de alineación del stack en las llamadas que nos hace el juego.
  -mincoming-stack-boundary=2
)

# El mod se compila dos veces sobre los mismos objetos: como winmm.dll (la de siempre) y como
# xinput1_3.dll (variante para máquinas donde Windows no carga la winmm de la carpeta del juego).
# Solo cambian proxy.c (la tabla de exports) y el .def.
add_library(aimp_core OBJECT
  src/dllmain.c
  src/cfg.c
  src/game.c
  src/hook.c
  src/probe.c
  src/trace.c
  src/pins.c
  src/autopad.c
  src/net.c
  src/ghost.c
  src/pose.c
  src/skin.c
  src/crash.c
  src/sync.c
  src/throw.c
  src/ctrl.c
  src/anim.c
  src/memsrv.c
  src/death.c
  src/pause.c
  src/inv.c
  src/weapons.c
  src/session.c
  src/savesync.c
  src/ui.c
  src/menu.c
  src/loot.c
  src/gfx.c
  src/diff.c
  src/gamesave.c
  src/log.c
  src/mem.c
  src/fmt.c
  src/rt.c
  src/crt.c
)
target_compile_options(aimp_core PRIVATE ${AIMP_C_FLAGS})
add_dependencies(aimp_core aimp_githash)
target_include_directories(aimp_core PRIVATE ${CMAKE_CURRENT_BINARY_DIR})

set(AIMP_LINK_OPTIONS
  -nostdlib -nostartfiles -static-libgcc -s
  -Wl,-e,_DllMainCRTStartup@12
  -Wl,--dynamicbase -Wl,--nxcompat
)

add_library(aimp_winmm SHARED $<TARGET_OBJECTS:aimp_core> src/proxy.c src/winmm.def)
set_target_properties(aimp_winmm PROPERTIES OUTPUT_NAME winmm PREFIX "" SUFFIX ".dll")
target_compile_options(aimp_winmm PRIVATE ${AIMP_C_FLAGS})
target_link_options(aimp_winmm PRIVATE ${AIMP_LINK_OPTIONS})
target_link_libraries(aimp_winmm PRIVATE kernel32 gcc)

add_library(aimp_xinput SHARED $<TARGET_OBJECTS:aimp_core> src/proxy.c src/xinput1_3.def)
set_target_properties(aimp_xinput PROPERTIES OUTPUT_NAME xinput1_3 PREFIX "" SUFFIX ".dll")
target_compile_options(aimp_xinput PRIVATE ${AIMP_C_FLAGS})
target_compile_definitions(aimp_xinput PRIVATE AIMP_PROXY_XINPUT)
target_link_options(aimp_xinput PRIVATE ${AIMP_LINK_OPTIONS})
target_link_libraries(aimp_xinput PRIVATE kernel32 gcc)

# ---- Tests (se corren con wine; ver README) ----
# test_host: importa winmm.dll como AI.exe (por nombre) y la usa. Con el proxy al lado
# y WINEDLLOVERRIDES=winmm=n,b, carga el proxy, que tiene que reenviar a la real.
add_executable(test_host test/test_host.c)
target_link_libraries(test_host PRIVATE winmm)
set_target_properties(test_host PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/test)

# test_host_xinput: importa XINPUT1_3.dll como AI.exe (ordinales 2, 3 y 4) con la variante al lado,
# y carga además la winmm del mod: el mod tiene que arrancar una sola vez.
add_executable(test_host_xinput test/test_host_xinput.c)
target_link_libraries(test_host_xinput PRIVATE xinput1_3)
set_target_properties(test_host_xinput PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/test)

# test_core: prueba hook.c sobre una función con el mismo prólogo que ModeManager::Run,
# y el formateador (fmt.c) contra el snprintf del CRT.
add_executable(test_core test/test_core.c test/test_shim.c src/hook.c src/mem.c src/fmt.c src/rt.c)
target_include_directories(test_core PRIVATE src)
target_compile_options(test_core PRIVATE -O2 -Wall -Wextra -Wno-unused-parameter -mincoming-stack-boundary=2)
set_target_properties(test_core PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/test)

# test_probe: la sonda (probe.c + log.c) contra una imagen de AI.exe simulada.
add_executable(test_probe test/test_probe.c src/probe.c src/ui.c src/menu.c src/gfx.c src/loot.c src/memsrv.c src/death.c src/pause.c src/inv.c src/weapons.c src/session.c src/savesync.c src/gamesave.c src/diff.c src/anim.c src/trace.c src/pins.c src/autopad.c src/net.c src/ghost.c src/skin.c src/pose.c src/sync.c src/throw.c src/ctrl.c src/hook.c src/log.c src/mem.c src/fmt.c src/rt.c)
target_include_directories(test_probe PRIVATE src)
target_compile_options(test_probe PRIVATE -O2 -Wall -Wextra -Wno-unused-parameter -mincoming-stack-boundary=2)
set_target_properties(test_probe PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/test)

# test_savesync: copia del save del host (canal confiable, LZNT1 de ntdll, pérdidas simuladas).
add_executable(test_savesync test/test_savesync.c src/savesync.c src/net.c src/log.c src/mem.c src/fmt.c src/rt.c)
target_include_directories(test_savesync PRIVATE src)
target_link_libraries(test_savesync PRIVATE ws2_32)
target_compile_options(test_savesync PRIVATE -O2 -Wall -Wextra -Wno-unused-parameter -mincoming-stack-boundary=2)
set_target_properties(test_savesync PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/test)

# test_net: host y cliente del protocolo de la fase 3 en el mismo proceso (UDP por 127.0.0.1).
add_executable(test_net test/test_net.c src/net.c src/log.c src/mem.c src/fmt.c src/rt.c)
target_include_directories(test_net PRIVATE src)
target_link_libraries(test_net PRIVATE ws2_32)
target_compile_options(test_net PRIVATE -O2 -Wall -Wextra -Wno-unused-parameter -mincoming-stack-boundary=2)
set_target_properties(test_net PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/test)

# test_ghost: fase 4 (ghost.c) contra stubs con los prólogos y el `ret N` reales del spawn
# de autoridad y del teleport (prueba las convenciones de llamada).
add_executable(test_ghost test/test_ghost.c src/ghost.c src/skin.c src/anim.c src/ctrl.c src/crash.c src/hook.c src/log.c src/mem.c src/fmt.c src/rt.c)
target_include_directories(test_ghost PRIVATE src)
target_compile_options(test_ghost PRIVATE -O2 -Wall -Wextra -Wno-unused-parameter -mincoming-stack-boundary=2)
set_target_properties(test_ghost PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/test)

# test_pins: fase 6 (pins.c) contra un stub con el prólogo y el `ret 0x18` reales de
# FUN_008be0d0 (disparar pin de salida de CATHODE), con entidades y tablas de links falsas.
add_executable(test_pins test/test_pins.c src/pins.c src/net.c src/hook.c src/log.c src/mem.c src/fmt.c src/rt.c)
target_include_directories(test_pins PRIVATE src)
target_link_libraries(test_pins PRIVATE ws2_32)
target_compile_options(test_pins PRIVATE -O2 -Wall -Wextra -Wno-unused-parameter -mincoming-stack-boundary=2)
set_target_properties(test_pins PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/test)

# test_autopad: mando virtual (autopad.c): guion y reemplazo de la IAT de XINPUT1_3.
add_executable(test_autopad test/test_autopad.c src/autopad.c src/log.c src/mem.c src/fmt.c src/rt.c)
target_include_directories(test_autopad PRIVATE src)
target_compile_options(test_autopad PRIVATE -O2 -Wall -Wextra -Wno-unused-parameter -mincoming-stack-boundary=2)
set_target_properties(test_autopad PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/test)

# test_sync: fase 5 (sync.c) contra stubs con los prólogos reales del productor del "usar",
# sus dos handlers y el wrapper de encolado A; la red es real (127.0.0.1).
add_executable(test_sync test/test_sync.c src/sync.c src/ui.c src/menu.c src/gfx.c src/loot.c src/inv.c src/death.c src/pause.c src/weapons.c src/session.c src/diff.c src/savesync.c src/throw.c src/ghost.c src/skin.c src/anim.c src/ctrl.c src/pins.c src/net.c src/hook.c src/log.c src/mem.c src/fmt.c src/rt.c)
target_include_directories(test_sync PRIVATE src)
target_compile_options(test_sync PRIVATE -O2 -Wall -Wextra -Wno-unused-parameter -mincoming-stack-boundary=2)
set_target_properties(test_sync PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/test)

# test_throw: objetos arrojados (throw.c, hallazgo 17) contra stubs con el prólogo SEH y los
# `ret 0x14` / `ret 0xC` reales de FUN_007b5050 (tirar) y FUN_007b5190 (colocar); red real.
add_executable(test_throw test/test_throw.c src/throw.c src/sync.c src/ui.c src/menu.c src/gfx.c src/loot.c src/inv.c src/death.c src/pause.c src/weapons.c src/session.c src/diff.c src/savesync.c src/ghost.c src/skin.c src/anim.c src/ctrl.c src/pins.c src/net.c src/hook.c src/log.c src/mem.c src/fmt.c src/rt.c)
target_include_directories(test_throw PRIVATE src)
target_compile_options(test_throw PRIVATE -O2 -Wall -Wextra -Wno-unused-parameter -mincoming-stack-boundary=2)
set_target_properties(test_throw PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/test)

# test_ctrl: trazas de control (ctrl.c) contra un stub con el prólogo y el `ret 4` reales de
# SwitchCommand (FUN_00678e20) y un CharacterManager falso.
add_executable(test_ctrl test/test_ctrl.c src/ctrl.c src/hook.c src/log.c src/mem.c src/fmt.c src/rt.c)
target_include_directories(test_ctrl PRIVATE src)
target_compile_options(test_ctrl PRIVATE -O2 -Wall -Wextra -Wno-unused-parameter -mincoming-stack-boundary=2)
set_target_properties(test_ctrl PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/test)

# test_own: avatar propio (AIMP_GHOST_OWN, ghost.c; corrida 193) contra stubs del spawn, el teleport y NPC_SetInvisible.
add_executable(test_own test/test_own.c src/ghost.c src/skin.c src/anim.c src/ctrl.c src/hook.c src/log.c src/mem.c src/fmt.c src/rt.c)
target_include_directories(test_own PRIVATE src)
target_compile_options(test_own PRIVATE -O2 -Wall -Wextra -Wno-unused-parameter -mincoming-stack-boundary=2)
set_target_properties(test_own PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/test)

# test_pose: pose del esqueleto del otro en el avatar (pose.c, incluido en el test) con esqueletos armados en memoria.
add_executable(test_pose test/test_pose.c src/hook.c src/net.c src/log.c src/mem.c src/fmt.c src/rt.c)
target_include_directories(test_pose PRIVATE src)
target_link_libraries(test_pose PRIVATE ws2_32)
target_compile_options(test_pose PRIVATE -O2 -Wall -Wextra -Wno-unused-parameter -mincoming-stack-boundary=2)
set_target_properties(test_pose PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/test)

# test_walk: AIMP_GHOST_WALK (ghost.c, fase 4b) contra stubs con los prólogos y el `ret 0x14` reales de
# FUN_0067e980 (MOVE_TOWARDS) y FUN_006797a0 (actualizar destino), más los del spawn y el teleport.
add_executable(test_walk test/test_walk.c src/ghost.c src/skin.c src/anim.c src/ctrl.c src/hook.c src/log.c src/mem.c src/fmt.c src/rt.c)
target_include_directories(test_walk PRIVATE src)
target_compile_options(test_walk PRIVATE -O2 -Wall -Wextra -Wno-unused-parameter -mincoming-stack-boundary=2)
set_target_properties(test_walk PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/test)

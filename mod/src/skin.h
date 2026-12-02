#ifndef AIMP_SKIN_H
#define AIMP_SKIN_H
#include "aimp.h"

/* Personaje fijo para el avatar (skin.c): el otro jugador se ve siempre como el mismo personaje de la historia
 * (AIMP_SKIN, p. ej. SAMUELS), en todos los niveles, sin tocar los archivos del juego.
 *
 * Cada nivel trae solo los modelos que usa. Para los niveles que no tienen al personaje, una herramienta
 * (work/tools/skinprep, adaptada de alien-isolation-coop de phoenixd123 y AI-MP de Dropper7856) arma, a partir de los
 * archivos instalados, una versión del nivel con el personaje agregado en AIMP_SKIN_DIR\<NIVEL>\{WORLD,RENDERABLE}\.
 * La DLL:
 * - redirige las aperturas de esos archivos (IAT de CreateFileW/CreateFileA de AI.exe) a la versión de AIMP_SKIN_DIR;
 * - saltea el chequeo de integridad del juego (FUN_00774ca0, que pide salir si un archivo de datos no tiene el tamaño
 *   y el hash de su tabla) solo para los archivos redirigidos;
 * - arma el pedido de spawn del personaje (su DisplayModel) para el avatar propio (ghost.c).
 *
 * Variables: AIMP_SKIN=SAMUELS (vacío = apagado), AIMP_SKIN_DIR (por defecto %LOCALAPPDATA%\AI_Multiplayer\skins),
 * AIMP_SKIN_REDIRECT=1 (0 = no redirigir, solo usar el personaje donde el nivel ya lo trae). */
int skin_install(void);
/* 1 si hay personaje fijo configurado. */
int skin_enabled(void);
/* Nombre del nivel cargado según las aperturas de archivos ("HAB_AIRPORT"), o "" si todavía no se vio. */
const char *skin_level(void);
/* Si el nivel cargado tiene el personaje (propio o redirigido), arma en req (0x130 bytes) el pedido de spawn con esa
 * clave, el id (8 bytes) y la posición. 1 si lo armó. why: por qué no (para el log). */
int skin_request(uint8_t *req, uint32_t key, const uint8_t *id8, const float *pos, float yaw, const char **why);
/* Nombre del personaje (para el log). */
const char *skin_name(void);

#endif

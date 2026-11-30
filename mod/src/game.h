/* Direcciones y offsets de AI.exe usados por el mod.
 *
 * Build: AI.exe PE32 i386, SHA-256 dde66521798aae8c39ed4e7a3400f561fcecfff83619d1426b9e0cedf5819a90
 * (Steam buildid 4940658). Todas son RVAs (AI.exe tiene ASLR): en runtime, base + RVA.
 * Cada valor sale de un hallazgo de work/findings/ (evidencia de Ghidra/REA).
 * NINGUNO está verificado en runtime todavía: esta versión del mod es la que los verifica.
 */
#ifndef AIMP_GAME_H
#define AIMP_GAME_H
#include <stdint.h>

/* ---- Huella de la build (hallazgo 01; verificado contra game/AI.exe) ---- */
#define AIMP_EXPECT_TIMESTAMP     0x54E3199Du  /* COFF TimeDateStamp */
#define AIMP_EXPECT_SIZEOFIMAGE   0x01F81000u
#define AIMP_RVA_OVR_INITIALIZE   0x00BA83B0u  /* export */
#define AIMP_RVA_CURL_EASY_INIT   0x00CEAB20u  /* export */

/* ---- Loop principal (hallazgo 02) ----
 * ModeManager::Run: thiscall(ECX = [g_root+0x3C]), sin argumentos en el stack (RET
 * simple en 0x7A868B/0x7A8693), devuelve AL (1 = seguir). Un solo caller: 0x7DB240.
 * Prólogo: push ecx; push ebx; push ebp; push esi; mov esi,ecx; cmp [esi+0x4C],-1.
 * Los 6 primeros bytes no tienen direccionamiento relativo ni relocations, y nadie
 * salta a 0x7A8461..0x7A8466 (el loop interno vuelve a 0x7A8471). */
#define AIMP_RVA_MODEMGR_RUN      0x003A8460u
#define AIMP_MODEMGR_RUN_STEAL    6
static const uint8_t AIMP_MODEMGR_RUN_PROLOGUE[10] __attribute__((unused)) = {
    0x51, 0x53, 0x55, 0x56, 0x8B, 0xF1, 0x83, 0x7E, 0x4C, 0xFF
};

#define AIMP_TEXT_RVA             0x00001000u  /* sección .text */
#define AIMP_TEXT_SIZE            0x00D9D13Bu

/* Fase 4 (hallazgo 12): spawn de autoridad y teletransporte de personajes. */
#define AIMP_RVA_SPAWN_CHAR       0x003D3B50u  /* SpawnCharacter: thiscall(interfaz, pedido*), ret 4 (hallazgo 05) */
#define AIMP_SPAWN_CHAR_STEAL     5            /* push ecx/ebx/ebp/esi/edi */
static const uint8_t AIMP_SPAWN_CHAR_PROLOGUE[9] __attribute__((unused)) = {
    0x51, 0x53, 0x55, 0x56, 0x57, 0x8B, 0x7C, 0x24, 0x18
};
/* Listas de observadores que recorren el spawn de autoridad y el handler del RPC 0x29.
 * Nadie las escribe en el binario (ni con dirección absoluta ni con base cercana): se
 * loguean en runtime para confirmar que están vacías. */
#define AIMP_RVA_OBS_AUTH_PRE     0x012F322Cu
#define AIMP_RVA_OBS_AUTH_POST    0x012F3230u
#define AIMP_RVA_OBS_RPC_PRE      0x012A6728u
#define AIMP_RVA_OBS_RPC_POST     0x012A672Cu
/* Fase 5 (hallazgo 12, parte 3): "usar" del jugador (RPC A 0x26, hallazgo 11). */
#define AIMP_RVA_USE_PRODUCER     0x00395D00u  /* FUN_00795d00: thiscall(this, payload*, flag), ret 8 */
#define AIMP_USE_PRODUCER_STEAL   5            /* push ebp; mov ebp,esp; push esi; push edi */
static const uint8_t AIMP_USE_PRODUCER_PROLOGUE[7] __attribute__((unused)) = { 0x55, 0x8B, 0xEC, 0x56, 0x57, 0x8B, 0xF9 };
#define AIMP_RVA_USE_HANDLER_A    0x00018A10u  /* FUN_00418a10: cdecl(ctx, payload), A 0x26 -> B 0x29 */
#define AIMP_USE_HANDLER_A_STEAL  6
static const uint8_t AIMP_USE_HANDLER_A_PROLOGUE[11] __attribute__((unused)) = {
    0x55, 0x8B, 0xEC, 0x53, 0x56, 0x57, 0xB8, 0x24, 0x00, 0x00, 0x00
};
#define AIMP_RVA_USE_HANDLER_S    0x00018980u  /* FUN_00418980: cdecl(ctx, payload), sesión 0x29: ctx->vf[1](copia) */
#define AIMP_USE_HANDLER_S_STEAL  5
static const uint8_t AIMP_USE_HANDLER_S_PROLOGUE[10] __attribute__((unused)) = {
    0x55, 0x8B, 0xEC, 0x56, 0x57, 0xB8, 0x24, 0x00, 0x00, 0x00
};
#define AIMP_RVA_USE_TYPE_A       0x0123652Cu  /* u16: id del RPC A de uso (0 en el archivo; lo asigna el registro) */
#define SREQ_KEY2                 0xF0  /* repite la clave (arg 1 de FUN_00787450) */
/* Bloques de 0x1D0 bytes por personaje en el CharacterManager (SpawnCharacter, hallazgos 05 y 10). */
#define CM_BLOCKS                 0x230 /* 0x22C relativo a la interfaz de spawn (CM+0x04), que es el this de SpawnCharacter */
#define CM_BLOCK_SIZE             0x1D0
#define CM_BLOCK_MAX              36    /* (0x4370 - 0x22C) / 0x1D0 */
/* Mapa clave -> índice de bloque (FUN_007b1760, ECX = interfaz + 0x22C + 0x4140, asm de SpawnCharacter en 0x7d3b89..96):
 * cantidad en +0x436C y pares (clave, índice) ordenados por clave desde +0x4370. Una clave nueva toma el índice que está
 * después del último par, sin chequear el límite (36): 2026-11-30, avatar propio. Relativo a la interfaz de spawn
 * (el this de SpawnCharacter, CM+0x04). */
#define SC_KEYMAP_COUNT           0x436C
#define SC_KEYMAP_PAIRS           0x4370
#define BLOCK_AUTHORITY           0x4F  /* byte: 1 = autoritativo (la lógica corre acá) */
#define BLOCK_CHARACTER           0x160 /* Character* */
#define SREQ_POS                  0x50  /* float[3]: posición del spawn */
#define SREQ_YAW                  0x60  /* float */
#define AIMP_RVA_SPAWN_AUTH       0x00397490u  /* FUN_00797490: thiscall(this, pedido*, flag), ret 8 */
#define AIMP_SPAWN_AUTH_STEAL     6            /* push ebp; mov ebp,esp; push ebx; push esi; push edi */
static const uint8_t AIMP_SPAWN_AUTH_PROLOGUE[8] __attribute__((unused)) = {
    0x55, 0x8B, 0xEC, 0x53, 0x56, 0x57, 0x8B, 0xF9
};
#define AIMP_RVA_CHR_TELEPORT     0x003C6330u  /* FUN_007c6330: thiscall(pj, pos*, yaw, p3) -> SetTransform(.., p3, 0), ret 0xC */
static const uint8_t AIMP_CHR_TELEPORT_PROLOGUE[13] __attribute__((unused)) = {
    0x53, 0x8B, 0x5C, 0x24, 0x08, 0x55, 0x8B, 0x6C, 0x24, 0x14, 0x57, 0x8B, 0xF9
};
#define SPAWN_REQ_SIZE            0x130
#define SREQ_KEY                  0x00  /* clave del bloque por personaje (mapa FUN_007b1760) */
#define SREQ_ID                   0x28  /* 8 bytes; en el del jugador, el id que va en los RPCs */
#define SREQ_TYPE                 0x30  /* 0 jugador; 3/6 en NPCs (= def+0x04) */
#define SREQ_NAME                 0x64  /* char[0x40] */
#define SREQ_PLAYER_FLAG          0x4C  /* != 0: RequestCharacter ata el personaje a la plaza de jugador con id +0x48 (FUN_007a37e0: input y cámara) */
#define SREQ_PLAYER_ID            0x48
#define SREQ_COMPOSITE            0xA4  /* char[0x40] (composite o "CUTSCENE") */

#define AIMP_RVA_G_ROOT           0x012F0C88u  /* Root* (dato en .data) */

/* Campos de g_root (Root::Init 0x7DA540, hallazgos 02, 04, 05 y 10) */
#define ROOT_NETZ                 0x04  /* NETZ (capa de red del engine) */
#define ROOT_CHARMGR              0x08  /* CharacterManager */
#define ROOT_MODEMGR              0x3C  /* ModeManager */
#define ROOT_GAMEFLOW             0x48
#define ROOT_QUEUE_A              0x50  /* cola de mensajes RPC "A" */
#define ROOT_SESSION              0x54  /* sesión de red (== *DAT_01be1bd4) */
#define ROOT_CAMMGR               0x58  /* gestor de la cámara del jugador */

/* ModeManager (hallazgo 02) */
#define MM_MODE                   0x40  /* modo actual */
#define MM_INDEX                  0x44  /* índice en el anillo (& 0xF) */
#define MM_STATE                  0x4C  /* estado; 5 = corriendo, -1 = salir */
#define MODE_LEVEL_INDEX          0x04  /* modo->m_4 = índice del nivel (GetCurrentLevelName 0x78BBE0) */
#define AIMP_RVA_VT_LEVEL_MODE    0x00EF43E8u  /* vtable del "modo de nivel" */

/* ---- Timer del frame (hallazgo 04; datos en .data) ---- */
#define AIMP_RVA_GAME_TIME        0x012410A8u  /* double, tiempo de juego acumulado */
#define AIMP_RVA_DT_SCALED        0x012410C0u  /* double, dt escalado (0 en pausa) */
#define AIMP_RVA_DT_REAL          0x012410D0u  /* double, dt real */
#define AIMP_RVA_FRAME_COUNTER    0x012410DCu  /* int, +1 por frame */

/* ---- Lista de niveles (hallazgo 09) ----
 * Doble indirección: FUN_00a2e800/0x00a2e810 = MOV EAX,[0x1BE1C4C]; MOV EAX,[EAX]; RET.
 * L = **(base + RVA). Nombres de 0x46 bytes; 160 entradas (0x2BC0 / 0x46). */
#define AIMP_RVA_LEVEL_LIST_PP    0x017E1C4Cu
#define LEVEL_NAME_STRIDE         0x46
#define LEVELS_MAX                160
#define LEVELS_COUNT              0x2BC0
#define LEVELS_CURRENT            0x2BC8  /* lo escribe ModeManager::Run en el estado 0 */

/* ---- Personajes (hallazgos 03 y 05) ---- */
#define CM_PLAYERS                0x80  /* Character** */
#define CM_NPLAYERS               0x84
#define CM_NPCS                   0xD0
#define CM_NNPCS                  0xD4
#define CM_NPENDING               0x174
#define AIMP_RVA_VT_CHARACTER     0x00EF5D80u  /* vtable final (clase derivada) */
#define CHR_ID                    0x54  /* id de 8 bytes (verificado en runtime: va en los RPCs, hallazgo 11) */
#define CHR_DEF                   0x64  /* definición: +0x04 tipo, +0x1C/+0x1F flags de jugador */
#define CHR_POS                   0x70  /* float x, y (vertical), z */
#define CHR_YAW                   0x174 /* float, radianes [-pi, pi] */
#define CHR_CTRL                  0x31C /* controlador de jugador (+0x48 = activo) */
#define DEF_TYPE                  0x04
#define DEF_FLAG_1C               0x1C
#define DEF_FLAG_1F               0x1F
#define CTRL_ACTIVE               0x48

/* ---- Cámara (hallazgo 04) ---- */
#define CAMMGR_ACTIVE             0x1DC /* cámara activa */
#define CAM_QUAT                  0x2C  /* float x4 */
#define CAM_POS                   0x3C  /* float x3 */

/* ---- Red del engine (hallazgo 10) ---- */
#define NETZ_MASK                 0x10  /* 2 dwords: canales sucios */
#define NETZ_TRANSPORT            0x69C /* NULL en retail (esperado) */
#define AIMP_RVA_NET_SESSION      0x017E1BD4u  /* DAT_01be1bd4 = sesión */
#define SESSION_PROVIDER          0x00  /* NULL en retail (esperado) */
#define SESSION_FLAG_2C           0x2C
#define SESSION_FLAG_2D           0x2D
#define QA_SINK                   0x00  /* sumidero; NULL en retail */
#define QA_HANDLERS               0x08
#define QA_DATA                   0x30
#define QA_SIZE                   0x34
/* La cola A también está en un global: DAT_01be1bc8, que solo escribe su
 * constructor FUN_00a2a340 (0xA2A3D7). Lo usa el wrapper de los productores. */
#define AIMP_RVA_QUEUE_A          0x017E1BC8u
/* Cola B = buffer de la sesión (FUN_00a2a760: +0x14 objeto buffer, +0x18 datos,
 * +0x1C tamaño; sin lock). FUN_00a2a5c0 solo lo entrega al proveedor de red; sin
 * proveedor lo descarta cada frame. */
#define SESSION_QDATA             0x18
#define SESSION_QSIZE             0x1C

/* ---- Catálogo de endpoints RPC (hallazgo 10, partes 5 y 7; experimento 3.5) ----
 * Listas estáticas que llenan inicializadores globales; RegisterAll asigna los ids en
 * el orden de la lista: cola A = FUN_00a2a2b0 (lista DAT_01be1bcc, tabla [colaA+0x08],
 * cantidad +0x0C); sesión = FUN_00a2a620 (lista DAT_01be1bd0, tabla [sesión+0x08]).
 * Endpoint: +0x00 next, +0x04 fn (handler: fn(ctx, payload) -> bytes), +0x08 ctx, +0x0C u16 tipo. */
#define AIMP_RVA_RPC_LIST_A       0x017E1BCCu
#define AIMP_RVA_RPC_LIST_S       0x017E1BD0u
#define EP_NEXT                   0x00
#define EP_FN                     0x04
#define EP_CTX                    0x08
#define EP_TYPE                   0x0C
#define QA_NHANDLERS              0x0C
#define SESSION_NHANDLERS         0x0C

/* ---- Productores de mensajes (hallazgo 10, parte 3; experimento 3.6) ----
 * Wrappers cdecl (tipo u16, datos, tamaño) -> encolar. Prólogo verificado en el
 * archivo, sin relocations en los 14 bytes:
 *   55 push ebp | 8B EC mov ebp,esp | 8B 45 10 mov eax,[ebp+10] | 8B 4D 0C mov ecx,[ebp+0C]
 *   8B 55 08 mov edx,[ebp+8] | 50 push eax | 51 push ecx   (sigue MOV ECX,[global] relocado)
 * A: FUN_00a2a290 (31 callers) -> FUN_00a2a160(cola A). B: FUN_00a2a810 (41) -> FUN_00a2a760(sesión). */
#define AIMP_RVA_ENQUEUE_A        0x0062A290u
#define AIMP_RVA_ENQUEUE_B        0x0062A810u
#define AIMP_ENQUEUE_STEAL        6
static const uint8_t AIMP_ENQUEUE_PROLOGUE[14] __attribute__((unused)) = {
    0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x10, 0x8B, 0x4D, 0x0C, 0x8B, 0x55, 0x08, 0x50, 0x51
};

/* ---- Scripts de CATHODE: disparo de pines de salida (hallazgo 15, fase 6) ----
 * FUN_008be0d0 = EntityInterface::vt[+0x394] (lo heredan 777 clases de entidad con RTTI y las
 * vtables concretas, p. ej. TriggerSimple 0x01261EB8). Lo llaman los wrappers por pin
 * (FUN_008bd920: this->vt[0x394](ctx, &pin, msg, 0.0, 0)), p. ej. on_triggered/on_finished.
 * thiscall(this = subobjeto EntityInterface, ctx*, pin*, msg, double demora, flag), ret 0x18.
 * Prólogo: 55 push ebp | 8B EC mov ebp,esp | 6A FF push -1 | 68 <imm32 relocado> push SEH. */
#define AIMP_RVA_FIRE_PIN         0x004BE0D0u
#define AIMP_FIRE_PIN_STEAL       5
static const uint8_t AIMP_FIRE_PIN_PROLOGUE[6] __attribute__((unused)) = { 0x55, 0x8B, 0xEC, 0x6A, 0xFF, 0x68 };
/* EntityInterface: +0x04 MemoryRefPtr a la tabla de links {+8 n, +0xC entradas de 12 bytes:
 * [0] ShortGuid del pin, [8] primer link}; link: +0x08 destino, +0x0C siguiente.
 * +0x08: índice (24 bits) en la tabla global de entidades [0x0174DFB0] | flags (8 bits). */
#define ENT_LINKS                 0x04u
#define ENT_INDEX                 0x08u
#define AIMP_RVA_ENTITY_TABLE     0x0134DFB0u  /* DAT_0174dfb0: puntero a {+0 array, +4 capacidad (potencia de 2), +8 cantidad} */
/* Ojo: esa tabla es un caché de tablas de links (FUN_008bd720 "CATHODE:update_cache"; entra quien
 * ya resolvió sus links), no un registro de todas las entidades (hallazgo 16). */
#define ENT_VT_FIRE               0x394u       /* slot de la vtable de EntityInterface = FUN_008be0d0 */
/* Objeto completo de una entidad (hallazgo 15): +0x08 handle al CompositeInstance padre,
 * +0x0C ShortGuid de la entidad, +0x10 ShortGuid del tipo. Handle: +4 refcount, +0xC objeto. */
#define OUT_PARENT                0x08u
#define OUT_ID                    0x0Cu
#define OUT_TYPE                  0x10u
#define HANDLE_OBJ                0x0Cu
/* CATHODE::CompositeInstance (hallazgo 16): vtable primaria 0x013E1D2C (ctor FUN_00965720; la de
 * EntityInterface, 0x013E196C, en +0x1C). +0x2C = refptr a {+8 cantidad, +0xC handles de los
 * hijos}; FUN_00964d80 busca un hijo por ShortGuid con FUN_00943bf0(&this->m_2c, &id, FUN_009616f0),
 * que compara handle->obj->+0x0C con el id. */
#define AIMP_RVA_VT_COMPOSITE     0x00FE1D2Cu
#define COMP_CHILDREN             0x2Cu

/* ---- Objetos arrojados y colocados (hallazgo 17) ----
 * Pool de 0x80 entradas de 12 bytes ([0] en uso, [4] handle del composite) en [0x016F0DE4]
 * (lo crea FUN_007d7650). Tirar: FUN_007b5050 thiscall(pool, float m[16]*, float vel[3]*,
 * float a3 (15.0), const char *plantilla, float time_left), ret 0x14; un solo caller,
 * FUN_007b9500 (evento de animación "spawn_projectile"). Colocar: FUN_007b5190 thiscall(pool,
 * float m[16]*, const char *plantilla, float time_left), ret 0xC (callers FUN_007c7ef0 y
 * FUN_007d4a00, "place_ied"). Las dos empiezan con el prólogo SEH de MSVC:
 *   64 A1 00 00 00 00 mov eax,fs:[0] | 6A FF push -1 | 68 <imm32 relocado> push handler
 * Se pisan los 6 bytes del MOV (sin relocations ni direccionamiento relativo al EIP). */
#define AIMP_RVA_THROW_POOL       0x012F0DE4u
#define AIMP_RVA_THROW_SPAWN      0x003B5050u
#define AIMP_RVA_THROW_PLACE      0x003B5190u
/* Dónde se asentó el arrojable (corridas 53-54, sonda con caminos; 2026-11-15):
 *   entrada del pool (pool+4+i*12: flag u8, handle +4) -> handle+0xC = CATHODE::TemporaryEntity (vt 0x13C8024)
 *   -> TemporaryEntity+0x80 = handle -> +0xC = entidad con vt RVA 0xE5B5C8 (sin RTTI) -> +0x24 = posición (vuelo y reposo).
 *   Visto igual en 3 bengalas remotas (run54). Se verifica la vtable antes de leer.
 * Liberar una entrada: FUN_007a10f0 thiscall(pool, id_lo, id_hi), ret 8 (lo que hace el composite con
 *   "kill_explosive", callback en 0x7ADC00): busca la entrada cuyo objeto da ese id con FUN_008c3360
 *   thiscall(obj, u32 out[2]) ret 4, la marca libre, pone obj+0x2D |= 1 y suelta el handle. */
#define TEMPENT_POS_HANDLE        0x80u
#define THROWN_POS                0x24u
#define AIMP_RVA_VT_THROWN_POS    0x00E5B5C8u
#define AIMP_RVA_THROW_RELEASE    0x003A10F0u
#define AIMP_RVA_ENT_IDS          0x004C3360u
static const uint8_t AIMP_ENT_IDS_PROLOGUE[] = { 0x55, 0x8B, 0xEC, 0x51, 0x56, 0x8B, 0xF1, 0x8B, 0x46, 0x08 };
#define AIMP_THROW_STEAL          6
static const uint8_t AIMP_THROW_PROLOGUE[9] __attribute__((unused)) = {
    0x64, 0xA1, 0x00, 0x00, 0x00, 0x00, 0x6A, 0xFF, 0x68
};
#define THROW_POOL_SLOTS          0x80
#define THROW_POOL_STRIDE         0x0C

/* ---- Control de personajes (NOTES 2026-11-15; hallazgos 17 y 18) ----
 * Character+0x31C = controlador de jugador (0x4C bytes; FUN_007b2630 -> FUN_0078fb90; +0x48 activo).
 * Character+0x36C = acción principal (FUN_0064f6e0): +0x0C y +0x10 punteros a bloques [largo][datos],
 * +0x19 id/secuencia de la acción. Character+0x2E4 = índice de jugador (1 si el nombre empieza con
 * "PLAYER_2", FUN_007cc400).
 * SwitchCommand = FUN_00678e20 thiscall(controlador de comandos, comando), ret 4; comando+0x28 = tipo
 * (nombres en 0x0163D010: NONE, IDLE, DIE, GOTO, …, READ_GAMEPAD_1 (0x11), …); controlador+0x0A & 4 =
 * [TASK] (si no, [SCRIPT]). Prólogo: 81 EC 00 01 00 00 sub esp,0x100 | 56 push esi | 8B F1 mov esi,ecx. */
#define CHR_PLAYER_INDEX          0x2E4
#define CHR_ACTION                0x36C
#define CTRL_SIZE                 0x4C
#define ACTION_BLOCK_A            0x0C
#define ACTION_BLOCK_B            0x10
#define ACTION_ID                 0x19
#define AIMP_RVA_SWITCH_COMMAND   0x00278E20u
#define AIMP_SWITCH_COMMAND_STEAL 6
static const uint8_t AIMP_SWITCH_COMMAND_PROLOGUE[9] __attribute__((unused)) = {
    0x81, 0xEC, 0x00, 0x01, 0x00, 0x00, 0x56, 0x8B, 0xF1
};
#define AIMP_RVA_COMMAND_NAMES    0x0123D010u  /* char*[20] */
#define COMMAND_TYPES             20
#define CMD_TYPE                  0x28
#define CMDCTRL_FLAGS             0x0A
/* Controlador de comandos de un personaje: Character+0x3820, con +0x34 = el Character (corrida 20,
 * 4 NPCs). +0x04 = comando actual. Un comando guarda sus dos ids de dueño (8 bytes c/u) en +0x34 y
 * +0x3C (FUN_0067e660). MOVE_TOWARDS = tipo 5 (CMD_MoveTowards, hallazgo 19):
 *   empezar   FUN_0067e980 thiscall(ctrl, a[8]*, b[8]*, destino 3x4*, parámetros*, never_succeed), ret 0x14
 *   actualizar FUN_006797a0, misma firma (busca el comando por (a, b) y le cambia destino y parámetros)
 * Del destino se lee la traslación (+0x0C, +0x1C, +0x2C). Parámetros (0x1C bytes, FUN_00677670):
 * +0x00 move_type (enum MOVE; 1 por defecto en el script), +0x04 disallow_traversal, +0x08
 * should_be_aiming, +0x09 use_current_target_as_aim, +0x10 id de AimTarget, +0x18 float (0,1). */
#define CHR_CMDCTRL               0x3820  /* controlador de tareas de la IA ([TASK]) */
/* Corrida 26: hay dos controladores consecutivos de 0x2B0 bytes (0x10 + 2 slots de 0x150). El de scripts
 * ([SCRIPT]) está en Character+0x3570: ConditionHasScript (FUN_006eaa80) mira sus +0/+4 y ActionScript
 * (FUN_006d2830) ejecuta su comando. Ahí hay que dar el MOVE_TOWARDS para que lo ejecute la rama cinemática. */
/* Esqueleto (2026-11-17, lector de memoria, 5 personajes): Character+0x600 -> +0x1C -> +0x60 = nombre ("MALE",
 * "FEMALEFP"), seguido de los índices de los padres de cada hueso. */
#define CHR_SKEL_OWNER            0x600
#define SKEL_OWNER_SKEL           0x1C
#define SKEL_NAME                 0x60
#define CHR_SCRIPTCTRL            0x3570
#define CMDCTRL_OWNER             0x34
#define CMDCTRL_EXEC              0x00  /* comando en ejecución (FUN_00677990 revisa +0 y +4; corrida 21) */
#define CMDCTRL_CURRENT           0x04  /* comando pendiente: lo pone SwitchCommand */
#define CMD_VT_CANCEL             0x24  /* vt+0x24: cancelar (FUN_00677ad0: evento 0x100004 al dueño y libera el slot) */
#define CMD_OWNER_A               0x34
#define CMD_OWNER_B               0x3C
#define CMD_TYPE_MOVE_TOWARDS     5
/* Índices de la tabla de nombres (AIMP_RVA_COMMAND_NAMES, hallazgo 19): NONE, IDLE, DIE, GOTO, GOTO_COVER,
 * MOVE_TOWARDS, FOLLOW, PLAY_ANIMATION... Corrida 29: la IA del avatar arranca un PLAY_ANIMATION en su
 * controlador de tareas al recibir la orden, y si se lo teletransporta mientras dura, cae del piso. */
#define CMD_TYPE_PLAY_ANIMATION   7
/* enum MOVE (tabla de nombres de los enums de los scripts en VA 0x0130FD18: "MOVE" y después SLOW_WALK, WALK,
 * FAST_WALK, RUN, OBSOLETE_1, OBSOLETE_2, TELEPORT). WALK = 1 es el valor por defecto de los scripts y con él
 * el avatar camina a ~1,2 m/s (corridas 27-30). */
#define MOVE_TYPE_WALK            1
#define MOVE_TYPE_RUN             3
#define MOVE_PARAMS_SIZE          0x1C
/* Layout de los parámetros (0x1C bytes), de la entidad de script CMD_MoveTowards: FUN_0052d600 los llena con
 * los getters FUN_008e23f0..FUN_008e2660, cada uno con el ShortGuid de su nombre (globals 0x01750950..0x01750988,
 * inicializados en 0x011586xx..0x011587xx). Los bool valen 0 por defecto y arrived_radius, 0,6 (DAT_011c6824).
 *   +0x00 move_type (u32)          +0x08 should_be_aiming          +0x0C always_stop_at_radius
 *   +0x04 disallow_traversal       +0x09 use_current_target_as_aim +0x0D stop_at_radius_if_lined_up
 *   +0x05 enable_lookaround        +0x0A DestinationIsBackstage    +0x0E maintain_current_facing
 *   +0x06 use_stopping_anim        +0x0B allow_to_use_vents        +0x0F start_instantly
 *   +0x07 continue_from_previous_move                              +0x10 AimTarget (8 bytes)
 *   +0x18 arrived_radius (float) */
#define MOVE_PARAMS_FLAGS         0x04  /* 12 bool, +0x04..+0x0F (AIMP_GHOST_WALK_FLAGS: bit i = byte +0x04+i) */
#define MOVE_PARAMS_NFLAGS        12
#define MOVE_PARAMS_F18           0x18  /* arrived_radius */
/* Árbol de comportamiento del civil (DATA/BEHAVIOR/NPC_INNOCENT_BEHAVE.XML): los comandos de script solo se
 * ejecutan en la rama ConditionHasMotivation(CINEMATIC_MOTIVATION) -> ConditionHasScript -> ActionScript.
 * Evaluación de ConditionHasMotivation: FUN_006d3630 thiscall(nodo, agente, x) -> bool, **ret 8** (x no se usa;
 * corrida 25: declarado con ret 4 hizo caer el juego); nodo+0x14 = tipo
 * (CINEMATIC = 1, FUN_006c9370); lee [agente+0x31EC]+0x1B+tipo. ConditionHasScript (FUN_006eaa80): agente+0x3570
 * o +0x3574 no nulos. Prólogo: 8B 44 24 04 mov eax,[esp+4] | 8B 80 EC 31 00 00 mov eax,[eax+0x31EC] (10 bytes,
 * sin direccionamiento relativo; sigue test/jz rel32). */
#define AIMP_RVA_HAS_MOTIVATION   0x002D3630u
#define AIMP_HAS_MOTIVATION_STEAL 10
static const uint8_t AIMP_HAS_MOTIVATION_PROLOGUE[10] __attribute__((unused)) = {
    0x8B, 0x44, 0x24, 0x04, 0x8B, 0x80, 0xEC, 0x31, 0x00, 0x00
};
#define BTNODE_MOTIVATION_TYPE    0x14
#define MOTIVATION_CINEMATIC      1
#define CHR_STRIDE                0x42D0  /* los Character están en un arreglo (corrida 20) */
#define AIMP_RVA_CMD_MOVE_START   0x0027E980u
#define AIMP_RVA_CMD_MOVE_UPDATE  0x002797A0u
/* Comando IDLE con postura (2026-11-15): FUN_0067db10 thiscall(ctrl, a[8]*, b[8]*, desired_stance, float (1,0),
 * should_face_target, should_raise_gun_while_turning, idle_style, lock_cameras, anchor, start_instantly), ret 0x28.
 * Lo usa la entidad de script del idle (FUN_0052e570). desired_stance = valor del enum CHARACTER_STANCE (por los
 * ShortGuids vecinos: DONT_CHANGE, DEFAULT, CROUCHED, IN_COVER...; el orden no está verificado). Mismo prólogo
 * que FUN_0067e980. */
#define AIMP_RVA_CMD_IDLE         0x0027DB10u
/* Agacharse (2026-11-16, estático): FUN_007cae20 thiscall(Character), ret simple: si el personaje no tiene
 * controlador de jugador activo (Character+0x31C nulo o su +0x48 en 0) y Character+0x2AF == 0, pone +0x2AF = 1
 * y le agrega la etiqueta de animación "CROUCHED" (FUN_007e0400). FUN_007cae90 hace lo contrario
 * (FUN_007e0460). Las llaman el nodo de script de agacharse, un comando (FUN_00687b60) y FUN_007cfd10.
 * ConditionIsCrouching (FUN_006eaf00) lee Character+0x2AF. */
#define AIMP_RVA_CHR_CROUCH       0x003CAE20u
#define AIMP_RVA_CHR_UNCROUCH     0x003CAE90u
#define CHR_CROUCHED              0x2AF /* u8 */
/* Tabla de posturas de locomoción en Character+0x3E2C (FUN_00784df0 thiscall(tabla, i, valor)): [i] = puede,
 * [6+i] = forzada, [0xC+i] = efectiva (= puede ? valor : 0, o la forzada si no es 0). i = 2 es agacharse:
 * FUN_007cae20 pone la efectiva (+0x3E3A) en 1 solo si +0x3E2E != 0. La locomoción (0x64xxxx-0x67xxxx) lee +0x3E3A.
 * Corrida 65: en el civil +0x3E2E = 0, +0x2AF queda en 1 y sigue parado. */
#define CHR_STANCE_CAN_CROUCH     0x3E2E
#define CHR_STANCE_CROUCH         0x3E3A
static const uint8_t AIMP_CHR_CROUCH_PROLOGUE[10] __attribute__((unused)) = {
    0x56, 0x8B, 0xF1, 0x80, 0xBE, 0x2E, 0x3E, 0x00, 0x00, 0x00
};
static const uint8_t AIMP_CHR_UNCROUCH_PROLOGUE[9] __attribute__((unused)) = {
    0x56, 0x8B, 0xF1, 0x8A, 0x86, 0x34, 0x3E, 0x00, 0x00
};
#define MOVE_TYPE_FAST_WALK       2
static const uint8_t AIMP_CMD_MOVE_START_PROLOGUE[10] __attribute__((unused)) = {
    0x56, 0x8B, 0xF1, 0x8B, 0x4E, 0x04, 0x85, 0xC9, 0x74, 0x0E
};
static const uint8_t AIMP_CMD_MOVE_UPDATE_PROLOGUE[10] __attribute__((unused)) = {
    0x8B, 0x44, 0x24, 0x08, 0x8B, 0x54, 0x24, 0x04, 0x50, 0x52
};


/* Invencibilidad (2026-11-15, estático): CHR_SetInvincibility (FUN_004937b0, parámetro damage_mode, enum
 * DAMAGE_MODE = DAMAGED_BY_ALL, DAMAGED_BY_PLAYER_ONLY, INVINCIBLE) escribe en el Character: INVINCIBLE
 * pone +0x2EA |= 8 y +0x2E8 |= 8; BY_PLAYER_ONLY solo +0x2EA; BY_ALL limpia los dos. La función central de
 * daño FUN_007caac0 (thiscall sobre el componente de salud) sale sin hacer nada si (componente+0x24)->+0x2E8 != 0.
 * El componente está embebido en Character+0x320 (salud u16 en componente+0x1C = Character+0x33C, máxima en
 * +0x33E; FUN_00493ea0) y su +0x24 apunta al Character. */
#define CHR_HEALTHCOMP            0x320
#define HEALTHCOMP_OWNER          0x24
#define CHR_INVINCIBLE            0x2E8
#define CHR_PLAYER_ONLY_DAMAGE    0x2EA
#define CHR_HEALTH                0x33C

#endif

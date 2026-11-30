/* Traza (y reinyección experimental) de los pines de salida de CATHODE (hallazgo 15; fase 6).
 *
 * Todo pin de salida que dispara una entidad de script pasa por EntityInterface::vt[+0x394]
 * = FUN_008be0d0 (777 clases con RTTI lo heredan, y también las vtables concretas sin RTTI,
 * p. ej. la de TriggerSimple 0x01261EB8). Firma (asm de FUN_008bd920 y FUN_008be0d0):
 *     thiscall(EntityInterface *this, Handle **ctx, uint32 *pin, Msg **msg, double demora, flag), ret 0x18
 * - ctx: puntero a un handle refcontado (+4 refcount atómico, +0xC objeto completo de la entidad;
 *   corrida 15: siempre la propia entidad, a 0x14..0x20 bytes antes de this).
 * - objeto completo: +0x0C ShortGuid de la entidad (está en el COMMANDS.PAK del nivel) y +0x10
 *   ShortGuid del tipo ("TriggerSimple", "Door", ...). Corrida 15: 78/78 y 77/77 en el PAK.
 * - msg: puntero a un objeto de 0x28 bytes de un pool (refcount en +0x24, FUN_0091e1e0); +0x20 flags.
 * FUN_008be0d0 busca el pin en la tabla de links de la entidad (this+4) y, por cada link, dispara
 * el destino directo o lo encola en el entity manager con la demora (FUN_009271c0).
 *
 * AIMP_TRACE_PINS=1: solo mira. Por cada (entidad, pin) loguea las primeras apariciones y cuenta el
 * resto; la tabla se vacía en cada cambio de nivel.
 * AIMP_PINS_FILE=ruta (experimento del paso 3): archivo de comandos que se relee cuando cambia.
 *     FIRE <pid o id de entidad, hex> <pin hex>   (pid = ruta de composites, único en el nivel)
 * vuelve a disparar ese pin sobre la entidad (tiene que haber disparado algún pin desde que cargó el
 * nivel), con copias propias del handle y del mensaje del primer disparo visto (refcount alto: el motor
 * nunca las libera). Corre en el thread principal, entre frames.
 *     FIRE <pid> <pin> [flags]  también funciona sin disparo previo, con el índice (abajo) y una
 *                               plantilla de mensaje (mismo pid y pin, mismo tipo y pin, mismo pin...).
 *     INDEX                     rearma el índice y lo verifica contra lo visto.
 *
 * Índice pid -> entidad (hallazgo 16): los CompositeInstance guardan sus hijos en +0x2C (refptr a
 * {+8 cantidad, +0xC handles}); se recorre el árbol desde las raíces (subiendo por +0x08 desde
 * cualquier entidad que haya disparado) y el pid se calcula con la pila de ancestros, igual que
 * path_id. El subobjeto EntityInterface (el this del disparo) es el primer puntero del objeto completo
 * a una vtable del módulo con FUN_008be0d0 en +0x394.
 *
 * AIMP_SYNC_PINS=1 (fase 6, paso 4; requiere AIMP_NET): reglas AIMP_SYNC_PINS_LIST = "tipo:pin,..."
 * (hex; pin * = todos). En el host, cada disparo natural que cumple una regla sale como evento
 * AIMP_EVT_PIN. En el cliente, todo disparo que cumple una regla se bloquea (no se llama al original)
 * salvo el que inyecta el mod al aplicar un evento del host (y solo ese: lo que dispara en cadena y
 * cumple una regla también se bloquea, porque el host lo manda aparte).
 * AIMP_SYNC_PINS_SHARED = "pid:pin,..." (hex; 2026-11-21, corrida 152): pines compartidos en los dos sentidos. El disparo
 * natural de uno de esos (pid, pin) lo manda el que lo hizo (host o cliente) y el otro lo reinyecta; no se bloquea nada y
 * lo reinyectado no se vuelve a mandar. Para "usar" que el avatar no puede hacer (arquetipo Archetypes\Gameplay\Use: el
 * RPC 0x26 con el NPC como actor no dispara nada, corrida 119). Por defecto, el robot barredor de HAB_ShoppingCentre
 * (Shopping_Center_1/Use_ActivateSweeper/UI_Icon_1.start; FIRE verificado en la corrida 152). Los pids salen de
 * work/tools/cathode-dump.sh (columna pid). No van acá los usos que mueven al jugador (soplete, palancas, mapas).
 * AIMP_SYNC_PINS_SHARED_IDS = "id:pin,..." (hex; corridas 163-164): lo mismo, pero por id de entidad (el ShortGuid de la
 * entidad dentro de su composite: igual en todas las instancias de ese composite), para cualquier pid. Por defecto, las
 * puertas: Archetypes\Misc_Subarchetypes\Door_Mechanism/IsLocked (LogicSwitch, id 09de34ae, único en todos los niveles)
 * .true_now_false (052a6840): toda forma de abrir una puerta (palanca, tarjeta, hackeo, soplete) termina ahí; reinyectado
 * en la otra máquina, la puerta queda desbloqueada y se abre al acercarse (sin animar a nadie).
 * Sin eco: al aplicar un compartido del otro, durante 2 s no se mandan los compartidos propios (la cascada local, como el
 * mecanismo del otro lado de la puerta, se dispara de forma natural).
 * AIMP_SYNC_PINS_SHARED_MAP = "id:pin>id2:pin2,..." (hex; corrida 168): un disparo natural de (id, pin) se manda como el
 * pin2 de la entidad hermana id2 (mismo composite; el pid se calcula con la cadena de ancestros de la que disparó), que el
 * otro reinyecta (id2:pin2 tiene que estar en los compartidos por id). Por defecto, las cajas con botín
 * (Archetypes\Gameplay\Container_SCRIPT): el contenido no se sortea al cargar sino al abrir la caja por primera vez,
 * del pool de ítems del nivel (AllocateGCItemsFromPool_1, id c30b5218, on_success de4f553f / on_failure 7c9ec1c7), y
 * cada máquina tiene su pool: el primero que la abre la sortea y en la otra máquina la caja queda saqueada
 * (UI_Container_1, id e10e7b26, emptied 5d29c014: se cierra y se oculta el "usar").
 * AIMP_SYNC_PINS_ZONES=1 (por defecto desde el 2026-11-30 a la noche, pedido del usuario después de jugar el aeropuerto:
 * "mejor que el primero que llegue o interactúe con algo lo triggeree"): la zona la dispara en las dos máquinas el
 * primero que entra (host o cliente) y sale cuando no queda adentro nadie que cuente. El cliente igual bloquea su
 * disparo natural y se lo avisa al host, que es el que dispara (así nunca se dispara dos veces).
 * AIMP_SYNC_PINS_ZONES=2 (el pedido anterior, 2026-11-30: "si están vivos varios, deben estar todos; si hay
 * uno solo, avanza solo"): las zonas del jugador (PlayerTriggerBox 2f3efad3, on_entered af66ad73 / on_exited b357f479:
 * diálogos, terminales de misión como la del Torrens, cinemáticas) se disparan cuando pasaron por ellas todos los
 * jugadores que cuentan: con jugador en el mismo nivel, datos frescos y no caídos (death.c). El que entra queda anotado
 * aunque después salga (2026-11-30, partida con el amigo: con "adentro a la vez", las zonas de paso como las luces del
 * pasillo del Torrens no se disparaban nunca; pedido del usuario: que no se bloquee). Ya disparada, la zona sigue adentro
 * mientras quede alguien que cuente adentro: on_exited cuando salieron todos. Cada máquina bloquea su disparo
 * natural y anota si su jugador está adentro (por pid); el cliente se lo avisa al host (AIMP_EVT_ZONE). El host combina y,
 * cuando cambia el resultado, dispara el pin en su máquina (inyectado) y lo manda al cliente (AIMP_EVT_PIN, como antes).
 * Sin compañero que cuente, el disparo natural del host pasa (como sin coop) y se manda. Cuando alguien deja de contar
 * (cae, se va del nivel, se corta), se recalculan todas las zonas; cuando vuelve a contar, no (las que ya se dispararon
 * siguen hasta que alguien salga). AIMP_SYNC_PINS_ZONES=0: solo cuenta el host (lo de antes).
 */
#include "death.h"
#include "pins.h"
#include "tvf_player.h"
#include "game.h"
#include "hook.h"
#include "log.h"

#define PK_SLOTS 65536 /* potencia de 2; claves (entidad, pin) */
#define VT_SLOTS 2048  /* vtables vistas (para el volcado de la primera instancia) */
#define MSG_SIZE 0x28
#define H_SIZE 0x10

typedef struct {
    uint32_t ent, pin;
    uint32_t vt, idx, links;
    uint32_t total, period;
    uint32_t outer, eid, type;
    uint32_t pid, depth; /* id de la ruta de composites (estable entre máquinas) y profundidad */
    uint32_t h, mobj;
    uint32_t t_first; /* GetTickCount del primer disparo */
    uint32_t hsnap[H_SIZE / 4];
    uint32_t msnap[MSG_SIZE / 4];
    uint8_t have_snap, snap_tries;
    /* Identidad cacheada (rendimiento): válida mientras *ctx siga siendo id_h */
    uint8_t have_id;
    uint32_t id_h, id_hout, idx_raw;
} PKey;

typedef void(__attribute__((fastcall)) * FireFn)(void *self, void *edx, void *ctx, const uint32_t *pin, void *msg,
                                                 double delay, uint32_t flag);

static AimpHook g_hk;
static FireFn g_orig;
static int g_on, g_per_key = 2, g_max_lines = 20000;
static CRITICAL_SECTION g_cs;
static PKey g_keys[PK_SLOTS];
static uint32_t g_nkeys, g_lines, g_fires, g_fires_period, g_full, g_other_thread, g_level, g_injected;
static uint32_t g_vts[VT_SLOTS], g_nvts;
static volatile LONG g_depth_max;
static int t_depth;     /* anidamiento en el thread principal: un pin dispara a otro directamente */
static int g_injecting; /* el disparo actual lo hizo el mod */
static volatile uint32_t g_win_until, g_win_lines; /* ventana después de una inyección: se detalla todo */
static wchar_t g_file[MAX_PATH];
static FILETIME g_file_time;
static int64_t g_next_file_check, g_freq;

/* Inyección en curso: solo ese (entidad, pin) pasa el bloqueo del cliente. */
static volatile uint32_t g_inj_ent, g_inj_pin;

/* ---- Índice pid -> entidad (hallazgo 16) ---- */
#define IX_SLOTS 262144 /* corrida 20: HAB_ShoppingCentre llenó 65536 (tope del 75 %: 49152 de ~93 mil nodos) */
#define VC_SLOTS 8192
#define MAX_DEPTH 32
typedef struct {
    uint32_t pid, outer, ent, h, vt, eid, type, depth;
} IxEnt;
static IxEnt g_ix[IX_SLOTS];
static uint32_t g_nix, g_ix_coll, g_ix_full, g_ix_ms, g_ix_builds, g_ix_at;
static int g_ix_dirty = 1;
static uint32_t g_vc_key[VC_SLOTS];
static uint8_t g_vc_val[VC_SLOTS]; /* 1 = vtable de EntityInterface, 2 = no */
static uint32_t g_level_at;        /* GetTickCount del último cambio de nivel */
static int g_ix_auto_done;

/* ---- Volcado de mensajes: el primero de cada (tipo, pin) ---- */
#define MD_SLOTS 4096
static uint32_t g_md_type[MD_SLOTS], g_md_pin[MD_SLOTS], g_nmd;

/* ---- Sincronización (AIMP_SYNC_PINS) ---- */
#define RULES_MAX 32
#define OUT_MAX 128
#define PEND_MAX 128
typedef struct {
    uint32_t type, pin;
    int any;
} Rule;
typedef struct {
    uint32_t pid, pin, type, eid, mflags;
} PinEvt;
typedef struct {
    PinEvt p;
    uint32_t level, seq, at, told;
} PinPend;
typedef struct {
    PinEvt p;
    uint16_t kind; /* AIMP_EVT_PIN o AIMP_EVT_ZONE */
} OutEvt;
static AimpNet *g_net;
static int g_sync; /* 0 apagada, 1 host (manda), 2 cliente (bloquea y aplica) */
static Rule g_rules[RULES_MAX];
static int g_nrules;
#define SHARED_MAX 64
static uint32_t g_sh_pid[SHARED_MAX], g_sh_pin[SHARED_MAX];
static int g_nshared;
static const char k_default_shared[] = "44be5383:830c2104";
static uint32_t g_shi_eid[SHARED_MAX], g_shi_pin[SHARED_MAX];
static int g_nshared_id;
/* + la radio (2026-11-30): AYZ\_Props_\Dynamic\Habitation\Boombox/IsOn (LogicGate, id 47dc65c3: solo eso en los 15 Boombox
 * de 10 niveles del volcado) .on_allowed (2bff4de1: apaga sonido y luz) / .on_disallowed (e99b26f6: los prende). */
static const char k_default_shared_ids[] = "09de34ae:052a6840,e10e7b26:5d29c014,47dc65c3:2bff4de1,47dc65c3:e99b26f6";
/* AIMP_SYNC_PINS_SHARED_TYPES = "tipo:pin,..." (2026-11-30, aeropuerto con el amigo: el generador y la terminal que activó
 * él no hacían efecto en el host; el avatar no puede hacer interacciones en primera persona). Como los compartidos, pero
 * para cualquier entidad de ese tipo (el de la columna 4 del volcado; para un composite, el de su plantilla), menos los
 * PROXY (vtable rva 0xF1271C: los 88 disparos de PROXY de la traza del aeropuerto, y solo ellos), que repiten el pin del
 * composite al que apuntan y si no se dispararía dos veces. Por defecto: AYZ\Controls\Wall_Generator (a493a82b)
 * .complete (80170d7d) y TerminalContent (ff945a1e, las opciones de las terminales: power_on, kill_power...)
 * .selected (ec54919a). 2026-11-30 (censo de los volcados: composites con un "usar"): las otras estaciones de energía
 * terminan con la misma salida complete (80170d7d): AYZ\_Props_\Interactive\Generic\Power_Generator_Control (1a410713;
 * SCI_HospitalLower Power_Generator_LEFT/RIGHT, ENG_ReactorCore, HAB_CorporatePent) y AYZ\Controls\Electric_Junction
 * (4229846f; ENG_ReactorCore, SCI_AndroidLab, Solace, TECH_Hub). Mismo mecanismo que el generador. Corrida 205: el complete de
 * Power_Generator_LEFT inyectado en el hospital arranca la cadena del guion (botones de la puerta, chispas); la
 * Electric_Junction, sin probar. */
#define VT_PROXY_RVA 0x00F1271Cu
static uint32_t g_sht_type[SHARED_MAX], g_sht_pin[SHARED_MAX];
static int g_nshared_type;
static const char k_default_shared_types[] = "a493a82b:80170d7d,ff945a1e:ec54919a,1a410713:80170d7d,4229846f:80170d7d";
static uint32_t g_map_eid[SHARED_MAX], g_map_pin[SHARED_MAX], g_map_eid2[SHARED_MAX], g_map_pin2[SHARED_MAX];
static int g_nmap;
static const char k_default_map[] = "c30b5218:de4f553f>e10e7b26:5d29c014,c30b5218:7c9ec1c7>e10e7b26:5d29c014";
static volatile LONG g_sh_quiet_until; /* GetTickCount(): hasta acá no se mandan compartidos (eco de uno aplicado) */
static uint32_t g_n_quiet;
static CRITICAL_SECTION g_out_cs;
static OutEvt g_out[OUT_MAX];
static uint32_t g_nout, g_out_drop;
static PinPend g_pend[PEND_MAX];
static int g_npend;
static uint32_t g_n_sent, g_n_blocked, g_n_applied, g_n_expired, g_sync_lines;
static uint32_t g_pend_ms = 60000;

int pins_enabled(void) { return g_on; }
int pins_sync_enabled(void) { return g_on && g_sync; }
void pins_test_role(int role) { g_sync = role; }

/* Con g_out_cs tomada. */
static void out_push_locked(uint16_t kind, uint32_t pid, uint32_t pin, uint32_t type, uint32_t eid, uint32_t mflags)
{
    if (g_nout >= OUT_MAX) {
        g_out_drop++;
        return;
    }
    OutEvt *o = &g_out[g_nout++];
    o->kind = kind;
    o->p.pid = pid;
    o->p.pin = pin;
    o->p.type = type;
    o->p.eid = eid;
    o->p.mflags = mflags;
}

static void pend_push(const PinEvt *p, uint32_t level, uint32_t seq)
{
    if (g_npend == PEND_MAX) {
        log_printf("PINSYNC: demasiados pines pendientes: se descarta el evento %u", g_pend[0].seq);
        for (int k = 1; k < g_npend; k++)
            g_pend[k - 1] = g_pend[k];
        g_npend--;
    }
    PinPend *q = &g_pend[g_npend++];
    q->p = *p;
    q->level = level;
    q->seq = seq;
    q->at = GetTickCount();
    q->told = 0;
}

/* ---- Zonas de todos los vivos (AIMP_SYNC_PINS_ZONES) ---- */
#define ZONE_SLOTS 4096
#define ZONE_TYPE 0x2F3EFAD3u /* PlayerTriggerBox */
#define ZONE_IN 0xAF66AD73u   /* on_entered */
#define ZONE_OUT 0xB357F479u  /* on_exited */
/* TriggerVolumeFilter (2026-11-30, pedido del usuario: "las interacciones con npcs y todo también que las triggeree el
 * primero en llegar"): volúmenes con filtro (2073 de 8713 en todos los niveles filtran FilterIsAPlayer y muchos de los
 * FilterAnd lo combinan). on_event_entered / on_event_exited, con los mismos flags que la zona (11/12). Su "triggered"
 * (0ff02876) no tiene links en ninguno de los 8713 del volcado: no se sincroniza. */
#define TVF_TYPE 0xF86133D4u
#define TVF_IN 0x98678B2Bu  /* on_event_entered */
#define TVF_OUT 0x4DACE76Au /* on_event_exited */
typedef struct {
    uint32_t pid, type, eid, mfl_in, mfl_out;
    uint8_t used, in_local, in_remote, fired;
    uint8_t seen_local, seen_remote; /* pasó por la zona desde la última salida (aunque ya no esté adentro) */
} Zone;
typedef struct {
    PinEvt p;
    int passed; /* el natural del host pasó (sin compañero que cuente) y ya salió al cliente */
} ZoneChg;
static Zone g_zone[ZONE_SLOTS];
static uint32_t g_nzone, g_zone_full, g_zone_lines;
static int g_zones_on = 1;
/* AIMP_SYNC_PINS_ZONES: 1 = la dispara el primero que entra (por defecto desde el 2026-11-30, pedido del usuario: "mejor
 * que el primero que llegue o interactúe con algo lo triggeree": un NPC del aeropuerto no salía corriendo hasta que
 * llegaban los dos), 2 = cuando pasaron todos los que cuentan, 0 = solo el host (lo de antes). */
static int g_zone_mode = 1;
static int g_z_cl = -1, g_z_cr = -1; /* último "cuenta el host" / "cuenta el compañero" (host) */
static ZoneChg g_zq[OUT_MAX];        /* cambios de presencia del host, para el thread principal (g_out_cs) */
static uint32_t g_nzq, g_zq_drop;
static uint32_t g_n_zone_fired, g_n_zone_wait, g_n_zone_remote, g_n_zone_pass;

/* Solo los TriggerVolumeFilter cuyo filtro exige a la jugadora (tvf_player.h, generado de los volcados): los que filtran
 * NPCs o al Alien siguen siendo del host. Un volumen de NPC (la radio: on_event_entered>NPC_SuspiciousItem.enter) usa
 * el personaje que entró, que viaja en el mensaje: reinyectado con una plantilla sería otro NPC. */
static int tvf_player(uint32_t eid)
{
    int lo = 0, hi = (int)(sizeof k_tvf_player / sizeof k_tvf_player[0]) - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (k_tvf_player[mid] == eid)
            return 1;
        if (k_tvf_player[mid] < eid)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return 0;
}
static int zone_is(uint32_t type, uint32_t pin, uint32_t eid)
{
    return (type == ZONE_TYPE && (pin == ZONE_IN || pin == ZONE_OUT)) ||
           (type == TVF_TYPE && (pin == TVF_IN || pin == TVF_OUT) && tvf_player(eid));
}
static int zone_pin_in(uint32_t pin) { return pin == ZONE_IN || pin == TVF_IN; }
static uint32_t zone_pin(uint32_t type, int in) { return type == TVF_TYPE ? (in ? TVF_IN : TVF_OUT) : (in ? ZONE_IN : ZONE_OUT); }

static Zone *zone_get(uint32_t pid, int create)
{
    uint32_t i = (pid * 2654435761u) & (ZONE_SLOTS - 1);
    for (uint32_t n = 0; n < ZONE_SLOTS; n++, i = (i + 1) & (ZONE_SLOTS - 1)) {
        if (!g_zone[i].used) {
            if (!create || g_nzone >= ZONE_SLOTS * 3 / 4) {
                if (create)
                    g_zone_full++;
                return NULL;
            }
            aimp_memset(&g_zone[i], 0, sizeof g_zone[i]);
            g_zone[i].used = 1;
            g_zone[i].pid = pid;
            g_nzone++;
            return &g_zone[i];
        }
        if (g_zone[i].pid == pid)
            return &g_zone[i];
    }
    return NULL;
}

static void zones_reset(void)
{
    aimp_memset(g_zone, 0, sizeof g_zone);
    g_nzone = 0;
    g_z_cl = g_z_cr = -1;
    EnterCriticalSection(&g_out_cs);
    g_nzq = 0;
    LeaveCriticalSection(&g_out_cs);
}

void pins_test_zone_mode(int mode)
{
    g_zone_mode = mode;
    g_zones_on = mode != 0;
    zones_reset();
}

/* El compañero está en este nivel, con jugador y con datos de hace menos de 3 s (cualquier thread). */
static int zone_partner_here(void)
{
    if (!g_net || !g_net->have_remote || !(g_net->remote.flags & AIMP_FLAG_PLAYER) || g_net->remote.level != g_level)
        return 0;
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart - g_net->remote_at <= 3 * g_freq;
}
static int zone_partner_counts(void) { return zone_partner_here() && !death_remote_is_downed(); }

static const char *zone_where(int in, int seen) { return in ? "adentro" : seen ? "pasó" : "afuera"; }

/* Host, thread principal: dispara el pin de la zona acá (inyectado, con reintento) y lo manda al cliente. */
static void zone_apply(Zone *z, int in, const char *why)
{
    uint32_t pin = zone_pin(z->type ? z->type : ZONE_TYPE, in);
    uint32_t mfl = in ? (z->mfl_in ? z->mfl_in : 0x11000000u) : (z->mfl_out ? z->mfl_out : 0x12000000u);
    PinEvt p = { z->pid, pin, z->type ? z->type : ZONE_TYPE, z->eid, mfl };
    z->fired = (uint8_t)in;
    if (!in) { /* salieron todos: para la próxima entrada cuenta de nuevo quién pasa */
        z->seen_local = z->in_local;
        z->seen_remote = z->in_remote;
    }
    g_n_zone_fired++;
    pend_push(&p, g_level, 0);
    EnterCriticalSection(&g_out_cs);
    out_push_locked(AIMP_EVT_PIN, p.pid, p.pin, p.type, p.eid, p.mflags);
    LeaveCriticalSection(&g_out_cs);
    if (g_zone_lines < 3000) {
        g_zone_lines++;
        log_printf("ZONA pid %08x: %s en las dos máquinas (%s; host %s, cliente %s)", z->pid,
                   in ? (g_zone_mode == 2 ? "ENTRARON" : "ENTRÓ EL PRIMERO") : "SALIERON", why,
                   zone_where(z->in_local, z->seen_local), zone_where(z->in_remote, z->seen_remote));
    }
}

/* Host, thread principal: la zona entra cuando entra el primero (AIMP_SYNC_PINS_ZONES=1) o cuando pasaron todos los que
 * cuentan (=2), y sale cuando no queda ninguno de los que cuentan adentro. */
static void zone_eval(Zone *z, const char *why)
{
    int cl = !death_is_downed(), cr = zone_partner_counts();
    if (!cl && !cr)
        return; /* nadie cuenta (caídos los dos): no cambia */
    int anyone = (cl && z->in_local) || (cr && z->in_remote);
    int want = z->fired || g_zone_mode != 2 ? anyone : (!cl || z->seen_local) && (!cr || z->seen_remote);
    if (want != (int)z->fired) {
        zone_apply(z, want, why);
        return;
    }
    if (g_zone_lines >= 3000)
        return;
    if (!want && g_zone_mode == 2 && (z->seen_local || z->seen_remote)) {
        g_n_zone_wait++;
        g_zone_lines++;
        log_printf("ZONA pid %08x: espera a todos (%s; host %s%s, cliente %s%s)", z->pid, why, zone_where(z->in_local, z->seen_local),
                   cl ? "" : " (no cuenta)", zone_where(z->in_remote, z->seen_remote), cr ? "" : " (no cuenta)");
    } else if (want && ((cl && !z->in_local) || (cr && !z->in_remote))) {
        g_zone_lines++;
        log_printf("ZONA pid %08x: sigue adentro mientras quede alguien (%s; host %s, cliente %s)", z->pid, why,
                   z->in_local ? "adentro" : "afuera", z->in_remote ? "adentro" : "afuera");
    }
}

/* Host, AIMP_SYNC_PINS_ZONES=1: ¿el disparo natural del host puede pasar tal cual? Al entrar, si la zona no estaba
 * disparada (es el primero); al salir, si estaba disparada y el cliente no está adentro (es el último). Así el natural
 * conserva su mensaje (quién entró) en vez de reinyectarse con una plantilla. Solo en el thread principal (la tabla de
 * zonas es de ese thread); en otro, como antes (se bloquea y decide zones_frame). */
static int zone_host_natural_ok(uint32_t pid, int in)
{
    if (g_zone_mode == 2 || GetCurrentThreadId() != g_aimp_main_tid)
        return 0;
    Zone *z = zone_get(pid, 0);
    if (in)
        return !z || !z->fired;
    return z && z->fired && !z->in_remote;
}

/* Host, thread principal: cambios de presencia del host y de quién cuenta. */
static void zones_frame(void)
{
    ZoneChg tmp[OUT_MAX];
    uint32_t n, drop;
    EnterCriticalSection(&g_out_cs);
    n = g_nzq;
    drop = g_zq_drop;
    aimp_memcpy(tmp, g_zq, n * sizeof tmp[0]);
    g_nzq = 0;
    g_zq_drop = 0;
    LeaveCriticalSection(&g_out_cs);
    if (drop)
        log_printf("ZONA: %u cambios de presencia perdidos (cola llena)", drop);
    for (uint32_t i = 0; i < n; i++) {
        int in = zone_pin_in(tmp[i].p.pin);
        Zone *z = zone_get(tmp[i].p.pid, 1);
        if (!z) {
            /* Tabla llena: el disparo natural se bloqueó; se aplica tal cual para no perderlo. */
            if (!tmp[i].passed) {
                pend_push(&tmp[i].p, g_level, 0);
                EnterCriticalSection(&g_out_cs);
                out_push_locked(AIMP_EVT_PIN, tmp[i].p.pid, tmp[i].p.pin, tmp[i].p.type, tmp[i].p.eid, tmp[i].p.mflags);
                LeaveCriticalSection(&g_out_cs);
            }
            continue;
        }
        z->type = tmp[i].p.type;
        z->eid = tmp[i].p.eid;
        if (in)
            z->mfl_in = tmp[i].p.mflags;
        else
            z->mfl_out = tmp[i].p.mflags;
        z->in_local = (uint8_t)in;
        if (in)
            z->seen_local = 1;
        if (tmp[i].passed) {
            z->fired = (uint8_t)in;
            z->seen_local = (uint8_t)in;
            g_n_zone_pass++;
            if (g_z_cr == 1 && g_zone_lines < 3000) { /* con compañero: el host fue el primero (o el último que sale) */
                g_zone_lines++;
                log_printf("ZONA pid %08x: %s en las dos máquinas, natural del host (%s; cliente %s)", z->pid, in ? "ENTRÓ EL PRIMERO" : "SALIERON",
                           in ? "el host entró" : "el host salió", z->in_remote ? "adentro" : "afuera");
            }
        } else
            zone_eval(z, in ? "el host entró" : "el host salió");
    }
    int cl = !death_is_downed(), here = zone_partner_here(), cr = here && !death_remote_is_downed();
    if (cl != g_z_cl || cr != g_z_cr) {
        int dropped = (g_z_cl == 1 && !cl) || (g_z_cr == 1 && !cr);
        int reset_remote = g_z_cr == 1 && !here; /* se fue del nivel o se cortó: cuando vuelva, avisa de nuevo */
        if (g_z_cl >= 0 || g_z_cr >= 0)
            log_printf("ZONA: cuentan host %s, compañero %s%s", cl ? "sí" : "no (caído)",
                       cr ? "sí" : here ? "no (caído)" : "no (no está en el nivel)", dropped ? ": se recalculan las zonas" : "");
        g_z_cl = cl;
        g_z_cr = cr;
        for (uint32_t i = 0; (dropped || reset_remote) && i < ZONE_SLOTS; i++) {
            if (!g_zone[i].used)
                continue;
            if (reset_remote)
                g_zone[i].in_remote = g_zone[i].seen_remote = 0;
            if (dropped)
                zone_eval(&g_zone[i], "cambió quién cuenta");
        }
    }
}

void pins_zone_event(const AimpEvt *e)
{
    if (g_sync != 1 || !g_zones_on)
        return;
    if (e->size != sizeof(PinEvt)) {
        log_printf("ZONA: evento %u ignorado (tamaño, %u bytes)", e->seq, e->size);
        return;
    }
    PinEvt pe;
    aimp_memcpy(&pe, e->data, sizeof pe);
    if (!zone_is(pe.type, pe.pin, pe.eid)) {
        log_printf("ZONA: evento %u ignorado (tipo %08x pin %08x)", e->seq, pe.type, pe.pin);
        return;
    }
    if (e->level != g_level) {
        if (g_zone_lines < 3000) {
            g_zone_lines++;
            log_printf("ZONA: evento %u del cliente en otro nivel (%u, acá %u): se ignora", e->seq, e->level, g_level);
        }
        return;
    }
    Zone *z = zone_get(pe.pid, 1);
    if (!z) {
        log_printf("ZONA: tabla llena (%u zonas): se ignora el evento %u", g_nzone, e->seq);
        return;
    }
    int in = zone_pin_in(pe.pin);
    if (!z->type) {
        z->type = pe.type;
        z->eid = pe.eid;
    }
    if (in && !z->mfl_in)
        z->mfl_in = pe.mflags;
    if (!in && !z->mfl_out)
        z->mfl_out = pe.mflags;
    z->in_remote = (uint8_t)in;
    if (in)
        z->seen_remote = 1;
    g_n_zone_remote++;
    zone_eval(z, in ? "el cliente entró" : "el cliente salió");
}

static uint32_t rva(uint32_t p) { return p >= (uint32_t)g_aimp_exe ? p - (uint32_t)g_aimp_exe : p; }

static uint32_t hash2(uint32_t a, uint32_t b)
{
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u + (a << 6) + (a >> 2));
    h ^= h >> 15;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    return h;
}

/* Links del pin en la tabla de la entidad: cantidad y primer destino. */
static uint32_t count_links(uint32_t ent, uint32_t pin, uint32_t *first_target)
{
    uint32_t tab = 0, n = 0, arr = 0, cnt = 0;
    *first_target = 0;
    if (!mem_u32(ent + ENT_LINKS, &tab) || !tab || !mem_u32(tab + 8, &n) || !mem_u32(tab + 0xC, &arr) || !arr)
        return 0;
    if (n > 8192)
        return 0xFFFFFFFFu;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t k = 0, link = 0;
        if (!mem_u32(arr + i * 12, &k))
            return 0;
        if (k != pin)
            continue;
        mem_u32(arr + i * 12 + 8, &link);
        if (link)
            mem_u32(link + 8, first_target);
        while (link && cnt < 1000) {
            cnt++;
            if (!mem_u32(link + 0xC, &link))
                break;
        }
        break;
    }
    return cnt;
}

static PKey *lookup(uint32_t ent, uint32_t pin, int *created)
{
    uint32_t h = hash2(ent, pin) & (PK_SLOTS - 1);
    *created = 0;
    for (uint32_t i = 0; i < PK_SLOTS; i++, h = (h + 1) & (PK_SLOTS - 1)) {
        PKey *k = &g_keys[h];
        if (k->ent == ent && k->pin == pin && k->total)
            return k;
        if (!k->total) {
            if (g_nkeys >= PK_SLOTS * 3 / 4)
                return NULL;
            k->ent = ent;
            k->pin = pin;
            g_nkeys++;
            *created = 1;
            return k;
        }
    }
    return NULL;
}

static int vt_first(uint32_t vt)
{
    for (uint32_t i = 0; i < g_nvts; i++)
        if (g_vts[i] == vt)
            return 0;
    if (g_nvts < VT_SLOTS)
        g_vts[g_nvts++] = vt;
    return 1;
}

/* Objeto completo de la entidad a partir del ctx (handle -> +0xC), si está cerca de this. */
static uint32_t outer_of(uint32_t ent, void *ctx, uint32_t *h_out)
{
    uint32_t h = 0, o = 0;
    *h_out = 0;
    if (!ctx || !mem_u32((uintptr_t)ctx, &h) || !h || !mem_u32(h + 0xC, &o) || !o)
        return 0;
    *h_out = h;
    int32_t rel = (int32_t)(o - ent);
    return (rel >= -0x40 && rel <= 0) ? o : 0;
}

/* Identidad estable de una instancia: hash de los ShortGuids de la entidad y de cada composite
 * padre (objeto completo +0x08 = handle al CompositeInstance padre; corrida 16: 60 de 124 volcados
 * apuntan a un handle de CompositeInstance conocido). */
static uint32_t path_id(uint32_t outer, uint32_t *depth)
{
    uint32_t x = 0x811C9DC5u, d = 0;
    for (; outer && d < 32; d++) {
        uint32_t eid = 0, h = 0, up = 0;
        if (!mem_u32(outer + 0xC, &eid))
            break;
        x = hash2(x, eid);
        if (!mem_u32(outer + 0x8, &h) || !h || !mem_u32(h + 0xC, &up) || up == outer)
            break;
        outer = up;
    }
    *depth = d + (outer ? 1 : 0);
    return x;
}

/* pid de la entidad hermana first_eid (mismo composite que outer): como path_id, con otro id en el primer eslabón. */
static uint32_t sibling_pid(uint32_t outer, uint32_t first_eid)
{
    uint32_t x = hash2(0x811C9DC5u, first_eid), h = 0, up = 0;
    for (int d = 0; outer && d < 32; d++) {
        if (!mem_u32(outer + 0x8, &h) || !h || !mem_u32(h + 0xC, &up) || !up || up == outer)
            break;
        uint32_t eid = 0;
        if (!mem_u32(up + 0xC, &eid))
            break;
        x = hash2(x, eid);
        outer = up;
    }
    return x;
}

/* Cajas compartidas (menú Coop, menu.c): el mapa por defecto son solo las cajas (AllocateGC -> emptied). */
static int g_boxes = 1;
void pins_set_boxes(int on)
{
    if ((on != 0) != g_boxes)
        log_printf("PINS: cajas compartidas %s (menú Coop)", on ? "prendidas" : "apagadas");
    g_boxes = on != 0;
}

static int map_match(uint32_t eid, uint32_t pin, uint32_t *eid2, uint32_t *pin2)
{
    if (!g_boxes)
        return 0;
    for (int i = 0; i < g_nmap; i++)
        if (g_map_eid[i] == eid && g_map_pin[i] == pin) {
            *eid2 = g_map_eid2[i];
            *pin2 = g_map_pin2[i];
            return 1;
        }
    return 0;
}

static int shared_match(uint32_t pid, uint32_t eid, uint32_t pin)
{
    for (int i = 0; i < g_nshared; i++)
        if (g_sh_pid[i] == pid && g_sh_pin[i] == pin)
            return 1;
    for (int i = 0; i < g_nshared_id; i++)
        if (g_shi_eid[i] == eid && g_shi_pin[i] == pin)
            return 1;
    return 0;
}

static int type_shared_match(uint32_t type, uint32_t pin)
{
    for (int i = 0; i < g_nshared_type; i++)
        if (g_sht_type[i] == type && g_sht_pin[i] == pin)
            return 1;
    return 0;
}

static int rule_match(uint32_t type, uint32_t pin)
{
    for (int i = 0; i < g_nrules; i++)
        if (g_rules[i].type == type && (g_rules[i].any || g_rules[i].pin == pin))
            return 1;
    return 0;
}

/* Primer mensaje de cada (tipo, pin): para aprender el layout (fase 6, paso 4). Bajo g_cs. */
static int msg_first(uint32_t type, uint32_t pin)
{
    if (g_nmd >= MD_SLOTS)
        return 0;
    for (uint32_t i = 0; i < g_nmd; i++)
        if (g_md_type[i] == type && g_md_pin[i] == pin)
            return 0;
    g_md_type[g_nmd] = type;
    g_md_pin[g_nmd] = pin;
    g_nmd++;
    return 1;
}

/* Devuelve 1 si el disparo se bloquea (cliente con AIMP_SYNC_PINS).
 * Rendimiento (2026-11-30, HAB_Airport con el amigo: ~20.000 disparos/s y el juego a 40-50 fps): cada mem_read es un
 * ReadProcessMemory, y bajo Proton 9 cuesta ~1,5 us (pasa por el wineserver); con ~25 lecturas por disparo eran 40 us
 * (test_pins, Wine de Proton 9.0), ~800 ms por segundo. Ahora: el pin y el handle del ctx se leen directo (el motor los
 * lee igual al entrar: FUN_008be0d0 hace *ctx y handle+0xC sin chequear), la identidad de la entidad (vtable, padre,
 * id, tipo, pid de la ruta) se cachea por (entidad, pin) mientras el handle sea el mismo, y el mensaje se lee solo si
 * hace falta (sincronizar, bloquear, loguear o la plantilla de los inyectados). */
static int note(uint32_t ent, void *ctx, const uint32_t *pinp, void *msg, double delay, uint32_t flag, uint32_t ret,
                int injected)
{
    if (!pinp)
        return 0;
    uint32_t pin = *pinp, h0 = ctx ? *(const uint32_t *)ctx : 0;
    uint32_t vt = 0, idx = 0, h = 0, outer = 0, eid = 0, type = 0, pid = 0, depth = 0;
    int created = 0, cached = 0;
    EnterCriticalSection(&g_cs);
    PKey *k = lookup(ent, pin, &created);
    if (k && !created && k->have_id && k->id_h == h0) {
        vt = k->vt;
        idx = k->idx_raw;
        h = k->id_hout;
        outer = k->outer;
        eid = k->eid;
        type = k->type;
        pid = k->pid;
        depth = k->depth;
        cached = 1;
    }
    LeaveCriticalSection(&g_cs);
    if (!cached) {
        mem_u32(ent, &vt);
        mem_u32(ent + ENT_INDEX, &idx);
        outer = outer_of(ent, ctx, &h);
        if (outer) {
            mem_u32(outer + OUT_ID, &eid);
            mem_u32(outer + OUT_TYPE, &type);
            pid = path_id(outer, &depth);
        }
    }
    /* Checkpoint.finished_saving (vtable rva 0xE51880 o la del subobjeto 0xE514E8; ShortGuid 5bacef5d): muerte en coop */
    if (pin == 0x5BACEF5Du && vt && (vt - (uint32_t)g_aimp_exe == 0x00E51880u || vt - (uint32_t)g_aimp_exe == 0x00E514E8u))
        death_note_checkpoint();
    int block = 0, send = 0, zone = 0, zpass = 0;
    if (g_sync && g_zones_on && outer && !injected && zone_is(type, pin, eid)) {
        /* Zona del jugador: la deciden todos los vivos (zones_*). */
        zone = g_sync;
        if (g_sync == 2)
            block = 1; /* el cliente se lo avisa al host y aplica lo que él decida */
        else if ((zpass = !zone_partner_counts()) != 0)
            send = 1; /* host sin compañero que cuente: como sin coop, y se manda */
        else if ((zpass = zone_host_natural_ok(pid, zone_pin_in(pin))) != 0)
            send = 1; /* el primero (o el último que sale) es el host: pasa el natural, con su mensaje, y se manda */
        else
            block = 1; /* host: espera a que estén todos, o ya estaba disparada */
    } else if (g_sync && outer && !injected && rule_match(type, pin)) {
        if (g_sync == 2)
            block = 1;
        else
            send = 1;
    }
    uint32_t m_eid = 0, m_pin = 0, m_pid = 0;
    int msend = 0;
    if (g_sync && outer && !injected && !block && map_match(eid, pin, &m_eid, &m_pin)) {
        if ((LONG)(GetTickCount() - (DWORD)g_sh_quiet_until) >= 0) {
            m_pid = sibling_pid(outer, m_eid);
            msend = 1;
        } else
            g_n_quiet++;
    }
    if (g_sync && outer && !injected && !block &&
        (shared_match(pid, eid, pin) || (type_shared_match(type, pin) && vt - (uint32_t)g_aimp_exe != VT_PROXY_RVA))) {
        if ((LONG)(GetTickCount() - (DWORD)g_sh_quiet_until) >= 0)
            send = 1; /* compartido: lo manda el que lo disparó, sea host o cliente */
        else
            g_n_quiet++; /* cascada de uno que vino del otro: no se devuelve */
    }
    uint32_t frame = *(volatile uint32_t *)(g_aimp_exe + AIMP_RVA_FRAME_COUNTER);
    int other = GetCurrentThreadId() != g_aimp_main_tid;
    uint32_t mobj = 0, mflags = 0;
    int have_msg = 0;
    EnterCriticalSection(&g_cs);
    g_fires++;
    g_fires_period++;
    if (other)
        g_other_thread++;
    if (k && (k->ent != ent || k->pin != pin)) /* la tabla se renovó entre las dos secciones (cambio de nivel) */
        k = lookup(ent, pin, &created);
    if (!k) {
        g_full++;
        LeaveCriticalSection(&g_cs);
        goto sync;
    }
    k->total++;
    k->period++;
    if (created) {
        k->vt = vt;
        k->idx = idx & 0xFFFFFF;
        k->outer = outer;
        k->eid = eid;
        k->type = type;
        k->pid = pid;
        k->depth = depth;
        k->h = h;
        k->t_first = GetTickCount();
    }
    if (!cached) {
        k->have_id = 1;
        k->id_h = h0;
        k->id_hout = h;
        k->idx_raw = idx;
        k->vt = vt;
        k->outer = outer;
        k->eid = eid;
        k->type = type;
        k->pid = pid;
        k->depth = depth;
    }
    /* Plantilla (handle y mensaje) del primer disparo natural: los inyectados llevan copias del mod. */
    int snapped = 0;
    if (!k->have_snap && !injected && h && msg && k->snap_tries < 3) {
        k->snap_tries++;
        mem_u32((uintptr_t)msg, &mobj);
        have_msg = 1;
        if (mobj) {
            k->h = h;
            k->mobj = mobj;
            k->have_snap = snapped = mem_read(h, k->hsnap, H_SIZE) && mem_read(mobj, k->msnap, MSG_SIZE);
        }
    }
    int win = g_win_until && (int32_t)(GetTickCount() - g_win_until) < 0 && g_win_lines < 600;
    int detail = ((int)k->total <= g_per_key && g_lines < (uint32_t)g_max_lines) || win;
    if (win)
        g_win_lines++;
    int dumpvt = created && g_per_key > 0 && vt_first(vt);
    if (!have_msg && msg && (detail || injected || dumpvt || send || msend || zone || block)) {
        mem_u32((uintptr_t)msg, &mobj);
        have_msg = 1;
    }
    if (mobj)
        mem_u32(mobj + 0x20, &mflags);
    if (created)
        k->mobj = mobj;
    int dumpmsg = snapped && g_per_key > 0 && outer && msg_first(type, pin);
    uint32_t total = k->total;
    if (detail)
        g_lines++;
    LeaveCriticalSection(&g_cs);
    if (detail || injected) {
        /* Lecturas y log fuera de la sección crítica (el log tiene su propio lock). */
        uint32_t tgt = 0, links = count_links(ent, pin, &tgt), mref = 0;
        if (mobj)
            mem_u32(mobj + 0x24, &mref);
        k->links = links;
        union {
            double d;
            uint32_t u[2];
        } dl = { delay };
        log_printf("PIN f%u ent 0x%08x vt %x idx %u fl %02x | id %08x tipo %08x pid %08x d%u | pin %08x n%u | links %u tgt 0x%08x | demora %08x%08x flag %x | msg 0x%08x m 0x%08x mfl %08x mref %u | ctx 0x%08x h 0x%08x o %+d | desde %x%s%s%s%s",
                   frame, ent, rva(vt), idx & 0xFFFFFF, idx >> 24, eid, type, pid, depth, pin, total, links, tgt, dl.u[1], dl.u[0],
                   flag, (unsigned)(uintptr_t)msg, mobj, mflags, mref, (unsigned)(uintptr_t)ctx, h,
                   outer ? (int32_t)(outer - ent) : 0, rva(ret), other ? " (otro thread)" : "",
                   !other && t_depth > 1 ? " (anidado)" : "", injected ? " (INYECTADO)" : win ? " (ventana)" : "",
                   block ? " (BLOQUEADO)" : send ? " (al otro)" : "");
    }
    if (dumpvt)
        log_dump32("PIN primera instancia de la vtable (desde ent-0x20)", ent - 0x20, 0x80);
    if (dumpmsg) {
        char t[96];
        aimp_snprintf(t, sizeof t, "PIN mensaje del primer %08x.%08x (mfl %08x)", type, pin, mflags);
        log_dump32(t, mobj, MSG_SIZE);
    }
sync:
    if (!have_msg && msg && (send || msend || zone || block)) { /* tabla llena: el mensaje no se leyó arriba */
        mem_u32((uintptr_t)msg, &mobj);
        if (mobj)
            mem_u32(mobj + 0x20, &mflags);
    }
    if (send || msend || zone) {
        EnterCriticalSection(&g_out_cs);
        if (send)
            out_push_locked(AIMP_EVT_PIN, pid, pin, type, eid, mflags);
        if (msend) /* el tipo de la hermana no se conoce acá; el que recibe la busca por pid */
            out_push_locked(AIMP_EVT_PIN, m_pid, m_pin, 0, m_eid, 0);
        if (zone == 2) /* cliente: su presencia, al host */
            out_push_locked(AIMP_EVT_ZONE, pid, pin, type, eid, mflags);
        if (zone == 1) { /* host: su presencia, para el thread principal */
            if (g_nzq < OUT_MAX) {
                ZoneChg *c = &g_zq[g_nzq++];
                c->p.pid = pid;
                c->p.pin = pin;
                c->p.type = type;
                c->p.eid = eid;
                c->p.mflags = mflags;
                c->passed = zpass;
            } else
                g_zq_drop++;
        }
        LeaveCriticalSection(&g_out_cs);
    }
    if (block) {
        g_n_blocked++;
        if (g_sync_lines < 400) {
            g_sync_lines++;
            log_printf("PINSYNC bloqueado (%s): tipo %08x id %08x pid %08x pin %08x mfl %08x%s",
                       g_sync == 2        ? "lo decide el host"
                       : g_zone_mode == 2 ? "zona: espera a todos los vivos"
                                          : "zona: el mod la dispara en las dos máquinas",
                       type, eid, pid, pin, mflags,
                       other ? " (otro thread)" : "");
        }
    }
    return block;
}

__attribute__((fastcall, force_align_arg_pointer, noinline)) static void det_fire(void *self, void *edx, void *ctx,
                                                                                const uint32_t *pin, void *msg,
                                                                                double delay, uint32_t flag)
{
    uint32_t ret = (uint32_t)(uintptr_t)__builtin_return_address(0);
    int main_thread = GetCurrentThreadId() == g_aimp_main_tid;
    /* Solo el disparo de arriba de una inyección cuenta como inyectado (el anidado se trata como natural). */
    int injected = 0;
    if (g_inj_ent && main_thread && (uint32_t)(uintptr_t)self == g_inj_ent && pin && *pin == g_inj_pin) {
        injected = 1;
        g_inj_ent = 0;
    }
    if (main_thread && ++t_depth > g_depth_max)
        g_depth_max = t_depth;
    if (!note((uint32_t)(uintptr_t)self, ctx, pin, msg, delay, flag, ret, injected))
        g_orig(self, edx, ctx, pin, msg, delay, flag);
    if (main_thread)
        t_depth--;
}

static uint32_t parse_hex(const char **pp);

static void parse_rules(const char *s)
{
    g_nrules = 0;
    for (const char *p = s; *p && g_nrules < RULES_MAX;) {
        while (*p == ' ' || *p == ',')
            p++;
        if (!*p)
            break;
        Rule r = { 0, 0, 0 };
        r.type = parse_hex(&p);
        if (*p == ':') {
            p++;
            if (*p == '*') {
                r.any = 1;
                p++;
            } else
                r.pin = parse_hex(&p);
        } else
            r.any = 1;
        g_rules[g_nrules++] = r;
        while (*p && *p != ',')
            p++;
    }
}

/* Reglas por defecto: las raíces de zona de la corrida 19.
 *   PlayerTriggerBox (2f3efad3): on_entered (af66ad73), on_exited (b357f479)
 *   TriggerVolumeFilter (f86133d4): on_event_entered (98678b2b), on_event_exited (4dace76a), triggered (0ff02876) */
static int parse_pairs(const char *s, uint32_t *a, uint32_t *b)
{
    int n = 0;
    for (const char *p = s; *p && n < SHARED_MAX;) {
        while (*p == ' ' || *p == ',')
            p++;
        if (!*p)
            break;
        uint32_t x = parse_hex(&p), y = 0;
        if (*p == ':') {
            p++;
            y = parse_hex(&p);
        }
        if (x && y) {
            a[n] = x;
            b[n] = y;
            n++;
        }
        while (*p && *p != ',')
            p++;
    }
    return n;
}

/* Con AIMP_SYNC_PINS_ZONES != 0 estos pines van por las zonas (el primero que llega); las reglas quedan para el modo 0
 * (solo el host). El "triggered" de los TriggerVolumeFilter salió (2026-11-30): no tiene links en ningún nivel. */
static const char k_default_rules[] = "2f3efad3:af66ad73,2f3efad3:b357f479,f86133d4:98678b2b,f86133d4:4dace76a";

int pins_install_at(void *target, AimpNet *net)
{
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    g_freq = f.QuadPart;
    InitializeCriticalSection(&g_cs);
    InitializeCriticalSection(&g_out_cs);
    int trace = aimp_env_int(L"AIMP_TRACE_PINS", 0);
    int sync = aimp_env_int(L"AIMP_SYNC_PINS", 0);
    /* Solo sincronización: sin líneas de detalle (sí los bloqueos, envíos y aplicaciones). */
    g_per_key = aimp_env_int(L"AIMP_TRACE_PINS_N", trace || !sync ? 2 : 0);
    g_max_lines = aimp_env_int(L"AIMP_TRACE_PINS_MAX", 20000);
    int ms = aimp_env_int(L"AIMP_SYNC_PENDING_MS", 60000);
    g_pend_ms = ms < 0 ? 0 : (uint32_t)ms;
    int have_file = aimp_env_str(L"AIMP_PINS_FILE", g_file, MAX_PATH);
    if (!hook_install(&g_hk, "disparar pin (FUN_008be0d0)", target, AIMP_FIRE_PIN_PROLOGUE, sizeof AIMP_FIRE_PIN_PROLOGUE,
                      AIMP_FIRE_PIN_STEAL, (void *)det_fire, (void **)&g_orig))
        return 0;
    g_on = 1;
    char f8[MAX_PATH * 3];
    log_printf("AIMP_TRACE_PINS (fase 6): pines de salida de CATHODE, %d líneas por (entidad, pin), tope %d%s%s", g_per_key,
               g_max_lines, have_file ? "; comandos FIRE/INDEX en " : "", have_file ? aimp_utf8(f8, sizeof f8, g_file) : "");
    g_net = net;
    if (sync) {
        wchar_t wl[512];
        char l8[1024];
        if (aimp_env_str(L"AIMP_SYNC_PINS_LIST", wl, 512))
            aimp_utf8(l8, sizeof l8, wl);
        else
            aimp_snprintf(l8, sizeof l8, "%s", k_default_rules);
        parse_rules(l8);
        char s8[1024];
        if (aimp_env_str(L"AIMP_SYNC_PINS_SHARED", wl, 512))
            aimp_utf8(s8, sizeof s8, wl);
        else
            aimp_snprintf(s8, sizeof s8, "%s", k_default_shared);
        g_nshared = parse_pairs(s8, g_sh_pid, g_sh_pin);
        log_printf("AIMP_SYNC_PINS_SHARED: %d pines compartidos en los dos sentidos [%s]", g_nshared, s8);
        if (aimp_env_str(L"AIMP_SYNC_PINS_SHARED_IDS", wl, 512))
            aimp_utf8(s8, sizeof s8, wl);
        else
            aimp_snprintf(s8, sizeof s8, "%s", k_default_shared_ids);
        g_nshared_id = parse_pairs(s8, g_shi_eid, g_shi_pin);
        log_printf("AIMP_SYNC_PINS_SHARED_IDS: %d pines compartidos por id de entidad [%s]", g_nshared_id, s8);
        if (aimp_env_str(L"AIMP_SYNC_PINS_SHARED_TYPES", wl, 512))
            aimp_utf8(s8, sizeof s8, wl);
        else
            aimp_snprintf(s8, sizeof s8, "%s", k_default_shared_types);
        g_nshared_type = parse_pairs(s8, g_sht_type, g_sht_pin);
        log_printf("AIMP_SYNC_PINS_SHARED_TYPES: %d pines compartidos por tipo de entidad, sin los PROXY [%s]", g_nshared_type, s8);
        if (aimp_env_str(L"AIMP_SYNC_PINS_SHARED_MAP", wl, 512))
            aimp_utf8(s8, sizeof s8, wl);
        else
            aimp_snprintf(s8, sizeof s8, "%s", k_default_map);
        g_nmap = 0;
        for (const char *p = s8; *p && g_nmap < SHARED_MAX;) {
            while (*p == ' ' || *p == ',')
                p++;
            if (!*p)
                break;
            uint32_t a = parse_hex(&p), b = 0, c = 0, d = 0;
            if (*p == ':') {
                p++;
                b = parse_hex(&p);
            }
            if (*p == '>') {
                p++;
                c = parse_hex(&p);
            }
            if (*p == ':') {
                p++;
                d = parse_hex(&p);
            }
            if (a && b && c && d) {
                g_map_eid[g_nmap] = a;
                g_map_pin[g_nmap] = b;
                g_map_eid2[g_nmap] = c;
                g_map_pin2[g_nmap] = d;
                g_nmap++;
            }
            while (*p && *p != ',')
                p++;
        }
        log_printf("AIMP_SYNC_PINS_SHARED_MAP: %d pines que se mandan como el de una hermana [%s]", g_nmap, s8);
        g_zone_mode = aimp_env_int(L"AIMP_SYNC_PINS_ZONES", 1);
        g_zones_on = g_zone_mode != 0;
        log_printf("AIMP_SYNC_PINS_ZONES=%d: %s", g_zone_mode,
                   g_zone_mode == 1 ? "las zonas del jugador (PlayerTriggerBox y TriggerVolumeFilter) las dispara el primero que entra, en las dos máquinas; salen cuando no queda nadie adentro"
                   : g_zone_mode == 2 ? "las zonas del jugador (PlayerTriggerBox y TriggerVolumeFilter) esperan a que pasen todos los jugadores vivos (no hace falta a la vez); con uno solo vivo, avanza solo"
                              : "las zonas del jugador las decide solo el host");
        if (!net || !net->mode)
            log_printf("AIMP_SYNC_PINS=1 sin red (AIMP_NET): no se sincroniza nada");
        else {
            g_sync = net->mode == 1 ? 1 : 2;
            log_printf("AIMP_SYNC_PINS=1 (fase 6): %s; %d reglas [%s]; pendientes hasta %u ms",
                       g_sync == 1 ? "host: manda los disparos de las reglas" : "cliente: bloquea los suyos y aplica los del host",
                       g_nrules, l8, g_pend_ms);
        }
    }
    return 1;
}

int pins_install(AimpNet *net)
{
    if (!aimp_env_int(L"AIMP_TRACE_PINS", 0) && !aimp_env_int(L"AIMP_SYNC_PINS", 0))
        return 0;
    return pins_install_at((void *)(g_aimp_exe + AIMP_RVA_FIRE_PIN), net);
}

/* Los 12 (entidad, pin) con más disparos en el período (o en total). */
static void top(int period, const char *title)
{
    enum { TOPN = 12 };
    PKey best[TOPN];
    int nb = 0;
    EnterCriticalSection(&g_cs);
    for (uint32_t i = 0; i < PK_SLOTS; i++) {
        PKey *k = &g_keys[i];
        uint32_t v = period ? k->period : k->total;
        if (!k->total || !v)
            continue;
        int pos = nb;
        while (pos > 0 && (period ? best[pos - 1].period : best[pos - 1].total) < v)
            pos--;
        if (pos >= TOPN)
            continue;
        if (nb < TOPN)
            nb++;
        for (int j = nb - 1; j > pos; j--)
            best[j] = best[j - 1];
        best[pos] = *k;
    }
    uint32_t fires = period ? g_fires_period : g_fires, nkeys = g_nkeys;
    if (period) {
        for (uint32_t i = 0; i < PK_SLOTS; i++)
            g_keys[i].period = 0;
        g_fires_period = 0;
    }
    LeaveCriticalSection(&g_cs);
    if (!fires && period)
        return;
    log_printf("PIN %s: %u disparos, %u (entidad, pin) distintos, %u líneas detalladas, %u sin lugar, %u en otro thread, anidamiento máx. %ld, nivel %u",
               title, fires, nkeys, g_lines, g_full, g_other_thread, (long)g_depth_max, g_level);
    for (int i = 0; i < nb; i++)
        log_printf("PIN   %6u x  ent 0x%08x vt %x idx %u id %08x tipo %08x pid %08x pin %08x links %u",
                   period ? best[i].period : best[i].total, best[i].ent, rva(best[i].vt), best[i].idx, best[i].eid,
                   best[i].type, best[i].pid, best[i].pin, best[i].links);
}

void pins_report_period(void)
{
    if (g_on)
        top(1, "período");
}

void pins_report_totals(const char *why)
{
    if (!g_on)
        return;
    char t[64];
    aimp_snprintf(t, sizeof t, "totales (%s)", why);
    top(0, t);
    if (g_sync)
        log_printf("PINSYNC totales (%s): %u mandados, %u bloqueados, %u aplicados, %u vencidos, %d pendientes; índice: %u armados, %u entidades; %u compartidos no devueltos (eco)",
                   why, g_n_sent, g_n_blocked, g_n_applied, g_n_expired, g_npend, g_ix_builds, g_nix, g_n_quiet);
    if (g_sync == 1 && g_zones_on)
        log_printf("ZONA totales (%s): %u zonas, %u disparadas para los dos, %u esperas, %u avisos del cliente, %u naturales sin compañero, %u sin lugar",
                   why, g_nzone, g_n_zone_fired, g_n_zone_wait, g_n_zone_remote, g_n_zone_pass, g_zone_full);
}

/* ---- Reinyección ---- */

static uint32_t parse_hex(const char **pp)
{
    const char *p = *pp;
    uint32_t v = 0;
    while (*p == ' ' || *p == '\t')
        p++;
    if (p[0] == '0' && (p[1] | 0x20) == 'x')
        p += 2;
    for (;; p++) {
        char c = *p;
        int d = c >= '0' && c <= '9' ? c - '0' : (c | 0x20) >= 'a' && (c | 0x20) <= 'f' ? (c | 0x20) - 'a' + 10 : -1;
        if (d < 0)
            break;
        v = v << 4 | (uint32_t)d;
    }
    *pp = p;
    return v;
}

/* ---- Índice pid -> entidad ---- */

static int in_image(uint32_t p, uint32_t n) { return p >= (uint32_t)g_aimp_exe && p + n <= (uint32_t)g_aimp_exe + AIMP_EXPECT_SIZEOFIMAGE; }

/* ¿vt es una vtable de EntityInterface (FUN_008be0d0 en +0x394)? Con caché. */
/* Los CompositeInstance redefinen el disparo (2026-11-30, corrida 187): su EntityInterface (objeto completo +0x1C, vtable
 * rva 0xFE196C) tiene en +0x394 FUN_00965920 (leído en runtime), que reparte el pin a la lista interna del composite
 * (FUN_00924110 + FUN_00930490: lo que entra) y después llama a FUN_008be0d0 (los links: los PROXY de la misión). */
#define AIMP_RVA_FIRE_PIN_COMPOSITE 0x00565920u
static int fire_fn_ok(uint32_t f)
{
    return f == (uint32_t)g_aimp_exe + AIMP_RVA_FIRE_PIN || f == (uint32_t)g_aimp_exe + AIMP_RVA_FIRE_PIN_COMPOSITE;
}

static int is_iface_vt(uint32_t vt)
{
    if (!vt || !in_image(vt, ENT_VT_FIRE + 4))
        return 0;
    uint32_t hsh = (vt * 0x9E3779B1u) >> 19; /* 13 bits */
    for (uint32_t i = 0; i < VC_SLOTS; i++, hsh = (hsh + 1) & (VC_SLOTS - 1)) {
        if (g_vc_key[hsh] == vt)
            return g_vc_val[hsh] == 1;
        if (!g_vc_key[hsh]) {
            uint32_t f = 0;
            int yes = mem_u32(vt + ENT_VT_FIRE, &f) && fire_fn_ok(f);
            g_vc_key[hsh] = vt;
            g_vc_val[hsh] = yes ? 1 : 2;
            return yes;
        }
    }
    uint32_t f = 0;
    return mem_u32(vt + ENT_VT_FIRE, &f) && fire_fn_ok(f);
}

/* Subobjeto EntityInterface del objeto completo: primer puntero (desde +4) a una vtable de entidad. */
static uint32_t iface_of(uint32_t outer, const uint32_t *w, int nw)
{
    for (int i = 1; i < nw; i++)
        if (is_iface_vt(w[i]))
            return outer + (uint32_t)i * 4;
    return is_iface_vt(w[0]) ? outer : 0;
}

static IxEnt *ix_find(uint32_t pid)
{
    uint32_t hsh = hash2(pid, 0x1D) & (IX_SLOTS - 1);
    for (uint32_t i = 0; i < IX_SLOTS; i++, hsh = (hsh + 1) & (IX_SLOTS - 1)) {
        if (!g_ix[hsh].outer)
            return NULL;
        if (g_ix[hsh].pid == pid)
            return &g_ix[hsh];
    }
    return NULL;
}

static void ix_add(const IxEnt *e)
{
    if (g_nix >= IX_SLOTS * 3 / 4) {
        g_ix_full++;
        return;
    }
    uint32_t hsh = hash2(e->pid, 0x1D) & (IX_SLOTS - 1);
    for (uint32_t i = 0; i < IX_SLOTS; i++, hsh = (hsh + 1) & (IX_SLOTS - 1)) {
        IxEnt *s = &g_ix[hsh];
        if (!s->outer) {
            *s = *e;
            g_nix++;
            return;
        }
        if (s->pid == e->pid) {
            if (s->outer != e->outer)
                g_ix_coll++;
            return;
        }
    }
}

/* pid de un nodo con su pila de ancestros (anc[0] = raíz): igual que path_id, que va de la entidad
 * hacia arriba. */
static uint32_t pid_of(uint32_t eid, const uint32_t *anc, uint32_t nanc)
{
    uint32_t x = hash2(0x811C9DC5u, eid);
    for (uint32_t j = nanc; j-- > 0;)
        x = hash2(x, anc[j]);
    return x;
}

typedef struct {
    uint32_t comp, items, n, i;
} Frame;

/* Agrega un nodo (objeto completo `o`, handle `h`) con sus ancestros. Devuelve 1 si es un composite. */
static int visit(uint32_t o, uint32_t h, const uint32_t *anc, uint32_t nanc, uint32_t *eid_out, uint32_t *bad_parent,
                 uint32_t parent_comp)
{
    uint32_t w[0x44 / 4];
    if (!mem_read(o, w, sizeof w))
        return 0;
    IxEnt e;
    e.outer = o;
    e.h = h;
    e.eid = w[OUT_ID / 4];
    e.type = w[OUT_TYPE / 4];
    e.pid = pid_of(e.eid, anc, nanc);
    e.depth = nanc + 1;
    e.ent = iface_of(o, w, (int)(sizeof w / 4));
    e.vt = 0;
    if (e.ent)
        mem_u32(e.ent, &e.vt);
    if (parent_comp) {
        uint32_t ph = w[OUT_PARENT / 4], po = 0;
        if (!ph || !mem_u32(ph + HANDLE_OBJ, &po) || po != parent_comp)
            (*bad_parent)++;
    }
    ix_add(&e);
    *eid_out = e.eid;
    return w[0] == (uint32_t)g_aimp_exe + AIMP_RVA_VT_COMPOSITE;
}

static uint32_t walk(uint32_t root, uint32_t *ncomp, uint32_t *maxd, uint32_t *bad_parent)
{
    Frame st[MAX_DEPTH];
    uint32_t anc[MAX_DEPTH], nodes = 0, eid = 0;
    if (!visit(root, 0, anc, 0, &eid, bad_parent, 0))
        return 1;
    int sp = 0;
    st[0].comp = root;
    st[0].i = 0;
    anc[0] = eid;
    for (;;) {
        Frame *f = &st[sp];
        if (f->i == 0) { /* entrar al composite: leer su arreglo de hijos */
            uint32_t arr = 0;
            f->n = 0;
            f->items = 0;
            (*ncomp)++;
            if (mem_u32(f->comp + COMP_CHILDREN, &arr) && arr && mem_u32(arr + 8, &f->n) && mem_u32(arr + 0xC, &f->items) &&
                f->n > 0x100000)
                f->n = 0;
        }
        if (f->i >= f->n || !f->items) {
            if (sp == 0)
                break;
            sp--;
            continue;
        }
        uint32_t hh = 0, o = 0;
        uint32_t i = f->i++;
        nodes++;
        if (!mem_u32(f->items + i * 4, &hh) || !hh || !mem_u32(hh + HANDLE_OBJ, &o) || !o)
            continue;
        if (visit(o, hh, anc, (uint32_t)sp + 1, &eid, bad_parent, f->comp) && sp + 1 < MAX_DEPTH) {
            sp++;
            st[sp].comp = o;
            st[sp].i = 0;
            anc[sp] = eid;
            if ((uint32_t)sp + 1 > *maxd)
                *maxd = (uint32_t)sp + 1;
        }
    }
    return nodes + 1;
}

uint32_t pins_path_id_of(uint32_t outer, uint32_t *depth) { return path_id(outer, depth); }

uint32_t pins_lookup_outer(uint32_t pid, int rebuild)
{
    IxEnt *e = ix_find(pid);
    if (!e && rebuild) {
        pins_index_build("búsqueda de un pickup");
        e = ix_find(pid);
    }
    return e ? e->outer : 0;
}

uint32_t pins_index_build(const char *why)
{
    LARGE_INTEGER t0, t1;
    QueryPerformanceCounter(&t0);
    /* Raíces: subir por el padre desde las entidades que dispararon. */
    enum { ROOTS = 16 };
    uint32_t roots[ROOTS], nroots = 0, samples = 0;
    EnterCriticalSection(&g_cs);
    for (uint32_t i = 0; i < PK_SLOTS && samples < 4000; i++) {
        PKey *k = &g_keys[i];
        if (!k->total || !k->outer)
            continue;
        samples++;
        uint32_t o = k->outer, up = 0, ph = 0, d = 0;
        while (d++ < MAX_DEPTH && mem_u32(o + OUT_PARENT, &ph) && ph && mem_u32(ph + HANDLE_OBJ, &up) && up && up != o)
            o = up;
        int seen = 0;
        for (uint32_t r = 0; r < nroots; r++)
            seen |= roots[r] == o;
        if (!seen && nroots < ROOTS)
            roots[nroots++] = o;
    }
    LeaveCriticalSection(&g_cs);
    aimp_memset(g_ix, 0, sizeof g_ix);
    g_nix = 0;
    g_ix_coll = 0;
    g_ix_full = 0;
    uint32_t ncomp = 0, maxd = 1, bad_parent = 0, nodes = 0;
    for (uint32_t r = 0; r < nroots; r++)
        nodes += walk(roots[r], &ncomp, &maxd, &bad_parent);
    QueryPerformanceCounter(&t1);
    g_ix_ms = g_freq ? (uint32_t)((t1.QuadPart - t0.QuadPart) * 1000 / g_freq) : 0;
    g_ix_dirty = 0;
    g_ix_builds++;
    g_ix_at = GetTickCount();
    /* Verificación contra lo visto: mismo objeto y mismo subobjeto que en el disparo. */
    uint32_t ok = 0, bad_ent = 0, missing = 0, shown = 0;
    EnterCriticalSection(&g_cs);
    for (uint32_t i = 0; i < PK_SLOTS; i++) {
        PKey *k = &g_keys[i];
        if (!k->total || !k->outer)
            continue;
        IxEnt *e = ix_find(k->pid);
        if (!e || e->outer != k->outer) {
            missing++;
            if (shown++ < 8) {
                uint32_t ph = 0, po = 0, pvt = 0;
                mem_u32(k->outer + OUT_PARENT, &ph);
                if (ph)
                    mem_u32(ph + HANDLE_OBJ, &po);
                if (po)
                    mem_u32(po, &pvt);
                log_printf("PINIX   falta: pid %08x id %08x tipo %08x d%u ent 0x%08x; padre 0x%08x vt %x%s", k->pid, k->eid, k->type,
                           k->depth, k->ent, po, rva(pvt), e ? " (el pid apunta a otro objeto)" : "");
            }
        } else if (e->ent != k->ent)
            bad_ent++;
        else
            ok++;
    }
    LeaveCriticalSection(&g_cs);
    log_printf("PINIX índice (%s, nivel %u): %u entidades (%u nodos, %u composites, %u raíces, prof. máx. %u) en %u ms; %u colisiones de pid, %u con otro padre, %u sin lugar; contra lo visto: %u ok, %u con otro subobjeto, %u faltan",
               why, g_level, g_nix, nodes, ncomp, nroots, maxd, g_ix_ms, g_ix_coll, bad_parent, g_ix_full, ok, bad_ent, missing);
    return g_nix;
}

/* Plantilla de mensaje: mismo pid y pin > mismo tipo y pin > mismo pin > mismo tipo. Bajo g_cs. */
static int find_template(uint32_t pid, uint32_t type, uint32_t pin, uint32_t *msnap, const char **from)
{
    static const char *names[] = { "mismo pid y pin", "mismo tipo y pin", "mismo pin", "mismo tipo" };
    int best = 99;
    for (uint32_t i = 0; i < PK_SLOTS && best > 0; i++) {
        PKey *k = &g_keys[i];
        if (!k->total || !k->have_snap)
            continue;
        int lv = k->pid == pid && k->pin == pin ? 0 : k->type == type && k->pin == pin ? 1 : k->pin == pin ? 2 : k->type == type ? 3 : 99;
        if (lv < best) {
            best = lv;
            aimp_memcpy(msnap, k->msnap, MSG_SIZE);
        }
    }
    if (best == 99)
        return 0;
    *from = names[best];
    return 1;
}

/* Dispara `pin` sobre la entidad (ent, objeto completo outer, handle de 0x10 bytes hsnap) con el mensaje msnap. */
static void inject(uint32_t ent, uint32_t outer, const uint32_t *hsnap, const uint32_t *msnap, uint32_t pin)
{
    /* Copias propias con refcount alto: el motor suma y resta, pero nunca llega a 0 (corrida 17). */
    uint32_t *hc = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 0x40);
    uint32_t *mc = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 0x40);
    if (!hc || !mc)
        return;
    aimp_memcpy(hc, hsnap, H_SIZE);
    hc[1] = 0x10000000;
    hc[3] = outer;
    aimp_memcpy(mc, msnap, MSG_SIZE);
    mc[9] = 0x10000000;
    /* Los slots (Handle **, Msg **) también en el heap (corrida 187): si el pin va a una entidad de otro composite, el
     * motor lo entrega en diferido (FUN_009271c0) y no conviene que apunten al stack de esta función. */
    void **slots = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 16);
    if (!slots)
        return;
    slots[0] = hc;
    slots[1] = mc;
    uint32_t pin_v = pin;
    g_win_lines = 0;
    g_win_until = GetTickCount() + 1500;
    g_inj_pin = pin;
    g_inj_ent = ent;
    g_injecting = 1;
    /* Por la vtable si la entidad redefine el disparo (los composites: FUN_00965920, que reparte adentro y termina en
     * FUN_008be0d0, o sea en det_fire); si no, directo al detour, como siempre. */
    uint32_t vt = 0, f = 0;
    if (mem_u32(ent, &vt) && mem_u32(vt + ENT_VT_FIRE, &f) && f == (uint32_t)g_aimp_exe + AIMP_RVA_FIRE_PIN_COMPOSITE)
        ((FireFn)(uintptr_t)f)((void *)(uintptr_t)ent, NULL, &slots[0], &pin_v, &slots[1], 0.0, 0);
    else
        det_fire((void *)(uintptr_t)ent, NULL, &slots[0], &pin_v, &slots[1], 0.0, 0);
    g_injecting = 0;
    g_inj_ent = 0;
    g_injected++;
}

/* 1 = disparó; 0 = no se puede (todavía). why: motivo, para el log. */
static int fire_ex(uint32_t id, uint32_t pin, uint32_t mflags, const char **why)
{
    PKey src;
    int found = 0;
    uint32_t msnap[MSG_SIZE / 4];
    const char *tfrom = "mensaje del primer disparo";
    EnterCriticalSection(&g_cs);
    for (uint32_t i = 0; i < PK_SLOTS && found < 2; i++) {
        PKey *k = &g_keys[i];
        if (!k->total || (k->pid != id && k->eid != id) || !k->have_snap)
            continue;
        if (k->pin == pin) {
            src = *k;
            found = 2;
        } else if (!found) {
            src = *k;
            found = 1;
        }
    }
    LeaveCriticalSection(&g_cs);
    uint32_t ent, outer, vt, hsnap[H_SIZE / 4], type, pid;
    const char *via;
    if (found) {
        /* La entidad tiene que seguir viva: su handle original sigue apuntando al mismo objeto. */
        uint32_t o = 0, v = 0;
        if (!mem_u32(src.h + HANDLE_OBJ, &o) || o != src.outer || !mem_u32(src.ent, &v) || v != src.vt) {
            *why = "la entidad ya no está";
            return 0;
        }
        ent = src.ent;
        outer = src.outer;
        vt = src.vt;
        type = src.type;
        pid = src.pid;
        aimp_memcpy(hsnap, src.hsnap, H_SIZE);
        aimp_memcpy(msnap, src.msnap, MSG_SIZE);
        if (found == 1)
            tfrom = "mensaje de otro pin de la misma entidad";
        via = "visto";
    } else {
        IxEnt *e = ix_find(id);
        /* Rearmar si el índice quedó viejo; si solo falta el pid, como mucho cada 2 s. */
        if (g_on && (g_ix_dirty || (!e && GetTickCount() - g_ix_at > 2000))) {
            pins_index_build("FIRE");
            e = ix_find(id);
        }
        if (!e) {
            *why = "el pid no está en el índice";
            return 0;
        }
        uint32_t o = 0, v = 0;
        if (!e->ent || !e->h || !mem_u32(e->h + HANDLE_OBJ, &o) || o != e->outer || !mem_u32(e->ent, &v) || v != e->vt ||
            !mem_read(e->h, hsnap, H_SIZE)) {
            g_ix_dirty = 1;
            *why = e->ent ? "la entidad del índice ya no está" : "sin subobjeto EntityInterface";
            return 0;
        }
        ent = e->ent;
        outer = e->outer;
        vt = e->vt;
        type = e->type;
        pid = e->pid;
        EnterCriticalSection(&g_cs);
        int t = find_template(pid, type, pin, msnap, &tfrom);
        LeaveCriticalSection(&g_cs);
        if (!t) {
            /* Sin ningún mensaje visto: uno armado. Los 1313 mensajes volcados en el aeropuerto (corrida 187) tienen la
             * clase 6575ca9b en +0 y un handle en +8; acá va el de la propia entidad. */
            aimp_memset(msnap, 0, sizeof msnap);
            msnap[0] = 0x6575CA9Bu;
            msnap[2] = e->h;
            msnap[8] = mflags;
            tfrom = "mensaje armado";
        }
        via = "índice";
    }
    uint32_t mfl0 = msnap[8];
    if (mflags)
        msnap[8] = (msnap[8] & ~0x0F000000u) | (mflags & 0x0F000000u);
    log_printf("PIN FIRE %08x %08x: ent 0x%08x (vt %x, tipo %08x, pid %08x, por %s), %s, mfl %08x -> %08x", id, pin, ent, rva(vt), type,
               pid, via, tfrom, mfl0, msnap[8]);
    inject(ent, outer, hsnap, msnap, pin);
    log_printf("PIN FIRE %08x %08x: hecho (inyecciones %u)", id, pin, g_injected);
    *why = "";
    return 1;
}

int pins_fire(uint32_t id, uint32_t pin, uint32_t mflags)
{
    const char *why = "";
    if (fire_ex(id, pin, mflags, &why))
        return 1;
    log_printf("PIN FIRE %08x %08x: no se disparó (%s)", id, pin, why);
    return 0;
}

static int word_is(const char *p, const char *w)
{
    for (; *w; p++, w++)
        if ((*p | 0x20) != *w)
            return 0;
    return *p == ' ' || *p == '\r' || *p == '\n' || *p == 0;
}

static void check_file(void)
{
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!g_file[0] || !GetFileAttributesExW(g_file, GetFileExInfoStandard, &fa))
        return;
    if (fa.ftLastWriteTime.dwLowDateTime == g_file_time.dwLowDateTime &&
        fa.ftLastWriteTime.dwHighDateTime == g_file_time.dwHighDateTime)
        return;
    int first = !g_file_time.dwLowDateTime && !g_file_time.dwHighDateTime;
    g_file_time = fa.ftLastWriteTime;
    if (first)
        return; /* lo que había antes de arrancar no se ejecuta */
    HANDLE h = CreateFileW(g_file, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                           0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return;
    char buf[2048];
    DWORD got = 0;
    ReadFile(h, buf, sizeof buf - 1, &got, NULL);
    CloseHandle(h);
    buf[got] = 0;
    for (const char *p = buf; *p;) {
        while (*p == ' ' || *p == '\r' || *p == '\n' || *p == '\t')
            p++;
        if (word_is(p, "fire")) {
            p += 4;
            uint32_t id = parse_hex(&p), pin = parse_hex(&p), mfl = parse_hex(&p);
            pins_fire(id, pin, mfl);
        } else if (word_is(p, "index")) {
            p += 5;
            pins_index_build("comando INDEX");
        }
        while (*p && *p != '\n')
            p++;
    }
}

/* ---- Sincronización ---- */

void pins_remote_event(const AimpEvt *e)
{
    if (!g_sync)
        return;
    if (e->size != sizeof(PinEvt)) {
        log_printf("PINSYNC: evento de pin %u ignorado (tamaño, %u bytes)", e->seq, e->size);
        return;
    }
    if (g_sync == 1) {
        /* El host solo aplica los compartidos (los demás los decide él). */
        PinEvt pe;
        aimp_memcpy(&pe, e->data, sizeof pe);
        if (!shared_match(pe.pid, pe.eid, pe.pin) && !type_shared_match(pe.type, pe.pin)) {
            log_printf("PINSYNC: evento de pin %u ignorado (el host solo aplica los compartidos; pid %08x pin %08x)", e->seq, pe.pid,
                       pe.pin);
            return;
        }
    }
    PinEvt pe;
    aimp_memcpy(&pe, e->data, sizeof pe);
    pend_push(&pe, e->level, e->seq);
}

static void sync_frame_pins(uint32_t level)
{
    if (g_sync && g_net) {
        OutEvt tmp[OUT_MAX];
        uint32_t n, drop;
        EnterCriticalSection(&g_out_cs);
        n = g_nout;
        drop = g_out_drop;
        aimp_memcpy(tmp, g_out, n * sizeof tmp[0]);
        g_out_drop = 0;
        LeaveCriticalSection(&g_out_cs);
        uint32_t sent = 0;
        for (; sent < n; sent++) {
            const PinEvt *pe = &tmp[sent].p;
            if (!net_event(g_net, tmp[sent].kind, level, pe, sizeof *pe))
                break; /* cola llena o sin par: lo que falta sale en el próximo frame */
            g_n_sent++;
            if (tmp[sent].kind == AIMP_EVT_ZONE) {
                if (g_zone_lines < 3000) {
                    g_zone_lines++;
                    log_printf("ZONA al host: %s pid %08x (id %08x, nivel %u)", zone_pin_in(pe->pin) ? "entré a" : "salí de", pe->pid,
                               pe->eid, level);
                }
            } else if (g_sync_lines < 400) {
                g_sync_lines++;
                log_printf("PINSYNC al %s: tipo %08x id %08x pid %08x pin %08x mfl %08x (nivel %u)", g_sync == 1 ? "cliente" : "host",
                           pe->type, pe->eid, pe->pid, pe->pin, pe->mflags, level);
            }
        }
        EnterCriticalSection(&g_out_cs);
        /* Sacar los mandados (pudieron llegar más mientras tanto). */
        for (uint32_t i = sent; i < g_nout; i++)
            g_out[i - sent] = g_out[i];
        g_nout -= sent;
        LeaveCriticalSection(&g_out_cs);
        if (drop)
            log_printf("PINSYNC: %u disparos no se mandaron (cola llena)", drop);
    }
    if (g_npend) {
        int w = 0, r = 0;
        uint32_t now = GetTickCount();
        for (; r < g_npend; r++) {
            PinPend *q = &g_pend[r];
            const char *why = "otro nivel";
            int done = q->level == level && fire_ex(q->p.pid, q->p.pin, q->p.mflags, &why);
            if (done) {
                g_n_applied++;
                if (shared_match(q->p.pid, q->p.eid, q->p.pin) || type_shared_match(q->p.type, q->p.pin))
                    InterlockedExchange(&g_sh_quiet_until, (LONG)(GetTickCount() + 2000));
                log_printf("PINSYNC aplicado (evento %u): tipo %08x id %08x pid %08x pin %08x", q->seq, q->p.type, q->p.eid, q->p.pid,
                           q->p.pin);
                continue;
            }
            if (now - q->at > g_pend_ms) {
                g_n_expired++;
                log_printf("PINSYNC vencido sin aplicar (evento %u, pid %08x pin %08x, nivel %u, acá %u): %s", q->seq, q->p.pid, q->p.pin,
                           q->level, level, why);
                continue;
            }
            if (!q->told) {
                q->told = 1;
                log_printf("PINSYNC pendiente (evento %u, pid %08x pin %08x, nivel %u, acá %u): %s", q->seq, q->p.pid, q->p.pin, q->level,
                           level, why);
            }
            g_pend[w++] = *q;
            /* En orden: si este no se pudo, los siguientes esperan; pero no más de 2 s (corrida 187: un evento que no se
             * podía aplicar frenó 60 s a los dos que venían atrás). Él sigue reintentando hasta vencer. */
            if (q->level == level && now - q->at <= 2000) {
                r++;
                break;
            }
        }
        for (; r < g_npend; r++)
            g_pend[w++] = g_pend[r];
        g_npend = w;
    }
}

void pins_frame(int64_t now, uint32_t level)
{
    if (!g_on)
        return;
    if (level != g_level) {
        /* El nivel nuevo empieza a disparar ~1 s antes de que la sonda vea el cambio (corrida 15):
         * se conservan las claves de los últimos 3 s y se descarta el resto. */
        if (g_nkeys)
            pins_report_totals("cambio de nivel");
        uint32_t now_ms = GetTickCount(), kept = 0;
        PKey *tmp = HeapAlloc(GetProcessHeap(), 0, sizeof(PKey) * 8192);
        EnterCriticalSection(&g_cs);
        for (uint32_t i = 0; tmp && i < PK_SLOTS; i++)
            if (g_keys[i].total && now_ms - g_keys[i].t_first <= 3000 && kept < 8192)
                tmp[kept++] = g_keys[i];
        aimp_memset(g_keys, 0, sizeof g_keys);
        g_nkeys = 0;
        g_full = 0;
        for (uint32_t i = 0; i < kept; i++) {
            int created;
            PKey *k = lookup(tmp[i].ent, tmp[i].pin, &created);
            if (k)
                *k = tmp[i];
        }
        LeaveCriticalSection(&g_cs);
        if (tmp)
            HeapFree(GetProcessHeap(), 0, tmp);
        log_printf("PIN nivel %u -> %u: tabla de (entidad, pin) renovada (%u claves de los últimos 3 s conservadas)", g_level,
                   level, kept);
        g_level = level;
        g_level_at = now_ms;
        g_ix_dirty = 1;
        g_ix_auto_done = 0;
        if (g_nzone)
            log_printf("ZONA: cambio de nivel: se olvidan %u zonas", g_nzone);
        zones_reset();
    }
    /* Con traza: un índice de verificación 10 s después de entrar al nivel (la carga ya pasó). */
    if (!g_ix_auto_done && g_per_key > 0 && g_level && GetTickCount() - g_level_at > 10000) {
        g_ix_auto_done = 1;
        pins_index_build("automático, 10 s después del cambio de nivel");
    }
    if (g_file[0] && now >= g_next_file_check) {
        g_next_file_check = now + g_freq / 4;
        check_file();
    }
    if (g_sync == 1 && g_zones_on)
        zones_frame();
    if (g_sync)
        sync_frame_pins(level);
}

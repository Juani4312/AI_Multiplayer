/* Fase 5 (experimental): "usar" compartido. Hallazgo 12 (parte 3) y hallazgo 11.
 *
 * Cuando el jugador usa algo (botón, caja, ítem, locker, terminal), el juego llama a
 * FUN_00795d00(this, payload, 0), con payload = objetivo[8] | personaje[8] | flag[4]
 * (FUN_007a3110 lo arma). Esa función encola el RPC A 0x26; el handler A (FUN_00418a10) lo
 * pasa a la sesión (B 0x29) y el handler de sesión (FUN_00418980) llama a ctx->vf[1]. Es el
 * mismo patrón que el spawn, donde lo que crea de verdad es un handler de sesión.
 *
 * Con AIMP_SYNC_USE=1 (y red):
 * - hook en FUN_00795d00: si el personaje del payload es el jugador local, el payload sale
 *   como evento AIMP_EVT_USE (net.c: se manda 3 veces y el receptor descarta repetidos);
 * - el receptor, si está en el mismo nivel, encola un A 0x26 (FUN_00a2a290, con el tipo que
 *   el juego guardó en [0x163652C]) con ese objetivo y su propio jugador como personaje,
 *   como si lo hubiera usado él. No vuelve a mandarse: no pasa por FUN_00795d00.
 * Los ids de entidad son iguales en las dos máquinas con el mismo nivel y los mismos datos
 * (corrida 9: el mismo NPC tenía el mismo id en papito y en la laptop).
 *
 * AIMP_TRACE_USE=1 (o AIMP_SYNC_USE=1) además hookea los dos handlers, solo para loguear
 * por dónde pasa cada uso.
 */
#include "session.h"
#include "weapons.h"
#include "death.h"
#include "ui.h"
#include "diff.h"
#include "menu.h"
#include "savesync.h"
#include "inv.h"
#include "sync.h"
#include "pause.h"
#include "game.h"
#include "ghost.h"
#include "hook.h"
#include "log.h"
#include "pins.h"
#include "throw.h"

#define LOG_MAX 64

typedef void(__attribute__((fastcall)) * UseFn)(void *self, void *edx, void *payload, uint32_t flag);
typedef uint32_t(__attribute__((cdecl)) * HandlerFn)(void *ctx, void *payload);
typedef uint32_t(__attribute__((cdecl)) * EnqueueFn)(uint32_t type, const void *data, uint32_t size);

static AimpHook g_hk_use, g_hk_ha, g_hk_hs;
static UseFn g_use_orig;
static HandlerFn g_ha_orig, g_hs_orig;
static AimpNet *g_net;
static int g_on, g_actor = 1; /* quién usa lo que llega: 1 = el avatar (si hay), 0 = el jugador local */
static volatile uint32_t g_level;
static volatile LONG g_n_use, g_n_ha, g_n_hs;
/* Prefijos de objetivo (primeros 4 bytes del id, en hex como en el log) cuyos usos no se mandan:
 * son acciones del jugador, no estado del mundo (hallazgo 13). Lockers y terminal de guardado. */
static char g_skip[256] = "3e3ec35d,1e38b898,087f97b5"; /* locker, terminal de guardado, plano de la EMP (Blueprint_EMP_Tier2/UI_Icon_Pickup; en 2026-11-17 se creyó que era una boca de conducto: use_names.py, 2026-11-21) */

static uint32_t rva(uint32_t p) { return p >= (uint32_t)g_aimp_exe ? p - (uint32_t)g_aimp_exe : p; }

static uint32_t rd32(const uint8_t *p)
{
    uint32_t v;
    aimp_memcpy(&v, p, 4);
    return v;
}

static void hex8(char *out, const uint8_t *id)
{
    static const char hx[] = "0123456789abcdef";
    for (int i = 0; i < 8; i++) {
        out[2 * i] = hx[id[i] >> 4];
        out[2 * i + 1] = hx[id[i] & 15];
    }
    out[16] = 0;
}

/* ¿El prefijo del objetivo (8 caracteres hex) está en g_skip? */
static int skipped(const char *hex8chars)
{
    for (const char *q = g_skip; *q;) {
        while (*q == ',' || *q == ' ')
            q++;
        int i = 0;
        while (i < 8 && q[i] && (q[i] | 0x20) == hex8chars[i])
            i++;
        if (i == 8 && (q[8] == 0 || q[8] == ',' || q[8] == ' '))
            return 1;
        while (*q && *q != ',')
            q++;
    }
    return 0;
}

static uint32_t local_player(void)
{
    uint32_t root = *(volatile uint32_t *)(g_aimp_exe + AIMP_RVA_G_ROOT), cm = 0, arr = 0, n = 0, pl = 0;
    if (!root || !mem_u32(root + ROOT_CHARMGR, &cm) || !cm || !mem_u32(cm + CM_NPLAYERS, &n) || !n ||
        !mem_u32(cm + CM_PLAYERS, &arr) || !mem_u32(arr, &pl))
        return 0;
    return pl;
}

static int g_save_rule, g_save_near_cm = 600;

/* menú Coop (menu.c): guardado exigente */
void sync_set_save_rule(int on)
{
    if ((on != 0) != (g_save_rule != 0))
        log_printf("SYNC: guardado exigente %s (menú Coop)", on ? "prendido" : "apagado");
    g_save_rule = on != 0;
}
static float sqrt_f(float x)
{
    float r = x > 1.0f ? x : 1.0f;
    for (int i = 0; i < 24 && x > 0.0f; i++)
        r = 0.5f * (r + x / r);
    return x > 0.0f ? r : 0.0f;
}
static char g_save_why[96];

/* NULL si se puede guardar; si no, el motivo. */
static const char *save_blocked(uint32_t pl)
{
    if (!g_save_rule || !g_net || !g_net->mode || !g_net->have_remote)
        return NULL;
    if (g_net->mode == 2)
        return death_remote_is_downed() ? NULL : TR("en coop guarda el host (salvo que esté caído)", "in coop the host saves (unless they're down)");
    const AimpPkt *r = &g_net->remote;
    if (!(r->flags & AIMP_FLAG_PLAYER) || r->level != g_level || death_remote_is_downed())
        return NULL; /* el otro no está en el nivel, o está caído: no cuenta */
    float me[3];
    if (!pl || !mem_read(pl + CHR_POS, me, sizeof me))
        return NULL;
    float dx = me[0] - r->pos[0], dy = me[1] - r->pos[1], dz = me[2] - r->pos[2];
    float d2 = dx * dx + dy * dy + dz * dz, lim = (float)g_save_near_cm / 100.0f;
    if (d2 <= lim * lim)
        return NULL;
    aimp_snprintf(g_save_why, sizeof g_save_why,
                  TR("el compañero está lejos (más de %.1f m; hace falta menos de %.1f)", "your partner is too far (over %.1f m; it must be under %.1f)"),
                  (double)sqrt_f(d2), (double)lim);
    return g_save_why;
}

__attribute__((fastcall, force_align_arg_pointer, noinline)) static void det_use(void *self, void *edx, void *payload,
                                                                               uint32_t flag)
{
    uint8_t p[20];
    if (payload && mem_read((uintptr_t)payload, p, sizeof p)) {
        LONG n = InterlockedIncrement(&g_n_use);
        uint32_t pl = local_player(), vt = 0, vf1 = 0;
        uint8_t id[8];
        int mine = pl && mem_read(pl + CHR_ID, id, sizeof id) && aimp_memcmp(id, p + 8, 8) == 0;
        char t[17], c[17];
        hex8(t, p);
        hex8(c, p + 8);
        if (mem_u32((uintptr_t)self, &vt) && vt)
            mem_u32(vt + 4, &vf1);
        if (n <= LOG_MAX)
            log_printf("SYNC uso local %ld: this 0x%08x (vtable rva 0x%x, vf[1] rva 0x%x), desde rva 0x%x | objetivo %s, personaje %s%s, flag %08x",
                       (long)n, (unsigned)(uintptr_t)self, rva(vt), rva(vf1), rva((uint32_t)(uintptr_t)__builtin_return_address(0)),
                       t, c, mine ? " (jugador local)" : "", rd32(p + 16));
        if (mine && aimp_memcmp(t, "1e38b898", 8) == 0) {
            /* Guardado exigente (DESIGN_DIFFICULTY, decisión del usuario 2026-11-17): con AIMP_COOP_SAVE_RULE=1 guarda
             * el host (la partida canónica es la suya: savesync pisaría el guardado del cliente) y solo si el
             * compañero vivo está a menos de AIMP_COOP_SAVE_NEAR_CM. Con el host caído guarda el cliente y su save
             * pasa al host (savesync inverso). Bloquear = no llamar al productor del uso. */
            const char *why = save_blocked(pl);
            if (why) {
                log_printf("SYNC   terminal de guardado bloqueada: %s", why);
                char m[200];
                aimp_snprintf(m, sizeof m, TR("Coop: no se puede guardar acá: %s.", "Coop: you can't save here: %s."), why);
                ui_message(m);
                return;
            }
            if (g_net && g_net->mode == 2 && death_remote_is_downed())
                savesync_client_saving(); /* host caído: este save se le manda al host (savesync, sentido inverso) */
            death_on_save_terminal(); /* terminal de guardado: revive al compañero caído (death.c) */
        }
        if (mine && g_on && g_net && g_net->mode && skipped(t)) {
            log_printf("SYNC   no se manda: el objetivo empieza con un prefijo de AIMP_SYNC_USE_SKIP (acción del jugador, no del mundo)");
        } else if (mine && g_on && g_net && g_net->mode) {
            if (net_event(g_net, AIMP_EVT_USE, g_level, p, sizeof p))
                log_printf("SYNC   mandado al otro jugador (evento %u, nivel %u)", g_net->evt_seq, g_level);
            else
                log_printf("SYNC   no se pudo mandar (sin par o cola llena)");
        }
    }
    g_use_orig(self, edx, payload, flag);
}

static void log_handler(const char *what, LONG n, void *ctx, void *payload)
{
    uint8_t p[20];
    char t[17] = "?", c[17] = "?";
    uint32_t vt = 0, f1 = 0, f2 = 0;
    if (payload && mem_read((uintptr_t)payload, p, sizeof p)) {
        hex8(t, p);
        hex8(c, p + 8);
    }
    if (ctx && mem_u32((uintptr_t)ctx, &vt) && vt) {
        mem_u32(vt + 4, &f1);
        mem_u32(vt + 8, &f2);
    }
    log_printf("SYNC %s %ld: ctx 0x%08x (vtable rva 0x%x, vf[1] rva 0x%x, vf[2] rva 0x%x) | objetivo %s, personaje %s", what,
               (long)n, (unsigned)(uintptr_t)ctx, rva(vt), rva(f1), rva(f2), t, c);
}

__attribute__((cdecl, force_align_arg_pointer, noinline)) static uint32_t det_ha(void *ctx, void *payload)
{
    LONG n = InterlockedIncrement(&g_n_ha);
    if (n <= LOG_MAX)
        log_handler("handler A del uso", n, ctx, payload);
    return g_ha_orig(ctx, payload);
}

__attribute__((cdecl, force_align_arg_pointer, noinline)) static uint32_t det_hs(void *ctx, void *payload)
{
    LONG n = InterlockedIncrement(&g_n_hs);
    if (n <= LOG_MAX)
        log_handler("handler de sesión del uso", n, ctx, payload);
    return g_hs_orig(ctx, payload);
}

int sync_install(AimpNet *net)
{
    int trace = aimp_env_int(L"AIMP_TRACE_USE", 0);
    g_on = aimp_env_int(L"AIMP_SYNC_USE", 0);
    if (!trace && !g_on)
        return 0;
    g_net = net;
    /* Corrida 11: con el jugador local como personaje, un botón remoto lo teletransporta al botón.
     * Con el avatar (el NPC que ya está donde está el otro), el que se mueve es el avatar. */
    g_actor = aimp_env_int(L"AIMP_SYNC_USE_ACTOR", 1);
    g_save_rule = aimp_env_int(L"AIMP_COOP_SAVE_RULE", 0);
    g_save_near_cm = aimp_env_int(L"AIMP_COOP_SAVE_NEAR_CM", 600);
    wchar_t wskip[128];
    if (aimp_env_str(L"AIMP_SYNC_USE_SKIP", wskip, 128))
        aimp_utf8(g_skip, sizeof g_skip, wskip);
    else if (aimp_env_int(L"AIMP_SYNC_USE_SKIP", 1) == 0)
        g_skip[0] = 0;
    int ok = hook_install(&g_hk_use, "usar (FUN_00795d00)", (void *)(g_aimp_exe + AIMP_RVA_USE_PRODUCER),
                          AIMP_USE_PRODUCER_PROLOGUE, sizeof AIMP_USE_PRODUCER_PROLOGUE, AIMP_USE_PRODUCER_STEAL,
                          (void *)det_use, (void **)&g_use_orig);
    hook_install(&g_hk_ha, "handler A del uso (FUN_00418a10)", (void *)(g_aimp_exe + AIMP_RVA_USE_HANDLER_A),
                 AIMP_USE_HANDLER_A_PROLOGUE, sizeof AIMP_USE_HANDLER_A_PROLOGUE, AIMP_USE_HANDLER_A_STEAL, (void *)det_ha,
                 (void **)&g_ha_orig);
    hook_install(&g_hk_hs, "handler de sesión del uso (FUN_00418980)", (void *)(g_aimp_exe + AIMP_RVA_USE_HANDLER_S),
                 AIMP_USE_HANDLER_S_PROLOGUE, sizeof AIMP_USE_HANDLER_S_PROLOGUE, AIMP_USE_HANDLER_S_STEAL, (void *)det_hs,
                 (void **)&g_hs_orig);
    if (!ok)
        g_on = 0;
    if (g_on)
        log_printf("AIMP_SYNC_USE=1 (fase 5, experimental): los usos del jugador local se mandan al otro y los del otro se aplican acá%s; no se mandan los objetivos con prefijo [%s]",
                   net && net->mode ? "" : " (sin red: solo se loguea)", g_skip);
    else
        log_printf("AIMP_TRACE_USE=1: se loguean los usos y sus handlers (solo mira)");
    return ok;
}

/* Eventos recibidos que todavía no se pueden aplicar: el receptor está en otro nivel (cargando
 * o en el menú) o su avatar todavía no apareció. Se reintentan por frame hasta g_pend_ticks
 * (corrida 14: un uso hecho mientras el otro estaba en el menú se perdía). */
#define PEND_MAX 16
typedef struct {
    AimpEvt e;
    int64_t at;
    int told;
} Pend;
static Pend g_pend[PEND_MAX];
static int g_npend;
static int64_t g_freq, g_pend_ticks;

static int64_t qpc_now(void)
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    if (!g_freq) {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        g_freq = f.QuadPart ? f.QuadPart : 1;
        int ms = aimp_env_int(L"AIMP_SYNC_PENDING_MS", 60000);
        g_pend_ticks = g_freq * (ms < 0 ? 0 : ms) / 1000;
    }
    return t.QuadPart;
}

/* 1 = aplicado, 0 = todavía no se puede (queda pendiente). */
static int try_apply(Pend *q, uint32_t level)
{
    const AimpEvt *e = &q->e;
    char t[17];
    hex8(t, e->data);
    if (e->level != level) {
        if (!q->told)
            log_printf("SYNC: uso remoto (evento %u, objetivo %s) del nivel %u; acá el nivel es %u: queda pendiente", e->seq, t,
                       e->level, level);
        q->told = 1;
        return 0;
    }
    uint32_t pl = 0;
    const char *who = "el avatar";
    if (g_actor && ghost_enabled()) {
        pl = ghost_avatar();
        if (!pl) { /* el avatar todavía no apareció: no usar al jugador local (lo teletransportaría) */
            if (q->told != 2)
                log_printf("SYNC: uso remoto (evento %u, objetivo %s) en espera: todavía no hay avatar", e->seq, t);
            q->told = 2;
            return 0;
        }
    } else {
        pl = local_player();
        who = "el jugador local";
    }
    uint8_t p[20];
    aimp_memcpy(p, e->data, sizeof p);
    if (!pl || !mem_read(pl + CHR_ID, p + 8, 8))
        return 0;
    uint16_t type = *(volatile uint16_t *)(g_aimp_exe + AIMP_RVA_USE_TYPE_A);
    if (!type) {
        if (q->told != 3)
            log_printf("SYNC: el id del RPC de uso todavía no está asignado: el evento %u queda pendiente", e->seq);
        q->told = 3;
        return 0;
    }
    char cid[17];
    hex8(cid, p + 8);
    log_printf("SYNC: aplicando uso remoto (evento %u): objetivo %s, RPC A 0x%x, personaje = %s (%s), flag %08x", e->seq, t, type,
               who, cid, rd32(p + 16));
    ((EnqueueFn)(void *)(g_aimp_exe + AIMP_RVA_ENQUEUE_A))(type, p, sizeof p);
    return 1;
}

void sync_frame(AimpNet *net, uint32_t level)
{
    g_level = level;
    int throws = throw_sync_enabled();
    /* con red siempre se despacha: la huella de la partida (session.c) va siempre; inventario, muerte y armas, si están */
    if (!net || !net->mode)
        return;
    int64_t now = qpc_now();
    AimpEvt e;
    while (net_take_event(net, &e)) {
        if (e.kind == AIMP_EVT_PIN) { /* fase 6: pines decididos por el host (pins.c) */
            pins_remote_event(&e);
            continue;
        }
        if (e.kind == AIMP_EVT_ZONE) { /* el cliente entró o salió de una zona del jugador (pins.c) */
            pins_zone_event(&e);
            continue;
        }
        if (e.kind == AIMP_EVT_THROW) { /* objetos arrojados y colocados (throw.c, hallazgo 17) */
            if (throws)
                throw_remote_event(&e, level);
            continue;
        }
        if (e.kind == AIMP_EVT_WEAPON) { /* armas de a una (weapons.c) */
            weapons_remote_event(&e);
            continue;
        }
        if (e.kind == AIMP_EVT_PAUSE) { /* pausa compartida (pause.c) */
            pause_remote_event(&e);
            continue;
        }
        if (e.kind == AIMP_EVT_COOP) { /* muerte en coop (death.c) */
            death_remote_event(&e);
            continue;
        }
        if (e.kind == AIMP_EVT_OPTIONS) { /* opciones del coop del host (diff.c) */
            diff_remote_event(&e);
            menu_remote_event(&e); /* tipo 2: las opciones avanzadas (menu.c) */
            continue;
        }
        if (e.kind == AIMP_EVT_SESSION) { /* huella de la partida (session.c) */
            session_remote_event(&e);
            continue;
        }
        if (e.kind == AIMP_EVT_INV_FULL) { /* inventario completo del host (inv.c) */
            inv_full_event(&e);
            continue;
        }
        if (e.kind == AIMP_EVT_INV) { /* inventario compartido (inv.c) */
            inv_remote_event(&e);
            continue;
        }
        if (e.kind == AIMP_EVT_PICKUP) { /* ítem recogido por el otro (throw.c) */
            if (throws)
                throw_pickup_event(&e, level);
            continue;
        }
        if (e.kind == AIMP_EVT_THROW_REST) { /* dónde se asentó un arrojable del otro (throw.c) */
            if (throws)
                throw_rest_event(&e, level);
            continue;
        }
        if (!g_on && e.kind == AIMP_EVT_USE)
            continue; /* AIMP_SYNC_USE apagado */
        if (e.kind != AIMP_EVT_USE || e.size != 20) {
            log_printf("SYNC: evento remoto desconocido (tipo %u, %u bytes): se ignora", e.kind, e.size);
            continue;
        }
        if (g_npend == PEND_MAX) {
            log_printf("SYNC: demasiados usos pendientes: se descarta el evento %u", g_pend[0].e.seq);
            for (int k = 1; k < g_npend; k++)
                g_pend[k - 1] = g_pend[k];
            g_npend--;
        }
        g_pend[g_npend].e = e;
        g_pend[g_npend].at = now;
        g_pend[g_npend].told = 0;
        g_npend++;
    }
    int w = 0;
    for (int r = 0; r < g_npend; r++) {
        Pend *q = &g_pend[r];
        if (try_apply(q, level))
            continue;
        if (now - q->at > g_pend_ticks) {
            char t[17];
            hex8(t, q->e.data);
            log_printf("SYNC: uso remoto (evento %u, objetivo %s) vencido sin aplicar (nivel %u, acá %u): se descarta", q->e.seq, t,
                       q->e.level, level);
            continue;
        }
        g_pend[w++] = *q;
    }
    g_npend = w;
    net_send_events(net);
}

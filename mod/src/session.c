/* Huella de la partida cargada (ver session.h). */
#include "session.h"
#include "game.h"
#include "log.h"

static AimpNet *g_net;

static float sq(float x)
{
    float r = x > 1.0f ? x : 1.0f;
    for (int i = 0; i < 20 && x > 0.0f; i++)
        r = 0.5f * (r + x / r);
    return x > 0.0f ? r : 0.0f;
}
static SessionEvt g_mine, g_theirs;
static int g_have_mine, g_have_theirs, g_match = -1, g_due, g_had_remote, g_logged = -2;
static uint32_t g_player;
static int64_t g_appeared, g_mis_since;

int session_match(void) { return g_match; }

/* 1 misma, 0 distintas, -1 en niveles distintos, -2 sin datos */
static int eval(float *dist)
{
    *dist = 0.0f;
    if (!g_have_mine || !g_have_theirs)
        return -2;
    if (g_mine.level != g_theirs.level)
        return -1;
    float dx = g_mine.pos[0] - g_theirs.pos[0], dy = g_mine.pos[1] - g_theirs.pos[1], dz = g_mine.pos[2] - g_theirs.pos[2];
    float d2 = dx * dx + dy * dy + dz * dz;
    *dist = sq(d2);
    return d2 < 0.25f;
}

/* 2026-11-30 (partida con el amigo, aimp.log de papito): dos falsas alarmas. A los 702 s el amigo terminó de cargar el
 * aeropuerto antes y su huella (nivel 8) llegó con papito todavía en el Torrens (nivel 4); a los 763 s papito recargó y
 * su huella nueva se comparó con la vieja del amigo, que llegó 0,7 s después (0,20 m). Ahora: en niveles distintos se
 * espera (uno está cargando) y "PARTIDAS DISTINTAS" sale solo si la diferencia dura 10 s. */
static void judge(int64_t now, int64_t freq)
{
    float d;
    int s = eval(&d);
    if (s == -2)
        return;
    if (s != 0)
        g_mis_since = 0;
    if (s == 1) {
        if (g_logged != 1)
            log_printf("SESSION: misma partida (nivel %u, aparición a %.2f m)", g_mine.level, (double)d);
        g_logged = 1;
        g_match = 1;
    } else if (s == -1) {
        if (g_logged != -1)
            log_printf("SESSION: el otro está en el nivel %u y acá en el %u (uno está cargando): se compara cuando estén en el mismo",
                       g_theirs.level, g_mine.level);
        g_logged = -1;
        g_match = -1;
    } else {
        if (!g_mis_since)
            g_mis_since = now;
        if (now - g_mis_since >= 10 * freq && g_logged != 0) {
            log_printf("SESSION: PARTIDAS DISTINTAS: acá nivel %u aparición (%.2f, %.2f, %.2f); el otro nivel %u (%.2f, %.2f, %.2f), a %.2f m "
                       "desde hace 10 s. Carguen el mismo save (saves/README.md)",
                       g_mine.level, (double)g_mine.pos[0], (double)g_mine.pos[1], (double)g_mine.pos[2], g_theirs.level,
                       (double)g_theirs.pos[0], (double)g_theirs.pos[1], (double)g_theirs.pos[2], (double)d);
            g_logged = 0;
            g_match = 0;
        }
    }
}

void session_frame(int64_t now, int64_t freq, uint32_t player, uint32_t level)
{
    if (!g_net || !g_net->mode)
        return;
    if (player != g_player) {
        /* Cambio directo de la entidad de la jugadora en el mismo nivel, sin pasar por 0 (Torrens: USE_GetChanged, el
         * traje): no es una carga; la huella sigue siendo la de la aparición. Una carga o un nivel nuevo pasan por 0. */
        if (!(g_player && player && g_have_mine && level == g_mine.level)) {
            g_have_mine = 0;
            g_appeared = now;
        } else {
            log_printf("SESSION: cambió la entidad de la jugadora en el mismo nivel (0x%08x -> 0x%08x): la huella no cambia", g_player, player);
        }
        g_player = player;
    }
    /* la posición de aparición: el primer frame con jugador (el save la fija) */
    if (player && !g_have_mine && mem_read(player + CHR_POS, g_mine.pos, sizeof g_mine.pos) && mem_f32(player + CHR_YAW, &g_mine.yaw)) {
        g_mine.level = level;
        g_have_mine = 1;
        g_due = 1;
        g_logged = -2;
    }
    if (g_net->have_remote && !g_had_remote)
        g_due = 1;
    g_had_remote = g_net->have_remote;
    if (g_due && g_have_mine && g_net->have_remote && now - g_appeared > freq) {
        g_due = 0;
        net_event(g_net, AIMP_EVT_SESSION, level, &g_mine, sizeof g_mine);
    }
    judge(now, freq);
}

void session_remote_event(const AimpEvt *e)
{
    if (e->size < sizeof g_theirs)
        return;
    aimp_memcpy(&g_theirs, e->data, sizeof g_theirs);
    g_have_theirs = 1;
    g_logged = -2; /* que se loguee de nuevo */
}

void session_install(AimpNet *net) { g_net = net; }

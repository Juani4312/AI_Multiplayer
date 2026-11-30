/* Pausa compartida (2026-11-30, pedido del usuario: "al pausar el juego, mi flujo de conversación se atrasaba con respecto
 * al juego de mi amigo: en mi juego los NPC no hablan por la pausa y en el de él sí").
 *
 * Corrida 190 (runtime con memsrv; estático: FUN_00790000, al empezar cada frame):
 *   - la palabra de pausa es *[0x016F194C] (+0; +4 es una copia): con el menú de pausa (START) vale 0x401 y el contador de
 *     frames se congela; al volver (B), 0;
 *   - FUN_00790000 atiende pedidos en el byte +0xD: bit 0 -> +0 |= 0x401 (pausa); bit 1 -> +0 &= ~0x8401 (reanuda).
 *     Escribir +0xD = 1 pausó el juego con el desenfoque y sin menú; +0xD = 2 lo reanudó. 0x8000 es otra causa de pausa
 *     (la saca el mismo pedido): no se toma como pausa del jugador, así cambiar de ventana no pausa al compañero.
 * Acá: si la pausa local (0x401) no la puso el mod, se le avisa al compañero (AIMP_EVT_PAUSE, y cada 2 s mientras dure).
 * Mientras el compañero esté en pausa (y haya datos suyos de hace menos de 3 s), el mod pide la pausa como el juego y
 * muestra un aviso; cuando vuelve, la saca. Si los dos pausan, siguen en pausa hasta que salen los dos. */
#include "pause.h"
#include "log.h"
#include "ui.h"

#define AIMP_RVA_PAUSE_PTR 0x012F194Cu /* VA 0x016F194C: puntero al estado de pausa */
#define PAUSE_REQ 0x0D
#define PAUSE_BITS 0x401u

static AimpNet *g_net;
static int g_on, g_remote, g_we, g_sent = -1, g_key_was;
static int64_t g_last_sent, g_last_hint;
typedef SHORT(WINAPI *KeyStateFn)(int vk);
static KeyStateFn g_key_state; /* GetAsyncKeyState sin importar user32 (el mod solo importa kernel32) */
static uint32_t g_n_sent, g_n_we;

int pause_by_partner(void) { return g_we; }

void pause_install(AimpNet *net)
{
    g_net = net;
    g_on = aimp_env_int(L"AIMP_COOP_PAUSE", 1);
    HMODULE u = GetModuleHandleW(L"user32.dll");
    g_key_state = u ? (KeyStateFn)(void *)GetProcAddress(u, "GetAsyncKeyState") : NULL;
    if (g_on && net && net->mode)
        log_printf("PAUSA: pausa compartida (AIMP_COOP_PAUSE=1): si uno pone pausa, el otro también");
}

static int pause_state(uint32_t *p, uint32_t *w)
{
    *p = *w = 0;
    return mem_u32(g_aimp_exe + AIMP_RVA_PAUSE_PTR, p) && *p && mem_u32(*p, w);
}

static void request(uint32_t p, uint8_t bit, const char *why)
{
    uint8_t b = 0;
    if (!mem_u8(p + PAUSE_REQ, &b))
        return;
    b = (uint8_t)(b | bit);
    mem_write(p + PAUSE_REQ, &b, 1);
    log_printf("PAUSA: %s (pedido +0xD |= %u)", why, (unsigned)bit);
}

static void send_state(int paused, int64_t now)
{
    PauseEvt ev = { (uint32_t)paused };
    if (net_event(g_net, AIMP_EVT_PAUSE, 0, &ev, sizeof ev)) {
        g_n_sent++;
        g_last_sent = now;
    }
}

void pause_frame(int64_t now, int64_t freq, uint32_t player)
{
    if (!g_on || !g_net || !g_net->mode)
        return;
    uint32_t p, w;
    if (!pause_state(&p, &w))
        return;
    int paused = (w & PAUSE_BITS) != 0;
    if (!player) { /* fuera de un nivel (menú principal, carga): si la pausa era del mod, se suelta */
        if (g_we) {
            request(p, 2, "fuera de un nivel: se saca la pausa que había puesto el mod");
            g_we = 0;
        }
        return;
    }
    int mine = paused && !g_we;
    if (mine != g_sent || (mine && now - g_last_sent >= 2 * freq)) {
        if (mine != g_sent)
            log_printf("PAUSA: %s (palabra 0x%08x): se le avisa al compañero", mine ? "pausa local" : "sin pausa local", w);
        send_state(mine, now);
        g_sent = mine;
    }
    int alive = g_net->have_remote && now - g_net->remote_at < 3 * freq;
    int want = g_remote && alive;
    if (want && !paused) {
        if (!g_we) {
            g_n_we++;
            ui_toast(TR("Tu compañero puso pausa", "Your partner paused the game"), 4000);
        }
        request(p, 1, g_we ? "el compañero sigue en pausa: se vuelve a pausar" : "el compañero puso pausa");
        g_we = 1;
    } else if (!want && g_we) {
        request(p, 2, alive ? "el compañero volvió: se reanuda" : "sin datos del compañero: se reanuda");
        g_we = 0;
    }
    /* Corridas 192b y 197: con cualquier bit de pausa el juego no atiende START/ESC, así que mientras el compañero está en
     * pausa no se puede abrir el menú propio. Al apretarlos, se avisa por qué (como mucho cada 2 s). */
    if (g_we) {
        int down = (g_key_state && (g_key_state(VK_ESCAPE) & 0x8000) != 0) || (g_aimp_pad_buttons & 0x0010) != 0;
        if (down && !g_key_was && now - g_last_hint >= 2 * freq) {
            ui_toast(TR("Tu compañero está en pausa: el menú se abre cuando vuelva", "Your partner is paused: the menu opens when they're back"),
                     4000);
            log_printf("PAUSA: START/ESC con el compañero en pausa: se avisa que el menú se abre cuando vuelva");
            g_last_hint = now;
        }
        g_key_was = down;
    } else {
        g_key_was = 0;
    }
}

void pause_remote_event(const AimpEvt *e)
{
    if (e->size != sizeof(PauseEvt))
        return;
    PauseEvt ev;
    aimp_memcpy(&ev, e->data, sizeof ev);
    int r = ev.paused != 0;
    if (r != g_remote)
        log_printf("PAUSA: el compañero %s", r ? "puso pausa" : "volvió a jugar");
    g_remote = r;
}

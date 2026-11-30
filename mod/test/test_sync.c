/* Test de la fase 5 (sync.c), con wine. Imagen de AI.exe falsa con stubs de código máquina en
 * las RVAs reales del productor del "usar" (FUN_00795d00, ret 8), los dos handlers (cdecl,
 * ret) y el wrapper de encolado de la cola A (FUN_00a2a290, cdecl). Los stubs tienen los
 * prólogos reales y llaman a funciones de prueba en C. La red es real (UDP por 127.0.0.1). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "aimp.h"
#include "game.h"
#include "log.h"
#include "net.h"
#include "sync.h"
#include "diff.h"
#include "loot.h"
#include "death.h"
#include "pause.h"
#include "session.h"

HMODULE g_aimp_self;
uintptr_t g_aimp_exe;
DWORD g_aimp_main_tid;

static int g_fail;
#define CHECK(cond, ...)                          \
    do {                                          \
        int ok_ = (cond);                         \
        printf(ok_ ? "  ok    " : "  FALLA ");    \
        printf(__VA_ARGS__);                      \
        printf("\n");                             \
        if (!ok_)                                 \
            g_fail++;                             \
    } while (0)

static void *obj(size_t n) { return calloc(1, n); }
static void put32(void *base, uint32_t off, uint32_t v) { memcpy((uint8_t *)base + off, &v, 4); }
static void putp(void *base, uint32_t off, void *p) { put32(base, off, (uint32_t)(uintptr_t)p); }

static uint32_t g_uses, g_enq, g_enq_type, g_enq_size, g_ha, g_hs;
static uint8_t g_enq_data[32];
static void *g_use_this;

static void __attribute__((cdecl)) fake_use(uint32_t self, const uint8_t *payload)
{
    g_uses++;
    (void)self;
    (void)payload;
}
static uint32_t __attribute__((cdecl)) fake_enqueue(uint32_t type, const uint8_t *data, uint32_t size)
{
    g_enq++;
    g_enq_type = type;
    g_enq_size = size;
    memcpy(g_enq_data, data, size < sizeof g_enq_data ? size : sizeof g_enq_data);
    return 0;
}
static void __attribute__((cdecl)) fake_ha(void) { g_ha++; }
static void __attribute__((cdecl)) fake_hs(void) { g_hs++; }

static void emit(uint8_t **p, const void *bytes, size_t n)
{
    memcpy(*p, bytes, n);
    *p += n;
}
static void emit_call(uint8_t **p, void *fn)
{
    uint8_t mov = 0xB8;
    uint32_t a = (uint32_t)(uintptr_t)fn;
    emit(p, &mov, 1);
    emit(p, &a, 4);
    emit(p, "\xFF\xD0", 2);
}

static void build_stubs(uint8_t *img)
{
    DWORD old;
    uint8_t *p = img + AIMP_RVA_USE_PRODUCER;
    VirtualProtect(p, 0x100, PAGE_EXECUTE_READWRITE, &old);
    emit(&p, AIMP_USE_PRODUCER_PROLOGUE, sizeof AIMP_USE_PRODUCER_PROLOGUE); /* push ebp/esi/edi; edi = this */
    emit(&p, "\xFF\x75\x08\x57", 4);                                         /* push payload; push this */
    emit_call(&p, (void *)fake_use);
    emit(&p, "\x83\xC4\x08\x5F\x5E\x5D\xC2\x08\x00", 9); /* add esp,8; pop edi/esi/ebp; ret 8 */

    p = img + AIMP_RVA_USE_HANDLER_A;
    VirtualProtect(p, 0x100, PAGE_EXECUTE_READWRITE, &old);
    emit(&p, AIMP_USE_HANDLER_A_PROLOGUE, sizeof AIMP_USE_HANDLER_A_PROLOGUE); /* push ebp/ebx/esi/edi; mov eax,0x24 */
    emit_call(&p, (void *)fake_ha);
    emit(&p, "\x5F\x5E\x5B\x5D\xB8\x14\x00\x00\x00\xC3", 10); /* pop edi/esi/ebx/ebp; mov eax,0x14; ret */

    p = img + AIMP_RVA_USE_HANDLER_S;
    VirtualProtect(p, 0x100, PAGE_EXECUTE_READWRITE, &old);
    emit(&p, AIMP_USE_HANDLER_S_PROLOGUE, sizeof AIMP_USE_HANDLER_S_PROLOGUE); /* push ebp/esi/edi; mov eax,0x24 */
    emit_call(&p, (void *)fake_hs);
    emit(&p, "\x5F\x5E\x5D\xB8\x14\x00\x00\x00\xC3", 9); /* pop edi/esi/ebp; mov eax,0x14; ret */

    p = img + AIMP_RVA_ENQUEUE_A;
    VirtualProtect(p, 0x100, PAGE_EXECUTE_READWRITE, &old);
    emit(&p, AIMP_ENQUEUE_PROLOGUE, sizeof AIMP_ENQUEUE_PROLOGUE); /* push ebp; ...; push size; push data */
    emit(&p, "\x52", 1);                                           /* push type */
    emit_call(&p, (void *)fake_enqueue);
    emit(&p, "\x83\xC4\x0C\x5D\xC3", 5); /* add esp,0xC; pop ebp; ret */
}

typedef void(__attribute__((fastcall)) * UseFn)(void *self, void *edx, void *payload, uint32_t flag);
typedef uint32_t(__attribute__((cdecl)) * HandlerFn)(void *ctx, void *payload);

static char *read_log(void)
{
    wchar_t path[MAX_PATH];
    if (!GetEnvironmentVariableW(L"AIMP_LOG", path, MAX_PATH))
        return NULL;
    FILE *f = _wfopen(path, L"rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *s = malloc((size_t)n + 1);
    s[fread(s, 1, (size_t)n, f)] = 0;
    fclose(f);
    return s;
}
static void expect(const char *log, const char *needle, int should)
{
    int has = strstr(log, needle) != NULL;
    printf(has == should ? "  ok    " : "  FALLA ");
    printf("%s \"%s\"\n", should ? "está" : "no está", needle);
    if (has != should)
        g_fail++;
}


/* GetRawInputData falsa: una pulsación de teclado con la tecla y los flags pedidos */
static USHORT g_fake_vk, g_fake_flags;
static UINT WINAPI fake_gri(HRAWINPUT h, UINT cmd, LPVOID data, PUINT size, UINT hdr)
{
    (void)h;
    (void)cmd;
    (void)hdr;
    RAWINPUT *ri = (RAWINPUT *)data;
    memset(ri, 0, sizeof *ri);
    ri->header.dwType = RIM_TYPEKEYBOARD;
    ri->data.keyboard.VKey = g_fake_vk;
    ri->data.keyboard.MakeCode = 0x13;
    ri->data.keyboard.Flags = g_fake_flags;
    *size = sizeof *ri;
    return sizeof *ri;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    g_aimp_main_tid = GetCurrentThreadId();
    log_open();
    uint8_t *img = VirtualAlloc(NULL, AIMP_EXPECT_SIZEOFIMAGE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    g_aimp_exe = (uintptr_t)img;
    build_stubs(img);
    void *root = obj(0x100), *cm = obj(0x200), *parr = obj(64), *pl = obj(0x400);
    g_use_this = obj(0x40);
    putp(img, AIMP_RVA_G_ROOT, root);
    putp(root, ROOT_CHARMGR, cm);
    putp(cm, CM_PLAYERS, parr);
    put32(cm, CM_NPLAYERS, 1);
    putp(parr, 0, pl);
    memcpy((uint8_t *)pl + CHR_ID, "\x2f\xf7\x22\xb2\x09\x9d\x5b\x9b", 8);

    /* red: este proceso hace de join (manda sus usos) y abre un host para recibirlos */
    LARGE_INTEGER f, now;
    QueryPerformanceFrequency(&f);
    AimpNet host, cli;
    SetEnvironmentVariableW(L"AIMP_NET", L"host");
    SetEnvironmentVariableW(L"AIMP_NET_PORT", L"47895");
    CHECK(net_init(&host, f.QuadPart), "host abierto");
    SetEnvironmentVariableW(L"AIMP_NET", L"join");
    SetEnvironmentVariableW(L"AIMP_NET_PEER", L"127.0.0.1:47895");
    CHECK(net_init(&cli, f.QuadPart), "cliente abierto");
    SetEnvironmentVariableW(L"AIMP_SYNC_USE", L"1");
    SetEnvironmentVariableW(L"AIMP_COOP_SAVE_RULE", L"1"); /* guardado exigente: el cliente no guarda */
    CHECK(sync_install(&cli) == 1, "sync_install");

    printf("[uso local: sale por la red]\n");
    static const uint8_t use_local[20] = { 0x04, 0x41, 0x06, 0xb1, 0x6f, 0x52, 0x99, 0x59, /* botón del transit */
                                           0x2f, 0xf7, 0x22, 0xb2, 0x09, 0x9d, 0x5b, 0x9b, /* el jugador local */
                                           0x00, 0x7c, 0x58, 0x01 };
    static const uint8_t use_npc[20] = { 0xee, 0xd1, 0x79, 0xbb, 0x3c, 0x73, 0x01, 0xa5, 0x1c, 0x34, 0x60, 0xb3,
                                         0x7e, 0x03, 0xa5, 0xdc, 0x00, 0x00, 0x00, 0x00 };
    uint8_t payload[20] __attribute__((aligned(16)));
    QueryPerformanceCounter(&now);
    net_poll(&host, now.QuadPart);
    AimpPkt hello;
    memset(&hello, 0, sizeof hello);
    net_send(&cli, now.QuadPart, &hello); /* el host aprende al cliente */
    Sleep(20);
    net_poll(&host, now.QuadPart);
    sync_frame(&cli, 16); /* fija el nivel actual en sync.c */
    uint32_t esp0, esp1;
    memcpy(payload, use_local, 20);
    __asm__ volatile("mov %%esp, %0" : "=r"(esp0));
    ((UseFn)(void *)(img + AIMP_RVA_USE_PRODUCER))(g_use_this, NULL, payload, 0);
    __asm__ volatile("mov %%esp, %0" : "=r"(esp1));
    CHECK(esp0 == esp1 && g_uses == 1, "productor hookeado: corrió el original y el stack quedó balanceado (%u)", g_uses);
    memcpy(payload, use_npc, 20);
    ((UseFn)(void *)(img + AIMP_RVA_USE_PRODUCER))(g_use_this, NULL, payload, 0);
    CHECK(g_uses == 2, "el uso de un NPC también pasa por el original");
    static const uint8_t use_locker[20] = { 0x3e, 0x3e, 0xc3, 0x5d, 0xbe, 0xbf, 0xb3, 0xd2, /* locker: no se manda */
                                            0x2f, 0xf7, 0x22, 0xb2, 0x09, 0x9d, 0x5b, 0x9b, 0x00, 0x7c, 0x58, 0x01 };
    memcpy(payload, use_locker, 20);
    ((UseFn)(void *)(img + AIMP_RVA_USE_PRODUCER))(g_use_this, NULL, payload, 0);
    CHECK(g_uses == 3, "el uso del locker corre igual en esta máquina");
    for (int i = 0; i < AIMP_EVT_REPEAT; i++)
        sync_frame(&cli, 16);
    Sleep(30);
    net_poll(&host, now.QuadPart);
    AimpEvt e;
    int got = net_take_event(&host, &e), more = net_take_event(&host, &(AimpEvt){ 0 });
    CHECK(got && !more, "llegó un solo evento (el del botón; ni el del NPC ni el del locker se mandan)");
    CHECK(got && e.kind == AIMP_EVT_USE && e.size == 20 && e.level == 16 && memcmp(e.data, use_local, 20) == 0,
          "evento de uso con el payload intacto y el nivel 16");

    printf("[guardado exigente: en coop la terminal de guardado del cliente no se abre]\n");
    {
        static const uint8_t use_save[20] = { 0x1e, 0x38, 0xb8, 0x98, 0x87, 0x22, 0xc9, 0x4d, /* terminal de guardado */
                                              0x2f, 0xf7, 0x22, 0xb2, 0x09, 0x9d, 0x5b, 0x9b, 0x00, 0x7c, 0x58, 0x01 };
        unsigned before = g_uses;
        memcpy(payload, use_save, 20);
        ((UseFn)(void *)(img + AIMP_RVA_USE_PRODUCER))(g_use_this, NULL, payload, 0);
        CHECK(g_uses == before + 1, "sin el host conectado todavía, la terminal se usa normal");
        AimpPkt hs;
        memset(&hs, 0, sizeof hs);
        hs.flags = AIMP_FLAG_PLAYER;
        hs.level = 16;
        QueryPerformanceCounter(&now);
        net_poll(&cli, now.QuadPart); /* el primer poll descarta lo viejo (net.c) */
        net_send(&host, now.QuadPart, &hs);
        Sleep(20);
        net_poll(&cli, now.QuadPart);
        before = g_uses;
        __asm__ volatile("mov %%esp, %0" : "=r"(esp0));
        ((UseFn)(void *)(img + AIMP_RVA_USE_PRODUCER))(g_use_this, NULL, payload, 0);
        __asm__ volatile("mov %%esp, %0" : "=r"(esp1));
        CHECK(cli.have_remote && g_uses == before && esp0 == esp1,
              "con el host conectado, el cliente no abre la terminal (el original no corre) y el stack queda balanceado");
        /* host caído: el cliente sí guarda (y su save pasa al host, savesync inverso) */
        SetEnvironmentVariableW(L"AIMP_COOP_DOWNED", L"1");
        death_install(&cli);
        AimpEvt de;
        memset(&de, 0, sizeof de);
        de.kind = AIMP_EVT_COOP;
        CoopEvt dv = { COOP_DOWNED, { 0, 0, 0 }, 0 };
        memcpy(de.data, &dv, sizeof dv);
        de.size = sizeof dv;
        death_remote_event(&de);
        before = g_uses;
        ((UseFn)(void *)(img + AIMP_RVA_USE_PRODUCER))(g_use_this, NULL, payload, 0);
        CHECK(death_remote_is_downed() && g_uses == before + 1, "con el host caído, el cliente abre la terminal de guardado");
        SetEnvironmentVariableW(L"AIMP_COOP_DOWNED", NULL);
    }

    printf("[dificultad del coop: escalones sobre la base y la elección del host]\n");
    {
        float base[26] = { 0 }, out[26];
        base[2] = -5.0f; /* Nightmare: radio de acecho mín −5 */
        base[13] = 1.0f; /* +1 amenaza */
        diff_apply_block(out, base, 0);
        int same = 1;
        for (int i = 0; i < 26; i++)
            same &= out[i] == base[i];
        CHECK(same, "Normal (0): la base sin cambios");
        diff_apply_block(out, base, 2);
        CHECK(out[2] == -15.0f && out[3] == -10.0f && out[13] == 3.0f && out[10] == -6.0f && out[17] == -20.0f && out[18] == -40.0f,
              "Pesadilla (2): radio %.0f/%.0f, amenazas %+.0f, menace %.0f, conductos %.0f/%.0f", (double)out[2], (double)out[3],
              (double)out[13], (double)out[10], (double)out[17], (double)out[18]);
        {
            float nb[16] = { 0 }, no[16];
            nb[9] = 1.0f;  /* daño que hace (Hard) */
            nb[10] = 1.0f; /* daño que recibe */
            diff_apply_npc(no, nb, 0);
            CHECK(no[0] == 0.0f && no[9] == 1.0f && no[10] == 1.0f, "humanos +0: sin cambios");
            diff_apply_npc(no, nb, 2);
            CHECK(no[0] == 10.0f && no[1] > 0.79f && no[1] < 0.81f && no[7] > 0.29f && no[7] < 0.31f && no[9] > 1.56f && no[9] < 1.57f &&
                      no[10] == 1.0f,
                  "humanos +2: oído %+.0f, armas %+.2f, vista %+.2f, daño que hace x%.4f, que recibe x%.2f", (double)no[0], (double)no[1],
                  (double)no[7], (double)no[9], (double)no[10]);
        }
        {
            int ok = loot_scale(3, 100, 0) == 3 && loot_scale(4, 200, 0) == 8 && loot_scale(4, 50, 0) == 2 && loot_scale(1, 50, 0) == 1 &&
                     loot_scale(1, 50, 0xFFFF) == 0 && loot_scale(3, 150, 0) == 5 && loot_scale(3, 150, 0xFFFF) == 4 && loot_scale(600, 200, 0) == 999;
            int sum = 0;
            for (unsigned r = 0; r < 65536; r += 16)
                sum += loot_scale(1, 75, r);
            CHECK(ok && sum > 3000 && sum < 3150, "botín: x2, x0,5 y x1,5 con redondeo al azar (1 al 75%%: %d de 4096)", sum);
            int k3 = 0;
            for (unsigned r = 0; r < 65536; r += 16)
                k3 += loot_box_keep(3, 50, r);
            CHECK(loot_box_keep(3, 100, 0) == 3 && loot_box_keep(0, 50, 0) == 0 && loot_box_keep(1, 75, 0) == 1 && loot_box_keep(1, 75, 0xFFFF) == 0 &&
                      k3 > 6000 && k3 < 6290,
                  "botín por caja: 3 ranuras al 50%% llenan 1,5 en promedio (%d de 4096 cajas)", k3);
        }
        diff_install(&cli); /* el hook del cargador falla en la imagen falsa; solo hace falta la red */
        diff_set_local(0);
        CHECK(cli.have_remote && !diff_from_host() && diff_effective() == 0, "sin noticias del host manda la elección local");
        AimpEvt oe;
        memset(&oe, 0, sizeof oe);
        oe.kind = AIMP_EVT_OPTIONS;
        OptionsEvt ov = { 1, 2 };
        memcpy(oe.data, &ov, sizeof ov);
        oe.size = sizeof ov;
        diff_remote_event(&oe);
        CHECK(diff_from_host() && diff_effective() == 2, "el cliente conectado usa la del host (%d)", diff_effective());
        diff_set_local(1);
        CHECK(diff_effective() == 2, "cambiar la local no pisa la del host mientras está conectado");
    }

    printf("[revivir en persona: la tecla no le llega al juego mientras se mira al compañero]\n");
    {
        RAWINPUT ri;
        UINT sz = sizeof ri;
        death_test_raw_input((void *)fake_gri, 'R');
        g_fake_vk = 'R';
        g_fake_flags = RI_KEY_MAKE;
        death_raw_input_filter(NULL, RID_INPUT, &ri, &sz, sizeof(RAWINPUTHEADER));
        int a = ri.data.keyboard.VKey == VK_F24 && ri.data.keyboard.MakeCode == 0x76;
        g_fake_flags = RI_KEY_BREAK;
        death_raw_input_filter(NULL, RID_INPUT, &ri, &sz, sizeof(RAWINPUTHEADER));
        int b = ri.data.keyboard.VKey == 'R';
        g_fake_vk = 'E';
        g_fake_flags = RI_KEY_MAKE;
        death_raw_input_filter(NULL, RID_INPUT, &ri, &sz, sizeof(RAWINPUTHEADER));
        int c = ri.data.keyboard.VKey == 'E';
        death_test_raw_input((void *)fake_gri, 0);
        g_fake_vk = 'R';
        death_raw_input_filter(NULL, RID_INPUT, &ri, &sz, sizeof(RAWINPUTHEADER));
        int d = ri.data.keyboard.VKey == 'R';
        CHECK(a && b && c && d, "R apretada -> F24; soltada, otra tecla y sin bloqueo pasan igual (%d %d %d %d)", a, b, c, d);
    }

    printf("[uso remoto: se aplica encolando un A 0x26 con el jugador local]\n");
    put32(img, AIMP_RVA_USE_TYPE_A, 0x26); /* el registro de RPCs ya corrió */
    AimpEvt in;
    memset(&in, 0, sizeof in);
    in.kind = AIMP_EVT_USE;
    in.size = 20;
    in.level = 16;
    in.seq = 7;
    memcpy(in.data, use_local, 20);
    memcpy(in.data + 8, "\x11\x22\x33\x44\x55\x66\x77\x88", 8); /* el personaje del otro, que acá no existe */
    cli.in[cli.in_tail] = in;
    cli.in_tail = (cli.in_tail + 1) % AIMP_EVT_QUEUE;
    __asm__ volatile("mov %%esp, %0" : "=r"(esp0));
    sync_frame(&cli, 16);
    __asm__ volatile("mov %%esp, %0" : "=r"(esp1));
    CHECK(esp0 == esp1 && g_enq == 1 && g_enq_type == 0x26 && g_enq_size == 20, "encolado A tipo 0x%x, %u bytes (llamadas %u)",
          g_enq_type, g_enq_size, g_enq);
    CHECK(memcmp(g_enq_data, use_local, 8) == 0 && memcmp(g_enq_data + 8, "\x2f\xf7\x22\xb2\x09\x9d\x5b\x9b", 8) == 0 &&
              memcmp(g_enq_data + 16, use_local + 16, 4) == 0,
          "objetivo y flag del otro, personaje = jugador local");
    CHECK(g_uses == 5, "aplicar no vuelve a pasar por el productor (no hay eco)"); /* 3 de arriba + la terminal sin host + con el host caído */
    in.level = 9;
    in.seq = 8;
    cli.in[cli.in_tail] = in;
    cli.in_tail = (cli.in_tail + 1) % AIMP_EVT_QUEUE;
    sync_frame(&cli, 16);
    CHECK(g_enq == 1, "un uso de otro nivel no se aplica todavía (queda pendiente)");
    sync_frame(&cli, 9); /* el receptor llega a ese nivel */
    CHECK(g_enq == 2, "al llegar al nivel 9 se aplica el pendiente (encolados %u)", g_enq);
    put32(img, AIMP_RVA_USE_TYPE_A, 0);
    in.level = 16;
    in.seq = 9;
    cli.in[cli.in_tail] = in;
    cli.in_tail = (cli.in_tail + 1) % AIMP_EVT_QUEUE;
    sync_frame(&cli, 16);
    CHECK(g_enq == 2, "sin id de RPC asignado no se encola nada (queda pendiente)");
    put32(img, AIMP_RVA_USE_TYPE_A, 0x26);
    sync_frame(&cli, 16);
    CHECK(g_enq == 3, "cuando el registro asigna el id, se aplica (encolados %u)", g_enq);

    printf("[handlers hookeados (solo traza)]\n");
    memcpy(payload, use_local, 20);
    __asm__ volatile("mov %%esp, %0" : "=r"(esp0));
    uint32_t ra = ((HandlerFn)(void *)(img + AIMP_RVA_USE_HANDLER_A))(g_use_this, payload);
    uint32_t rs = ((HandlerFn)(void *)(img + AIMP_RVA_USE_HANDLER_S))(g_use_this, payload);
    __asm__ volatile("mov %%esp, %0" : "=r"(esp1));
    CHECK(esp0 == esp1 && ra == 0x14 && rs == 0x14 && g_ha == 1 && g_hs == 1, "los dos handlers corrieron y devolvieron 0x14");
    net_close(&cli);
    net_close(&host);
    printf("[pausa compartida: si uno pone pausa, el otro también]\n");
    {
        /* Corrida 190: *[0x016F194C] +0 = palabra de pausa (0x401 en pausa), +0xD = pedidos (1 pausa, 2 reanuda). */
        uint8_t *ps = obj(0x20);
        putp(img, 0x012F194C, ps);
        AimpNet pn;
        memset(&pn, 0, sizeof pn);
        pn.mode = 1;
        pn.have_peer = 1;
        pn.have_remote = 1;
        LARGE_INTEGER t;
        QueryPerformanceCounter(&t);
        int64_t fq = f.QuadPart, tn = t.QuadPart;
        pn.remote_at = tn;
        pause_install(&pn);
        uint32_t plv = (uint32_t)(uintptr_t)pl;
        int npause = 0, last = -1;
#define PAUSE_SENT()                                                                                  \
    do {                                                                                              \
        npause = 0;                                                                                   \
        for (int i = 0; i < AIMP_EVT_QUEUE; i++)                                                      \
            if (pn.out_left[i] && pn.out[i].kind == AIMP_EVT_PAUSE) {                                 \
                npause++;                                                                             \
                last = (int)pn.out[i].data[0];                                                        \
            }                                                                                         \
        memset(pn.out_left, 0, sizeof pn.out_left);                                                   \
    } while (0)
        pause_frame(tn, fq, plv);
        PAUSE_SENT();
        CHECK(npause == 1 && last == 0, "primer frame: avisa que no está en pausa");
        put32(ps, 0, 0x401); /* el jugador abre el menú de pausa */
        pause_frame(tn, fq, plv);
        PAUSE_SENT();
        CHECK(npause == 1 && last == 1 && ps[0x0D] == 0, "pausa local: se le avisa al compañero (y no se pide nada)");
        put32(ps, 0, 0);
        pause_frame(tn, fq, plv);
        PAUSE_SENT();
        CHECK(npause == 1 && last == 0, "sale del menú: avisa que volvió");
        AimpEvt pe;
        memset(&pe, 0, sizeof pe);
        pe.kind = AIMP_EVT_PAUSE;
        pe.size = 4;
        pe.data[0] = 1;
        pause_remote_event(&pe);
        pause_frame(tn, fq, plv);
        PAUSE_SENT();
        CHECK(ps[0x0D] == 1 && pause_by_partner() && npause == 0, "el compañero pone pausa: se pide la pausa (+0xD = 1) y no se avisa como propia");
        ps[0x0D] = 0;
        put32(ps, 0, 0x401); /* el juego atendió el pedido */
        pause_frame(tn, fq, plv);
        PAUSE_SENT();
        CHECK(npause == 0 && ps[0x0D] == 0, "la pausa que puso el mod no se manda como del jugador");
        put32(ps, 0, 0); /* el jugador sale con el menú mientras el compañero sigue en pausa */
        pause_frame(tn, fq, plv);
        CHECK(ps[0x0D] == 1, "el compañero sigue en pausa: se vuelve a pedir");
        ps[0x0D] = 0;
        put32(ps, 0, 0x401);
        pe.data[0] = 0;
        pause_remote_event(&pe);
        pause_frame(tn, fq, plv);
        CHECK(ps[0x0D] == 2 && !pause_by_partner(), "el compañero vuelve: se reanuda (+0xD = 2)");
        ps[0x0D] = 0;
        put32(ps, 0, 0);
        pe.data[0] = 1;
        pause_remote_event(&pe);
        pn.remote_at = tn - 4 * fq; /* sin datos del compañero hace 4 s */
        pause_frame(tn, fq, plv);
        CHECK(ps[0x0D] == 0 && !pause_by_partner(), "sin datos frescos del compañero no se pausa");
        pn.remote_at = tn;
        pause_frame(tn, fq, 0);
        CHECK(ps[0x0D] == 0, "fuera de un nivel no se pausa");
        pe.data[0] = 0;
        pause_remote_event(&pe);
#undef PAUSE_SENT
    }
    printf("[huella de la partida: sin falsas alarmas al cargar]\n");
    {
        AimpNet sn;
        memset(&sn, 0, sizeof sn);
        sn.mode = 1;
        sn.have_peer = 1;
        sn.have_remote = 1;
        LARGE_INTEGER t;
        QueryPerformanceCounter(&t);
        int64_t fq = f.QuadPart, tn = t.QuadPart;
        session_install(&sn);
        uint8_t *p1 = obj(0x200), *p2 = obj(0x200), *p3 = obj(0x200);
        float a[3] = { 1.0f, 2.0f, 3.0f }, b[3] = { 30.0f, 7.0f, 10.0f }, c3[3] = { 5.0f, 2.0f, 3.0f };
        memcpy(p1 + CHR_POS, a, 12);
        memcpy(p2 + CHR_POS, b, 12);
        memcpy(p3 + CHR_POS, c3, 12);
        session_frame(tn, fq, (uint32_t)(uintptr_t)p1, 8);
        AimpEvt se;
        memset(&se, 0, sizeof se);
        se.kind = AIMP_EVT_SESSION;
        se.size = sizeof(SessionEvt);
        SessionEvt sv = { 4, { 9.0f, 9.0f, 9.0f }, 0.0f };
        memcpy(se.data, &sv, sizeof sv);
        session_remote_event(&se); /* el otro todavía en el nivel anterior */
        session_frame(tn += fq / 60, fq, (uint32_t)(uintptr_t)p1, 8);
        CHECK(session_match() == -1, "en niveles distintos se espera (%d)", session_match());
        sv.level = 8;
        memcpy(sv.pos, a, 12);
        memcpy(se.data, &sv, sizeof sv);
        session_remote_event(&se);
        session_frame(tn += fq / 60, fq, (uint32_t)(uintptr_t)p1, 8);
        CHECK(session_match() == 1, "misma aparición en el mismo nivel: misma partida");
        session_frame(tn += fq / 60, fq, (uint32_t)(uintptr_t)p2, 8); /* el traje del Torrens: otra entidad, sin carga */
        session_frame(tn += fq / 60, fq, (uint32_t)(uintptr_t)p2, 8);
        CHECK(session_match() == 1, "cambio directo de la entidad en el mismo nivel: la huella no cambia");
        session_frame(tn += fq / 60, fq, 0, 8); /* recarga: pasa por 0 */
        session_frame(tn += fq / 60, fq, (uint32_t)(uintptr_t)p3, 8);
        session_frame(tn += fq, fq, (uint32_t)(uintptr_t)p3, 8);
        CHECK(session_match() != 0, "recién cargado y distinto: todavía no es alarma (%d)", session_match());
        session_frame(tn += 11 * fq, fq, (uint32_t)(uintptr_t)p3, 8);
        CHECK(session_match() == 0, "distinto por más de 10 s: PARTIDAS DISTINTAS");
        memcpy(sv.pos, c3, 12);
        memcpy(se.data, &sv, sizeof sv);
        session_remote_event(&se);
        session_frame(tn += fq / 60, fq, (uint32_t)(uintptr_t)p3, 8);
        CHECK(session_match() == 1, "llega la huella nueva del otro: misma partida");
    }

    log_close();

    char *log = read_log();
    if (!log) {
        printf("FALLA: no se pudo leer el log\n");
        return 1;
    }
    expect(log, "SESSION: el otro está en el nivel 4 y acá en el 8 (uno está cargando)", 1);
    expect(log, "SESSION: cambió la entidad de la jugadora en el mismo nivel", 1);
    expect(log, "desde hace 10 s. Carguen el mismo save", 1);
    expect(log, "hook usar (FUN_00795d00): instalado", 1);
    expect(log, "hook handler A del uso (FUN_00418a10): instalado", 1);
    expect(log, "hook handler de sesión del uso (FUN_00418980): instalado", 1);
    expect(log, "AIMP_SYNC_USE=1 (fase 5, experimental)", 1);
    expect(log, "objetivo 044106b16f529959, personaje 2ff722b2099d5b9b (jugador local), flag 01587c00", 1);
    expect(log, "SYNC   mandado al otro jugador (evento 1, nivel 16)", 1);
    expect(log, "no se mandan los objetivos con prefijo [3e3ec35d,1e38b898,087f97b5]", 1);
    expect(log, "SYNC   no se manda: el objetivo empieza con un prefijo de AIMP_SYNC_USE_SKIP", 1);
    expect(log, "SYNC   mandado al otro jugador (evento 2", 0);
    expect(log, "objetivo eed179bb3c7301a5, personaje 1c3460b37e03a5dc, flag 00000000", 1);
    expect(log, "SYNC: aplicando uso remoto (evento 7): objetivo 044106b16f529959, RPC A 0x26, personaje = el jugador local (2ff722b2099d5b9b)", 1);
    expect(log, "del nivel 9; acá el nivel es 16: queda pendiente", 1);
    expect(log, "todavía no está asignado: el evento 9 queda pendiente", 1);
    expect(log, "SYNC handler A del uso 1: ctx 0x", 1);
    expect(log, "SYNC handler de sesión del uso 1: ctx 0x", 1);
    expect(log, "PAUSA: pausa compartida (AIMP_COOP_PAUSE=1)", 1);
    expect(log, "PAUSA: el compañero puso pausa", 1);
    expect(log, "PAUSA: el compañero sigue en pausa: se vuelve a pausar (pedido +0xD |= 1)", 1);
    expect(log, "PAUSA: el compañero volvió: se reanuda (pedido +0xD |= 2)", 1);
    printf("%s (%d fallas)\n", g_fail ? "TEST_SYNC CON FALLAS" : "TEST_SYNC OK", g_fail);
    return g_fail ? 1 : 0;
}

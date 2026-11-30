/* Test de la fase 6, paso 1 (pins.c), con wine. Imagen de AI.exe falsa con un stub en la RVA real de
 * FUN_008be0d0 (disparar pin de salida): prólogo real (push ebp; mov ebp,esp; push -1; push imm32),
 * llama a una función de prueba en C con (this, ctx, pin) y termina con el `ret 0x18` real.
 * Entidades y tablas de links falsas con el layout del hallazgo 15. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "aimp.h"
#include "game.h"
#include "log.h"
#include "net.h"
#include "pins.h"

HMODULE g_aimp_self;
uintptr_t g_aimp_exe;
DWORD g_aimp_main_tid;

static int g_fail;
static int g_t_downed, g_t_rdowned; /* stubs de death.c (al final) */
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
static uint32_t get32(void *base, uint32_t off)
{
    uint32_t v;
    memcpy(&v, (uint8_t *)base + off, 4);
    return v;
}

typedef void(__attribute__((fastcall)) * FireFn)(void *self, void *edx, void *ctx, const uint32_t *pin, void *msg,
                                                 double delay, uint32_t flag);

static uint32_t g_calls, g_last_this, g_last_ctx, g_last_pin, g_last_outer;
static FireFn g_fire;
static void *g_nested_ent, *g_nested_ctx;
static uint32_t g_nested_pin = 0x71b80569; /* on_finished */

/* Igual que pins.c (el pid se calcula igual en las dos máquinas). */
static uint32_t hash2(uint32_t a, uint32_t b)
{
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u + (a << 6) + (a >> 2));
    h ^= h >> 15;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    return h;
}

static void __attribute__((cdecl)) fake_fire(uint32_t self, uint32_t ctx, const uint32_t *pin)
{
    g_calls++;
    g_last_this = self;
    g_last_ctx = ctx;
    g_last_pin = *pin;
    g_last_outer = 0;
    if (ctx)
        memcpy(&g_last_outer, (uint8_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)ctx) + 0xC, 4);
    if (g_nested_ent) { /* un pin que dispara a otro directamente (como FUN_008be0d0 con un link inmediato) */
        void *e = g_nested_ent;
        g_nested_ent = NULL;
        g_fire(e, NULL, g_nested_ctx, &g_nested_pin, NULL, 0.0, 0);
    }
}

static void emit(uint8_t **p, const void *bytes, size_t n)
{
    memcpy(*p, bytes, n);
    *p += n;
}

static void build_stub(uint8_t *img)
{
    DWORD old;
    uint8_t *p = img + AIMP_RVA_FIRE_PIN;
    VirtualProtect(p, 0x100, PAGE_EXECUTE_READWRITE, &old);
    emit(&p, AIMP_FIRE_PIN_PROLOGUE, sizeof AIMP_FIRE_PIN_PROLOGUE); /* push ebp; mov ebp,esp; push -1; push ... */
    emit(&p, "\xA0\x4F\x13\x01", 4);                                 /* ... imm32 (relocado en el juego) */
    emit(&p, "\x83\xC4\x08", 3);                                     /* add esp,8 */
    emit(&p, "\xFF\x75\x0C\xFF\x75\x08\x51", 7);                     /* push pin; push ctx; push this */
    uint8_t mov = 0xB8;
    uint32_t a = (uint32_t)(uintptr_t)fake_fire;
    emit(&p, &mov, 1);
    emit(&p, &a, 4);
    emit(&p, "\xFF\xD0", 2);                 /* call eax */
    emit(&p, "\x83\xC4\x0C\x5D\xC2\x18\x00", 7); /* add esp,0xC; pop ebp; ret 0x18 */
}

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

static int count(const char *log, const char *needle)
{
    int n = 0;
    for (const char *q = log; (q = strstr(q, needle)); q++)
        n++;
    return n;
}

static void expect_n(const char *log, const char *needle, int want)
{
    int n = count(log, needle);
    printf(n == want ? "  ok    " : "  FALLA ");
    printf("%d vez/veces \"%s\" (se esperaban %d)\n", n, needle, want);
    if (n != want)
        g_fail++;
}

/* Eventos en la cola de salida de la red (los que faltan mandar). */
static int out_count(const AimpNet *n, uint16_t kind)
{
    int c = 0;
    for (int i = 0; i < AIMP_EVT_QUEUE; i++)
        c += n->out_left[i] && n->out[i].kind == kind;
    return c;
}
static int out_has(const AimpNet *n, uint16_t kind, uint32_t pid, uint32_t pin)
{
    for (int i = 0; i < AIMP_EVT_QUEUE; i++) {
        uint32_t d[5];
        memcpy(d, n->out[i].data, sizeof d);
        if (n->out_left[i] && n->out[i].kind == kind && n->out[i].size == 20 && d[0] == pid && d[1] == pin)
            return 1;
    }
    return 0;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    g_aimp_main_tid = GetCurrentThreadId();
    log_open();
    uint8_t *img = VirtualAlloc(NULL, AIMP_EXPECT_SIZEOFIMAGE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    g_aimp_exe = (uintptr_t)img;
    build_stub(img);
    put32(img, AIMP_RVA_FRAME_COUNTER, 77);
    g_fire = (FireFn)(void *)(img + AIMP_RVA_FIRE_PIN);

    /* Entidad: vtable concreta de TriggerSimple (RVA 0x00E61EB8), índice 0x123, flags 0x01.
     * Pin "trigger" (d9d0ca29) con 2 links; "on_triggered" (19d97b56) sin links. */
    uint8_t *outer = obj(0x100), *ent = outer + 0x14;
    putp(ent, 0, img + 0x00E61EB8);
    uint8_t *tab = obj(0x20), *arr = obj(36), *l1 = obj(0x10), *l2 = obj(0x10), *t1 = obj(0x10);
    putp(ent, ENT_LINKS, tab);
    put32(ent, ENT_INDEX, 0x01000123);
    put32(tab, 8, 3);
    putp(tab, 0xC, arr);
    put32(arr, 0, 0x19d97b56);
    put32(arr, 12, 0xd9d0ca29);
    putp(arr, 12 + 8, l1);
    put32(arr, 24, 0x71b80569);
    putp(l1, 8, t1);
    putp(l1, 0xC, l2);
    putp(l2, 8, t1);
    /* ctx = puntero a un handle refcontado cuyo +0xC es el objeto completo (outer = ent - 0x14),
     * con el id de la entidad en +0xC y el tipo ("TriggerSimple") en +0x10. */
    uint8_t *h = obj(0x10);
    put32(h, 4, 3);
    putp(h, 0xC, outer);
    put32(outer, 0xC, 0x73da3779);
    put32(outer, 0x10, 0xdd5a65d6);
    /* composite padre: outer+8 = handle -> CompositeInstance con id 11111111 y sin padre */
    uint8_t *parent = obj(0x60), *hp = obj(0x10);
    put32(parent, 0xC, 0x11111111);
    putp(hp, 0xC, parent);
    putp(outer, 8, hp);
    /* El padre es un CompositeInstance (vtable primaria real) con dos hijos: la entidad de arriba y un
     * PlayerTriggerBox que nunca disparó (EntityInterface en +0x18). Las dos vtables tienen
     * FUN_008be0d0 en +0x394, como en el juego. */
    putp(parent, 0, img + AIMP_RVA_VT_COMPOSITE);
    putp(img, 0x00E61EB8 + ENT_VT_FIRE, img + AIMP_RVA_FIRE_PIN);
    putp(img, 0x00E39EF8 + ENT_VT_FIRE, img + AIMP_RVA_FIRE_PIN);
    uint8_t *outer2 = obj(0x100), *ent2 = outer2 + 0x18, *h2 = obj(0x10);
    putp(ent2, 0, img + 0x00E39EF8);
    put32(outer2, 0xC, 0xfa26b87f);
    put32(outer2, 0x10, 0x2f3efad3);
    putp(outer2, 8, hp);
    put32(h2, 4, 2);
    putp(h2, 0xC, outer2);
    uint8_t *kids = obj(0x10), *kid_items = obj(8);
    putp(parent, COMP_CHILDREN, kids);
    put32(kids, 8, 2);
    putp(kids, 0xC, kid_items);
    putp(kid_items, 0, h);
    putp(kid_items, 4, h2);
    uint32_t pid1 = hash2(hash2(0x811C9DC5u, 0x73da3779), 0x11111111);
    uint32_t pid2 = hash2(hash2(0x811C9DC5u, 0xfa26b87f), 0x11111111);
    void *ctx = obj(4);
    putp(ctx, 0, h);
    /* msg = puntero a un objeto de 0x28 bytes del pool (refcount +0x24, flags +0x20) */
    uint8_t *mo = obj(0x28);
    put32(mo, 0x20, 0x01000000);
    put32(mo, 0x24, 1);
    void *msg = obj(4);
    putp(msg, 0, mo);

    SetEnvironmentVariableW(L"AIMP_TRACE_PINS", L"1");
    SetEnvironmentVariableW(L"AIMP_SYNC_PINS", L"1"); /* cliente: reglas por defecto (zona) */
    /* Pin compartido (en los dos sentidos): la primera entidad con un pin que no usa el resto del test. */
    static const uint32_t shpin = 0x0c0ffee0;
    wchar_t shw[64];
    swprintf(shw, 64, L"%08x:%08x", pid1, shpin);
    SetEnvironmentVariableW(L"AIMP_SYNC_PINS_SHARED", shw);
    /* compartido por id de entidad (como las puertas): el PlayerTriggerBox (id fa26b87f) con un pin que no usa el resto */
    static const uint32_t shid_pin = 0x0dd0beef;
    SetEnvironmentVariableW(L"AIMP_SYNC_PINS_SHARED_IDS", L"fa26b87f:0dd0beef");
    /* mapeo a una hermana (como las cajas): el pin 0badf00d de la primera entidad sale como 0dd0beef del PlayerTriggerBox */
    static const uint32_t map_pin = 0x0badf00d;
    SetEnvironmentVariableW(L"AIMP_SYNC_PINS_SHARED_MAP", L"73da3779:0badf00d>fa26b87f:0dd0beef");
    /* compartido por tipo (como el complete del generador): el tipo de la primera entidad con un pin que no usa el resto */
    static const uint32_t sht_pin = 0x0feedbac;
    SetEnvironmentVariableW(L"AIMP_SYNC_PINS_SHARED_TYPES", L"dd5a65d6:0feedbac");
    AimpNet net;
    memset(&net, 0, sizeof net);
    net.mode = 2;
    CHECK(pins_install_at(img + AIMP_RVA_FIRE_PIN, &net) == 1, "hook instalado sobre el prólogo real");
    CHECK(pins_sync_enabled(), "sincronización de pines activada (cliente)");

    printf("[disparos]\n");
    static const uint32_t trig = 0xd9d0ca29, ontrig = 0x19d97b56;
    uint32_t esp0, esp1;
    __asm__ volatile("mov %%esp, %0" : "=r"(esp0));
    for (int i = 0; i < 3; i++)
        g_fire(ent, NULL, ctx, &trig, msg, 0.0, 0);
    __asm__ volatile("mov %%esp, %0" : "=r"(esp1));
    CHECK(esp0 == esp1, "stack balanceado después de 3 disparos (ret 0x18)");
    CHECK(g_calls == 3 && g_last_this == (uint32_t)(uintptr_t)ent && g_last_ctx == (uint32_t)(uintptr_t)ctx &&
              g_last_pin == trig,
          "el original recibió this, ctx y pin intactos (%u llamadas)", g_calls);
    g_fire(ent, NULL, ctx, &ontrig, msg, 1.5, 0);
    CHECK(g_calls == 4, "pin sin links también llega al original");

    printf("[anidado]\n");
    g_nested_ent = ent;
    g_nested_ctx = ctx;
    g_fire(ent, NULL, ctx, &ontrig, msg, 0.0, 0);
    CHECK(g_calls == 6 && g_last_pin == 0x71b80569, "disparo anidado pasa por el hook y por el original");

    printf("[reinyección]\n");
    CHECK(pins_fire(0x73da3779, 0x12345678, 0) == 1 && g_calls == 7 && g_last_pin == 0x12345678 &&
              g_last_this == (uint32_t)(uintptr_t)ent && g_last_outer == (uint32_t)(uintptr_t)outer,
          "FIRE con id de entidad: el original recibe la entidad, el pin pedido y un handle que apunta al objeto completo");
    CHECK(pins_fire(0xdeadbeef, 0x12345678, 0) == 0 && g_calls == 7, "id desconocido: no dispara");
    putp(h, 0xC, NULL); /* la entidad "murió": su handle ya no apunta al objeto */
    CHECK(pins_fire(0x73da3779, trig, 0) == 0 && g_calls == 7, "entidad muerta: no dispara");
    putp(h, 0xC, outer);
    CHECK(get32(h, 4) == 3 && get32(mo, 0x24) == 1, "el handle y el mensaje originales no se tocaron");

    printf("[cambio de nivel]\n");
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    pins_frame(now.QuadPart, 16);
    CHECK(pins_fire(0x73da3779, trig, 0) == 1, "las claves recientes sobreviven al cambio de nivel");

    printf("[índice]\n");
    CHECK(pins_index_build("test") == 3, "índice: el composite y sus dos hijos");
    static const uint32_t on_entered = 0xaf66ad73;
    uint32_t c0 = g_calls;
    CHECK(pins_fire(pid2, on_entered, 0x01000000) == 1 && g_calls == c0 + 1 && g_last_this == (uint32_t)(uintptr_t)ent2 &&
              g_last_outer == (uint32_t)(uintptr_t)outer2 && g_last_pin == on_entered,
          "FIRE por pid de una entidad que nunca disparó: el original recibe su EntityInterface (+0x18) y su objeto");
    CHECK(pins_fire(pid1, trig, 0) == 1 && g_last_this == (uint32_t)(uintptr_t)ent, "FIRE por pid de una entidad vista");
    CHECK(get32(h2, 4) == 2, "el handle del índice no se tocó (se usa una copia)");

    printf("[sincronización, cliente]\n");
    net.have_peer = 1;
    void *ctx2 = obj(4), *msg2 = obj(4);
    uint8_t *mo2 = obj(0x28);
    putp(ctx2, 0, h2);
    put32(mo2, 0x20, 0x11000000);
    put32(mo2, 0x24, 1);
    putp(msg2, 0, mo2);
    c0 = g_calls;
    g_fire(ent2, NULL, ctx2, &on_entered, msg2, 0.0, 0);
    CHECK(g_calls == c0, "un on_entered propio del PlayerTriggerBox se bloquea (lo decide el host)");
    g_fire(ent, NULL, ctx, &trig, msg, 0.0, 0);
    CHECK(g_calls == c0 + 1, "un pin que no está en las reglas pasa");
    AimpEvt ev;
    memset(&ev, 0, sizeof ev);
    ev.kind = AIMP_EVT_PIN;
    ev.seq = 7;
    ev.level = 16;
    ev.size = 20;
    uint32_t data[5] = { pid2, on_entered, 0x2f3efad3, 0xfa26b87f, 0x12000000 };
    memcpy(ev.data, data, sizeof data);
    pins_remote_event(&ev);
    ev.seq = 8;
    ev.level = 99;
    pins_remote_event(&ev);
    c0 = g_calls;
    g_nested_ent = ent2; /* durante la inyección, el mismo pin vuelve a dispararse en cadena: se bloquea */
    g_nested_ctx = ctx2;
    g_nested_pin = on_entered;
    QueryPerformanceCounter(&now);
    pins_frame(now.QuadPart, 16);
    CHECK(g_calls == c0 + 1 && g_last_this == (uint32_t)(uintptr_t)ent2 && g_last_pin == on_entered,
          "el pin del host se aplica en el cliente (una llamada: el anidado se bloqueó)");
    CHECK(out_count(&net, AIMP_EVT_ZONE) == 1 && out_has(&net, AIMP_EVT_ZONE, pid2, on_entered),
          "cliente: el on_entered bloqueado sale al host como presencia (AIMP_EVT_ZONE)");
    pins_frame(now.QuadPart, 16);
    CHECK(g_calls == c0 + 1, "el evento de otro nivel queda pendiente");

    printf("[sincronización, host]\n");
    pins_test_role(1);
    net.mode = 1;
    net.have_peer = 1;
    memset(net.out_left, 0, sizeof net.out_left);
    c0 = g_calls;
    g_fire(ent2, NULL, ctx2, &on_entered, msg2, 0.0, 0);
    g_fire(ent, NULL, ctx, &trig, msg, 0.0, 0);
    CHECK(g_calls == c0 + 2, "en el host nada se bloquea");
    pins_frame(now.QuadPart, 16);
    int nev = 0, okev = 0;
    for (int i = 0; i < AIMP_EVT_QUEUE; i++) {
        if (!net.out_left[i])
            continue;
        nev++;
        uint32_t d[5];
        memcpy(d, net.out[i].data, sizeof d);
        okev = net.out[i].kind == AIMP_EVT_PIN && net.out[i].size == 20 && net.out[i].level == 16 && d[0] == pid2 &&
               d[1] == on_entered && d[2] == 0x2f3efad3 && d[3] == 0xfa26b87f && d[4] == 0x11000000;
    }
    CHECK(nev == 1 && okev, "sale un solo evento AIMP_EVT_PIN (el de la regla) con pid, pin, tipo, id y flags del mensaje");

    pins_report_totals("test");
    char *log = read_log();
    CHECK(log != NULL, "log leído");
    if (log) {
        expect_n(log, "pin d9d0ca29 n1 | links 2 tgt 0x", 1);
        expect_n(log, "pin d9d0ca29 n2 | links 2", 1);
        expect_n(log, "pin d9d0ca29 n3", 0);
        expect_n(log, "pin 19d97b56 n1 | links 0", 1);
        expect_n(log, "demora 3ff8000000000000", 1);
        expect_n(log, "vt e61eb8 idx 291 fl 01", 10); /* 4 naturales detalladas, 3 inyecciones, 3 en la ventana */
        expect_n(log, "| id 73da3779 tipo dd5a65d6 pid ", 10);
        expect_n(log, "o -20 |", 10);
        expect_n(log, "o -24 |", 5); /* el PlayerTriggerBox (EntityInterface en +0x18) */
        expect_n(log, " d2 | pin", 15);
        expect_n(log, "(INYECTADO)", 5);
        expect_n(log, "mfl 01000000 mref 1", 6); /* el anidado no tiene msg */
        expect_n(log, "renovada (3 claves", 0);
        expect_n(log, "claves de los últimos 3 s conservadas", 1);
        expect_n(log, "f77 ", 15);
        expect_n(log, "pin 71b80569 n1 | links 0", 1);
        expect_n(log, "(anidado)", 2);
        expect_n(log, "PIN primera instancia de la vtable", 2);
        expect_n(log, "PIN totales (test): 16 disparos, 5 (entidad, pin) distintos", 1);
        expect_n(log, "3 entidades (3 nodos, 1 composites, 1 raíces, prof. máx. 1)", 2);
        expect_n(log, "contra lo visto: 4 ok, 0 con otro subobjeto, 0 faltan", 2);
        expect_n(log, "por índice), mensaje armado, mfl 01000000 -> 01000000", 1);
        expect_n(log, "(BLOQUEADO)", 2);
        expect_n(log, "PINSYNC bloqueado (lo decide el host): tipo 2f3efad3", 2);
        expect_n(log, "PINSYNC aplicado (evento 7)", 1);
        expect_n(log, "mfl 11000000 -> 12000000", 1); /* clase del mensaje del host (salió) sobre la plantilla vista */
        expect_n(log, "PINSYNC pendiente (evento 8", 1);
        expect_n(log, "PINSYNC al cliente: tipo 2f3efad3 id fa26b87f", 1);
        expect_n(log, "3 mandados, 2 bloqueados, 1 aplicados, 0 vencidos, 1 pendientes", 1); /* 1 pin del host y 2 presencias del cliente */
        expect_n(log, "PIN mensaje del primer", 3); /* d9d0ca29, 19d97b56 y el on_entered natural; los inyectados no */
        expect_n(log, "PIN mensaje del primer 2f3efad3.af66ad73 (mfl 11000000)", 1);
        expect_n(log, "anidamiento máx. 2", 2); /* resumen del cambio de nivel y el final */
        expect_n(log, "PIN        7 x  ent", 1);
        expect_n(log, "AIMP_SYNC_PINS_SHARED: 1 pines compartidos", 1);
        free(log);
    }

    printf("[compartidos]\n");
    /* Host: su disparo natural sale y no se bloquea; aplica el compartido del cliente y no lo devuelve; ignora otros. */
    memset(net.out_left, 0, sizeof net.out_left);
    c0 = g_calls;
    g_fire(ent, NULL, ctx, &shpin, msg, 0.0, 0);
    CHECK(g_calls == c0 + 1, "host: el pin compartido llega al original");
    pins_frame(now.QuadPart, 16);
    int nsh = 0, oksh = 0;
    for (int i = 0; i < AIMP_EVT_QUEUE; i++) {
        if (!net.out_left[i])
            continue;
        nsh++;
        uint32_t d[5];
        memcpy(d, net.out[i].data, sizeof d);
        oksh = net.out[i].kind == AIMP_EVT_PIN && d[0] == pid1 && d[1] == shpin;
    }
    CHECK(nsh == 1 && oksh, "host: el pin compartido sale como AIMP_EVT_PIN");
    memset(net.out_left, 0, sizeof net.out_left);
    uint32_t sh[5] = { pid1, shpin, 0xdd5a65d6, 0x73da3779, 0x01000000 };
    memcpy(ev.data, sh, sizeof sh);
    ev.seq = 20;
    ev.level = 16;
    pins_remote_event(&ev);
    uint32_t other_ev[5] = { pid2, on_entered, 0x2f3efad3, 0xfa26b87f, 0x11000000 };
    memcpy(ev.data, other_ev, sizeof other_ev);
    ev.seq = 21;
    pins_remote_event(&ev);
    c0 = g_calls;
    pins_frame(now.QuadPart, 16);
    CHECK(g_calls == c0 + 1 && g_last_this == (uint32_t)(uintptr_t)ent && g_last_pin == shpin,
          "host: aplica el pin compartido del cliente (y solo ese)");
    nsh = 0;
    for (int i = 0; i < AIMP_EVT_QUEUE; i++)
        nsh += net.out_left[i] != 0;
    CHECK(nsh == 0, "host: lo reinyectado no se vuelve a mandar");
    /* Cliente: el compartido no se bloquea y sale hacia el host. (Antes, que venza el silencio de eco de 2 s que dejó el
     * compartido que aplicó el "host": en el juego son dos máquinas.) */
    Sleep(2100);
    pins_test_role(2);
    net.mode = 2;
    c0 = g_calls;
    g_fire(ent, NULL, ctx, &shpin, msg, 0.0, 0);
    CHECK(g_calls == c0 + 1, "cliente: el pin compartido no se bloquea");
    pins_frame(now.QuadPart, 16);
    nsh = 0;
    for (int i = 0; i < AIMP_EVT_QUEUE; i++)
        nsh += net.out_left[i] != 0;
    CHECK(nsh == 1, "cliente: el pin compartido sale hacia el host");
    printf("[compartidos por id y eco]\n");
    /* Cliente: un compartido por id (cualquier pid con ese id) sale; si recién se aplicó uno del otro, no se devuelve. */
    memset(net.out_left, 0, sizeof net.out_left);
    c0 = g_calls;
    g_fire(ent2, NULL, ctx2, &shid_pin, msg2, 0.0, 0);
    CHECK(g_calls == c0 + 1, "cliente: el compartido por id no se bloquea");
    pins_frame(now.QuadPart, 16);
    nsh = 0;
    for (int i = 0; i < AIMP_EVT_QUEUE; i++)
        nsh += net.out_left[i] != 0;
    CHECK(nsh == 1, "cliente: el compartido por id sale hacia el host");
    memset(net.out_left, 0, sizeof net.out_left);
    uint32_t shi[5] = { pid2, shid_pin, 0x2f3efad3, 0xfa26b87f, 0x11000000 };
    memcpy(ev.data, shi, sizeof shi);
    ev.seq = 30;
    ev.level = 16;
    pins_remote_event(&ev);
    c0 = g_calls;
    pins_frame(now.QuadPart, 16);
    CHECK(g_calls == c0 + 1 && g_last_this == (uint32_t)(uintptr_t)ent2 && g_last_pin == shid_pin, "cliente: aplica el compartido por id del host");
    g_fire(ent2, NULL, ctx2, &shid_pin, msg2, 0.0, 0); /* la cascada local, natural, justo después */
    pins_frame(now.QuadPart, 16);
    nsh = 0;
    for (int i = 0; i < AIMP_EVT_QUEUE; i++)
        nsh += net.out_left[i] != 0;
    CHECK(nsh == 0, "cliente: un compartido natural dentro de los 2 s de uno aplicado no se devuelve (sin eco)");
    printf("[mapeo a una hermana]\n");
    Sleep(2100); /* que venza el silencio de eco del compartido aplicado arriba */
    memset(net.out_left, 0, sizeof net.out_left);
    c0 = g_calls;
    g_fire(ent, NULL, ctx, &map_pin, msg, 0.0, 0);
    CHECK(g_calls == c0 + 1, "el pin mapeado llega al original");
    pins_frame(now.QuadPart, 16);
    int nmap = 0, okmap = 0;
    for (int i = 0; i < AIMP_EVT_QUEUE; i++) {
        if (!net.out_left[i])
            continue;
        nmap++;
        uint32_t d[5];
        memcpy(d, net.out[i].data, sizeof d);
        okmap = net.out[i].kind == AIMP_EVT_PIN && d[0] == pid2 && d[1] == shid_pin && d[3] == 0xfa26b87f;
    }
    CHECK(nmap == 1 && okmap, "sale como el pin de la hermana, con su pid (misma cadena de ancestros, otro id)");
    printf("[compartidos por tipo, sin los PROXY]\n");
    {
        memset(net.out_left, 0, sizeof net.out_left);
        c0 = g_calls;
        g_fire(ent, NULL, ctx, &sht_pin, msg, 0.0, 0);
        CHECK(g_calls == c0 + 1, "el compartido por tipo no se bloquea");
        pins_frame(now.QuadPart, 16);
        int nt = 0, okt = 0;
        for (int i = 0; i < AIMP_EVT_QUEUE; i++) {
            if (!net.out_left[i])
                continue;
            nt++;
            uint32_t d[5];
            memcpy(d, net.out[i].data, sizeof d);
            okt = net.out[i].kind == AIMP_EVT_PIN && d[0] == pid1 && d[1] == sht_pin && d[2] == 0xdd5a65d6;
        }
        CHECK(nt == 1 && okt, "cliente: el compartido por tipo sale hacia el host con su pid y su tipo");
        /* Un PROXY de la misión que apunta a una entidad de ese tipo repite el pin con el mismo tipo: no se manda. */
        uint8_t *outer3 = obj(0x100), *ent3 = outer3 + 0x18, *h3 = obj(0x10);
        putp(ent3, 0, img + 0x00F1271C);
        put32(outer3, 0xC, 0x51dd67db);
        put32(outer3, 0x10, 0xdd5a65d6);
        putp(outer3, 8, hp);
        putp(h3, 0xC, outer3);
        void *ctx3 = obj(4);
        putp(ctx3, 0, h3);
        memset(net.out_left, 0, sizeof net.out_left);
        c0 = g_calls;
        g_fire(ent3, NULL, ctx3, &sht_pin, msg, 0.0, 0);
        pins_frame(now.QuadPart, 16);
        nt = 0;
        for (int i = 0; i < AIMP_EVT_QUEUE; i++)
            nt += net.out_left[i] != 0;
        CHECK(g_calls == c0 + 1 && nt == 0, "el mismo pin desde un PROXY (vtable 0xF1271C) llega al original y no se manda");
        /* El host aplica un compartido por tipo que le manda el cliente. */
        pins_test_role(1);
        uint32_t sht[5] = { pid1, sht_pin, 0xdd5a65d6, 0x73da3779, 0x40000000 };
        memcpy(ev.data, sht, sizeof sht);
        ev.seq = 31;
        ev.level = 16;
        pins_remote_event(&ev);
        c0 = g_calls;
        pins_frame(now.QuadPart, 16);
        CHECK(g_calls == c0 + 1 && g_last_this == (uint32_t)(uintptr_t)ent && g_last_pin == sht_pin,
              "host: aplica el compartido por tipo del cliente");
        pins_test_role(2);
    }
    pins_report_totals("compartidos");
    log = read_log();
    if (log) {
        expect_n(log, "AIMP_SYNC_PINS_SHARED_IDS: 1 pines compartidos por id de entidad", 1);
        expect_n(log, "1 compartidos no devueltos (eco)", 1);
        expect_n(log, "AIMP_SYNC_PINS_SHARED_MAP: 1 pines que se mandan como el de una hermana", 1);
        expect_n(log, "AIMP_SYNC_PINS_SHARED_TYPES: 1 pines compartidos por tipo de entidad, sin los PROXY [dd5a65d6:0feedbac]", 1);
        expect_n(log, "el host solo aplica los compartidos; pid", 1);
        expect_n(log, "PINSYNC al host: tipo dd5a65d6 id 73da3779", 2); /* el compartido por pid y el compartido por tipo */
    }
    printf("[zonas, AIMP_SYNC_PINS_ZONES=2: todos los vivos (pasaron todos; sale cuando no queda nadie adentro)]\n");
    static const uint32_t on_exited = 0xb357f479;
    pins_test_role(1);
    pins_test_zone_mode(2);
    net.mode = 1;
    net.have_peer = 1;
    net.have_remote = 0;
    g_t_downed = g_t_rdowned = 0;
    memset(net.out_left, 0, sizeof net.out_left);
    /* El host salió de la zona estando solo (pasa natural): arranca afuera. */
    c0 = g_calls;
    g_fire(ent2, NULL, ctx2, &on_exited, msg2, 0.0, 0);
    CHECK(g_calls == c0 + 1, "host sin compañero: el on_exited natural pasa");
    pins_frame(now.QuadPart, 16);
    CHECK(out_has(&net, AIMP_EVT_PIN, pid2, on_exited), "y se manda al cliente, como antes");
    memset(net.out_left, 0, sizeof net.out_left);
    LARGE_INTEGER qn;
    QueryPerformanceCounter(&qn);
    net.have_remote = 1;
    net.remote.flags = AIMP_FLAG_PLAYER;
    net.remote.level = 16;
    net.remote_at = qn.QuadPart;
    pins_frame(qn.QuadPart, 16);
    c0 = g_calls;
    g_fire(ent2, NULL, ctx2, &on_entered, msg2, 0.0, 0);
    CHECK(g_calls == c0, "host con el compañero vivo en el nivel: su on_entered se bloquea");
    pins_frame(qn.QuadPart, 16);
    CHECK(g_calls == c0 && out_count(&net, AIMP_EVT_PIN) == 0, "solo el host adentro: no se dispara ni se manda nada");
    AimpEvt zev;
    memset(&zev, 0, sizeof zev);
    zev.kind = AIMP_EVT_ZONE;
    zev.level = 16;
    zev.size = 20;
    uint32_t zin[5] = { pid2, on_entered, 0x2f3efad3, 0xfa26b87f, 0x11000000 };
    memcpy(zev.data, zin, sizeof zin);
    zev.seq = 40;
    pins_zone_event(&zev);
    pins_frame(qn.QuadPart, 16);
    CHECK(g_calls == c0 + 1 && g_last_this == (uint32_t)(uintptr_t)ent2 && g_last_pin == on_entered,
          "entra el cliente: están los dos y el host dispara on_entered en su máquina");
    CHECK(out_has(&net, AIMP_EVT_PIN, pid2, on_entered), "y se lo manda al cliente");
    memset(net.out_left, 0, sizeof net.out_left);
    uint32_t zout[5] = { pid2, on_exited, 0x2f3efad3, 0xfa26b87f, 0x12000000 };
    memcpy(zev.data, zout, sizeof zout);
    zev.seq = 41;
    pins_zone_event(&zev);
    pins_frame(qn.QuadPart, 16);
    CHECK(g_calls == c0 + 1 && out_count(&net, AIMP_EVT_PIN) == 0, "sale el cliente con el host adentro: la zona sigue adentro");
    g_fire(ent2, NULL, ctx2, &on_exited, msg2, 0.0, 0);
    CHECK(g_calls == c0 + 1, "el on_exited natural del host se bloquea");
    pins_frame(qn.QuadPart, 16);
    CHECK(g_calls == c0 + 2 && g_last_pin == on_exited && out_has(&net, AIMP_EVT_PIN, pid2, on_exited),
          "sale también el host: no queda nadie, on_exited en las dos máquinas");
    memset(net.out_left, 0, sizeof net.out_left);
    /* Lo que pasó en el Torrens (2026-11-30): pasan por la zona en momentos distintos, nunca adentro a la vez. */
    g_fire(ent2, NULL, ctx2, &on_entered, msg2, 0.0, 0);
    pins_frame(qn.QuadPart, 16);
    g_fire(ent2, NULL, ctx2, &on_exited, msg2, 0.0, 0);
    pins_frame(qn.QuadPart, 16);
    CHECK(g_calls == c0 + 2 && out_count(&net, AIMP_EVT_PIN) == 0, "el host pasó y salió: todavía no (falta el cliente)");
    memcpy(zev.data, zin, sizeof zin);
    zev.seq = 42;
    pins_zone_event(&zev);
    pins_frame(qn.QuadPart, 16);
    CHECK(g_calls == c0 + 3 && g_last_pin == on_entered && out_has(&net, AIMP_EVT_PIN, pid2, on_entered),
          "entra el cliente después: pasaron los dos, on_entered en las dos máquinas");
    memset(net.out_left, 0, sizeof net.out_left);
    memcpy(zev.data, zout, sizeof zout);
    zev.seq = 43;
    pins_zone_event(&zev);
    pins_frame(qn.QuadPart, 16);
    CHECK(g_calls == c0 + 4 && g_last_pin == on_exited && out_has(&net, AIMP_EVT_PIN, pid2, on_exited),
          "sale el cliente (el host ya estaba afuera): on_exited en las dos máquinas");
    memset(net.out_left, 0, sizeof net.out_left);
    zev.level = 17;
    memcpy(zev.data, zin, sizeof zin);
    zev.seq = 44;
    pins_zone_event(&zev);
    pins_frame(qn.QuadPart, 16);
    CHECK(g_calls == c0 + 4 && out_count(&net, AIMP_EVT_PIN) == 0, "la presencia del cliente en otro nivel se ignora");
    g_fire(ent2, NULL, ctx2, &on_entered, msg2, 0.0, 0);
    pins_frame(qn.QuadPart, 16);
    CHECK(g_calls == c0 + 4, "el host entra solo: espera al cliente");
    g_t_rdowned = 1;
    pins_frame(qn.QuadPart, 16);
    CHECK(g_calls == c0 + 5 && g_last_pin == on_entered && out_has(&net, AIMP_EVT_PIN, pid2, on_entered),
          "el compañero cae: el host, que está adentro, avanza solo");
    memset(net.out_left, 0, sizeof net.out_left);
    g_fire(ent2, NULL, ctx2, &on_exited, msg2, 0.0, 0);
    CHECK(g_calls == c0 + 6 && g_last_pin == on_exited, "con el compañero caído, el on_exited natural del host pasa");
    pins_frame(qn.QuadPart, 16);
    CHECK(out_has(&net, AIMP_EVT_PIN, pid2, on_exited), "y se manda");
    memset(net.out_left, 0, sizeof net.out_left);
    g_t_rdowned = 0;
    g_t_downed = 1;
    pins_frame(qn.QuadPart, 16);
    memcpy(zev.data, zin, sizeof zin);
    zev.level = 16;
    zev.seq = 45;
    pins_zone_event(&zev);
    pins_frame(qn.QuadPart, 16);
    CHECK(g_calls == c0 + 7 && g_last_pin == on_entered && out_has(&net, AIMP_EVT_PIN, pid2, on_entered),
          "el host está caído: el cliente solo hace avanzar la zona");
    g_t_downed = 0;
    pins_report_totals("zonas");

    printf("[zonas, AIMP_SYNC_PINS_ZONES=1 (por defecto): la dispara el primero que entra]\n");
    pins_test_zone_mode(1);
    memset(net.out_left, 0, sizeof net.out_left);
    QueryPerformanceCounter(&qn);
    net.remote_at = qn.QuadPart;
    pins_frame(qn.QuadPart, 16);
    c0 = g_calls;
    g_fire(ent2, NULL, ctx2, &on_entered, msg2, 0.0, 0);
    CHECK(g_calls == c0 + 1, "entra el host primero: su on_entered natural pasa tal cual (con su mensaje)");
    pins_frame(qn.QuadPart, 16);
    CHECK(g_calls == c0 + 1 && out_has(&net, AIMP_EVT_PIN, pid2, on_entered),
          "y se manda al cliente, sin reinyectarlo en el host");
    memset(net.out_left, 0, sizeof net.out_left);
    memcpy(zev.data, zin, sizeof zin);
    zev.level = 16;
    zev.seq = 50;
    pins_zone_event(&zev);
    pins_frame(qn.QuadPart, 16);
    CHECK(g_calls == c0 + 1 && out_count(&net, AIMP_EVT_PIN) == 0, "entra el cliente: ya estaba disparada, no se repite");
    g_fire(ent2, NULL, ctx2, &on_exited, msg2, 0.0, 0);
    pins_frame(qn.QuadPart, 16);
    CHECK(g_calls == c0 + 1 && out_count(&net, AIMP_EVT_PIN) == 0, "sale el host con el cliente adentro: su natural se bloquea y sigue adentro");
    memcpy(zev.data, zout, sizeof zout);
    zev.seq = 51;
    pins_zone_event(&zev);
    pins_frame(qn.QuadPart, 16);
    CHECK(g_calls == c0 + 2 && g_last_pin == on_exited && out_has(&net, AIMP_EVT_PIN, pid2, on_exited),
          "sale el cliente: no queda nadie, on_exited en las dos máquinas");
    memset(net.out_left, 0, sizeof net.out_left);
    memcpy(zev.data, zin, sizeof zin);
    zev.seq = 52;
    pins_zone_event(&zev);
    pins_frame(qn.QuadPart, 16);
    CHECK(g_calls == c0 + 3 && g_last_pin == on_entered && out_has(&net, AIMP_EVT_PIN, pid2, on_entered),
          "entra el cliente primero: el host la dispara en las dos máquinas");
    memset(net.out_left, 0, sizeof net.out_left);
    printf("[TriggerVolumeFilter, AIMP_SYNC_PINS_ZONES=1: también el primero que entra]\n");
    {
        static const uint32_t tvf_in = 0x98678b2b, tvf_out = 0x4dace76a, tvf_trig = 0x0ff02876;
        uint8_t *outer4 = obj(0x100), *ent4 = outer4 + 0x18, *h4 = obj(0x10);
        putp(ent4, 0, img + 0x00E39EF8);
        put32(outer4, 0xC, 0xb993d3b8); /* Boombox/TriggerVolumeFilter_2: FilterIsAPlayer (tvf_player.h) */
        put32(outer4, 0x10, 0xf86133d4);
        putp(outer4, 8, hp);
        putp(h4, 0xC, outer4);
        void *ctx4 = obj(4);
        putp(ctx4, 0, h4);
        uint32_t pid4 = hash2(hash2(0x811C9DC5u, 0xb993d3b8), 0x11111111);
        c0 = g_calls;
        g_fire(ent4, NULL, ctx4, &tvf_in, msg2, 0.0, 0);
        CHECK(g_calls == c0 + 1 && g_last_this == (uint32_t)(uintptr_t)ent4 && g_last_pin == tvf_in,
              "entra el host primero al volumen de jugadora: el natural pasa");
        pins_frame(qn.QuadPart, 16);
        CHECK(g_calls == c0 + 1 && out_has(&net, AIMP_EVT_PIN, pid4, tvf_in), "y se manda al cliente");
        memset(net.out_left, 0, sizeof net.out_left);
        g_fire(ent4, NULL, ctx4, &tvf_trig, msg2, 0.0, 0);
        pins_frame(qn.QuadPart, 16);
        CHECK(g_calls == c0 + 2 && out_count(&net, AIMP_EVT_PIN) == 0, "el triggered del volumen pasa natural y no se manda");
        g_fire(ent4, NULL, ctx4, &tvf_out, msg2, 0.0, 0);
        pins_frame(qn.QuadPart, 16);
        CHECK(g_calls == c0 + 3 && g_last_pin == tvf_out && out_has(&net, AIMP_EVT_PIN, pid4, tvf_out),
              "sale el host y no queda nadie: su natural pasa y se manda");
        /* Un volumen de NPC (el de la radio que atrae NPCs, id 7608688e) no es zona: sigue siendo del host. */
        uint8_t *outer5 = obj(0x100), *ent5 = outer5 + 0x18, *h5 = obj(0x10);
        putp(ent5, 0, img + 0x00E39EF8);
        put32(outer5, 0xC, 0x7608688e);
        put32(outer5, 0x10, 0xf86133d4);
        putp(outer5, 8, hp);
        putp(h5, 0xC, outer5);
        void *ctx5 = obj(4);
        putp(ctx5, 0, h5);
        memset(net.out_left, 0, sizeof net.out_left);
        c0 = g_calls;
        g_fire(ent5, NULL, ctx5, &tvf_in, msg2, 0.0, 0);
        pins_frame(qn.QuadPart, 16);
        CHECK(g_calls == c0 + 1 && out_count(&net, AIMP_EVT_PIN) == 1 && out_count(&net, AIMP_EVT_ZONE) == 0,
              "volumen de NPC en el host: pasa y se manda como antes (no es zona)");
        pins_test_role(2);
        memset(net.out_left, 0, sizeof net.out_left);
        c0 = g_calls;
        g_fire(ent5, NULL, ctx5, &tvf_in, msg2, 0.0, 0);
        pins_frame(qn.QuadPart, 16);
        CHECK(g_calls == c0 && out_count(&net, AIMP_EVT_ZONE) == 0, "volumen de NPC en el cliente: se bloquea (lo decide el host)");
        pins_test_role(1);
        memset(net.out_left, 0, sizeof net.out_left);
        pins_test_role(2);
        c0 = g_calls;
        g_fire(ent4, NULL, ctx4, &tvf_in, msg2, 0.0, 0);
        pins_frame(qn.QuadPart, 16);
        CHECK(g_calls == c0 && out_has(&net, AIMP_EVT_ZONE, pid4, tvf_in),
              "cliente: su on_event_entered se bloquea y sale como presencia hacia el host");
        memset(net.out_left, 0, sizeof net.out_left);
        pins_test_role(1);
    }
    log = read_log();
    if (log) {
        expect_n(log, "AIMP_SYNC_PINS_ZONES=1: las zonas del jugador", 1);
        expect_n(log, "ZONA al host: entré a pid", 3); /* el bloqueado y el que se dispara en cadena (natural: presencia real) */
        expect_n(log, "espera a todos (el host entró; host adentro, cliente afuera)", 3);
        expect_n(log, "espera a todos (el host salió; host pasó, cliente afuera)", 1);
        expect_n(log, ": ENTRARON en las dos máquinas (el cliente entró; host adentro, cliente adentro)", 1);
        expect_n(log, "sigue adentro mientras quede alguien (el cliente salió; host adentro, cliente afuera)", 1);
        expect_n(log, ": SALIERON en las dos máquinas (el host salió; host afuera, cliente afuera)", 1);
        expect_n(log, ": SALIERON en las dos máquinas, natural del host (el host salió; cliente afuera)", 1); /* el volumen */
        expect_n(log, ": ENTRARON en las dos máquinas (el cliente entró; host pasó, cliente adentro)", 1);
        expect_n(log, ": ENTRARON en las dos máquinas (el cliente entró; host afuera, cliente adentro)", 1);
        expect_n(log, "ZONA: cuentan host sí, compañero no (caído): se recalculan las zonas", 1);
        expect_n(log, ": ENTRARON en las dos máquinas (cambió quién cuenta; host adentro, cliente afuera)", 1);
        expect_n(log, "ZONA: cuentan host no (caído), compañero sí: se recalculan las zonas", 1);
        expect_n(log, "del cliente en otro nivel (17, acá 16): se ignora", 1);
        expect_n(log, "PINSYNC bloqueado (zona: espera a todos los vivos): tipo 2f3efad3", 5); /* entradas y salidas del host con el compañero vivo */
        expect_n(log, "ZONA totales (zonas): 1 zonas, 6 disparadas para los dos, 4 esperas, 5 avisos del cliente, 3 naturales sin compañero", 1);
        expect_n(log, ": ENTRÓ EL PRIMERO en las dos máquinas, natural del host (el host entró; cliente afuera)", 2); /* la zona y el volumen */
        expect_n(log, "PINSYNC bloqueado (zona: el mod la dispara en las dos máquinas): tipo 2f3efad3", 1); /* la salida del host con el cliente adentro */
        expect_n(log, "sigue adentro mientras quede alguien (el host salió; host afuera, cliente adentro)", 1);
        expect_n(log, ": SALIERON en las dos máquinas (el cliente salió; host afuera, cliente afuera)", 2);
        expect_n(log, ": ENTRÓ EL PRIMERO en las dos máquinas (el cliente entró; host afuera, cliente adentro)", 1);
        free(log);
    }
    printf("[rendimiento: un pin común en una entidad con 6 composites padre (HAB_Airport: ~20.000 disparos/s)]\n");
    {
        uint8_t *bo = obj(0x100), *be = bo + 0x18, *bh = obj(0x10), *cur = bo;
        putp(be, 0, img + 0x00E39EF8);
        put32(bo, 0xC, 0x1af3fd2c);
        put32(bo, 0x10, 0xdf69cc8b);
        for (int d = 0; d < 6; d++) {
            uint8_t *pc = obj(0x60), *ph = obj(0x10);
            put32(pc, 0xC, 0x5000 + d);
            putp(ph, 0xC, pc);
            putp(cur, 8, ph);
            cur = pc;
        }
        putp(bh, 0xC, bo);
        void *bctx = obj(4), *bmsg = obj(4);
        uint8_t *bmo = obj(0x28);
        putp(bctx, 0, bh);
        put32(bmo, 0x20, 0x01000000);
        putp(bmsg, 0, bmo);
        static const uint32_t upd = 0x8fecea29;
        enum { N = 20000 };
        LARGE_INTEGER f, a, b;
        QueryPerformanceFrequency(&f);
        c0 = g_calls;
        QueryPerformanceCounter(&a);
        for (int i = 0; i < N; i++)
            g_fire(be, NULL, bctx, &upd, bmsg, 0.0, 0);
        QueryPerformanceCounter(&b);
        double us = (double)(b.QuadPart - a.QuadPart) * 1e6 / (double)f.QuadPart / N;
        printf("  %.2f us por disparo (%d disparos; a 20.000/s son %.0f ms por segundo)\n", us, N, us * 20000.0 / 1000.0);
        CHECK(g_calls == c0 + N, "los %d disparos llegan al original", N);
        CHECK(pins_fire(hash2(hash2(hash2(hash2(hash2(hash2(hash2(0x811C9DC5u, 0x1af3fd2c), 0x5000), 0x5001), 0x5002), 0x5003), 0x5004), 0x5005),
                        upd, 0) == 1 && g_last_this == (uint32_t)(uintptr_t)be,
              "el pid de la entidad (ruta de 7 ids) se calcula bien");
    }
    printf(g_fail ? "test_pins: %d FALLAS\n" : "test_pins: todo OK\n", g_fail);
    return g_fail ? 1 : 0;
}

/* stubs: death.c (muerte en coop) no se enlaza en este test */
void death_note_checkpoint(void) {}
int death_is_downed(void) { return g_t_downed; }
int death_remote_is_downed(void) { return g_t_rdowned; }

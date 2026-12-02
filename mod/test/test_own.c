/* Test del avatar propio (AIMP_GHOST=3 + AIMP_GHOST_OWN=1, ghost.c; 2026-11-30, corrida 193), con wine. Mismos stubs que
 * test_ghost.c (prólogos y `ret N` reales del spawn de autoridad, SpawnCharacter y el teleport) más NPC_SetInvisible
 * (FUN_0078b100, ret 4). El spawn de autoridad falso crea el personaje cuando la clave es del mod (>= 0x40), como hizo el
 * juego en la corrida 193 (autoridad -> SpawnCharacter -> NPC nuevo), y lo anota en el mapa de claves de la interfaz.
 * Cubre: sin compañero no se clona; con el compañero se clona el pedido de la mujer viva (no el del cadáver ni el del
 * hombre) con la menor clave libre desde 0x40; el clon sigue al compañero; si el compañero se va queda oculto y quieto,
 * y al volver, visible; sin lugar en el mapa (reserva) se usa un NPC del nivel. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "aimp.h"
#include "game.h"
#include "ghost.h"
#include "log.h"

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
static uint32_t get32(const void *base, uint32_t off)
{
    uint32_t v;
    memcpy(&v, (const uint8_t *)base + off, 4);
    return v;
}
static float getf(const void *base, uint32_t off)
{
    float v;
    memcpy(&v, (const uint8_t *)base + off, 4);
    return v;
}

static void *g_cm, *g_parr, *g_narr, *g_this, *g_sc_this;
static uint32_t g_bad_this, g_clones, g_last_clone_key, g_invis_calls, g_misaligned;
static uint8_t g_last_auth_req[SPAWN_REQ_SIZE];

static void append(uint32_t f_arr, uint32_t f_n, void *c)
{
    uint8_t *arr = (uint8_t *)(uintptr_t)get32(g_cm, f_arr);
    uint32_t n = get32(g_cm, f_n);
    putp(arr, n * 4, c);
    put32(g_cm, f_n, n + 1);
}

/* mapa clave -> índice de la interfaz de spawn (ordenado por clave, como FUN_007b1760) */
static void map_set(const uint32_t *keys, uint32_t n)
{
    put32(g_sc_this, SC_KEYMAP_COUNT, n);
    for (uint32_t i = 0; i < n; i++) {
        put32(g_sc_this, SC_KEYMAP_PAIRS + i * 8, keys[i]);
        put32(g_sc_this, SC_KEYMAP_PAIRS + i * 8 + 4, i);
    }
}
static void map_add(uint32_t key)
{
    uint32_t n = get32(g_sc_this, SC_KEYMAP_COUNT), keys[64], k = 0;
    for (uint32_t i = 0; i < n; i++)
        keys[k++] = get32(g_sc_this, SC_KEYMAP_PAIRS + i * 8);
    keys[k++] = key;
    for (uint32_t i = 1; i < k; i++) /* inserción */
        for (uint32_t j = i; j > 0 && keys[j - 1] > keys[j]; j--) {
            uint32_t t = keys[j];
            keys[j] = keys[j - 1];
            keys[j - 1] = t;
        }
    map_set(keys, k);
}

/* crea el personaje del pedido: jugador (tipo 0) o NPC con esqueleto y salud (hp 0 y sin esqueleto = cadáver) */
static uint8_t *create(const uint8_t *req, const char *skel, uint16_t hp)
{
    uint8_t *c = obj(0x800), *d = obj(0x40);
    put32(c, 0, (uint32_t)g_aimp_exe + AIMP_RVA_VT_CHARACTER);
    memcpy(c + CHR_ID, req + SREQ_ID, 8);
    memcpy(c + CHR_POS, req + SREQ_POS, 12);
    float w = 1.0f;
    memcpy(c + CHR_POS + 12, &w, 4);
    uint32_t type = get32(req, SREQ_TYPE);
    put32(d, DEF_TYPE, type);
    putp(c, CHR_DEF, d);
    if (type == 0) {
        uint8_t *ctrl = obj(0x60);
        d[DEF_FLAG_1C] = d[DEF_FLAG_1F] = 1;
        ctrl[CTRL_ACTIVE] = 1;
        putp(c, CHR_CTRL, ctrl);
        append(CM_PLAYERS, CM_NPLAYERS, c);
    } else {
        if (skel) {
            uint8_t *so = obj(0x40), *sk = obj(0x80);
            putp(c, CHR_SKEL_OWNER, so);
            putp(so, SKEL_OWNER_SKEL, sk);
            strcpy((char *)sk + SKEL_NAME, skel);
        }
        memcpy(c + CHR_HEALTH, &hp, 2);
        putp(c, CHR_HEALTHCOMP + HEALTHCOMP_OWNER, c); /* componente de salud del propio personaje (invencible) */
        append(CM_NPCS, CM_NNPCS, c);
    }
    return c;
}

static void __attribute__((cdecl)) fake_auth(uint32_t self, const uint8_t *req)
{
    if (self != (uint32_t)(uintptr_t)g_this)
        g_bad_this++;
    uint32_t key = get32(req, SREQ_KEY);
    if (key >= 0x40) { /* el clon del mod: el juego lo crea (corrida 193) */
        g_clones++;
        g_last_clone_key = key;
        memcpy(g_last_auth_req, req, SPAWN_REQ_SIZE);
        create(req, "FEMALENPC", 100);
        map_add(key);
    }
}

static uint32_t __attribute__((cdecl)) fake_spawnchar(uint32_t self, const uint8_t *req)
{
    if (self != (uint32_t)(uintptr_t)g_sc_this)
        g_bad_this++;
    (void)req;
    return 0;
}

static void __attribute__((cdecl)) fake_teleport(uint32_t pj, const float *pos, float yaw)
{
    if ((uintptr_t)pos & 15)
        g_misaligned++;
    memcpy((uint8_t *)(uintptr_t)pj + CHR_POS, pos, 16);
    memcpy((uint8_t *)(uintptr_t)pj + CHR_YAW, &yaw, 4);
}

/* NPC_SetInvisible: Character+0x2D9 = on */
static void __attribute__((cdecl)) fake_invisible(uint32_t chr, uint32_t on)
{
    g_invis_calls++;
    ((uint8_t *)(uintptr_t)chr)[0x2D9] = (uint8_t)on;
}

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
    uint8_t *p = img + AIMP_RVA_SPAWN_AUTH;
    VirtualProtect(p, 0x100, PAGE_EXECUTE_READWRITE, &old);
    emit(&p, AIMP_SPAWN_AUTH_PROLOGUE, sizeof AIMP_SPAWN_AUTH_PROLOGUE);
    emit(&p, "\xFF\x75\x08\x57", 4);
    emit_call(&p, (void *)fake_auth);
    emit(&p, "\x83\xC4\x08\x5F\x5E\x5B\x5D\xC2\x08\x00", 10);

    p = img + AIMP_RVA_SPAWN_CHAR;
    VirtualProtect(p, 0x100, PAGE_EXECUTE_READWRITE, &old);
    emit(&p, AIMP_SPAWN_CHAR_PROLOGUE, sizeof AIMP_SPAWN_CHAR_PROLOGUE);
    emit(&p, "\x8B\x4C\x24\x10\x57\x51", 6);
    emit_call(&p, (void *)fake_spawnchar);
    emit(&p, "\x83\xC4\x08\x5F\x5E\x5D\x5B\x59\xC2\x04\x00", 11);

    p = img + AIMP_RVA_CHR_TELEPORT;
    VirtualProtect(p, 0x100, PAGE_EXECUTE_READWRITE, &old);
    emit(&p, AIMP_CHR_TELEPORT_PROLOGUE, sizeof AIMP_CHR_TELEPORT_PROLOGUE);
    emit(&p, "\xFF\x74\x24\x14\x53\x57", 6);
    emit_call(&p, (void *)fake_teleport);
    emit(&p, "\x83\xC4\x0C\x5F\x5D\x5B\xC2\x0C\x00", 9);

    /* FUN_0078b100: push ebx; mov ebx,[esp+8] (on); push esi; mov esi,ecx (personaje); lea ecx,[esi+0x3F0] */
    p = img + 0x0038B100u;
    VirtualProtect(p, 0x100, PAGE_EXECUTE_READWRITE, &old);
    emit(&p, "\x53\x8B\x5C\x24\x08\x56\x8B\xF1\x8D\x8E\xF0\x03\x00\x00", 14);
    emit(&p, "\x53\x56", 2); /* push ebx (on); push esi (personaje) */
    emit_call(&p, (void *)fake_invisible);
    emit(&p, "\x83\xC4\x08\x5E\x5B\xC2\x04\x00", 8); /* add esp,8; pop esi; pop ebx; ret 4 */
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

static void expect(const char *log, const char *needle, int should)
{
    int has = strstr(log, needle) != NULL;
    printf(has == should ? "  ok    " : "  FALLA ");
    printf("%s \"%s\"\n", should ? "está" : "no está", needle);
    if (has != should)
        g_fail++;
}

typedef void(__attribute__((fastcall)) * AuthFn)(void *self, void *edx, void *req, uint32_t flag);
typedef uint32_t(__attribute__((fastcall)) * ScFn)(void *self, void *edx, void *req);

static void make_req(uint8_t *r, uint32_t key, uint32_t type, const char *id8, const char *def, float x)
{
    memset(r, 0, SPAWN_REQ_SIZE);
    put32(r, SREQ_KEY, key);
    put32(r, SREQ_KEY2, key);
    put32(r, SREQ_TYPE, type);
    memcpy(r + SREQ_ID, id8, 8);
    strcpy((char *)r + SREQ_COMPOSITE, def);
    float pos[3] = { x, 13.0f, 30.0f }, yaw = -3.0f;
    memcpy(r + SREQ_POS, pos, 12);
    memcpy(r + SREQ_YAW, &yaw, 4);
}

/* el juego: pedido de autoridad (lo ve el hook), SpawnCharacter y el personaje creado */
static uint8_t *game_spawn(uint8_t *img, uint8_t *r, const char *skel, uint16_t hp)
{
    ((AuthFn)(void *)(img + AIMP_RVA_SPAWN_AUTH))(g_this, NULL, r, 0);
    ((ScFn)(void *)(img + AIMP_RVA_SPAWN_CHAR))(g_sc_this, NULL, r);
    map_add(get32(r, SREQ_KEY));
    return create(r, skel, hp);
}

static AimpNet g_net;
static int64_t g_now, g_step;
static void frames(int n, uint32_t level)
{
    for (int i = 0; i < n; i++, g_now += g_step) {
        g_net.remote_at = g_net.have_remote ? g_now : g_net.remote_at;
        ghost_frame(g_now, &g_net, level);
    }
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    g_aimp_main_tid = GetCurrentThreadId();
    SetEnvironmentVariableW(L"AIMP_GHOST", L"3");
    SetEnvironmentVariableW(L"AIMP_GHOST_OWN", L"1");
    SetEnvironmentVariableW(L"AIMP_GHOST_DELAY_MS", L"100");
    SetEnvironmentVariableW(L"AIMP_GHOST_NOAUTH", L"0");
    SetEnvironmentVariableW(L"AIMP_GHOST_FEMALE_SPAWN", L"0");
    log_open();

    uint8_t *img = VirtualAlloc(NULL, AIMP_EXPECT_SIZEOFIMAGE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    g_aimp_exe = (uintptr_t)img;
    build_stubs(img);
    void *root = obj(0x100);
    g_cm = obj(0x5000);
    g_parr = obj(64 * 4);
    g_narr = obj(64 * 4);
    g_this = obj(0x40);
    g_sc_this = obj(0x4600);
    putp(img, AIMP_RVA_G_ROOT, root);
    putp(root, ROOT_CHARMGR, g_cm);
    putp(g_cm, CM_PLAYERS, g_parr);
    putp(g_cm, CM_NPCS, g_narr);

    printf("[instalación]\n");
    CHECK(ghost_install() == 1, "ghost_install");

    printf("[nivel: jugadora, civil hombre, civil mujer, cadáver (CUTSCENE) y androide]\n");
    uint8_t r[SPAWN_REQ_SIZE] __attribute__((aligned(16)));
    make_req(r, 1, 6, "\x1c\x34\x60\xb3\xcd\xab\x65\x03", "INNOCENT", 29.0f);
    uint8_t *man = game_spawn(img, r, "MALE", 100);
    make_req(r, 2, 6, "\x1c\x34\x60\xb3\x41\xb2\xae\x18", "CUTSCENE", 31.0f);
    game_spawn(img, r, NULL, 0);
    make_req(r, 3, 6, "\x1c\x34\x60\xb3\x1f\x4a\xd5\xb3", "INNOCENT", 33.0f);
    uint8_t *woman = game_spawn(img, r, "FEMALENPC", 100);
    make_req(r, 5, 2, "\x1c\x34\x60\xb3\x4d\x96\x76\xf8", "ANDROID", 35.0f);
    game_spawn(img, r, "ANDROID", 100);
    make_req(r, 6, 0, "\x12\x84\x68\x3f\xdd\x48\x83\x5b", "THE_PLAYER", 4.5f);
    uint8_t *local = game_spawn(img, r, NULL, 100);
    CHECK(get32(g_cm, CM_NPLAYERS) == 1 && get32(g_cm, CM_NNPCS) == 4 && get32(g_sc_this, SC_KEYMAP_COUNT) == 5,
          "1 jugadora, 4 NPCs, 5 claves en el mapa");
    float lp[3] = { 1.0f, 2.0f, 3.0f }, lyaw = 0.25f;
    memcpy(local + CHR_POS, lp, 12);
    memcpy(local + CHR_YAW, &lyaw, 4);
    float man_x = getf(man, CHR_POS), woman_x = getf(woman, CHR_POS);

    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    g_now = 1000000;
    g_step = f.QuadPart / 60;
    memset(&g_net, 0, sizeof g_net);

    printf("[sin compañero: no hay avatar]\n");
    frames(90, 8); /* 1,5 s */
    CHECK(g_clones == 0, "no se clonó (%u)", g_clones);
    CHECK(getf(man, CHR_POS) == man_x && getf(woman, CHR_POS) == woman_x, "nadie se movió: el mod no tomó ningún NPC del nivel");
    CHECK(ghost_avatar() == 0, "sin avatar");

    printf("[llega el compañero al nivel 8]\n");
    g_net.have_remote = 1;
    g_net.remote.flags = AIMP_FLAG_PLAYER;
    g_net.remote.level = 8;
    g_net.remote.pos[0] = 50.0f;
    g_net.remote.pos[1] = 1.0f;
    g_net.remote.pos[2] = -20.0f;
    g_net.remote.yaw = -1.0f;
    frames(90, 8);
    CHECK(g_clones == 1 && g_bad_this == 0, "un clon por el spawn de autoridad (%u; this malos %u)", g_clones, g_bad_this);
    CHECK(g_last_clone_key == 0x40, "con la menor clave libre desde 0x40 (%u)", g_last_clone_key);
    CHECK(get32(g_last_auth_req, SREQ_KEY2) == 0x40, "la clave también en +0xF0");
    CHECK(memcmp(g_last_auth_req + SREQ_ID, "\x1c\x34\x60\xb3\x41\x49\x4d\x50", 8) == 0, "el pedido de la mujer, con 'AIMP' en el id");
    CHECK(g_last_auth_req[SREQ_PLAYER_FLAG] == 0 && get32(g_last_auth_req, SREQ_PLAYER_ID) == 0, "sin plaza de jugador (+0x4C y +0x48 como estaban)");
    uint8_t *own = (uint8_t *)(uintptr_t)get32(g_narr, 4 * 4);
    CHECK(own && ghost_avatar() == (uint32_t)(uintptr_t)own, "el avatar es el clon (NPCs[4])");
    CHECK(own && getf(own, CHR_POS) == 50.0f && getf(own, CHR_POS + 8) == -20.0f, "el clon está donde el compañero (%.1f, %.1f)",
          own ? (double)getf(own, CHR_POS) : 0.0, own ? (double)getf(own, CHR_POS + 8) : 0.0);
    CHECK(getf(man, CHR_POS) == man_x && getf(woman, CHR_POS) == woman_x, "los civiles del nivel siguen donde estaban");
    CHECK(own && (own[CHR_INVINCIBLE] & 8), "el clon es invencible");

    printf("[el compañero se va del nivel]\n");
    g_net.remote.level = 9;
    frames(30, 8);
    float ox = own ? getf(own, CHR_POS) : 0.0f;
    g_net.remote.pos[0] = 70.0f;
    frames(30, 8);
    CHECK(own && own[0x2D9] == 1, "oculto (NPC_SetInvisible, %u llamadas)", g_invis_calls);
    CHECK(own && getf(own, CHR_POS) == ox, "quieto (%.1f)", own ? (double)getf(own, CHR_POS) : 0.0);
    CHECK(g_clones == 1, "no se clonó otro");

    printf("[vuelve]\n");
    g_net.remote.level = 8;
    frames(30, 8);
    CHECK(own && own[0x2D9] == 0, "visible de nuevo");
    CHECK(own && getf(own, CHR_POS) == 70.0f, "donde está el compañero (%.1f)", own ? (double)getf(own, CHR_POS) : 0.0);
    CHECK(g_clones == 1, "el mismo clon");

    printf("[recarga con un clon del mod ya en el nivel (como si el save lo trajera): se reusa]\n");
    put32(g_cm, CM_NPLAYERS, 0);
    put32(g_cm, CM_NNPCS, 0);
    frames(1, 8);
    make_req(r, 7, 6, "\x1c\x34\x60\xb3\x1f\x4a\xd5\xb3", "INNOCENT", 33.0f);
    game_spawn(img, r, "FEMALENPC", 100);
    make_req(r, 9, 6, "\x1c\x34\x60\xb3\x41\x49\x4d\x50", "INNOCENT", 40.0f); /* clave del nivel: el stub crea clones con >= 0x40 */
    uint8_t *saved = game_spawn(img, r, "FEMALENPC", 100);
    make_req(r, 8, 0, "\x12\x84\x68\x3f\x09\x09\x09\x09", "THE_PLAYER", 4.5f);
    game_spawn(img, r, NULL, 100);
    uint32_t clones0 = g_clones;
    frames(90, 8);
    CHECK(g_clones == clones0, "no se clonó otro (%u)", g_clones - clones0);
    CHECK(ghost_avatar() == (uint32_t)(uintptr_t)saved, "el avatar es el clon que ya estaba");

    printf("[nivel nuevo sin lugar en el mapa: no se toma un NPC del nivel (AIMP_GHOST_OWN_ONLY, pedido del usuario 2026-12-02)]\n");
    put32(g_cm, CM_NPLAYERS, 0);
    put32(g_cm, CM_NNPCS, 0);
    frames(1, 8);
    uint32_t full[30];
    for (uint32_t i = 0; i < 30; i++)
        full[i] = i + 1;
    map_set(full, 28); /* 28 + 1 + 8 > 36 */
    make_req(r, 29, 6, "\x22\x34\x60\xb3\x01\x02\x03\x04", "INNOCENT", 29.0f);
    uint8_t *man2 = game_spawn(img, r, "MALE", 100);
    make_req(r, 30, 0, "\x12\x84\x68\x3f\x01\x02\x03\x04", "THE_PLAYER", 4.5f);
    game_spawn(img, r, NULL, 100);
    g_net.remote.level = 10;
    frames(120, 10);
    CHECK(g_clones == 1, "no se clonó (sin lugar)");
    CHECK(ghost_avatar() == 0 && man2, "sin avatar: el civil del nivel no se toca");
    CHECK(g_misaligned == 0, "posiciones alineadas a 16 (%u desalineadas)", g_misaligned);
    log_close();

    char *log = read_log();
    if (!log) {
        printf("FALLA: no se pudo leer el log\n");
        return 1;
    }
    expect(log, "AIMP_GHOST_OWN=1: el avatar es un NPC propio (clon de un civil cargado de tipo 6,3, mujer si hay)", 1);
    expect(log, "GHOST: avatar propio: se crea cuando el compañero esté en este nivel", 1);
    expect(log, "GHOST: avatar propio: se clona el pedido de NPCs[2] \"\" (tipo 6, FEMALENPC) con la clave 64 (antes 3; mapa: 5 de 36 [1,2,3,5,6]), id 1c3460b31f4ad5b3 -> 1c3460b341494d50", 1);
    expect(log, "GHOST: apareció el avatar propio: NPCs[4]", 1);
    expect(log, "oculto: el compañero no está en el nivel", 1);
    expect(log, "GHOST: avatar propio 0x", 1);
    expect(log, "queda oculto y quieto", 1);
    expect(log, "volvió el compañero", 1);
    expect(log, "GHOST: avatar propio: se reusa un clon del mod que ya estaba en el nivel: NPCs[1]", 1);
    expect(log, "GHOST: avatar propio: el mapa de personajes tiene 30 de 36 lugares ocupados", 1);
    expect(log, "GHOST: NPC elegido para mover", 0);
    expect(log, "GHOST: avatar propio: no se toma un NPC del nivel (AIMP_GHOST_OWN_ONLY); se reintenta en 10 s (1 de 3)", 1);
    printf("%s (%d fallas)\n", g_fail ? "TEST_OWN CON FALLAS" : "TEST_OWN OK", g_fail);
    return g_fail ? 1 : 0;
}

int pins_enabled(void) { return 0; }
int pins_fire(uint32_t id, uint32_t pin, uint32_t mflags)
{
    (void)id;
    (void)pin;
    (void)mflags;
    return 0;
}

/* Personaje fijo para el avatar (ver skin.h).
 *
 * Verificado en estático (work/NOTES.md, 2026-12-02):
 * - El juego abre los archivos con CreateFileW/CreateFileA (importados de KERNEL32 por AI.exe).
 * - FUN_00774ca0(ruta, tabla, n) es cdecl (los llamadores hacen `add esp,0xc`) y devuelve un byte: pasa la ruta a
 *   mayúsculas, la busca por hash en la tabla (entradas de 32 bytes), abre el archivo, compara el tamaño, 8 bytes en un
 *   offset que sale del hash y un hash de 64 bits del contenido. Si devuelve 0 los llamadores (FUN_007db4b0 con 0x22
 *   entradas y FUN_009e88c0) llaman a FUN_00a14770 = `mov byte [0x1BDA920],1; ret` (pedir salir: el juego se cierra
 *   sin aviso). Prólogo SEH `6A FF 68 <imm32>`.
 * - El composite `DisplayModel:SAMUELS` tiene el GUID 0xC03257C5 en SCI_HUB, BSP_TORRENS y en el aeropuerto armado por
 *   la herramienta (leído con CathodeLib; en el aeropuerto original no está).
 * El pedido de spawn de un personaje por su DisplayModel (valores de abajo) es el de AI-MP ("AI-MP — originally
 * created by Dropper7856", https://github.com/Dropper7856/AIMP, licencia no comercial con atribución), tomado de
 * alien-isolation-coop de phoenixd123 (MIT), que lo verificó en el juego; acá va por el spawn de autoridad que ya usa el
 * avatar propio (ghost.c), con la clave y el id del mod. */
#include "skin.h"
#include "game.h"
#include "hook.h"
#include "log.h"

#define AIMP_RVA_INTEGRITY 0x00374CA0u /* FUN_00774ca0 */
static const uint8_t INTEGRITY_PROLOGUE[7] = { 0x6A, 0xFF, 0x68, 0x2B, 0xD3, 0x12, 0x01 };

typedef struct {
    const char *name, *anim_set, *skeleton;
    uint32_t display_guid;
    const char *levels; /* niveles que ya lo traen: " NIVEL NIVEL " */
} Skin;

static const Skin k_skins[] = {
    { "SAMUELS", "SAMUELS", "SAMUELS", 0xC03257C5u, " BSP_TORRENS HAB_SHOPPINGCENTRE SCI_ANDROIDLAB SCI_HUB " },
};

typedef HANDLE(WINAPI *CreateFileWFn)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
typedef HANDLE(WINAPI *CreateFileAFn)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
typedef uint8_t(__attribute__((cdecl)) * IntegrityFn)(const char *path, uint32_t *table, uint32_t n);

static const Skin *g_skin;
static int g_redirect = 1;
static wchar_t g_dir[MAX_PATH];
static CreateFileWFn g_cfw;
static CreateFileAFn g_cfa;
static AimpHook g_hook_integ;
static IntegrityFn g_integ_orig;
static volatile LONG g_lk;
static char g_level[64];
#define MAX_RED 64
static char g_red[MAX_RED][160]; /* "PRODUCTION\NIVEL\SUB\ARCHIVO" en mayúsculas, redirigidos */
static int g_nred;
static volatile LONG g_n_integ_log;

static void lock(void)
{
    for (int i = 0; InterlockedCompareExchange(&g_lk, 1, 0); i++)
        if (i > 64)
            SwitchToThread();
}
static void unlock(void) { InterlockedExchange(&g_lk, 0); }

static wchar_t up_w(wchar_t c) { return c >= L'a' && c <= L'z' ? (wchar_t)(c - 32) : c == L'/' ? L'\\' : c; }
static char up_a(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c == '/' ? '\\' : c; }

static uint32_t fnv(const char *s)
{
    uint32_t h = 2166136261u;
    for (; *s; s++)
        h = (h ^ (uint8_t)*s) * 16777619u;
    return h;
}
static void put32(uint8_t *b, int off, uint32_t v) { aimp_memcpy(b + off, &v, 4); }

/* "...\PRODUCTION\HAB_AIRPORT\RENDERABLE\LEVEL_MODELS.PAK" -> nivel "HAB_AIRPORT" (las carpetas anidadas de los DLC se
 * unen con '_'), resto "RENDERABLE\LEVEL_MODELS.PAK" y la cola "PRODUCTION\HAB_AIRPORT\RENDERABLE\..." en mayúsculas.
 * 0 si no es un archivo de WORLD o RENDERABLE de un nivel. */
static int split(const wchar_t *p, char *level, size_t lcap, char *rest, size_t rcap, char *tail, size_t tcap)
{
    static const wchar_t k[] = L"\\PRODUCTION\\";
    const wchar_t *hit = NULL;
    for (const wchar_t *q = p; *q; q++) {
        size_t i = 0;
        while (k[i] && q[i] && up_w(q[i]) == k[i])
            i++;
        if (!k[i])
            hit = q + 1; /* desde "PRODUCTION\" */
    }
    if (!hit)
        return 0;
    const wchar_t *lv = hit + 11, *sub = NULL;
    for (const wchar_t *q = lv; *q; q++)
        if (up_w(*q) == L'\\') {
            static const wchar_t *const subs[2] = { L"WORLD\\", L"RENDERABLE\\" };
            for (int s = 0; s < 2 && !sub; s++) {
                size_t i = 0;
                while (subs[s][i] && q[1 + i] && up_w(q[1 + i]) == subs[s][i])
                    i++;
                if (!subs[s][i])
                    sub = q + 1;
            }
            if (sub)
                break;
        }
    if (!sub || sub - lv < 2 || (size_t)(sub - lv) > lcap)
        return 0;
    size_t n = 0;
    for (const wchar_t *q = lv; q < sub - 1 && n + 1 < lcap; q++)
        level[n++] = up_w(*q) == L'\\' ? '_' : (char)up_w(*q);
    level[n] = 0;
    n = 0;
    for (const wchar_t *q = sub; *q && n + 1 < rcap; q++)
        rest[n++] = (char)up_w(*q);
    rest[n] = 0;
    n = 0;
    for (const wchar_t *q = hit; *q && n + 1 < tcap; q++)
        tail[n++] = (char)up_w(*q);
    tail[n] = 0;
    return 1;
}

static int native(const Skin *s, const char *level)
{
    char k[72];
    aimp_snprintf(k, sizeof k, " %s ", level);
    for (const char *p = s->levels; *p; p++) {
        size_t i = 0;
        while (k[i] && p[i] == k[i])
            i++;
        if (!k[i])
            return 1;
    }
    return 0;
}

/* Ruta del archivo armado para este nivel en AIMP_SKIN_DIR, si existe. */
static int cache_path(const char *level, const char *rest, wchar_t *out)
{
    size_t n = aimp_wcscpy(out, MAX_PATH, g_dir);
    if (n + 4 + aimp_strlen(level) + aimp_strlen(rest) >= MAX_PATH)
        return 0;
    out[n++] = L'\\';
    for (const char *q = level; *q; q++)
        out[n++] = (wchar_t)*q;
    out[n++] = L'\\';
    for (const char *q = rest; *q; q++)
        out[n++] = (wchar_t)*q;
    out[n] = 0;
    return GetFileAttributesW(out) != INVALID_FILE_ATTRIBUTES;
}

/* Manifiesto del nivel armado (skinprep: "SUB\ARCHIVO<tab>tamaño<tab>fecha Unix" de cada original). El nivel armado se usa
 * solo si todos los originales siguen iguales (si no, se mezclarían archivos de dos versiones del nivel): se decide una
 * vez por nivel, con la primera apertura. */
static char g_chk_level[64];
static int g_chk_ok;

static const char *parse_u64(const char *q, uint64_t *v)
{
    *v = 0;
    if (*q < '0' || *q > '9')
        return NULL;
    while (*q >= '0' && *q <= '9')
        *v = *v * 10 + (uint64_t)(*q++ - '0');
    return q;
}

static int validate(const wchar_t *p, const char *level, const char *rest)
{
    wchar_t man[MAX_PATH], orig[MAX_PATH], alt[MAX_PATH];
    static char buf[16384];
    if (!cache_path(level, "manifest.txt", man)) {
        log_printf("SKIN: %s armado sin manifest.txt; se usa el original (volver a correr skinprep)", level);
        return 0;
    }
    HANDLE h = g_cfw(man, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    DWORD got = 0;
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    int rd = ReadFile(h, buf, sizeof buf - 1, &got, NULL);
    CloseHandle(h);
    if (!rd || !got)
        return 0;
    buf[got] = 0;
    size_t plen = aimp_wcslen(p), rlen = aimp_strlen(rest);
    if (rlen > plen || plen - rlen + 64 >= MAX_PATH)
        return 0;
    plen -= rlen; /* p[0..plen) = "...\PRODUCTION\<nivel>\" */
    int n = 0;
    for (char *line = buf; *line;) {
        char *end = line;
        while (*end && *end != '\n')
            end++;
        char save = *end;
        *end = 0;
        if (end > line && end[-1] == '\r')
            end[-1] = 0;
        if (*line && *line != '#') {
            char *tab = line;
            while (*tab && *tab != '\t')
                tab++;
            uint64_t size = 0, mt = 0;
            const char *q = *tab ? parse_u64(tab + 1, &size) : NULL;
            if (q && *q == '\t')
                q = parse_u64(q + 1, &mt);
            if (!q) {
                log_printf("SKIN: %s: línea del manifiesto ilegible: %s", level, line);
                return 0;
            }
            *tab = 0;
            size_t k = 0;
            for (; k < plen; k++)
                orig[k] = p[k];
            for (const char *c = line; *c && k + 1 < MAX_PATH; c++)
                orig[k++] = (wchar_t)*c;
            orig[k] = 0;
            WIN32_FILE_ATTRIBUTE_DATA fa;
            if (!GetFileAttributesExW(orig, GetFileExInfoStandard, &fa) || !cache_path(level, line, alt)) {
                log_printf("SKIN: %s: falta %s (original o armado); se usa el original", level, line);
                return 0;
            }
            uint64_t osz = ((uint64_t)fa.nFileSizeHigh << 32) | fa.nFileSizeLow;
            uint64_t ft = ((uint64_t)fa.ftLastWriteTime.dwHighDateTime << 32) | fa.ftLastWriteTime.dwLowDateTime;
            int64_t omt = (int64_t)((ft - 116444736000000000ULL) / 10000000ULL), dmt = omt - (int64_t)mt;
            if (osz != size || dmt > 2 || dmt < -2) {
                log_printf("SKIN: %s: %s cambió desde que se armó el nivel (tamaño %llu, antes %llu; fecha %+lld s): se usa el original "
                           "(volver a correr skinprep)",
                           level, line, (unsigned long long)osz, (unsigned long long)size, (long long)dmt);
                return 0;
            }
            n++;
        }
        *end = save;
        line = *end ? end + 1 : end;
    }
    if (n)
        log_printf("SKIN: %s armado con %s: %d archivos coinciden con los instalados", level, g_skin->name, n);
    return n > 0;
}

static int level_ready(const wchar_t *p, const char *level, const char *rest)
{
    lock();
    int same = aimp_memcmp(g_chk_level, level, aimp_strlen(level) + 1) == 0, ok = g_chk_ok;
    unlock();
    if (same)
        return ok;
    ok = validate(p, level, rest);
    lock();
    aimp_snprintf(g_chk_level, sizeof g_chk_level, "%s", level);
    g_chk_ok = ok;
    unlock();
    return ok;
}

/* Mira la ruta: anota el nivel y, si hay versión armada y el nivel no trae al personaje, devuelve la ruta nueva. */
static int map_path(const wchar_t *p, DWORD access, DWORD disp, wchar_t *alt)
{
    char level[64], rest[128], tail[160];
    if (!p || !split(p, level, sizeof level, rest, sizeof rest, tail, sizeof tail))
        return 0;
    if (rest[0] == 'W') { /* WORLD: el nivel que se está cargando */
        lock();
        int changed = aimp_memcmp(g_level, level, aimp_strlen(level) + 1) != 0;
        if (changed)
            aimp_snprintf(g_level, sizeof g_level, "%s", level);
        unlock();
        if (changed)
            log_printf("SKIN: nivel %s (por la apertura de sus archivos)", level);
    }
    if (!g_redirect || native(g_skin, level) || (access & GENERIC_WRITE) || disp != OPEN_EXISTING || !cache_path(level, rest, alt) ||
        !level_ready(p, level, rest))
        return 0;
    lock();
    int known = 0;
    for (int i = 0; i < g_nred && !known; i++)
        known = aimp_memcmp(g_red[i], tail, aimp_strlen(tail) + 1) == 0;
    if (!known && g_nred < MAX_RED)
        aimp_snprintf(g_red[g_nred++], sizeof g_red[0], "%s", tail);
    unlock();
    if (!known) {
        char a[MAX_PATH];
        log_printf("SKIN: %s -> %s", tail, aimp_utf8(a, sizeof a, alt));
    }
    return 1;
}

static HANDLE WINAPI my_cfw(LPCWSTR p, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE tmpl)
{
    wchar_t alt[MAX_PATH];
    if (map_path(p, acc, disp, alt))
        return g_cfw(alt, acc, share, sa, disp, fl, tmpl);
    return g_cfw(p, acc, share, sa, disp, fl, tmpl);
}

static HANDLE WINAPI my_cfa(LPCSTR p, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE tmpl)
{
    wchar_t w[MAX_PATH], alt[MAX_PATH];
    if (p && MultiByteToWideChar(CP_ACP, 0, p, -1, w, MAX_PATH) > 0 && map_path(w, acc, disp, alt) && g_cfw)
        return g_cfw(alt, acc, share, sa, disp, fl, tmpl);
    return g_cfa(p, acc, share, sa, disp, fl, tmpl);
}

/* ¿La ruta que verifica el juego es de un archivo que se le da (o se le va a dar) armado? El chequeo corre antes de
 * que el juego abra el archivo, así que se pregunta lo mismo que en la apertura. */
static int would_redirect(const char *path)
{
    wchar_t w[MAX_PATH], alt[MAX_PATH];
    char level[64], rest[128], tail[160];
    if (!g_redirect || MultiByteToWideChar(CP_ACP, 0, path, -1, w, MAX_PATH) <= 0)
        return 0;
    /* la ruta del chequeo es relativa ("DATA\ENV\PRODUCTION\..."): split busca "\PRODUCTION\" */
    return split(w, level, sizeof level, rest, sizeof rest, tail, sizeof tail) && !native(g_skin, level) && cache_path(level, rest, alt) &&
           level_ready(w, level, rest);
}

/* ¿La ruta que verifica el juego es de un archivo que ya se le dio armado? */
static int was_redirected(const char *path)
{
    char u[512];
    size_t n = 0;
    for (const char *q = path; *q && n + 1 < sizeof u; q++)
        u[n++] = up_a(*q);
    u[n] = 0;
    int hit = 0;
    lock();
    for (int i = 0; i < g_nred && !hit; i++) {
        size_t l = aimp_strlen(g_red[i]);
        for (size_t j = 0; j + l <= n && !hit; j++)
            hit = aimp_memcmp(u + j, g_red[i], l) == 0 && (j + l == n);
    }
    unlock();
    return hit;
}

static uint8_t __attribute__((cdecl, force_align_arg_pointer)) det_integrity(const char *path, uint32_t *table, uint32_t n)
{
    if (path && (was_redirected(path) || would_redirect(path))) {
        log_printf("SKIN: chequeo de integridad de %s salteado (archivo armado con %s)", path, g_skin->name);
        return 1;
    }
    uint8_t r = g_integ_orig(path, table, n);
    if (InterlockedIncrement(&g_n_integ_log) <= 64 || !r)
        log_printf("SKIN: chequeo de integridad de %s: %s", path ? path : "(nulo)", r ? "bien" : "FALLA (el juego va a pedir salir)");
    return r;
}

int skin_install(void)
{
    wchar_t w[64];
    char name[64];
    if (!aimp_env_str(L"AIMP_SKIN", w, 64) || !w[0])
        return 0;
    aimp_utf8(name, sizeof name, w);
    for (size_t i = 0; name[i]; i++)
        name[i] = up_a(name[i]);
    for (size_t i = 0; i < sizeof k_skins / sizeof k_skins[0]; i++)
        if (aimp_memcmp(k_skins[i].name, name, aimp_strlen(k_skins[i].name) + 1) == 0)
            g_skin = &k_skins[i];
    if (!g_skin) {
        log_printf("SKIN: AIMP_SKIN=%s no es un personaje conocido; sin personaje fijo", name);
        return 0;
    }
    g_redirect = aimp_env_int(L"AIMP_SKIN_REDIRECT", 1);
    if (!aimp_env_str(L"AIMP_SKIN_DIR", g_dir, MAX_PATH) || !g_dir[0]) {
        wchar_t base[MAX_PATH];
        if (aimp_env_str(L"LOCALAPPDATA", base, MAX_PATH)) {
            aimp_wcscpy(g_dir, MAX_PATH, base);
            aimp_wcscat(g_dir, MAX_PATH, L"\\AI_Multiplayer\\skins");
        }
    }
    size_t l = aimp_wcslen(g_dir);
    while (l && (g_dir[l - 1] == L'\\' || g_dir[l - 1] == L'/'))
        g_dir[--l] = 0;
    if (g_redirect) {
        g_cfw = (CreateFileWFn)hook_iat_name(g_aimp_exe, "KERNEL32.dll", "CreateFileW", (void *)my_cfw);
        g_cfa = (CreateFileAFn)hook_iat_name(g_aimp_exe, "KERNEL32.dll", "CreateFileA", (void *)my_cfa);
        if (!g_cfw || !g_cfa)
            log_printf("SKIN: no se encontró CreateFileW/A en la IAT de AI.exe (W %p, A %p)", (void *)g_cfw, (void *)g_cfa);
        if (!hook_install(&g_hook_integ, "chequeo de integridad (FUN_00774ca0)", (void *)(g_aimp_exe + AIMP_RVA_INTEGRITY), INTEGRITY_PROLOGUE,
                          sizeof INTEGRITY_PROLOGUE, sizeof INTEGRITY_PROLOGUE, (void *)det_integrity, (void **)&g_integ_orig))
            log_printf("SKIN: sin el hook del chequeo de integridad los niveles armados harían cerrar el juego: no se redirige nada");
        if (!g_integ_orig)
            g_redirect = 0;
    }
    char d[MAX_PATH];
    log_printf("SKIN: el avatar es %s (DisplayModel 0x%08x); niveles armados en %s%s", g_skin->name, g_skin->display_guid, aimp_utf8(d, sizeof d, g_dir),
               g_redirect ? "" : " (sin redirigir: solo donde el nivel ya lo trae)");
    return 1;
}

int skin_enabled(void) { return g_skin != NULL; }
const char *skin_name(void) { return g_skin ? g_skin->name : ""; }

const char *skin_level(void)
{
    static char copy[64];
    lock();
    aimp_snprintf(copy, sizeof copy, "%s", g_level);
    unlock();
    return copy;
}

int skin_request(uint8_t *req, uint32_t key, const uint8_t *id8, const float *pos, float yaw, const char **why)
{
    const char *lv = skin_level();
    wchar_t alt[MAX_PATH];
    *why = "";
    if (!g_skin) {
        *why = "sin personaje fijo";
        return 0;
    }
    if (!lv[0]) {
        *why = "no se sabe qué nivel está cargado";
        return 0;
    }
    if (!native(g_skin, lv)) {
        lock();
        int ok = aimp_memcmp(g_chk_level, lv, aimp_strlen(lv) + 1) == 0 && g_chk_ok;
        unlock();
        if (!(g_redirect && ok && cache_path(lv, "WORLD\\COMMANDS.PAK", alt))) {
            *why = "el nivel no lo trae y no hay versión armada que coincida con la instalada";
            return 0;
        }
    }
    aimp_memset(req, 0, 0x130);
    put32(req, 0x00, key);
    put32(req, 0x10, 0x02000100u);
    put32(req, 0x14, fnv(g_skin->anim_set));
    put32(req, 0x18, fnv("HUMANOID"));
    put32(req, 0x20, fnv(g_skin->skeleton));
    put32(req, 0x24, fnv(g_skin->name));
    aimp_memcpy(req + 0x28, id8, 8);
    put32(req, 0x30, 3u); /* CIVILIAN */
    put32(req, 0x34, 2u);
    put32(req, 0x38, 1u);
    put32(req, 0x3C, 0xA21D4E0Bu);
    put32(req, 0x40, 0x5E5739EAu);
    put32(req, 0x44, 0xA6CB83CFu);
    put32(req, 0x4C, 0x33000000u);
    aimp_memcpy(req + 0x50, pos, 12);
    aimp_memcpy(req + 0x60, &yaw, 4);
    aimp_memcpy(req + 0xA4, "CIVILIAN", 9);
    put32(req, 0xF0, key);
    req[0xF4] = 0; /* el parámetro es el DisplayModel */
    put32(req, 0xFC, g_skin->display_guid);
    *why = native(g_skin, lv) ? "el nivel lo trae" : "nivel armado";
    return 1;
}

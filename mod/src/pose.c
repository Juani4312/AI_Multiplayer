/* Pose del esqueleto del otro jugador en el avatar (hallazgo 22; ver pose.h).
 *
 * Lo verificado en estático (work/findings/22-pose-del-avatar.md):
 * - FUN_006a5040 es la actualización por personaje que corre en los threads de trabajo: hace `push 7; mov ecx,esi;
 *   call FUN_00692210` (mundo del modelo de este frame en anim+0x10, matriz 4x4 por filas con la traslación en +0x40),
 *   después las matrices de los adjuntos (FUN_006a2fb0 con la capa 7) y la paleta del skinning desde la pose de modelo
 *   que devuelve FUN_00bba260 sobre *(anim+0x24C).
 * - FUN_00bba260 = hkaPose::getSyncedPoseModelSpace: `call FUN_00bba090` (modelo = padre * local, por los flags de
 *   +0x1C) y `jmp FUN_00bb9b90` (pone +0x28 = 1 y devuelve pose+0x10, el hkArray {datos, cantidad} de la pose de
 *   modelo). hkaPose: +0 esqueleto, +4 pose local, +0x10 pose de modelo. hkQsTransform = 0x30 bytes (t, q, s).
 *   hkaSkeleton: +0xC padres (int16), +0x18 huesos (8 bytes, nombre con el bit 0 de marca), +0x1C cantidad, +0x24 pose
 *   de referencia (local), +0x28 cantidad.
 * - La animación del personaje es Character+0x3F0 (NPC_SetInvisible hace `lea ecx,[esi+0x3f0]`).
 *
 * Qué hace:
 * - hook de FUN_00692210 (thiscall(anim, capa), ret 4): al volver, si la capa es 7 y la animación es la de la jugadora
 *   local, captura la rotación de modelo de 63 huesos por nombre, la traslación de la cadera y el mundo del modelo; si
 *   es la del avatar, le escribe la pose del otro: rotaciones de modelo del otro, largos de hueso propios, cadera a la
 *   altura del otro (escalada por la altura de la cadera en reposo) y todo el cuerpo corrido al mundo del modelo del
 *   otro. Como pasa antes de los adjuntos y del skinning, el engine dibuja esa pose.
 * - en el thread principal: manda la pose propia (AIMP_PKT_POSE, ~500 bytes, AIMP_GHOST_POSE_HZ por segundo), recibe
 *   la del otro e interpola entre las dos que rodean "ahora - retardo" (reloj del otro estimado con el mínimo de
 *   llegada - envío).
 * Los threads de trabajo y el principal comparten la pose capturada y la del avatar con spinlocks cortos.
 */
#include "pose.h"
#include "game.h"
#include "hook.h"
#include "log.h"

#define AIMP_RVA_ANIM_WORLD 0x00292210u /* FUN_00692210 */
#define AIMP_RVA_POSE_SYNC 0x007BA260u  /* FUN_00bba260 */
#define AIMP_RVA_BONE_INDEX 0x002B3100u /* FUN_006b3100: thiscall(anim, nombre, capa) -> índice del hueso o -1, ret 8 */
static const uint8_t ANIM_WORLD_PROLOGUE[9] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x44 };
static const uint8_t POSE_SYNC_CODE[10] = { 0xE8, 0x2B, 0xFE, 0xFF, 0xFF, 0xE9, 0x26, 0xF9, 0xFF, 0xFF };
static const uint8_t BONE_INDEX_PROLOGUE[15] = { 0x83, 0xEC, 0x40, 0x56, 0x6A, 0x40, 0x8D, 0x44, 0x24, 0x08, 0x6A, 0x00, 0x50, 0x8B, 0xF1 };

#define CHR_ANIM 0x3F0
#define ANIM_WORLD 0x10
#define ANIM_POSE7 0x24C
#define HKSKEL_PARENTS 0x0C
#define HKSKEL_BONES 0x18
#define HKSKEL_NBONES 0x1C
#define HKSKEL_REF 0x24
#define HKSKEL_NREF 0x28
#define QS 0x30
#define MAXB 256
#define NAMED 62 /* k_names (abajo): un _Static_assert lo verifica */
#define NFR 8
#define POSE_QK (32767.0f / 0.70710678f)

typedef void(__attribute__((fastcall)) * AnimWorldFn)(void *anim, void *edx, uint32_t layer);
typedef uint32_t(__attribute__((fastcall)) * PoseSyncFn)(void *pose, void *edx);
typedef int(__attribute__((fastcall)) * BoneIndexFn)(void *anim, void *edx, const char *name, int layer);

/* Los huesos del cuerpo tienen los mismos nombres en los esqueletos de la jugadora (FEMALEFP) y de los NPC humanos
 * (FEMALENPC, MALE...): por nombre la pose de uno se pasa al otro. */
static const char *const k_names[] = {
    "Hips", "Pelvis", "Spine", "Spine1", "Spine2", "Spine3", "Neck", "Neck1", "Head", "Head1",
    "LeftUpLeg", "LeftLeg", "LeftFoot", "LeftToeBase", "RightUpLeg", "RightLeg", "RightFoot", "RightToeBase",
    "LeftShoulder", "LeftArm", "LeftArmRoll", "LeftForeArm", "LeftForeArmRoll", "LeftForeArmRoll1", "LeftHand",
    "RightShoulder", "RightArm", "RightArmRoll", "RightForeArm", "RightForeArmRoll", "RightForeArmRoll1", "RightHand",
    "LeftHandIndex1", "LeftHandIndex2", "LeftHandIndex3", "LeftHandMiddle1", "LeftHandMiddle2", "LeftHandMiddle3",
    "LeftHandPinky1", "LeftHandPinky2", "LeftHandPinky3", "LeftHandRing1", "LeftHandRing2", "LeftHandRing3",
    "LeftHandThumb1", "LeftHandThumb2", "LeftHandThumb3",
    "RightHandIndex1", "RightHandIndex2", "RightHandIndex3", "RightHandMiddle1", "RightHandMiddle2", "RightHandMiddle3",
    "RightHandPinky1", "RightHandPinky2", "RightHandPinky3", "RightHandRing1", "RightHandRing2", "RightHandRing3",
    "RightHandThumb1", "RightHandThumb2", "RightHandThumb3",
};
_Static_assert(sizeof k_names / sizeof k_names[0] == NAMED, "NAMED tiene que ser la cantidad de nombres de k_names");

typedef struct {
    float x, y, z, w;
} Q;
typedef struct {
    float t[3];
    Q q;
    float s[3];
} X;

typedef struct {
    uint32_t skel;
    int n, found, hips;
    int16_t par[MAXB];
    int16_t named[NAMED];
    float rest_hips; /* altura de la cadera en la pose de referencia (m) */
    float max_hips;  /* jugadora: la mayor altura de la cadera vista animada (parada); avatar: promedio móvil de la de su
                      * propia animación (la de base es siempre la de parado). Los escriben los threads de trabajo. */
} Skel;

typedef struct {
    uint32_t ts, recv, level;
    float wt[3];
    Q wq;
    int has_hips;
    float hips[3], rest_hips;
    uint8_t has[NAMED];
    Q q[NAMED];
} Frame;

typedef struct {
    int on;
    float wt[3];
    Q wq;
    int has_hips;
    float hips[3], rest_hips;
    uint8_t has[NAMED];
    Q q[NAMED];
} Target;

#pragma pack(push, 1)
typedef struct {
    uint32_t magic;
    uint8_t version;
    uint8_t type; /* AIMP_PKT_POSE */
    uint16_t flags;
    uint32_t seq;
    uint32_t time_ms;
    uint32_t level;
    float wt[3];
    int16_t wq[4];
    int16_t hips[3];   /* mm */
    uint16_t rest_hips; /* mm */
    uint8_t nb;
    uint8_t pflags; /* 1 = con cadera */
    uint16_t pad;
    uint8_t mask[(NAMED + 7) / 8];
    uint8_t idx[NAMED];      /* componente más grande del cuaternión */
    int16_t comp[NAMED][3]; /* las otras tres, x32767/0,7071 */
} PosePkt;
#pragma pack(pop)

static int g_on, g_mirror_cm, g_mirror_face, g_hz = 30, g_delay_ms = 100;
static AimpHook g_hook;
static AnimWorldFn g_orig;
static PoseSyncFn g_sync;
static BoneIndexFn g_bone_index;
static AimpNet *g_net;

/* compartido con los threads de trabajo */
static volatile uint32_t g_local_anim, g_tgt_anim;
static volatile LONG g_lk_snap, g_lk_tgt, g_lk_cap, g_lk_apply;
static Frame g_snap; /* última pose capturada de la jugadora (g_lk_snap) */
static volatile LONG g_snap_seq;
static Target g_tgt; /* pose que se escribe en el avatar (g_lk_tgt) */
static Skel g_skl, g_ska; /* esqueleto de la jugadora (g_lk_cap) y del avatar (g_lk_apply); los arma el thread principal */
static volatile LONG g_n_cap, g_n_apply, g_n_skip;
static uint32_t g_skl_seen, g_ska_seen; /* thread principal: último esqueleto leído de cada uno */
static X g_scr_m[MAXB], g_scr_l[MAXB]; /* g_lk_apply */
static volatile float g_scale_seen;

/* thread principal */
static Frame g_fr[NFR];
static int g_nfr, g_head = -1;
static int32_t g_off;
static int g_off_ok;
static uint32_t g_off_relax, g_last_recv, g_recv_n, g_sent_n, g_seq, g_last_sent_seq, g_last_send_ms, g_last_stat_ms;
static LONG g_mirror_seq;
static int g_driving;
static uint32_t g_level;

static void lock(volatile LONG *l)
{
    for (int i = 0; InterlockedCompareExchange(l, 1, 0); i++)
        if (i > 64)
            SwitchToThread();
}
static void unlock(volatile LONG *l) { InterlockedExchange(l, 0); }

static float p_sqrtf(float x)
{
    float r;
    __asm__("fsqrt" : "=t"(r) : "0"(x));
    return r;
}
static float p_sinf(float x)
{
    float r;
    __asm__("fsin" : "=t"(r) : "0"(x));
    return r;
}
static float p_cosf(float x)
{
    float r;
    __asm__("fcos" : "=t"(r) : "0"(x));
    return r;
}
static float p_fabs(float x) { return x < 0.0f ? -x : x; }
static int p_round(float x) { return (int)(x >= 0.0f ? x + 0.5f : x - 0.5f); }
static int p_finite(float x) { return x == x && x < 1e30f && x > -1e30f; }

/* Producto de Hamilton, conjugado, norma, rotación de un vector, interpolación normalizada. */
static Q q_mul(Q a, Q b)
{
    Q r = { a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z };
    return r;
}
static Q q_conj(Q a)
{
    Q r = { -a.x, -a.y, -a.z, a.w };
    return r;
}
static Q q_norm(Q q)
{
    float l = p_sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (!(l > 1e-6f) || !p_finite(l)) {
        Q id = { 0, 0, 0, 1 };
        return id;
    }
    Q r = { q.x / l, q.y / l, q.z / l, q.w / l };
    return r;
}
static void q_rot(Q q, const float *v, float *o) /* o = q v q* */
{
    float tx = 2 * (q.y * v[2] - q.z * v[1]), ty = 2 * (q.z * v[0] - q.x * v[2]), tz = 2 * (q.x * v[1] - q.y * v[0]);
    o[0] = v[0] + q.w * tx + (q.y * tz - q.z * ty);
    o[1] = v[1] + q.w * ty + (q.z * tx - q.x * tz);
    o[2] = v[2] + q.w * tz + (q.x * ty - q.y * tx);
}
static Q q_nlerp(Q a, Q b, float t)
{
    if (a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0.0f) {
        b.x = -b.x;
        b.y = -b.y;
        b.z = -b.z;
        b.w = -b.w;
    }
    Q r = { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t };
    return q_norm(r);
}
/* Matriz 4x4 por filas (filas 0..2 = ejes del modelo en el mundo): en columnas, R[f][c] = a[c*4 + f]. */
static Q q_from_rows(const float *a)
{
    float m00 = a[0], m01 = a[4], m02 = a[8], m10 = a[1], m11 = a[5], m12 = a[9], m20 = a[2], m21 = a[6], m22 = a[10];
    float tr = m00 + m11 + m22, s;
    Q q;
    if (tr > 0.0f) {
        s = p_sqrtf(tr + 1.0f) * 2.0f;
        q.x = (m21 - m12) / s;
        q.y = (m02 - m20) / s;
        q.z = (m10 - m01) / s;
        q.w = 0.25f * s;
    } else if (m00 > m11 && m00 > m22) {
        s = p_sqrtf(1.0f + m00 - m11 - m22) * 2.0f;
        q.x = 0.25f * s;
        q.y = (m01 + m10) / s;
        q.z = (m02 + m20) / s;
        q.w = (m21 - m12) / s;
    } else if (m11 > m22) {
        s = p_sqrtf(1.0f + m11 - m00 - m22) * 2.0f;
        q.x = (m01 + m10) / s;
        q.y = 0.25f * s;
        q.z = (m12 + m21) / s;
        q.w = (m02 - m20) / s;
    } else {
        s = p_sqrtf(1.0f + m22 - m00 - m11) * 2.0f;
        q.x = (m02 + m20) / s;
        q.y = (m12 + m21) / s;
        q.z = 0.25f * s;
        q.w = (m10 - m01) / s;
    }
    return q_norm(q);
}

static void enc_q(Q q, uint8_t *ix, int16_t *c)
{
    float v[4] = { q.x, q.y, q.z, q.w };
    int m = 0;
    for (int i = 1; i < 4; i++)
        if (p_fabs(v[i]) > p_fabs(v[m]))
            m = i;
    float sg = v[m] < 0.0f ? -1.0f : 1.0f;
    for (int i = 0, k = 0; i < 4; i++) {
        if (i == m)
            continue;
        int x = p_round(v[i] * sg * POSE_QK);
        c[k++] = (int16_t)(x > 32767 ? 32767 : x < -32767 ? -32767 : x);
    }
    *ix = (uint8_t)m;
}
static Q dec_q(uint8_t ix, const int16_t *c)
{
    float v[4], sum = 0.0f;
    for (int i = 0, k = 0; i < 4; i++) {
        if (i == (ix & 3))
            continue;
        v[i] = (float)c[k++] / POSE_QK;
        sum += v[i] * v[i];
    }
    v[ix & 3] = p_sqrtf(sum < 1.0f ? 1.0f - sum : 0.0f);
    Q q = { v[0], v[1], v[2], v[3] };
    return q_norm(q);
}

static int name_eq(const char *a, const char *b)
{
    for (;; a++, b++) {
        char x = *a, y = *b;
        if (x >= 'A' && x <= 'Z')
            x += 32;
        if (y >= 'A' && y <= 'Z')
            y += 32;
        if (x != y)
            return 0;
        if (!x)
            return 1;
    }
}

/* Lee el esqueleto (con lecturas seguras: corre una vez por esqueleto). */
static int read_skel(uint32_t skel, Skel *s)
{
    uint32_t n = 0, par = 0, bones = 0;
    aimp_memset(s, 0, sizeof *s);
    s->skel = skel;
    s->hips = -1;
    for (int k = 0; k < NAMED; k++)
        s->named[k] = -1;
    if (!skel || !mem_u32(skel + HKSKEL_NBONES, &n) || !n || n > MAXB || !mem_u32(skel + HKSKEL_PARENTS, &par) ||
        !mem_read(par, s->par, n * 2))
        return 0;
    s->n = (int)n;
    if (mem_u32(skel + HKSKEL_BONES, &bones) && bones)
        for (uint32_t i = 0; i < n; i++) {
            uint32_t np = 0;
            char nm[48];
            if (!mem_u32(bones + i * 8, &np) || !(np & ~1u) || !mem_cstr(np & ~1u, nm, sizeof nm))
                continue;
            for (int k = 0; k < NAMED; k++)
                if (s->named[k] < 0 && name_eq(nm, k_names[k])) {
                    s->named[k] = (int16_t)i;
                    s->found++;
                    break;
                }
        }
    return 1;
}

/* Cadera (el hueso "Hips" o la primera raíz) y su altura en la pose de referencia. */
static void skel_hips(Skel *s)
{
    uint32_t skel = s->skel, n = (uint32_t)s->n;
    s->hips = s->named[0];
    for (int i = 0; s->hips < 0 && i < s->n; i++)
        if (s->par[i] < 0)
            s->hips = i;
    /* altura de la cadera en la pose de referencia: la cadena de transformaciones locales desde la raíz */
    uint32_t ref = 0, nref = 0;
    if (s->hips >= 0 && mem_u32(skel + HKSKEL_REF, &ref) && ref && mem_u32(skel + HKSKEL_NREF, &nref) && nref == n) {
        int chain[MAXB], cn = 0;
        for (int i = s->hips; i >= 0 && cn < MAXB; i = s->par[i] < i ? s->par[i] : -1)
            chain[cn++] = i;
        float t[3] = { 0, 0, 0 };
        Q q = { 0, 0, 0, 1 };
        int ok = 1;
        for (int k = cn - 1; k >= 0 && ok; k--) {
            float b[8], o[3];
            if (!mem_read(ref + (uint32_t)chain[k] * QS, b, sizeof b)) {
                ok = 0;
                break;
            }
            q_rot(q, b, o);
            t[0] += o[0];
            t[1] += o[1];
            t[2] += o[2];
            Q lq = { b[4], b[5], b[6], b[7] };
            q = q_mul(q, lq);
        }
        if (ok && t[1] > 0.1f && t[1] < 5.0f)
            s->rest_hips = t[1];
    }
}

/* Pose de modelo sincronizada de la capa 7: datos y cantidad (0 si no hay). Solo en el hook (el engine acaba de usar
 * la animación). */
static uint32_t synced_pose(uint32_t anim, uint32_t *skel, int *n)
{
    uint32_t pose = *(volatile uint32_t *)(anim + ANIM_POSE7);
    if (pose < 0x10000u)
        return 0;
    *skel = *(volatile uint32_t *)pose;
    uint32_t hdr = g_sync((void *)pose, NULL);
    if (!hdr || !*skel)
        return 0;
    *n = *(volatile int *)(hdr + 4);
    return *(volatile uint32_t *)hdr;
}

static void read_world(uint32_t anim, Q *q, float *t)
{
    float a[16];
    aimp_memcpy(a, (const void *)(anim + ANIM_WORLD), sizeof a);
    *q = q_from_rows(a);
    t[0] = a[12];
    t[1] = a[13];
    t[2] = a[14];
}

static void capture(uint32_t anim)
{
    lock(&g_lk_cap);
    uint32_t skel = 0;
    int n = 0;
    uint32_t arr = synced_pose(anim, &skel, &n);
    if (!arr || skel != g_skl.skel || !g_skl.n || n != g_skl.n || !g_skl.found) {
        unlock(&g_lk_cap);
        InterlockedIncrement(&g_n_skip);
        return;
    }
    static Frame f;
    aimp_memset(&f, 0, sizeof f);
    f.ts = GetTickCount();
    read_world(anim, &f.wq, f.wt);
    for (int k = 0; k < NAMED; k++) {
        int i = g_skl.named[k];
        if (i < 0)
            continue;
        const float *b = (const float *)(arr + (uint32_t)i * QS + 0x10);
        Q q = { b[0], b[1], b[2], b[3] };
        f.q[k] = q_norm(q);
        f.has[k] = 1;
    }
    if (g_skl.hips >= 0) {
        const float *b = (const float *)(arr + (uint32_t)g_skl.hips * QS);
        if (p_finite(b[0]) && p_finite(b[1]) && p_finite(b[2])) {
            f.hips[0] = b[0];
            f.hips[1] = b[1];
            f.hips[2] = b[2];
            f.has_hips = 1;
        }
    }
    if (f.has_hips && f.hips[1] > g_skl.max_hips && f.hips[1] < 3.0f)
        g_skl.max_hips = f.hips[1];
    /* altura de la cadera parada: la de la pose de referencia, o si el esqueleto no la trae (los del juego), la mayor
     * que se vio animada (parada es la más alta) */
    f.rest_hips = g_skl.rest_hips > 0.1f ? g_skl.rest_hips : g_skl.max_hips;
    lock(&g_lk_snap);
    g_snap = f;
    InterlockedIncrement(&g_snap_seq);
    unlock(&g_lk_snap);
    unlock(&g_lk_cap);
    InterlockedIncrement(&g_n_cap);
}

static void apply(uint32_t anim)
{
    lock(&g_lk_apply);
    uint32_t skel = 0;
    int n = 0;
    uint32_t arr = synced_pose(anim, &skel, &n);
    static Target t;
    lock(&g_lk_tgt);
    t = g_tgt;
    unlock(&g_lk_tgt);
    if (!arr || !t.on || skel != g_ska.skel || !g_ska.n || n != g_ska.n || !g_ska.found) {
        unlock(&g_lk_apply);
        InterlockedIncrement(&g_n_skip);
        return;
    }
    X *M = g_scr_m, *L = g_scr_l;
    for (int i = 0; i < n; i++) {
        const float *b = (const float *)(arr + (uint32_t)i * QS);
        M[i].t[0] = b[0];
        M[i].t[1] = b[1];
        M[i].t[2] = b[2];
        M[i].q.x = b[4];
        M[i].q.y = b[5];
        M[i].q.z = b[6];
        M[i].q.w = b[7];
        M[i].s[0] = b[8];
        M[i].s[1] = b[9];
        M[i].s[2] = b[10];
    }
    /* local = (modelo del padre)^-1 * modelo: así se conservan los largos de los huesos propios */
    for (int i = 0; i < n; i++) {
        int p = g_ska.par[i];
        if (p < 0 || p >= i) {
            L[i] = M[i];
            continue;
        }
        Q ci = q_conj(M[p].q);
        float d[3] = { M[i].t[0] - M[p].t[0], M[i].t[1] - M[p].t[1], M[i].t[2] - M[p].t[2] }, lt[3];
        q_rot(ci, d, lt);
        for (int k = 0; k < 3; k++) {
            float ps = p_fabs(M[p].s[k]) > 1e-6f ? M[p].s[k] : 1.0f;
            L[i].t[k] = lt[k] / ps;
            L[i].s[k] = M[i].s[k] / ps;
        }
        L[i].q = q_mul(ci, M[i].q);
    }
    /* recomponer de la raíz hacia afuera con las rotaciones de modelo del otro */
    static int16_t own_of[MAXB];
    static Q tq[MAXB];
    for (int i = 0; i < n; i++)
        own_of[i] = -1;
    for (int k = 0; k < NAMED; k++) {
        int i = g_ska.named[k];
        if (i >= 0 && t.has[k]) {
            own_of[i] = (int16_t)k;
            tq[i] = t.q[k];
        }
    }
    if (g_ska.hips >= 0 && g_ska.hips < n && M[g_ska.hips].t[1] > 0.3f && M[g_ska.hips].t[1] < 3.0f) {
        /* su propia animación (parado), antes de pisarla: promedio móvil. Corrida 210: el máximo de un hombre daba
         * 1,33 m (un valor de cuando apareció); el promedio no se queda con un pico. */
        float h = M[g_ska.hips].t[1];
        g_ska.max_hips = g_ska.max_hips > 0.3f ? g_ska.max_hips + (h - g_ska.max_hips) * 0.02f : h;
    }
    float own = g_ska.rest_hips > 0.1f ? g_ska.rest_hips : g_ska.max_hips, scale = 1.0f;
    if (own > 0.3f && t.rest_hips > 0.3f) {
        scale = own / t.rest_hips;
        if (scale < 0.85f || scale > 1.15f) /* algo raro (avatar acostado, jugadora en una animación): sin escala */
            scale = 1.0f;
    }
    g_scale_seen = scale;
    for (int i = 0; i < n; i++) {
        int p = g_ska.par[i];
        X m = L[i];
        if (p >= 0 && p < i) {
            const X *P = &L[p]; /* ya recompuesto */
            float st[3] = { P->s[0] * m.t[0], P->s[1] * m.t[1], P->s[2] * m.t[2] }, o[3];
            q_rot(P->q, st, o);
            for (int k = 0; k < 3; k++) {
                m.t[k] = P->t[k] + o[k];
                m.s[k] = P->s[k] * m.s[k];
            }
            m.q = q_mul(P->q, m.q);
        }
        if (own_of[i] >= 0)
            m.q = tq[i];
        if (t.has_hips && i == g_ska.hips) {
            m.t[0] = t.hips[0] * scale;
            m.t[1] = t.hips[1] * scale;
            m.t[2] = t.hips[2] * scale;
        }
        L[i] = m;
    }
    /* el cuerpo se dibuja en el mundo del modelo del otro: M' = conj(qw) qs M, t' = conj(qw) (ts - tw) */
    Q qw;
    float tw[3];
    read_world(anim, &qw, tw);
    Q cw = q_conj(qw), qc = q_norm(q_mul(cw, t.wq));
    float dt[3] = { t.wt[0] - tw[0], t.wt[1] - tw[1], t.wt[2] - tw[2] }, tc[3];
    q_rot(cw, dt, tc);
    for (int i = 0; i < n; i++) {
        float o[3];
        q_rot(qc, L[i].t, o);
        Q q = q_norm(q_mul(qc, L[i].q));
        if (!p_finite(o[0] + o[1] + o[2] + q.x + q.y + q.z + q.w))
            continue;
        float *b = (float *)(arr + (uint32_t)i * QS);
        b[0] = o[0] + tc[0];
        b[1] = o[1] + tc[1];
        b[2] = o[2] + tc[2];
        b[4] = q.x;
        b[5] = q.y;
        b[6] = q.z;
        b[7] = q.w;
    }
    unlock(&g_lk_apply);
    InterlockedIncrement(&g_n_apply);
}

static void __attribute__((fastcall)) hk_anim_world(void *anim, void *edx, uint32_t layer)
{
    g_orig(anim, edx, layer);
    uint32_t a = (uint32_t)anim;
    if (layer != 7 || !a)
        return;
    if (a == g_local_anim)
        capture(a);
    else if (a == g_tgt_anim)
        apply(a);
}

/* ---- red (thread principal) ---- */

static void push_frame(const Frame *f)
{
    g_head = (g_head + 1) % NFR;
    g_fr[g_head] = *f;
    if (g_nfr < NFR)
        g_nfr++;
    int32_t off = (int32_t)(f->recv - f->ts);
    if (!g_off_ok || off < g_off) {
        g_off = off;
        g_off_ok = 1;
        g_off_relax = f->recv;
    } else if (f->recv - g_off_relax > 500) { /* los relojes se corren o hubo un paquete rápido suelto */
        g_off += 2;
        g_off_relax = f->recv;
    }
    g_last_recv = f->recv;
}

static void pose_rx(void *ctx, const uint8_t *p, int len, int64_t now)
{
    (void)ctx;
    (void)now;
    const PosePkt *k = (const PosePkt *)p;
    if (len < (int)sizeof *k || k->nb != NAMED || g_mirror_cm) /* en el espejo de prueba el avatar muestra la pose propia */
        return;
    static Frame f;
    aimp_memset(&f, 0, sizeof f);
    f.ts = k->time_ms;
    f.recv = GetTickCount();
    f.level = k->level;
    for (int i = 0; i < 3; i++)
        f.wt[i] = k->wt[i];
    Q wq = { k->wq[0] / 32767.0f, k->wq[1] / 32767.0f, k->wq[2] / 32767.0f, k->wq[3] / 32767.0f };
    f.wq = q_norm(wq);
    f.has_hips = k->pflags & 1;
    for (int i = 0; i < 3; i++)
        f.hips[i] = k->hips[i] / 1000.0f;
    f.rest_hips = k->rest_hips / 1000.0f;
    for (int i = 0; i < NAMED; i++)
        if (k->mask[i >> 3] & (1u << (i & 7))) {
            f.has[i] = 1;
            f.q[i] = dec_q(k->idx[i], k->comp[i]);
        }
    if (!p_finite(f.wt[0] + f.wt[1] + f.wt[2]))
        return;
    if (f.level != g_level) /* el otro está en otro nivel (o cargando) */
        return;
    push_frame(&f);
    g_recv_n++;
}

static void send_local(const Frame *f)
{
    if (!g_net)
        return;
    static PosePkt k;
    aimp_memset(&k, 0, sizeof k);
    k.magic = AIMP_NET_MAGIC;
    k.version = AIMP_NET_VERSION;
    k.type = AIMP_PKT_POSE;
    k.seq = ++g_seq;
    k.time_ms = f->ts;
    k.level = g_level;
    for (int i = 0; i < 3; i++)
        k.wt[i] = f->wt[i];
    k.wq[0] = (int16_t)p_round(f->wq.x * 32767.0f);
    k.wq[1] = (int16_t)p_round(f->wq.y * 32767.0f);
    k.wq[2] = (int16_t)p_round(f->wq.z * 32767.0f);
    k.wq[3] = (int16_t)p_round(f->wq.w * 32767.0f);
    if (f->has_hips) {
        k.pflags |= 1;
        for (int i = 0; i < 3; i++) {
            int mm = p_round(f->hips[i] * 1000.0f);
            k.hips[i] = (int16_t)(mm > 32767 ? 32767 : mm < -32767 ? -32767 : mm);
        }
    }
    int rh = p_round(f->rest_hips * 1000.0f);
    k.rest_hips = (uint16_t)(rh < 0 ? 0 : rh > 65535 ? 65535 : rh);
    k.nb = NAMED;
    for (int i = 0; i < NAMED; i++)
        if (f->has[i]) {
            k.mask[i >> 3] |= (uint8_t)(1u << (i & 7));
            enc_q(f->q[i], &k.idx[i], k.comp[i]);
        }
    if (net_send_raw(g_net, &k, (int)sizeof k))
        g_sent_n++;
}

/* Pose del avatar para "ahora - retardo": interpolada entre las dos recibidas que lo rodean. */
static int build_target(uint32_t now_ms, Target *t)
{
    if (!g_nfr)
        return 0;
    uint32_t rts = now_ms - (uint32_t)g_off - (uint32_t)g_delay_ms;
    const Frame *newer = NULL, *older = NULL;
    for (int k = 0; k < g_nfr; k++) {
        const Frame *f = &g_fr[(g_head - k + NFR) % NFR];
        if ((int32_t)(f->ts - rts) > 0)
            newer = f;
        else {
            older = f;
            break;
        }
    }
    if (!older)
        older = newer;
    if (!newer)
        newer = older;
    float a = 1.0f;
    if (newer != older) {
        float span = (float)(int32_t)(newer->ts - older->ts);
        a = span > 0.0f ? (float)(int32_t)(rts - older->ts) / span : 1.0f;
        if (a < 0.0f)
            a = 0.0f;
        if (a > 1.0f)
            a = 1.0f;
    }
    aimp_memset(t, 0, sizeof *t);
    t->on = 1;
    for (int i = 0; i < 3; i++) {
        t->wt[i] = older->wt[i] + (newer->wt[i] - older->wt[i]) * a;
        t->hips[i] = older->hips[i] + (newer->hips[i] - older->hips[i]) * a;
    }
    t->wq = q_nlerp(older->wq, newer->wq, a);
    t->has_hips = newer->has_hips && older->has_hips;
    t->rest_hips = newer->rest_hips;
    for (int k = 0; k < NAMED; k++) {
        if (!newer->has[k])
            continue;
        t->has[k] = 1;
        t->q[k] = older->has[k] ? q_nlerp(older->q[k], newer->q[k], a) : newer->q[k];
    }
    return 1;
}

static void log_skel(const char *who, const Skel *s);

/* Thread principal: si cambió el esqueleto de la animación, lo lee y arma la tabla nombre -> índice. Los esqueletos
 * del juego vienen sin nombres (corrida 206: 69 huesos, 0 nombres): entonces se le pregunta al juego por cada nombre
 * (FUN_006b3100, como hacen sus propios adjuntos), que los busca en el recurso de la animación. */
static void skel_update(uint32_t anim, uint32_t *seen, Skel *dst, volatile LONG *lk, const char *who)
{
    uint32_t pose = 0, skel = 0;
    if (!anim || !mem_u32(anim + ANIM_POSE7, &pose) || pose < 0x10000u || !mem_u32(pose, &skel) || !skel || skel == *seen)
        return;
    *seen = skel;
    static Skel s;
    if (!read_skel(skel, &s)) {
        log_printf("POSE: esqueleto %s 0x%08x ilegible", who, skel);
        return;
    }
    int by_game = 0;
    if (!s.found && g_bone_index)
        for (int k = 0; k < NAMED; k++) {
            int i = g_bone_index((void *)anim, NULL, k_names[k], 7);
            if (i >= 0 && i < s.n) {
                s.named[k] = (int16_t)i;
                s.found++;
                by_game = 1;
            }
        }
    skel_hips(&s);
    lock(lk);
    *dst = s;
    unlock(lk);
    log_skel(by_game ? (dst == &g_skl ? "de la jugadora (nombres del juego)" : "del avatar (nombres del juego)") : who, &s);
}

static void log_skel(const char *who, const Skel *s)
{
    char miss[200];
    size_t ml = 0;
    miss[0] = 0;
    for (int k = 0; k < NAMED && ml + 20 < sizeof miss; k++)
        if (s->named[k] < 0) {
            aimp_snprintf(miss + ml, sizeof miss - ml, "%s%s", ml ? "," : "", k_names[k]);
            while (miss[ml])
                ml++;
        }
    log_printf("POSE: esqueleto %s 0x%08x: %d huesos, %d de %d por nombre, cadera #%d a %.2f m en reposo%s%s", who, s->skel, s->n,
               s->found, NAMED, s->hips, (double)s->rest_hips, ml ? "; faltan: " : "", miss);
}

int pose_install(AimpNet *net)
{
    g_on = aimp_env_int(L"AIMP_GHOST_POSE", 1);
    g_mirror_cm = aimp_env_int(L"AIMP_GHOST_POSE_MIRROR", 0);
    g_mirror_face = aimp_env_int(L"AIMP_GHOST_POSE_MIRROR_FACE", 0);
    g_hz = aimp_env_int(L"AIMP_GHOST_POSE_HZ", 30);
    g_delay_ms = aimp_env_int(L"AIMP_GHOST_POSE_DELAY_MS", 100);
    if (g_hz < 1)
        g_hz = 1;
    if (g_delay_ms < 0)
        g_delay_ms = 0;
    if (!g_on || !aimp_env_int(L"AIMP_GHOST", 0)) {
        g_on = 0;
        return 0;
    }
    g_net = net;
    uint8_t *code = (uint8_t *)(g_aimp_exe + AIMP_RVA_POSE_SYNC);
    if (aimp_code_cmp(code, POSE_SYNC_CODE, sizeof POSE_SYNC_CODE) != 0) {
        log_printf("POSE: FUN_00bba260 (pose de modelo sincronizada) no tiene los bytes esperados; sin pose del avatar");
        g_on = 0;
        return 0;
    }
    g_sync = (PoseSyncFn)code;
    uint8_t *bi = (uint8_t *)(g_aimp_exe + AIMP_RVA_BONE_INDEX);
    if (aimp_code_cmp(bi, BONE_INDEX_PROLOGUE, sizeof BONE_INDEX_PROLOGUE) == 0)
        g_bone_index = (BoneIndexFn)bi;
    else
        log_printf("POSE: FUN_006b3100 (hueso por nombre) no tiene los bytes esperados; solo nombres del esqueleto");
    if (!hook_install(&g_hook, "mundo de la animación (FUN_00692210)", (void *)(g_aimp_exe + AIMP_RVA_ANIM_WORLD), ANIM_WORLD_PROLOGUE,
                      sizeof ANIM_WORLD_PROLOGUE, sizeof ANIM_WORLD_PROLOGUE, (void *)hk_anim_world, (void **)&g_orig)) {
        g_on = 0;
        return 0;
    }
    if (net && net->mode) {
        net->pose_rx = pose_rx;
        net->pose_ctx = NULL;
    }
    log_printf("POSE: activa (%d por segundo, retardo %d ms%s%d cm)", g_hz, g_delay_ms, g_mirror_cm ? "; espejo de prueba a " : "",
               g_mirror_cm);
    return 1;
}

int pose_driving(void) { return g_driving; }

void pose_frame(int64_t now, uint32_t level, uint32_t player, uint32_t avatar, int suspend)
{
    (void)now;
    if (!g_on)
        return;
    uint32_t ms = GetTickCount();
    if (level != g_level) { /* nivel nuevo: lo recibido es de otro lugar */
        g_level = level;
        g_nfr = 0;
        g_head = -1;
    }
    int peer = g_net && g_net->mode && g_net->have_peer;
    if (player && (peer || g_mirror_cm))
        skel_update(player + CHR_ANIM, &g_skl_seen, &g_skl, &g_lk_cap, "de la jugadora");
    g_local_anim = player && (peer || g_mirror_cm) ? player + CHR_ANIM : 0;
    /* pose propia: a la red y, en el espejo, a la cola de recibidas */
    LONG sq = g_snap_seq;
    if (player && sq != g_mirror_seq) {
        static Frame f;
        lock(&g_lk_snap);
        f = g_snap;
        unlock(&g_lk_snap);
        if (peer && ms - g_last_send_ms >= 1000u / (uint32_t)g_hz && (uint32_t)sq != g_last_sent_seq) {
            send_local(&f);
            g_last_send_ms = ms;
            g_last_sent_seq = (uint32_t)sq;
        }
        if (g_mirror_cm) {
            float yaw = 0.0f, d = (float)g_mirror_cm / 100.0f;
            mem_f32(player + CHR_YAW, &yaw);
            f.wt[0] += d * p_sinf(yaw);
            f.wt[2] += d * p_cosf(yaw);
            if (g_mirror_face) { /* AIMP_GHOST_POSE_MIRROR_FACE=1: girada 180 grados, mirando a la jugadora */
                Q y180 = { 0.0f, 1.0f, 0.0f, 0.0f };
                f.wq = q_norm(q_mul(y180, f.wq));
            }
            f.recv = f.ts;
            f.level = level;
            push_frame(&f);
            g_mirror_seq = sq;
        }
    }
    /* pose del avatar */
    int fresh = g_nfr && ms - g_last_recv < 500u;
    static Target t;
    if (avatar)
        skel_update(avatar + CHR_ANIM, &g_ska_seen, &g_ska, &g_lk_apply, "del avatar");
    int drive = avatar && !suspend && fresh && build_target(ms, &t);
    if (drive) {
        lock(&g_lk_tgt);
        g_tgt = t;
        unlock(&g_lk_tgt);
        g_tgt_anim = avatar + CHR_ANIM;
    } else {
        g_tgt_anim = 0;
    }
    if (drive != g_driving) {
        log_printf("POSE: el avatar 0x%08x %s", avatar,
                   drive ? "muestra la pose del otro" : suspend ? "deja la pose del otro (caído)" : avatar ? "deja la pose del otro (no llegan poses)" : "ya no está");
        g_driving = drive;
    }
    if (ms - g_last_stat_ms >= 10000u) {
        if (g_last_stat_ms && (g_n_cap || g_n_apply || g_recv_n || g_sent_n))
            log_printf("POSE: en 10 s: %ld capturas, %u mandadas, %u recibidas, %ld aplicadas, %ld salteadas; reloj del otro %+d ms; "
                       "cadera parada: jugadora %.2f m, avatar %.2f m (escala %.2f)",
                       (long)InterlockedExchange(&g_n_cap, 0), g_sent_n, g_recv_n, (long)InterlockedExchange(&g_n_apply, 0),
                       (long)InterlockedExchange(&g_n_skip, 0), (int)g_off, (double)g_skl.max_hips, (double)g_ska.max_hips,
                       (double)g_scale_seen);
        g_sent_n = g_recv_n = 0;
        g_last_stat_ms = ms;
    }
}

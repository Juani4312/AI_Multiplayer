/* test_pose: pose.c (pose del esqueleto del otro en el avatar) contra esqueletos y poses armados en memoria.
 * Incluye pose.c para llegar a sus funciones internas (read_skel, capture, apply, codificación). Se corre con wine
 * (run_tests.sh). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/pose.c"

uintptr_t g_aimp_exe;
DWORD g_aimp_main_tid;
static int g_fail;

#define CHECK(cond, ...)                \
    do {                                \
        if (cond) {                     \
            printf("  ok    ");         \
        } else {                        \
            printf("  FALLA ");         \
            g_fail++;                   \
        }                               \
        printf(__VA_ARGS__);            \
        printf("\n");                   \
    } while (0)

static uint32_t __attribute__((fastcall)) fake_sync(void *pose, void *edx)
{
    (void)edx;
    return (uint32_t)pose + 0x10;
}

typedef struct {
    int n;
    const char *names[8];
    int16_t par[8];
    float len[8][3]; /* traslación local de referencia */
} Def;

typedef struct {
    uint8_t *skel, *pose, *anim;
    float *model; /* n hkQsTransform */
} Body;

static Q qaxis(float ax, float ay, float az, float ang)
{
    float s = sinf(ang / 2), l = sqrtf(ax * ax + ay * ay + az * az);
    Q q = { ax / l * s, ay / l * s, az / l * s, cosf(ang / 2) };
    return q;
}

static void set_world(Body *b, float yaw, float tx, float ty, float tz)
{
    /* filas: eje X, eje Y, eje Z del modelo en el mundo; fila 3 = traslación */
    float c = cosf(yaw), s = sinf(yaw);
    float m[16] = { c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0, tx, ty, tz, 1 };
    memcpy(b->anim + ANIM_WORLD, m, sizeof m);
}

/* esqueleto + pose de modelo a partir de rotaciones locales */
static void make_body(Body *b, const Def *d, const Q *local)
{
    b->skel = calloc(1, 0x40);
    int16_t *par = calloc(8, 2);
    memcpy(par, d->par, sizeof d->par);
    uint32_t *bones = calloc(8, 8);
    float *ref = _aligned_malloc(8 * QS, 16);
    memset(ref, 0, 8 * QS);
    for (int i = 0; i < d->n; i++) {
        /* el nombre con el bit 0 de marca, como hkStringPtr */
        bones[i * 2] = d->names[i] ? (uint32_t)d->names[i] | 1u : 0;
        float *r = ref + i * 12;
        r[0] = d->len[i][0];
        r[1] = d->len[i][1];
        r[2] = d->len[i][2];
        r[7] = 1;
        r[8] = r[9] = r[10] = 1;
    }
    *(uint32_t *)(b->skel + HKSKEL_PARENTS) = (uint32_t)par;
    *(uint32_t *)(b->skel + HKSKEL_BONES) = (uint32_t)bones;
    *(uint32_t *)(b->skel + HKSKEL_NBONES) = (uint32_t)d->n;
    *(uint32_t *)(b->skel + HKSKEL_REF) = (uint32_t)ref;
    *(uint32_t *)(b->skel + HKSKEL_NREF) = (uint32_t)d->n;
    b->model = _aligned_malloc(8 * QS, 16);
    memset(b->model, 0, 8 * QS);
    b->pose = calloc(1, 0x40);
    *(uint32_t *)(b->pose + 0) = (uint32_t)b->skel;
    *(uint32_t *)(b->pose + 0x10) = (uint32_t)b->model;
    *(uint32_t *)(b->pose + 0x14) = (uint32_t)d->n;
    b->anim = calloc(1, 0x400);
    *(uint32_t *)(b->anim + ANIM_POSE7) = (uint32_t)b->pose;
    set_world(b, 0, 0, 0, 0);
    /* modelo = padre * local */
    Q mq[8];
    float mt[8][3];
    for (int i = 0; i < d->n; i++) {
        int p = d->par[i];
        if (p < 0) {
            mq[i] = local[i];
            memcpy(mt[i], d->len[i], 12);
        } else {
            mq[i] = q_mul(mq[p], local[i]);
            float o[3];
            q_rot(mq[p], d->len[i], o);
            for (int k = 0; k < 3; k++)
                mt[i][k] = mt[p][k] + o[k];
        }
        float *m = b->model + i * 12;
        m[0] = mt[i][0];
        m[1] = mt[i][1];
        m[2] = mt[i][2];
        m[4] = mq[i].x;
        m[5] = mq[i].y;
        m[6] = mq[i].z;
        m[7] = mq[i].w;
        m[8] = m[9] = m[10] = 1;
    }
}

static float qdist(Q a, Q b)
{
    float d = fabsf(a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w);
    return 1.0f - (d > 1 ? 1 : d);
}
static Q model_q(const Body *b, int i)
{
    const float *m = b->model + i * 12;
    Q q = { m[4], m[5], m[6], m[7] };
    return q;
}
static float dist3(const float *a, const float *b)
{
    float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return sqrtf(x * x + y * y + z * z);
}

int main(void)
{
    g_sync = fake_sync;
    printf("== codificación de cuaterniones\n");
    float worst = 0;
    srand(7);
    for (int i = 0; i < 2000; i++) {
        Q q = { (float)rand() / RAND_MAX - 0.5f, (float)rand() / RAND_MAX - 0.5f, (float)rand() / RAND_MAX - 0.5f,
                (float)rand() / RAND_MAX - 0.5f };
        q = q_norm(q);
        uint8_t ix;
        int16_t c[3];
        enc_q(q, &ix, c);
        float e = qdist(q, dec_q(ix, c));
        if (e > worst)
            worst = e;
    }
    CHECK(worst < 1e-6f, "2000 cuaterniones al azar: peor 1-|q.q'| = %g", (double)worst);

    printf("== matriz del mundo -> cuaternión\n");
    Body w;
    Def d0 = { 1, { "Hips" }, { -1 }, { { 0, 1, 0 } } };
    Q id = { 0, 0, 0, 1 };
    make_body(&w, &d0, &id);
    set_world(&w, 0.7f, 1, 2, 3);
    Q wq;
    float wt[3];
    read_world((uint32_t)w.anim, &wq, wt);
    float ex[3] = { 0, 0, 1 }, o[3];
    q_rot(wq, ex, o); /* el eje Z del modelo tiene que quedar en la fila 2 */
    CHECK(fabsf(o[0] - sinf(0.7f)) < 1e-5f && fabsf(o[2] - cosf(0.7f)) < 1e-5f && wt[2] == 3,
          "yaw 0,7: Z del modelo -> (%.4f, %.4f, %.4f), traslación (%g, %g, %g)", o[0], o[1], o[2], wt[0], wt[1], wt[2]);

    printf("== esqueletos: la jugadora (FP) y el avatar (otro orden, otros largos, huesos sin nombre)\n");
    static const char n_hips[] = "Hips", n_spine[] = "Spine", n_head[] = "Head", n_leg[] = "LeftUpLeg", n_knee[] = "LeftLeg",
                      n_empty[] = "", n_cam[] = "Camera_FP", n_twist[] = "Spine_twist";
    Def fp = { 6,
               { n_hips, n_spine, n_head, n_leg, n_knee, n_cam },
               { -1, 0, 1, 0, 3, 2 },
               { { 0, 0.95f, 0 }, { 0, 0.15f, 0 }, { 0, 0.5f, 0 }, { 0.1f, -0.05f, 0 }, { 0, -0.45f, 0 }, { 0, 0.1f, 0.1f } } };
    /* el avatar: un hueso sin nombre (NULL), uno con nombre vacío y uno de más entre la columna y la cabeza */
    Def npc = { 8,
                { n_hips, n_leg, n_knee, n_spine, n_twist, n_head, NULL, n_empty },
                { -1, 0, 1, 0, 3, 4, 0, 5 },
                { { 0, 1.0f, 0 }, { 0.12f, -0.06f, 0 }, { 0, -0.5f, 0 }, { 0, 0.18f, 0 }, { 0, 0.1f, 0 }, { 0, 0.45f, 0 },
                  { 0, 0, 0.1f }, { 0, 0.05f, 0 } } };
    Q lfp[6] = { qaxis(0, 1, 0, 0.3f), qaxis(1, 0, 0, 0.2f), qaxis(0, 0, 1, -0.4f), qaxis(1, 0, 0, -0.9f), qaxis(1, 0, 0, 1.1f),
                 qaxis(0, 1, 0, 0.1f) };
    Q lnpc[8];
    for (int i = 0; i < 8; i++)
        lnpc[i] = id;
    Body a, b;
    make_body(&a, &fp, lfp);
    make_body(&b, &npc, lnpc);
    /* la jugadora agachada: la cadera más baja que en reposo */
    a.model[1] = 0.6f;
    Skel sa, sb;
    int ra = read_skel((uint32_t)a.skel, &sa), rb = read_skel((uint32_t)b.skel, &sb);
    skel_hips(&sa);
    skel_hips(&sb);
    CHECK(ra && sa.found == 5 && sa.hips == 0 && fabsf(sa.rest_hips - 0.95f) < 1e-5f, "jugadora: %d huesos, %d por nombre, cadera #%d a %.2f m",
          sa.n, sa.found, sa.hips, (double)sa.rest_hips);
    CHECK(rb && sb.found == 5 && sb.hips == 0 && sb.named[8] == 5 && fabsf(sb.rest_hips - 1.0f) < 1e-5f,
          "avatar: %d huesos, %d por nombre (sin nombre y vacío se saltean), Head #%d, cadera a %.2f m", sb.n, sb.found, sb.named[8],
          (double)sb.rest_hips);

    printf("== captura de la jugadora y pose en el avatar\n");
    set_world(&a, 0.5f, 10, 0, 20);
    set_world(&b, -1.0f, 11, 0, 19); /* el cuerpo físico del avatar quedó corrido y girado */
    /* el thread principal arma los esqueletos; antes, captura y aplicación no hacen nada */
    capture((uint32_t)a.anim);
    CHECK(g_n_cap == 0, "sin esqueleto armado no se captura");
    skel_update((uint32_t)a.anim, &g_skl_seen, &g_skl, &g_lk_cap, "de la jugadora");
    skel_update((uint32_t)b.anim, &g_ska_seen, &g_ska, &g_lk_apply, "del avatar");
    CHECK(g_skl.found == 5 && g_ska.found == 5 && g_ska.hips == 0, "esqueletos armados en el thread principal");
    capture((uint32_t)a.anim);
    CHECK(g_n_cap == 1 && g_snap.has[0] && g_snap.has[8] && !g_snap.has[1] && g_snap.has_hips, "captura: Hips, Head, sin Pelvis, con cadera");
    /* el objetivo: lo que llegaría por red, codificado y decodificado */
    g_level = 8;
    send_local(&g_snap); /* sin red: no sale nada, pero no tiene que romper */
    Frame f = g_snap;
    f.recv = f.ts;
    f.level = 8;
    push_frame(&f);
    Target t;
    CHECK(build_target(f.ts + (uint32_t)g_delay_ms, &t) && t.on, "objetivo armado");
    g_tgt = t;
    float before_len = dist3(b.model + 2 * 12, b.model + 1 * 12); /* rodilla - muslo del avatar */
    apply((uint32_t)b.anim);
    CHECK(g_n_apply == 1, "aplicada");
    /* en el mundo: el modelo del avatar llevado con SU mundo tiene que coincidir con el de la jugadora */
    Q aw, bw;
    float at[3], bt[3];
    read_world((uint32_t)a.anim, &aw, at);
    read_world((uint32_t)b.anim, &bw, bt);
    int idx_a[5] = { 0, 1, 2, 3, 4 }, idx_b[5] = { 0, 3, 5, 1, 2 };
    const char *nm[5] = { "Hips", "Spine", "Head", "LeftUpLeg", "LeftLeg" };
    for (int k = 0; k < 5; k++) {
        Q qa = q_mul(aw, model_q(&a, idx_a[k])), qb = q_mul(bw, model_q(&b, idx_b[k]));
        CHECK(qdist(qa, qb) < 1e-5f, "%s: misma rotación en el mundo (1-|q.q'| = %g)", nm[k], (double)qdist(qa, qb));
    }
    float after_len = dist3(b.model + 2 * 12, b.model + 1 * 12);
    CHECK(fabsf(after_len - before_len) < 1e-4f, "largo del muslo del avatar conservado (%.4f -> %.4f)", (double)before_len, (double)after_len);
    /* cadera: en el mundo, donde la de la jugadora escalada por las alturas en reposo (1,0 / 0,95) */
    float ha[3], hb[3], pa[3], pb[3] = { b.model[0], b.model[1], b.model[2] };
    for (int k = 0; k < 3; k++)
        pa[k] = a.model[k] * (1.0f / 0.95f);
    q_rot(aw, pa, ha);
    q_rot(bw, pb, hb);
    float herr = 0;
    for (int k = 0; k < 3; k++)
        herr += fabsf((ha[k] + at[k]) - (hb[k] + bt[k]));
    CHECK(herr < 1e-4f && fabsf(hb[1] - 0.6f / 0.95f) < 1e-4f, "cadera del avatar a %.3f m (la jugadora agachada a 0,60 de 0,95), error %g",
          (double)hb[1], (double)herr);
    /* huesos sin correspondencia: el sin nombre sigue a la cadera, el vacío a la cabeza (largos propios) */
    float c6 = dist3(b.model + 6 * 12, b.model), c7 = dist3(b.model + 7 * 12, b.model + 5 * 12);
    CHECK(fabsf(c6 - 0.1f) < 1e-4f && fabsf(c7 - 0.05f) < 1e-4f, "huesos sin nombre: siguen a su padre (%.3f, %.3f)", (double)c6, (double)c7);

    printf("== sin objetivo o con otro esqueleto: no se toca\n");
    float snap[8 * 12];
    memcpy(snap, b.model, sizeof snap);
    g_tgt.on = 0;
    apply((uint32_t)b.anim);
    CHECK(memcmp(snap, b.model, sizeof snap) == 0, "sin objetivo: la pose del avatar queda igual");
    g_tgt.on = 1;
    *(uint32_t *)(b.pose + 0x14) = 7; /* el engine dice otra cantidad que el esqueleto */
    apply((uint32_t)b.anim);
    CHECK(memcmp(snap, b.model, sizeof snap) == 0, "cantidad distinta: no se toca");

    printf("== %s\n", g_fail ? "HAY FALLAS" : "todo ok");
    return g_fail ? 1 : 0;
}

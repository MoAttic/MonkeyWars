/* SPDX-License-Identifier: GPL-3.0-or-later */
#if defined(__linux__) && defined(__x86_64__)
#define _GNU_SOURCE
#endif
#include <fenv.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "PORT/GUEST_ADDRESS.H"
#include "TYPES.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"

typedef struct {
    u32 rdram_bytes, rom_bytes, video_clock_hz;
} N64cMemoryConfig;

extern int n64c_pi_open(const char *path);
extern int n64c_memory_open(const N64cMemoryConfig *config);
extern void n64c_memory_close(void);
extern void guMtxL2F(f32 mf[4][4], const void *mtx);
extern f32 n64c_sinf(f32 x);
extern f32 n64c_cosf(f32 x);
extern f32 n64c_sqrtf(f32 x);

extern void GraphU64_PackFixedMatrix(float *, void *);
extern void Graphu64_ConvertMatrixToFixed(float *, void *);
extern void Gobjinst_PackAffineMatrixWords(float *, void *);
extern s32 Gobjinst_BuildActorPose(Shared_PoseActor *actor, void *modelPack, s32 model);
extern void Camera_AnimateViewColorsAndLight(void *actor);
extern int Widget_PromptCapFormat(void);

/* RGB565 precedes RGBA5551 in the image table. */
int Frontend_GetImagePixelType(unsigned char *id) { return *id == 1 || *id == 5 ? 16 : 32; }
int Frontend_HasImageFormatMaskComponent(unsigned char *id) { return *id == 5; }

/* Globals and stubs for Gobjinst_BuildActorPose and Camera_AnimateViewColorsAndLight. */
f32 g_matrixUnpackHomogeneousScale = 1.0f;
f32 g_quaternionMatrixUnitScale = 1.0f / 65536.0f;
f32 g_quaternionInterpolationUnitScale = 1.0f / 65536.0f;
f32 g_matrixAndSlerpUnitConstants[2] = {1.0f, 1.0f};
f32 g_quaternionInterpolationThresholdConstants[2] = {0.99f, 1.0f};
f32 g_quaternionSlerpUnitScale = 1.0f;
char g_actorRotationBlendAndResourceTuning[16];
s32 g_gameFrameCounter;
s32 g_lightingBufferIndex;
s32 g_gameSettings;
char g_actorMatrixPool;
char g_world;
char g_actorParticleScene;
f32 g_boneTwistImpulseCurve[32];
u64 g_actorPoseTiming[8];
u32 g_gameLoopFrameCount;
Shared_ParticleLighting g_playerModelLighting[2];

long long n64c_boot_missing(const char *symbol)
{
    fprintf(stderr, "boot-missing: %s\n", symbol ? symbol : "(null)");
    abort();
}

static struct {
    s32 stride;
    s32 count;
    Shared_PosePartEntry entries[2];
} *test_part_table_ptr;

static s32 *test_anim_mem_ptr;
static u32 test_pose_handle = 0x80020000u;

void *SetN64_GetPackSection(void *pack, s32 section)
{
    (void)pack;
    (void)section;
    return test_part_table_ptr;
}
s32 Map_ReserveEntries(void *pool, s32 count)
{
    (void)pool;
    (void)count;
    return (s32)test_pose_handle;
}
void *Cache_RequestResource(s32 a, u32 b, u32 c, u32 d, u32 e, s32 f, void *g, const char *h, u32 i)
{
    (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; (void)i;
    return test_anim_mem_ptr;
}
void Cache_UnlockResource(s32 a, void *b) { (void)a; (void)b; }
void Gastate_SwitchRequestedAnimation(void *a, s32 b, s32 c, s32 d, s32 e, s32 f)
{
    (void)a; (void)b; (void)c; (void)d; (void)e; (void)f;
}
s32 Gastate_IsAnimationResourceRetained(void *a) { (void)a; return 1; }
void Gastate_PrepareAnimationFrames(void *a, void *b) { (void)a; (void)b; }
void Gastate_ReleaseAnimationResource(void *a) { (void)a; }
s32 Cinema_IsSequenceInWindow(void) { return 0; }
void CopyMatrix(f32 dst[4][4], f32 src[4][4]) { memcpy(dst, src, sizeof(f32) * 16); }
void TranslateMatrix(f32 m[4][4], f32 x, f32 y, f32 z) { m[3][0] += x; m[3][1] += y; m[3][2] += z; }
void ScaleMatrixLocal(f32 m[4][4], f32 sx, f32 sy, f32 sz)
{
    for (int c = 0; c < 3; ++c) {
        m[0][c] *= sx;
        m[1][c] *= sy;
        m[2][c] *= sz;
    }
}
void Graphu64_ScaleVector(CVector3 *out, CVector3 *in, f32 s)
{
    out->x = in->x * s;
    out->y = in->y * s;
    out->z = in->z * s;
}
void Graphu64_NormalizeVec3(CVector3 *v)
{
    f32 len = sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
    if (len > 0.0f) {
        v->x /= len;
        v->y /= len;
        v->z /= len;
    }
}
void Graphu64_BuildAxisAngleMatrix(void *m, f32 a, f32 x, f32 y, f32 z) { (void)m; (void)a; (void)x; (void)y; (void)z; }
f32 Graphu64_GetTrianglePlaneHeight(void *s, f32 x, f32 z) { (void)s; (void)x; (void)z; return 0.0f; }
s32 Graphu64_NextRandom(void) { return 0; }
f32 Graphu64_ArcCos(f32 c) { return acosf(c); }
void Gobjinst_ApplyImpactBoneTwist(void *a, void *b, void *c, CVector3 d, CVector3 e, s32 f)
{
    (void)a; (void)b; (void)c; (void)d; (void)e; (void)f;
}
void Gobjinst_ApplyTimedMatrixWobble(void *a, s32 b, void *c) { (void)a; (void)b; (void)c; }
f32 Gobjinst_GetActorHeight(void *a) { (void)a; return 1.0f; }
void Ghot_DispatchAttachmentEffects(void *a, s32 b, void *c, void *d, void *e)
{
    (void)a; (void)b; (void)c; (void)d; (void)e;
}
void Fx_AddActorRibbonSamples(void *a, s32 b, void *c) { (void)a; (void)b; (void)c; }
void Scene_SampleWorldLighting(void *a, void *b, void *c) { (void)a; (void)b; (void)c; }
f32 Gu_Sinf(f32 x) { return n64c_sinf(x); }
f32 Math_Cosf(f32 x) { return n64c_cosf(x); }
f32 Gu_Sqrtf(f32 x) { return n64c_sqrtf(x); }

/* Pose callback applying a 90-degree Z rotation and negative local translation on bone 1. */
static void test_child_bone_callback(f32 m[4][4], Shared_PoseContext *ctx)
{
    if (ctx->index == 1) {
        m[0][0] = 0.0f;  m[0][1] = 1.0f;  m[0][2] = 0.0f; m[0][3] = 0.0f;
        m[1][0] = -1.0f; m[1][1] = 0.0f;  m[1][2] = 0.0f; m[1][3] = 0.0f;
        m[2][0] = 0.0f;  m[2][1] = 0.0f;  m[2][2] = 1.0f; m[2][3] = 0.0f;
        m[3][0] = -12.5f; m[3][1] = -4.0f; m[3][2] = -8.25f; m[3][3] = 1.0f;
    }
}

static float make_snan(void)
{
    uint32_t bits = 0x7F800001u;
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static int check_words(const char *label, const uint32_t got[16], const uint32_t want[16])
{
    for (int i = 0; i < 16; i++) {
        if (got[i] != want[i]) {
            fprintf(stderr, "%s word[%d]: got 0x%08x want 0x%08x\n", label, i, got[i], want[i]);
            return 1;
        }
    }
    return 0;
}

static int check_mat_near(const char *label, const f32 got[4][4], const f32 want[4][4])
{
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            if (fabsf(got[r][c] - want[r][c]) > 1e-3f) {
                fprintf(stderr, "%s [%d][%d]: got %.5f want %.5f\n", label, r, c, got[r][c], want[r][c]);
                return 1;
            }
        }
    }
    return 0;
}

int main(void)
{
    const float snan = make_snan();
    uint32_t words[16];
    int failed = 0;

    const N64cMemoryConfig mem_cfg = {.rdram_bytes = 0x400000u, .rom_bytes = 0x2000u, .video_clock_hz = 48681812u};
    n64c_pi_open("/dev/zero");
    const int have_guest_mem = n64c_memory_open(&mem_cfg);

#if defined(__linux__) && defined(__x86_64__)
    feclearexcept(FE_ALL_EXCEPT);
    if (feenableexcept(FE_INVALID) < 0) {
        fprintf(stderr, "feenableexcept(FE_INVALID) failed\n");
        return 1;
    }
#endif

    {
        float full[16] = {
            1.5f, -2.25f, 32768.0f, -32769.0f,
            INFINITY, -INFINITY, NAN, snan,
            -100.0f, -500.0f, 1e20f, -1e20f,
            -32768.0f, 0.0f, -0.0f, 1.0f
        };
        const uint32_t want[16] = {
            0x0001FFFDu, 0x7FFF8000u, 0x7FFF8000u, 0x7FFF7FFFu,
            0xFF9CFE0Cu, 0x7FFF8000u, 0x80000000u, 0x00000001u,
            0x8000C000u, 0xFFFF0000u, 0xFFFF0000u, 0xFFFFFFFFu,
            0x00000000u, 0xFFFF0000u, 0x00000000u, 0x00000000u
        };
        feclearexcept(FE_ALL_EXCEPT);
        GraphU64_PackFixedMatrix(full, words);
        if (fetestexcept(FE_INVALID | FE_OVERFLOW)) {
            fprintf(stderr, "GraphU64_PackFixedMatrix raised FP exception\n");
            failed = 1;
        }
        failed |= check_words("GraphU64_PackFixedMatrix", words, want);
    }

    {
        float affine[16] = {
            1.5f, -2.25f, -100.0f, snan,
            0.0f, 1.0f, -500.0f, NAN,
            32768.0f, -32769.0f, INFINITY, -INFINITY,
            -INFINITY, NAN, -1e20f, snan
        };
        const uint32_t want[16] = {
            0x0001FFFDu, 0xFF9C0000u, 0x00000001u, 0xFE0C0000u,
            0x7FFF8000u, 0x7FFF0000u, 0x80007FFFu, 0x80000001u,
            0x8000C000u, 0x00000000u, 0x00000000u, 0x00000000u,
            0xFFFF0000u, 0xFFFF0000u, 0x0000FFFFu, 0x00000000u
        };
        feclearexcept(FE_ALL_EXCEPT);
        Graphu64_ConvertMatrixToFixed(affine, words);
        if (fetestexcept(FE_INVALID | FE_OVERFLOW)) {
            fprintf(stderr, "Graphu64_ConvertMatrixToFixed raised FP exception\n");
            failed = 1;
        }
        failed |= check_words("Graphu64_ConvertMatrixToFixed", words, want);
    }

    {
        float backdrop[16] = {
            1.0f, 0.0f, 0.0f, 0.0f,
            0.0f, snan, 1e20f, 0.0f,
            0.0f, 0.0f, 1.0f, 0.0f,
            0.0f, -100.0f, -500.0f, 0.0f
        };
        const uint32_t want[16] = {
            0x00010000u, 0x00000000u, 0x00007FFFu, 0x7FFF0000u,
            0x00000000u, 0x00010000u, 0x0000FF9Cu, 0xFE0C0001u,
            0x00000000u, 0x00000000u, 0x0000FFFFu, 0xFFFF0000u,
            0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u
        };
        feclearexcept(FE_ALL_EXCEPT);
        Graphu64_ConvertMatrixToFixed(backdrop, words);
        if (fetestexcept(FE_INVALID | FE_OVERFLOW)) {
            fprintf(stderr, "Graphu64_ConvertMatrixToFixed backdrop raised FP exception\n");
            failed = 1;
        }
        failed |= check_words("Graphu64_ConvertMatrixToFixed backdrop", words, want);
    }

    {
        float gobj_affine[16] = {
            -100.0f, -500.0f, 65536.0f, snan,
            2147483648.0f, 3000000000.0f, 4294967296.0f, NAN,
            INFINITY, -INFINITY, NAN, INFINITY,
            snan, -1e20f, 1e20f, -INFINITY
        };
        const uint32_t want[16] = {
            0xFFFFFFFFu, 0x00010000u, 0x8000B2D0u, 0xFFFF0000u,
            0xFFFF8000u, 0x7FFF0000u, 0x7FFF8000u, 0xFFFF0001u,
            0xFF9CFE0Cu, 0x00000000u, 0x00005E00u, 0xFFFF0000u,
            0xFFFF0000u, 0xFFFF0000u, 0xFFFF0000u, 0xFFFF0000u
        };
        feclearexcept(FE_ALL_EXCEPT);
        Gobjinst_PackAffineMatrixWords(gobj_affine, words);
        if (fetestexcept(FE_INVALID | FE_OVERFLOW)) {
            fprintf(stderr, "Gobjinst_PackAffineMatrixWords raised FP exception\n");
            failed = 1;
        }
        failed |= check_words("Gobjinst_PackAffineMatrixWords", words, want);
    }

    if (!have_guest_mem) {
        fprintf(stderr, "n64c_memory_open failed\n");
        failed = 1;
    } else {
        Shared_PoseActor *actor = n64c_guest_to_host(0x80010000u, (u32)sizeof *actor);
        Shared_PoseModel *model = n64c_guest_to_host(0x80012000u, (u32)sizeof *model);
        test_part_table_ptr = n64c_guest_to_host(0x80013000u, (u32)sizeof *test_part_table_ptr);
        test_anim_mem_ptr = n64c_guest_to_host(0x80014000u, (u32)sizeof *test_anim_mem_ptr);
        memset(actor, 0, sizeof *actor);
        memset(model, 0, sizeof *model);
        memset(test_part_table_ptr, 0, sizeof *test_part_table_ptr);
        *test_anim_mem_ptr = 1;
        test_part_table_ptr->stride = (s32)sizeof(Shared_PosePartEntry);
        test_part_table_ptr->count = 2;
        test_part_table_ptr->entries[0].u.b.parent = -1;
        test_part_table_ptr->entries[1].u.b.parent = 0;

        GUEST_SET(actor->model, model);
        GUEST_SET_CB(actor->callback, test_child_bone_callback);
        actor->flags = 8 | 1; /* skip lighting sample */
        /* 180-deg Y rotation + negative translation (typical weapon/actor bone root). */
        actor->mtx.right.x = -1.0f;  actor->mtx.right.y = 0.0f;   actor->mtx.right.z = 0.0f;
        actor->mtx.up.x = 0.0f;      actor->mtx.up.y = 1.0f;      actor->mtx.up.z = 0.0f;
        actor->mtx.forward.x = 0.0f; actor->mtx.forward.y = 0.0f; actor->mtx.forward.z = -1.0f;
        actor->mtx.m30 = -120.5f;    actor->mtx.m31 = -42.25f;    actor->mtx.m32 = -310.75f;

        feclearexcept(FE_ALL_EXCEPT);
        s32 ok = Gobjinst_BuildActorPose(actor, test_part_table_ptr, 0);
        if (fetestexcept(FE_INVALID | FE_OVERFLOW)) {
            fprintf(stderr, "Gobjinst_BuildActorPose raised FP exception\n");
            failed = 1;
        }
        if (ok != 1) {
            fprintf(stderr, "Gobjinst_BuildActorPose returned %d, want 1\n", ok);
            failed = 1;
        } else {
            const u32 *packed_bones = n64c_guest_to_host(test_pose_handle, 128);
            f32 bone0[4][4], bone1[4][4];
            guMtxL2F(bone0, packed_bones);
            guMtxL2F(bone1, packed_bones + 16);
            const f32 want0[4][4] = {
                {-1.0f, 0.0f, 0.0f, 0.0f},
                {0.0f, 1.0f, 0.0f, 0.0f},
                {0.0f, 0.0f, -1.0f, 0.0f},
                {-120.5f, -42.25f, -310.75f, 1.0f},
            };
            /* Child bone: local 90-deg Z rot + (-12.5, -4.0, -8.25) multiplied by bone0. */
            const f32 want1[4][4] = {
                {0.0f, 1.0f, 0.0f, 0.0f},
                {1.0f, 0.0f, 0.0f, 0.0f},
                {0.0f, 0.0f, -1.0f, 0.0f},
                {-108.0f, -46.25f, -302.5f, 1.0f},
            };
            failed |= check_mat_near("Gobjinst_BuildActorPose bone0", bone0, want0);
            failed |= check_mat_near("Gobjinst_BuildActorPose bone1", bone1, want1);
        }

        /* Out-of-range and quiet non-finite bone inputs must pack via n64c_f32_to_u32 without FE_INVALID. */
        actor->flags = 8 | 1;
        actor->mtx.right.x = -200000.0f;
        actor->mtx.up.y = 200000.0f;
        actor->mtx.forward.z = -1e10f;
        actor->mtx.m30 = -1e20f;
        actor->mtx.m31 = 1e20f;
        actor->mtx.m32 = NAN;
        test_part_table_ptr->count = 1;
        feclearexcept(FE_ALL_EXCEPT);
        ok = Gobjinst_BuildActorPose(actor, test_part_table_ptr, 0);
        if (fetestexcept(FE_INVALID | FE_OVERFLOW)) {
            fprintf(stderr, "Gobjinst_BuildActorPose overflow/NaN raised FP exception\n");
            failed = 1;
        }
        if (ok != 1) {
            fprintf(stderr, "Gobjinst_BuildActorPose overflow/NaN returned %d, want 1\n", ok);
            failed = 1;
        }
    }

    {
        /* Camera_AnimateViewColorsAndLight: negative light direction components must stay signed s8. */
        u8 fake_view[0x600];
        memset(fake_view, 0, sizeof fake_view);
        memset(g_playerModelLighting, 0, sizeof g_playerModelLighting);
        g_gameLoopFrameCount = 35u;
        feclearexcept(FE_ALL_EXCEPT);
        Camera_AnimateViewColorsAndLight(fake_view);
        if (fetestexcept(FE_INVALID | FE_OVERFLOW)) {
            fprintf(stderr, "Camera_AnimateViewColorsAndLight raised FP exception\n");
            failed = 1;
        }
        if (!(g_playerModelLighting[0].direction[0] < -30 &&
              g_playerModelLighting[0].direction[1] < -60 &&
              g_playerModelLighting[0].direction[2] > 50)) {
            fprintf(stderr, "Camera_AnimateViewColorsAndLight frame 35 dir=(%d,%d,%d)\n",
                    (int)g_playerModelLighting[0].direction[0],
                    (int)g_playerModelLighting[0].direction[1],
                    (int)g_playerModelLighting[0].direction[2]);
            failed = 1;
        }
        g_gameLoopFrameCount = 18u;
        Camera_AnimateViewColorsAndLight(fake_view);
        if (!(g_playerModelLighting[0].direction[2] < -60)) {
            fprintf(stderr, "Camera_AnimateViewColorsAndLight frame 18 dir=(%d,%d,%d)\n",
                    (int)g_playerModelLighting[0].direction[0],
                    (int)g_playerModelLighting[0].direction[1],
                    (int)g_playerModelLighting[0].direction[2]);
            failed = 1;
        }
    }

#if defined(__linux__) && defined(__x86_64__)
    fedisableexcept(FE_INVALID);
#endif

    if (Widget_PromptCapFormat() != 5) {
        fprintf(stderr, "Button caps need the alpha mask\n");
        failed = 1;
    }
    if (have_guest_mem) n64c_memory_close();
    return failed;
}

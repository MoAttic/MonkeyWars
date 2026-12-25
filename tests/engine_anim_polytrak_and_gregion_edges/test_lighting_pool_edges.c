/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Light volumes, the light of models, the volume query caps and the sequence prompt of the pool
 * module. */
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "LIGHTING/LIT_MODEL.H"
#include "assets/pack_model.h"
#include "test_check.h"

extern void Lighting_DecodeBoxTransform(u8 *volume, u8 *source);
extern s32 Lighting_EvaluateLocalVolume(SceneLightVolume *volume, CVector3 local,
                                        CVector3 *direction, f32 *intensity);
extern s32 Lighting_EvaluateLightVolume(SceneLightVolume *volume, CVector3 point, CVector3 normal,
                                        f32 *transform, CVector3 *contribution, f32 *weight);
extern s32 Lighting_QueryLightVolumes(void *bounds, void *table, void **out, s32 *count,
                                      u8 *wanted);
extern s32 Simppool_CheckSequencePromptRequest(void *session);
extern s8 g_lightAnimationOffsetTable[];

static void identity(f32 *m) {
    memset(m, 0, 16 * sizeof *m);
    m[0] = m[5] = m[10] = m[15] = 1.0f;
}

static void test_local_volume(void) {
    SceneLightVolume volume = {.falloff = 0.5f};
    CVector3 direction;
    f32 intensity;
    const float outside[] = {1.0f, -1.0f, 1337.0f, -FLT_MAX, INFINITY, -INFINITY};
    for (int shape = 0; shape < 4; shape++) {
        volume.shape = (u8)shape;
        for (size_t i = 0; i < 6; i++) {
            const CVector3 at = {0.0f, outside[i], 0.0f};
            intensity = 9.0f;
            Test_Check(!Lighting_EvaluateLocalVolume(&volume, at, &direction, &intensity),
                       "outside the unit volume");
            Test_Check(intensity == 0.0f && direction.y == 0.0f && direction.z == 0.0f,
                       "no light outside");
        }
    }
    const CVector3 centre = {0.0f, 0.0f, 0.0f};
    const CVector3 near = {FLT_TRUE_MIN, 0.0f, 0.0f};
    const CVector3 behind = {-0.5f, 0.0f, 0.0f};
    const CVector3 corner = {0.999f, 0.999f, 0.999f};

    volume.shape = 0;
    Test_Check(!Lighting_EvaluateLocalVolume(&volume, corner, &direction, &intensity),
               "a sphere has no corner");
    Test_Check(Lighting_EvaluateLocalVolume(&volume, centre, &direction, &intensity) &&
                   isfinite(intensity),
               "centre");
    volume.shape = 2;
    Test_Check(!Lighting_EvaluateLocalVolume(&volume, centre, &direction, &intensity),
               "a cone has no apex");
    Test_Check(!Lighting_EvaluateLocalVolume(&volume, behind, &direction, &intensity),
               "a cone has no back");
    Test_Check(Lighting_EvaluateLocalVolume(&volume, near, &direction, &intensity),
               "a subnormal step into a cone");
    volume.shape = 1;
    volume.axis.y = 1.0f;
    volume.falloff = 0.0f;
    Test_Check(Lighting_EvaluateLocalVolume(&volume, behind, &direction, &intensity),
               "a box is two sided");
    Test_Check(intensity == 1.0f && direction.y == 1.0f, "no falloff is full light along the axis");
    volume.falloff = INFINITY;
    Test_Check(Lighting_EvaluateLocalVolume(&volume, behind, &direction, &intensity) &&
                   intensity == 0.0f,
               "faded out");
}

/* A box of the given half extents at the origin, built by the level decoder and lit from inside. */
static void test_decoded_volume(void) {
    const float sizes[][2] = {
        {1.0f, 1.0f}, {1337.0f, 777.0f}, {419.0f, 1999.0f}, {20000.0f, 10984.0f}};
    g_gameSettings.flags = 0;
    for (size_t s = 0; s < 4; s++) {
        SceneLightVolume volume = {0};
        s32 record[19] = {0};
        const float unit = 2.38418579e-05f;
        record[6] = (s32)(sizes[s][0] / unit);
        record[7] = (s32)(sizes[s][1] / unit);
        record[8] = (s32)(1.0f / unit);
        Lighting_DecodeBoxTransform((u8 *)&volume, (u8 *)record);
        Test_Check(fabsf(volume.bounds.max.x - sizes[s][0]) < sizes[s][0] * 0.001f, "width");
        Test_Check(fabsf(volume.bounds.min.y + sizes[s][1]) < sizes[s][1] * 0.001f, "height");

        volume.falloff = 0.5f;
        volume.direction.x = 1.0f;
        CVector3 point = {sizes[s][0] * 0.25f, 0.0f, 0.0f};
        CVector3 normal = {-1.0f, 0.0f, 0.0f};
        CVector3 contribution;
        f32 weight = 9.0f;
        Test_Check(Lighting_EvaluateLightVolume(&volume, point, normal, volume.inverse,
                                                &contribution, &weight),
                   "lit");
        Test_Check(isfinite(weight) && weight >= 0.0f && weight <= 1.0f,
                   "a weight between none and full");
        Test_Check(contribution.x == weight, "the contribution follows the weight");
    }
}

static void test_animate_model(void) {
    for (int i = 0; i < 64; i++) {
        g_lightAnimationOffsetTable[i] = (s8)(i % 2 ? 127 : -128);
    }
    const uint32_t counts[] = {0, 1, 37, 1337};
    for (size_t c = 0; c < 4; c++) {
        LitModel *lit = calloc(1, LitModel_Bytes(counts[c]));
        Test_Check(lit != NULL, "allocation");
        lit->count = counts[c];
        lit->animated = true;
        for (uint32_t i = 0; i < counts[c]; i++) {
            LitModel_Pulse(lit)[i] = (uint8_t)i;
            memset(LitModel_Resting(lit)[i], i % 2 ? 225 : 30, 3);
        }
        const s32 frames[] = {0, 2, 36, 984, -2, INT32_MIN, INT32_MAX - 63};
        for (size_t f = 0; f < 7; f++) {
            Lighting_AnimateModel(lit, frames[f]);
        }
        for (uint32_t i = 0; i < counts[c]; i++) {
            if ((i & (uint32_t)LIT_PULSE_PHASE) == 0u) {
                Test_Check(LitModel_Colors(lit)[i][0] == 0, "a resting vertex is not written");
            }
        }
        if (counts[c] > 16) {
            const uint8_t before = LitModel_Colors(lit)[16][0];
            LitModel_Resting(lit)[16][0] = 100;
            Lighting_AnimateModel(lit, 1);
            Test_Check(LitModel_Colors(lit)[16][0] == before, "an odd frame moves nothing");
            lit->animated = false;
            Lighting_AnimateModel(lit, 2);
            Test_Check(LitModel_Colors(lit)[16][0] == before, "a still model moves nothing");
        }
        free(lit);
    }
}

static void test_light_model(void) {
    enum { COUNT = 3 };
    static R_Vertex vertices[COUNT];
    static float normals[COUNT][3];
    static float baked[COUNT][3] = {
        {-FLT_MAX, 0.0f, FLT_TRUE_MIN}, {INFINITY, -INFINITY, 1337.0f}, {0.0f, 0.0f, 0.0f}};
    static uint32_t slots[COUNT] = {0, 1, PACK_LIT_NONE};
    static PackedMatrixWords matrix;
    Pack_Model pack = {0};
    pack.vertices = vertices;
    pack.normals = normals;
    pack.baked = baked;
    pack.lit_slots = slots;
    pack.lit_count = 2;
    LitModel *lit = calloc(1, LitModel_Bytes(2));
    Test_Check(lit != NULL, "allocation");
    lit->count = 2;

    Lighting_LightModel(&pack, &matrix, 0, NULL, 0, 0, lit);
    Test_Check(!lit->animated, "an empty model is not animated");

    const u32 gammas[] = {0, 254, 255, UINT32_MAX};
    g_gameSettings.flags = 0;
    pack.vertex_count = COUNT;
    for (size_t g = 0; g < 4; g++) {
        g_gameSettings.lightingGamma = gammas[g];
        Lighting_LightModel(&pack, &matrix, 1, NULL, 0, 0, lit);
        Test_Check(!lit->animated && LitModel_Pulse(lit)[0] == 0, "no volume, no flicker");
        for (int v = 0; v < 2; v++) {
            for (int k = 0; k < 3; k++) {
                Test_Check(LitModel_Colors(lit)[v][k] >= 5, "a colour keeps its floor");
                Test_Check(LitModel_Resting(lit)[v][k] >= 30 && LitModel_Resting(lit)[v][k] <= 225,
                           "resting span");
            }
        }
    }
    g_gameSettings.flags = 0x4000;
    Lighting_LightModel(&pack, &matrix, 0, NULL, 0, 1, lit);
    Test_Check(LitModel_Colors(lit)[1][2] == 0, "the black setting");
    g_gameSettings.flags = 0;
    free(lit);
}

typedef struct {
    u8 pad0[0x60];
    u32 signature[16];
    f32 min[3];
    f32 max[3];
    u8 padB8[2];
    u8 flagBA;
    u8 padBB[2];
    u8 flagBD;
    u8 padBE[2];
} HitRecord;
_Static_assert(sizeof(HitRecord) == 0xC0, "hit box record");

static void test_query_cap(void) {
    static struct {
        u32 count;
        u32 offsets[5];
        struct {
            s32 reserved;
            s32 count;
            HitRecord boxes[70];
        } table;
        s32 ids;
    } pack;
    pack.count = 4;
    pack.offsets[2] = offsetof(__typeof__(pack), table);
    pack.offsets[3] = offsetof(__typeof__(pack), ids);
    pack.offsets[4] = sizeof pack;
    for (int i = 0; i < 70; i++) {
        HitRecord *box = &pack.table.boxes[i];
        for (int axis = 0; axis < 3; axis++) {
            box->min[axis] = -1.0f;
            box->max[axis] = 1.0f;
        }
    }
    pack.table.boxes[69].flagBA = 1;
    f32 bounds[6] = {0.0f, 0.0f, 0.0f, 0.5f, 0.5f, 0.5f};
    void *out[65];
    out[64] = &pack;
    s32 count = -1;
    u8 wanted = 1;

    const s32 counts[] = {0, 1, 63, 64, 70};
    for (size_t i = 0; i < 5; i++) {
        pack.table.count = counts[i];
        const s32 flagged = Lighting_QueryLightVolumes(bounds, &pack, out, &count, &wanted);
        Test_Check(count == (counts[i] < 64 ? counts[i] : 64), "the query returns at most 64");
        Test_Check(!flagged, "the flag of a volume past the cap is not reported");
        Test_Check(out[64] == &pack, "nothing is written past the cap");
    }
    pack.table.count = 70;
    const f32 nowhere[] = {NAN, INFINITY, 1.0f};
    for (size_t i = 0; i < 3; i++) {
        f32 elsewhere[6] = {nowhere[i], nowhere[i], nowhere[i], nowhere[i], nowhere[i], nowhere[i]};
        Lighting_QueryLightVolumes(elsewhere, &pack, out, &count, &wanted);
        Test_Check(count == 0, "bounds that touch nothing find nothing");
    }
    wanted = 0;
    pack.table.count = 1;
    pack.table.boxes[0].flagBD = 1;
    Lighting_QueryLightVolumes(bounds, &pack, out, &count, &wanted);
    Test_Check(count == 0, "a restricted volume with an empty list is left out");

    g_world.sectorEntryCount = 0;
    Test_Check(!Lighting_QueryLightVolumes(bounds, NULL, out, &count, &wanted) && count == 0,
               "an empty world");
}

static void test_sequence_prompt(void) {
    g_gameSettings.counters.first = 0;
    Test_Check(Simppool_CheckSequencePromptRequest(NULL) == 0,
               "no sequence, no prompt, request unread");
}

int main(void) {
    test_local_volume();
    test_decoded_volume();
    test_animate_model();
    test_light_model();
    test_query_cap();
    test_sequence_prompt();
    return 0;
}

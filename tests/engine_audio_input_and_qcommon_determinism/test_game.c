/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Bit identical game engine output over repeated runs: the animation bit streams and curves, the
 * vector and matrix maths, the segment distance of the collision code and the vertex light of a
 * placed model. */
#include "det.h"

#include "COMMON/SHARED_GAMESLOT.H"
#include "LIGHTING/LIGHTING.H"
#include "LIGHTING/LIT_MODEL.H"
#include "assets/pack_model.h"

extern void Graphu64_ConvertMatrixToFixed(f32 *, PackedMatrixWords *);
extern void Graphu64_MatrixFromEulerXYZ(f32 *, f32, f32, f32);
extern f32 Graphu64_GetAngleDistance(f32, f32);
extern void Graphu64_CrossVectors(CVector3 *, CVector3 *, CVector3 *);
extern void Graphu64_NormalizeVec3(f32 *);
extern void Graphu64_TransformPoint(void *, void *, void *);
extern f32 CCollision_DistanceToSegment(CVector3 *, CVector3 *, CVector3 *);
extern uintptr_t Polytrak2_ByteAddressToBitAddress(const void *);
extern void Polytrak2_WriteBitsAndAdvance(uintptr_t *, u32, u32);
extern u32 Polytrak2_ReadBitsAndAdvance(uintptr_t *, u32);
extern float Polytrak2_UnpackUnitValue(float, int);
extern f32 Polytrak2_ScaleToRange(f32, f32, f32);
extern f32 Bitarray_EvaluateCubicPolynomial(s32, s32, s32, s32, s32, f32);
extern s32 Bitarray_GetQuantizationBitCount(f32);
extern s32 AnimPool_ReadSignedBits(void *, s32);
extern void AnimPool_InitializeBitReader(void *, void *);
extern u8 g_sceneLightDirection[];
extern s8 g_lightAnimationOffsetTable[];

static CVector3 vector_next(uint32_t *state) {
    const float x = det_unit(state), y = det_unit(state), z = det_unit(state);
    return (CVector3){x * 100.0f, y * 100.0f, z * 100.0f};
}

static void det_vector(Det *det, CVector3 v) {
    DET(det, v.x);
    DET(det, v.y);
    DET(det, v.z);
}

/* One second of keys at a rate: packed into a bit stream, read back as curve values and as signed
 * bit fields. */
static void animation_scenario(Det *det, int poison, uint32_t index) {
    const s32 count = (s32)det_rates[index];
    static u32 packed[1024];
    memset(packed, poison, sizeof packed);
    uint32_t state = 47u;
    uintptr_t write = Polytrak2_ByteAddressToBitAddress(packed);
    for (s32 i = 0; i < count; ++i) {
        const u32 width = 1u + (u32)i % 31u;
        Polytrak2_WriteBitsAndAdvance(&write, width, det_next(&state) & ((1u << width) - 1u));
    }
    uintptr_t read = Polytrak2_ByteAddressToBitAddress(packed);
    for (s32 i = 0; i < count; ++i) {
        const u32 width = 1u + (u32)i % 31u;
        const u32 value = Polytrak2_ReadBitsAndAdvance(&read, width);
        DET(det, value);
        const f32 unit = Polytrak2_UnpackUnitValue((f32)(value & 0xFFu), 8);
        const f32 ranged = Polytrak2_ScaleToRange(unit, -3.0f, 5.0f);
        const float keys[4] = {unit, ranged, det_unit(&state), det_unit(&state)};
        s32 bits[4];
        memcpy(bits, keys, sizeof bits);
        const f32 sample = Bitarray_EvaluateCubicPolynomial(bits[0], bits[1], bits[2], bits[3], 0,
                                                            (f32)i / (f32)count);
        const s32 quantization =
            Bitarray_GetQuantizationBitCount((det_unit(&state) + 1.5f) * 0.01f);
        DET(det, ranged);
        DET(det, sample);
        DET(det, quantization);
    }
    struct {
        void *data;
        s32 bitPos;
    } reader;
    memset(&reader, poison, sizeof reader);
    AnimPool_InitializeBitReader(&reader, packed);
    for (s32 i = 0; i < count; ++i) {
        const s32 value = AnimPool_ReadSignedBits(&reader, 1 + i % 31);
        DET(det, value);
    }
    DET(det, reader.bitPos);
}

static void collision_scenario(Det *det, int poison, uint32_t index) {
    const DetSize size = det_sizes[index];
    uint32_t state = 53u;
    for (int i = 0; i < 128; ++i) {
        CVector3 a = vector_next(&state), b = vector_next(&state), p = vector_next(&state), cross;
        a.x *= (f32)size.width;
        b.z *= (f32)size.height;
        memset(&cross, poison, sizeof cross);
        Graphu64_CrossVectors(&cross, &a, &b);
        det_vector(det, cross);
        Graphu64_NormalizeVec3(&cross.x);
        det_vector(det, cross);
        const f32 distance = CCollision_DistanceToSegment(&a, &b, &p);
        const f32 turn =
            Graphu64_GetAngleDistance(det_unit(&state) * 7.0f, det_unit(&state) * 7.0f);
        DET(det, distance);
        DET(det, turn);
        f32 matrix[16];
        memset(matrix, poison, sizeof matrix);
        Graphu64_MatrixFromEulerXYZ(matrix, det_unit(&state), det_unit(&state), det_unit(&state));
        DET(det, matrix);
        CVector3 moved;
        memset(&moved, poison, sizeof moved);
        Graphu64_TransformPoint(matrix, &p, &moved);
        det_vector(det, moved);
    }
}

enum { VERTICES = 48, VOLUMES = 2 };

/* A model lit by two volumes, one of them flickering, and the level light, then animated for a
 * second. */
static void light_scenario(Det *det, int poison, uint32_t index) {
    const uint32_t hz = det_rates[index];
    static R_Vertex vertices[VERTICES];
    static float normals[VERTICES][3], baked[VERTICES][3];
    static uint32_t slots[VERTICES];
    static Pack_Model pack = {.vertices = vertices,
                              .normals = normals,
                              .baked = baked,
                              .lit_slots = slots,
                              .lit_count = VERTICES,
                              .vertex_count = VERTICES};
    static SceneLightVolume volumes[VOLUMES];
    static PackedMatrixWords placement;
    static union {
        LitModel lit;
        uint8_t bytes[sizeof(LitModel) + (size_t)VERTICES * 7u];
    } block;
    uint32_t state = 59u;
    for (int i = 0; i < VERTICES; ++i) {
        for (int k = 0; k < 3; ++k) {
            vertices[i].position[k] = det_unit(&state) * 30.0f;
            normals[i][k] = det_unit(&state);
            baked[i][k] = det_unit(&state) * 200.0f;
        }
        slots[i] = (uint32_t)i;
    }
    for (int v = 0; v < VOLUMES; ++v) {
        SceneLightVolume *volume = &volumes[v];
        memset(volume, 0, sizeof *volume);
        volume->falloff = 0.5f;
        volume->value = 0.25f;
        volume->flagB9 = 1;
        volume->shape = (u8)v;
        volume->animatedLight = (u8)v;
        volume->animationSeed = 5;
        volume->direction = (CVector3){200.0f, 100.0f, 50.0f};
        volume->axis = (CVector3){0.0f, 0.0f, -1.0f};
        volume->inverse[0] = volume->inverse[5] = volume->inverse[10] = 1.0f / 40.0f;
        volume->inverse[15] = 1.0f;
        volume->bounds.min = (CVector3){-40.0f, -40.0f, -40.0f};
        volume->bounds.max = (CVector3){40.0f, 40.0f, 40.0f};
    }
    float identity[16] = {0};
    identity[0] = identity[5] = identity[10] = identity[15] = 1.0f;
    Graphu64_ConvertMatrixToFixed(identity, &placement);
    for (int i = 0; i < 64; ++i)
        g_lightAnimationOffsetTable[i] = (s8)(i - 32);
    g_sceneLightDirection[0] = 30;
    g_sceneLightDirection[1] = 90;
    g_sceneLightDirection[2] = 60;
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_gameSettings.lightingGamma = 37u;
    memset(&block, poison, sizeof block);
    block.lit.count = VERTICES;
    SceneLightVolume *list[VOLUMES] = {&volumes[0], &volumes[1]};
    Lighting_LightModel(&pack, &placement, 0, list, VOLUMES, 1, &block.lit);
    det_u64(det, block.lit.animated);
    det_bytes(det, block.lit.bytes, (size_t)VERTICES * 7u);
    for (uint32_t frame = 0; frame < hz; ++frame) {
        Lighting_AnimateModel(&block.lit, (s32)frame);
        det_bytes(det, LitModel_Colors(&block.lit), (size_t)VERTICES * 3u);
    }
}

int main(void) {
    det_sweep("animation and curve", animation_scenario, DET_RATES);
    det_sweep("collision and math", collision_scenario, DET_SIZES);
    det_sweep("vertex light", light_scenario, DET_RATES);
    puts("game engine determinism passed");
    return 0;
}

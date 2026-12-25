/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Seeded weighted picks, rumble curves, control mappings, bit arrays and the memory helpers repeat
 * bit for bit. */
#include "COMMON/ACTORRECAT5E0.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "RENDER/ACTOR_LIST_AND_RANDOM_CURVE.H"
#include "SYSTEM/LIST.H"
#include "TYPES.H"
#include "qcommon/com_rng.h"

#include "determinism.h"

#include <stdlib.h>

/* The engine's own declarations of these units are scattered or missing. */
extern void Lists_ClearWeightedTable(WeightedTable *table);
extern s32 Lists_AppendWeightedEntry(WeightedTable *table, s16 value, s16 weight);
extern s16 Lists_ChooseWeightedEntry(s16 *entries);
extern s16 Lists_ChooseWeightedTableEntry(WeightedTable *table);
extern void Rumble_InitPoolNodes(void *pool, void *nodes, s32 count);
extern void Rumble_RecycleFinishedEffectNodes(void *pool);
extern void Rumble_FreeAllPoolNodes(void *pool);
extern f32 Rumble_GetSpatialEffectLevel(struct RumbleNodePoolView *pool, CVector3 position);
extern void Control_InitializeCurvePlayer(SampledEffectCurveState *record, void *curve);
extern void Control_UpdateControllerInput(ControllerProfile *state, s8 x, s8 y, u32 buttons);
extern void Control_CommitProfileInput(void *profile);
extern int Control_IsStartPressed(struct ControllerProfile *profile);
extern unsigned int Control_IsAButtonPressed(struct ControllerProfile *profile);
extern int Control_IsButtonBSet(struct ControllerProfile *profile);
extern int Control_IsLeftPressed(struct ControllerProfile *profile);
extern int Control_IsRightPressed(struct ControllerProfile *profile);
extern int Control_IsNavUp(void *profile);
extern int Control_IsNavDown(void *profile);
extern int Defs_GetBitArrayByteCount(int bits);
extern s32 Defs_TestBit(void *array, s32 index);
extern void Defs_SetBitValue(u8 *array, s32 index, s32 set);
extern void Defs_ToggleBit(u8 *array, s32 index);
extern void Defs_MoveMemory(u8 *destination, u8 *source, s32 bytes);
extern s32 Defs_CompareMemory(u8 *left, u8 *right, s32 bytes);
extern s32 Defs_FindSortedValue(void *entries, s32 count, s32 value);
extern s32 Defs_FindSortedGroupRange(u32 *keys, s32 count, u32 group, s32 *first, s32 *last);
extern unsigned int Bitarray_GetWordBitOffset(unsigned int value);
extern s32 Bitarray_GetQuantizationBitCount(f32 error);
extern f32 Bitarray_EvaluateCubicPolynomial(s32 constant, s32 linear, s32 quadratic, s32 cubic,
                                            s32 unused, f32 time);

static void weighted_scenario(Digest *digest) {
    Com_RngReseed(digest->state);
    for (int round = 0; round < 200; round++) {
        s16 pairs[25 * 2];
        WeightedTable table;
        memset(pairs, digest->poison, sizeof pairs);
        memset(&table, digest->poison, sizeof table);
        Lists_ClearWeightedTable(&table);
        const int count = 1 + (int)(next_input(digest) % 24u);
        for (int i = 0; i < count; i++) {
            s16 *pair = &pairs[(size_t)i * 2u];
            pair[0] = (s16)(next_input(digest) % 984u);
            pair[1] = (s16)(1u + next_input(digest) % 37u);
            digest_int(digest, Lists_AppendWeightedEntry(&table, pair[0], pair[1]));
        }
        pairs[(size_t)count * 2u] = -1;
        for (int draw = 0; draw < 8; draw++) {
            digest_int(digest, Lists_ChooseWeightedEntry(pairs));
            digest_int(digest, Lists_ChooseWeightedTableEntry(&table));
        }
    }
}

/* Curve effects at every tick rate: sampled and random curves run in a pool until they end and are
 * recycled. */
static void rumble_scenario(Digest *digest) {
    enum { EFFECTS = 8 };
    Com_RngReseed(digest->state);
    for (int r = 0; r < COUNT_OF(k_tickRates); r++) {
        const int hz = k_tickRates[r];
        struct RumbleNodePoolView pool;
        RumbleEffectNode nodes[EFFECTS];
        struct SampledCurve sampled;
        RandomCurve random;
        memset(&pool, digest->poison, sizeof pool);
        memset(nodes, digest->poison, sizeof nodes);
        sampled.type = 0;
        for (int i = 0; i < 16; i++) {
            sampled.samples[i] = (unsigned char)next_input(digest);
        }
        sampled.length = 1.5f;
        random.type = 1;
        random.period = 0.1f;
        random.minimum = 37;
        random.maximum = 200;
        /* The divisor of a curve step is the build's tick rate, so the scale turns a step into 1 /
         * hz seconds. */
        g_controllerEffectTimeAdvanceScale.value = 60.0f / (f32)hz;
        g_controllerEffectTimeRetreatScale.value = 60.0f / (f32)hz;

        Rumble_InitPoolNodes(&pool, nodes, EFFECTS);
        for (int i = 0; i < EFFECTS; i++) {
            RumbleEffectNode *node = pool.free.head;
            List_RemoveIntrusive(&pool.free, node);
            List_AppendIntrusive(&pool.active, node);
            node->position.x = next_float(digest, 100.0f);
            node->position.y = next_float(digest, 100.0f);
            node->position.z = next_float(digest, 100.0f);
            node->value0 = 50.0f + next_float(digest, 50.0f);
            node->value1 = next_float(digest, 1.0f);
            node->owner = NULL;
            Control_InitializeCurvePlayer(&node->amplitudeHandle, &sampled);
            Control_InitializeCurvePlayer(&node->lifetimeHandle,
                                          i % 2 ? (void *)&random : (void *)&sampled);
        }
        for (int tick = 0; tick < hz * 2; tick++) {
            Rumble_RecycleFinishedEffectNodes(&pool);
            CVector3 listener = {next_float(digest, 10.0f), 0.0f, 0.0f};
            digest_float(digest, Rumble_GetSpatialEffectLevel(&pool, listener));
            digest_int(digest, pool.active.count);
        }
        Rumble_FreeAllPoolNodes(&pool);
        digest_int(digest, pool.free.count);
    }
}

/* Every stick position and random button words, committed frame by frame and read back through the
 * mappings. */
static void control_scenario(Digest *digest) {
    static ControllerProfile profile;
    memset(&profile, 0, sizeof profile);
    profile.connected = 1;
    for (int step = 0; step < 4096; step++) {
        const s8 x = (s8)next_input(digest);
        const s8 y = (s8)next_input(digest);
        const u32 buttons = next_input(digest) % 5u == 0u ? 0u : next_input(digest) & 0xFFFFu;
        Control_UpdateControllerInput(&profile, x, y, buttons);
        Control_CommitProfileInput(&profile);
        digest_int(digest, profile.previousStickX);
        digest_int(digest, profile.previousStickY);
        digest_int(digest, profile.buttons);
        digest_int(digest, profile.pressedButtons);
        digest_int(digest, profile.buttonState);
        digest_int(digest, Control_IsStartPressed(&profile));
        digest_int(digest, Control_IsAButtonPressed(&profile));
        digest_int(digest, Control_IsButtonBSet(&profile));
        digest_int(digest, Control_IsLeftPressed(&profile));
        digest_int(digest, Control_IsRightPressed(&profile));
        digest_int(digest, Control_IsNavUp(&profile));
        digest_int(digest, Control_IsNavDown(&profile));
    }
}

/* Bit arrays of one bit up to 20000 x 10984. Every bit is written before it is read, and the guard
 * byte stays. */
static void bit_scenario(Digest *digest) {
    for (int s = 0; s < COUNT_OF(k_sizes); s++) {
        const int bits = k_sizes[s].width * k_sizes[s].height;
        const int bytes = Defs_GetBitArrayByteCount(bits);
        u8 *array = malloc((size_t)bytes + 1u);
        Test_Check(array != NULL, "a bit array is allocated");
        memset(array, digest->poison, (size_t)bytes + 1u);
        digest_int(digest, bytes);
        for (int step = 0; step < 2000; step++) {
            const s32 index = step == 0 ? bits - 1 : (s32)(next_input(digest) % (u32)bits);
            Defs_SetBitValue(array, index, (s32)(next_input(digest) & 1u));
            digest_int(digest, Defs_TestBit(array, index));
            Defs_ToggleBit(array, index);
            digest_int(digest, Defs_TestBit(array, index));
        }
        Test_Check(array[bytes] == (u8)digest->poison, "the bit after the array stays");
        free(array);
        digest_int(digest, Bitarray_GetWordBitOffset((unsigned)bits));
    }
    for (int i = 1; i <= 984; i++) {
        digest_int(digest, Bitarray_GetQuantizationBitCount((f32)i / 1337.0f));
        s32 c[4];
        for (int k = 0; k < 4; k++) {
            const f32 coefficient = next_float(digest, 37.0f);
            memcpy(&c[k], &coefficient, sizeof c[k]);
        }
        digest_float(digest,
                     Bitarray_EvaluateCubicPolynomial(c[0], c[1], c[2], c[3], 0, (f32)i / 984.0f));
    }
}

/* Overlapping moves, equal compares and searches of sorted tables. */
static void memory_helper_scenario(Digest *digest) {
    static u32 words[1024];
    u32 keys[419];
    s32 sorted[419];
    u8 *bytes = (u8 *)words;
    memset(words, digest->poison, sizeof words);
    const size_t size = sizeof words;
    for (size_t i = 0; i < size; i++) {
        bytes[i] = (u8)next_input(digest);
    }
    for (int step = 0; step < 500; step++) {
        const s32 count = (s32)(next_input(digest) % 1999u);
        const u32 from = next_input(digest) % 2000u;
        const u32 to = next_input(digest) % 2000u;
        Defs_MoveMemory(bytes + to, bytes + from, count);
        Defs_MoveMemory(bytes + (to & ~3u), bytes + (from & ~3u), (s32)((u32)count & ~3u));
        digest_bytes(digest, words, sizeof words);
        digest_int(digest, Defs_CompareMemory(bytes + to, bytes + to, count));
        /* Unaligned operands take the byte walk. */
        digest_int(digest, Defs_CompareMemory(bytes + (to | 1u), bytes + (from | 1u), count));
    }
    u32 key = 0;
    for (int i = 0; i < COUNT_OF(keys); i++) {
        key += next_input(digest) % 3u;
        keys[i] = key;
        sorted[i] = i * 7;
    }
    for (u32 wanted = 0; wanted <= key + 1u; wanted++) {
        s32 first = -1;
        s32 last = -1;
        digest_int(digest, Defs_FindSortedGroupRange(keys, COUNT_OF(keys), wanted, &first, &last));
        digest_int(digest, first);
        digest_int(digest, last);
        digest_int(digest, Defs_FindSortedValue(sorted, COUNT_OF(sorted), (s32)wanted));
    }
}

int main(void) {
    check_deterministic("weighted picks follow the seed", weighted_scenario);
    check_deterministic("rumble curves give one level", rumble_scenario);
    check_deterministic("the control mappings repeat", control_scenario);
    check_deterministic("the bit arrays repeat", bit_scenario);
    check_deterministic("the memory helpers repeat", memory_helper_scenario);
    return 0;
}

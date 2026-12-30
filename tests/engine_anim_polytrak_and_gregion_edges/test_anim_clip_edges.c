/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The per node clip cache, the pack readers, frame selection, the joint samplers and the signed bit
 * reader. */
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>

#include "COMMON/ANIMATION_TRACK.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OBJRECAT5F14.H"
#include "PORT/ANIM_CLIP.H"
#include "assets/tests/anim_clip_pack.h"
#include "test_check.h"

extern void Polytrak2_InterpolateJointTranslation(void *links, s32 joint, void *out);
extern void Polytrak2_InterpolateJointQuaternion(void *links, s32 joint, void *out);
extern void Gastate_ResetAnimationReference(void *record);
extern s32 Gastate_IsAnimationResourceRetained(void *state);
extern s32 Gastate_RequestAnimationResource(void *state, void *table, s32 group, s32 id);
extern void AnimPool_InitializeBitReader(BitReader *reader, void *data);
extern s32 CBitReader_ReadBits(BitReader *reader, s32 count);
extern s32 AnimPool_ReadSignedBits(BitReader *reader, s32 count);

static _Alignas(8) uint8_t pack[4096];
static size_t packSize;

static const void *node(uintptr_t n) {
    return (const void *)(0x100000u + n * 8u);
}

static void word_set(uint8_t *at, size_t index, uint32_t value) {
    memcpy(at + index * 4u, &value, 4u);
}

static void test_refused_tables(void) {
    static _Alignas(8) uint8_t bad[1024];
    Test_Check(Anim_ClipForResource(node(1), NULL) == NULL, "no pack gives no clip");
    Test_Check(Anim_ClipForResource(node(1), pack + 1) == NULL, "a misaligned pack is refused");
    const uint32_t counts[] = {0u, 1u, 5u, 65u, 0x7FFFFFFFu, UINT32_MAX};
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; i++) {
        word_set(bad, 0, counts[i]);
        Test_Check(Anim_ClipForResource(node(1), bad) == NULL,
                   "a section count outside the pack range is refused");
    }
    word_set(bad, 0, 6u);
    word_set(bad, 7, 31u); /* the total is smaller than the table itself */
    Test_Check(Anim_ClipForResource(node(1), bad) == NULL,
               "a total below the table size is refused");
    word_set(bad, 7, 32u); /* a table and nothing else: the decoder refuses it */
    for (int i = 1; i < 7; i++) {
        word_set(bad, (size_t)i, 32u);
    }
    Test_Check(Anim_ClipForResource(node(1), bad) == NULL,
               "an empty pack is refused by the decoder");
    Test_Check(Anim_ClipForResource(node(1), bad) == NULL, "a refused pack stays refused");
    Anim_ClipDropNode(node(1));
    Test_Check(pack_anim_live_blocks() == 0, "a refused pack leaves no blocks");
}

static void test_cache_reload_and_drop(void) {
    Anim_ClipDropNode(NULL);
    Anim_ClipDropNode(node(999));
    const Pack_AnimClip *clip = Anim_ClipForResource(node(2), pack);
    Test_Check(clip != NULL && clip->jointCount == JOINTS && clip->frameCount == FRAMES,
               "a good pack decodes");
    const long blocks = pack_anim_live_blocks();
    Test_Check(Anim_ClipForResource(node(2), pack) == clip, "the same bytes reuse the clip");
    pack[packSize - 20u] ^= 0x55u;
    Test_Check(Anim_ClipForResource(node(2), pack) != NULL,
               "other bytes at the same address decode again");
    Test_Check(pack_anim_live_blocks() == blocks, "the replaced clip was freed");
    pack[packSize - 20u] ^= 0x55u;
    Test_Check(Anim_ClipForResource(node(2), NULL) == NULL,
               "a node that lost its pack has no clip");
    Test_Check(pack_anim_live_blocks() == 0, "the lost clip was freed");
}

/* Every slot of the table, and every slot again after the drops. */
static void test_full_table(void) {
    static _Alignas(8) uint8_t empty[32];
    word_set(empty, 0, 6u);
    for (int i = 1; i < 8; i++) {
        word_set(empty, (size_t)i, 32u);
    }
    for (int round = 0; round < 2; round++) {
        for (uintptr_t n = 0; n < 4095u; n++) {
            Anim_ClipForResource(node(5000u + n), empty);
        }
        Test_Check(Anim_ClipForResource(node(2), pack) != NULL, "the last free slot still decodes");
        for (uintptr_t n = 0; n < 4095u; n++) {
            Anim_ClipDropNode(node(5000u + n));
        }
        Anim_ClipDropNode(node(2));
        Test_Check(pack_anim_live_blocks() == 0, "dropping every node frees every clip");
    }
}

static void test_object_info_and_sections(void) {
    unsigned short info[2] = {1, 2};
    Test_Check(!Anim_ObjectInfoForResource(NULL, info), "object info needs a pack");
    Test_Check(!Anim_ObjectInfoForResource(pack, NULL), "object info needs a destination");
    Test_Check(info[0] == 1 && info[1] == 2, "a refusal leaves the destination alone");
    Test_Check(Anim_ObjectInfoForResource(pack, info) && info[0] == 9 && info[1] == 0x3F80,
               "object info reads");
    /* An object names a pack of two sections, far fewer than the six of a clip. */
    static _Alignas(8) uint8_t object[72];
    const uint32_t table[] = {2u, 16u, 48u, 72u};
    for (size_t i = 0; i < 4; i++) {
        word_set(object, i, table[i]);
    }
    word_set(object, 11, 0x3F800003u);
    Test_Check(Anim_ObjectInfoForResource(object, info) && info[0] == 3 && info[1] == 0x3F80,
               "the info of an object reads from its short pack");
    Test_Check(Anim_ClipForResource(node(1), object) == NULL, "a short pack is no clip");
    Anim_ClipDropNode(node(1));

    int key = 77;
    int size = 88;
    Test_Check(!Anim_LocateSection(NULL, 0, 0, &key, &size), "no pack has no section");
    Test_Check(!Anim_LocateSection(pack + 2, 0, 0, &key, &size),
               "a misaligned pack has no section");
    Test_Check(!Anim_LocateSection(pack, 0, -1, &key, &size), "a negative index is refused");
    Test_Check(!Anim_LocateSection(pack, 0, INT_MIN, &key, &size), "the lowest index is refused");
    Test_Check(!Anim_LocateSection(pack, 0, 7, &key, &size), "an index past the table is refused");
    Test_Check(!Anim_LocateSection(pack, 0, 0, NULL, &size), "a key destination is required");
    Test_Check(!Anim_LocateSection(pack, 0, 0, &key, NULL), "a size destination is required");
    Test_Check(!Anim_LocateSection(pack, INT_MAX, 0, &key, &size), "a key past INT_MAX is refused");
    Test_Check(key == 77 && size == 88, "refusals write nothing");
    Test_Check(Anim_LocateSection(pack, INT_MIN, 0, &key, &size) && key < 0 && size > 0,
               "a low bank key adds");

    static _Alignas(8) uint8_t bad[64];
    word_set(bad, 0, 0u);
    Test_Check(!Anim_LocateSection(bad, 0, 0, &key, &size), "an empty table has no section");
    word_set(bad, 0, 2u);
    word_set(bad, 1, 40u);
    word_set(bad, 2, 16u);
    word_set(bad, 3, 0x80000000u);
    Test_Check(!Anim_LocateSection(bad, 0, 0, &key, &size), "a backwards section is refused");
    Test_Check(!Anim_LocateSection(bad, 0, 1, &key, &size), "an end above INT_MAX is refused");
}

/* Whatever the play head holds, the four records stay inside the clip. */
static void test_frame_selection(void) {
    const Pack_AnimClip *clip = Anim_ClipForResource(node(3), pack);
    Test_Check(clip != NULL, "clip for selection");
    const float positions[] = {0.0f,    -0.0f,    FLT_TRUE_MIN, -FLT_TRUE_MIN, 4.999f,
                               5.0f,    6.0f,     -1.5f,        1.0e9f,        -1.0e9f,
                               FLT_MAX, -FLT_MAX, NAN,          INFINITY,      -INFINITY};
    const int32_t counts[] = {0, 1, FRAMES, 37, 984, INT32_MAX, -1, INT32_MIN};
    const int32_t loops[] = {0, 1, 5, 6, 1337, 0xFFFF, -1, INT32_MIN};
    Pack_AnimFrames pick;
    for (size_t p = 0; p < sizeof positions / sizeof positions[0]; p++) {
        for (size_t c = 0; c < sizeof counts / sizeof counts[0]; c++) {
            for (size_t l = 0; l < sizeof loops / sizeof loops[0]; l++) {
                const Pack_AnimPlayState state = {positions[p], counts[c], loops[l]};
                Test_Check(pack_anim_frame_select(clip, &state, &pick), "selection succeeds");
                Test_Check(pick.rotationFirst < FRAMES && pick.rotationNext < FRAMES &&
                               pick.translationFirst < FRAMES && pick.translationNext < FRAMES,
                           "every record stays inside the clip");
            }
        }
    }
    const int rates[] = {1, 37, 984};
    for (size_t r = 0; r < 3; r++) {
        for (int tick = 0; tick <= rates[r] * 2; tick++) {
            const Pack_AnimPlayState state = {(float)tick / (float)rates[r], FRAMES, 0xFFFF};
            Test_Check(pack_anim_frame_select(clip, &state, &pick),
                       "selection at an odd tick rate");
            Test_Check(pick.blend >= 0.0f && pick.blend < 1.0f, "the blend is a fraction");
        }
    }
    const Pack_AnimPlayState still = {0.0f, FRAMES, 0xFFFF};
    Test_Check(!pack_anim_frame_select(NULL, &still, &pick), "no clip selects nothing");
    Test_Check(!pack_anim_frame_select(clip, NULL, &pick), "no state selects nothing");
    Anim_ClipDropNode(node(3));
}

static void test_joint_samplers(void) {
    BoneRotationTrackView view = {0};
    CVector3 moved;
    CQuatern turn;
    const s32 joints[] = {INT_MIN, -1, JOINTS, 256, INT_MAX};

    Polytrak2_InterpolateJointTranslation(&view, 0, &moved);
    Polytrak2_InterpolateJointQuaternion(&view, 0, &turn);
    Test_Check(moved.x == 0.0f && moved.y == 0.0f && moved.z == 0.0f, "no clip translates nothing");
    Test_Check(turn.x == 0.0f && turn.y == 0.0f && turn.z == 0.0f && turn.w == 1.0f,
               "no clip turns nothing");

    view.boneIndexPairs = (void *)Anim_ClipForResource(node(4), pack);
    for (size_t i = 0; i < sizeof joints / sizeof joints[0]; i++) {
        Polytrak2_InterpolateJointTranslation(&view, joints[i], &moved);
        Polytrak2_InterpolateJointQuaternion(&view, joints[i], &turn);
        Test_Check(moved.x == 0.0f && turn.w == 1.0f,
                   "a joint outside the clip samples the identity");
    }
    view.rotationFirst = view.translationFirst = -1;
    view.rotationNext = view.translationNext = INT_MAX;
    Polytrak2_InterpolateJointTranslation(&view, 2, &moved);
    Polytrak2_InterpolateJointQuaternion(&view, 2, &turn);
    Test_Check(moved.x == 0.0f && moved.y == 0.0f && turn.w == 1.0f,
               "a record outside the clip samples the identity");

    const s32 blends[] = {0, 1, -1, INT_MAX, INT_MIN};
    view.rotationFirst = view.translationFirst = 0;
    view.rotationNext = view.translationNext = FRAMES - 1;
    for (size_t b = 0; b < sizeof blends / sizeof blends[0]; b++) {
        /* The view declares the blend as an integer. */
        view.frameBlend = blends[b];
        for (s32 j = 0; j < (s32)JOINTS; j++) {
            Polytrak2_InterpolateJointTranslation(&view, j, &moved);
            Polytrak2_InterpolateJointQuaternion(&view, j, &turn);
        }
    }
    Anim_ClipDropNode(node(4));
    Test_Check(pack_anim_live_blocks() == 0, "samplers own nothing");
}

static void test_state_without_resource(void) {
    struct Anim anim;
    memset(&anim, 0xA5, sizeof anim);
    Gastate_ResetAnimationReference(&anim);
    Test_Check(anim.current == -1 && anim.next == 0 && anim.time == 0.0f && anim.frames == 0,
               "reset clears");
    Test_Check(anim.resource == NULL && anim.active == 1 && anim.blending == 0,
               "reset leaves no resource");
    Test_Check(!Gastate_IsAnimationResourceRetained(&anim), "no resource is not retained");
    anim.resource = (void *)pack;
    Test_Check(!Gastate_RequestAnimationResource(&anim, NULL, 0, -1), "animation -1 loads nothing");
    Test_Check(anim.resource == NULL, "animation -1 lets the resource go");
}

static void test_signed_bits(void) {
    uint8_t bytes[8] = {0x01, 0x7F, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0x7F};
    BitReader reader;
    AnimPool_InitializeBitReader(&reader, bytes);
    Test_Check(CBitReader_ReadBits(&reader, 0) == 0 && CBitReader_ReadBits(&reader, -5) == 0,
               "no bits read zero");
    Test_Check(reader.bitPos == 0, "an empty read stays put");
    Test_Check(AnimPool_ReadSignedBits(&reader, 8) == 1, "a positive byte");
    Test_Check(AnimPool_ReadSignedBits(&reader, 8) == 127, "the highest positive byte");
    reader.bitPos = 32;
    Test_Check(CBitReader_ReadBits(&reader, 31) == INT_MAX, "31 set bits");
}

int main(void) {
    packSize = build_pack(pack, sizeof pack, PACK_ANIM_ORDER_HOST);
    test_refused_tables();
    test_cache_reload_and_drop();
    test_full_table();
    test_object_info_and_sections();
    test_frame_selection();
    test_joint_samplers();
    test_state_without_resource();
    test_signed_bits();
    return 0;
}

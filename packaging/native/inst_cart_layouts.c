/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The layout tables and the world map of inst_cart_convert.h. */
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "packaging/native/inst_cart_convert.h"

/* Table builders. L is the layout's enumerator prefix and n the type name, so L_n is the type id. */
#define REC(L, n, w) [L##_##n] = {.name = #n, .kind = INST_CART_RECORD, .record = {.widths = w}}
#define RECREFS(L, n, w, ...)                                                                           \
    [L##_##n] = {.name = #n, .kind = INST_CART_RECORD,                                                  \
                 .record = {.widths = w, .refs = (const InstCartRef[]){__VA_ARGS__},                    \
                            .ref_count = sizeof((const InstCartRef[]){__VA_ARGS__}) / sizeof(InstCartRef)}}
#define CASES(...)                                                                                      \
    .cases = (const InstCartCase[]){__VA_ARGS__},                                                       \
    .case_count = sizeof((const InstCartCase[]){__VA_ARGS__}) / sizeof(InstCartCase)
#define VAR(L, n, off, wid, ...)                                                                        \
    [L##_##n] = {.name = #n, .kind = INST_CART_VARIANT, .select = {.offset = off, .width = wid, CASES(__VA_ARGS__)}}
#define SLOTS(L, n, cnt, str, rest_type, off, wid, stp, ...)                                            \
    [L##_##n] = {.name = #n, .kind = INST_CART_SLOTS,                                                   \
                 .slots = {.count = cnt, .stride = str, .rest = rest_type,                              \
                           .select = {.offset = off, .width = wid, .step = stp, CASES(__VA_ARGS__)}}}
#define TAIL(L, n, head_type, element_type)                                                             \
    [L##_##n] = {.name = #n, .kind = INST_CART_TAIL, .tail = {.head = head_type, .element = element_type}}
#define COUNTED(L, n, head_type, element_type, expr)                                                    \
    [L##_##n] = {.name = #n, .kind = INST_CART_COUNTED,                                                 \
                 .counted = {.head = head_type, .element = element_type, .count = expr}}
#define CHAIN(L, n, head_type, block_type, count_expr, payload_expr)                                    \
    [L##_##n] = {.name = #n, .kind = INST_CART_CHAIN,                                                   \
                 .chain = {.head = head_type, .block = block_type, .count = count_expr, .payload = payload_expr}}
#define PACKED(L, n, inner_type) [L##_##n] = {.name = #n, .kind = INST_CART_PACKED, .inner = inner_type}
#define LEAF(L, n, inner_type) [L##_##n] = {.name = #n, .kind = INST_CART_LEAF, .inner = inner_type}
#define PLANES(L, n, inner_type) [L##_##n] = {.name = #n, .kind = INST_CART_PLANES, .inner = inner_type}
#define EACH(L, n, inner_type) [L##_##n] = {.name = #n, .kind = INST_CART_DIRECTORY_EACH, .inner = inner_type}
#define DIR(L, n, ...)                                                                                  \
    [L##_##n] = {.name = #n, .kind = INST_CART_DIRECTORY,                                               \
                 .directory = {.sections = (const InstCartTypeId[]){__VA_ARGS__},                       \
                               .count = sizeof((const InstCartTypeId[]){__VA_ARGS__}) / sizeof(InstCartTypeId)}}
#define DIR_RAW(L, n) [L##_##n] = {.name = #n, .kind = INST_CART_DIRECTORY, .directory = {.sections = nullptr, .count = 0}}
#define TAGGED(L, n, off, wid, ...)                                                                     \
    [L##_##n] = {.name = #n, .kind = INST_CART_DIRECTORY_TAGGED,                                        \
                 .select = {.offset = off, .width = wid, CASES(__VA_ARGS__)}}
/* One scalar count: multiply * field / divide. Two scalars: multiply * a * b / divide. */
#define COUNT1(o, w, m, d) {.terms = {{o, w}}, .term_count = 1, .multiply = m, .divide = d}
#define COUNT2(o1, w1, o2, w2, m, d) {.terms = {{o1, w1}, {o2, w2}}, .term_count = 2, .multiply = m, .divide = d}

/* The event tag of the animation and particle records picks one of six value records. */
#define EVENT_CASES(h, w, d, b, q, e)                                                                   \
    {0, h}, {23, h}, {29, h}, {1, w}, {5, w}, {6, w}, {7, w}, {8, w}, {10, w}, {11, w}, {14, w}, {22, w}, \
    {24, w}, {26, w}, {27, w}, {28, w}, {30, w}, {31, w}, {32, w}, {33, w}, {34, w}, {35, w}, {36, w},   \
    {2, d}, {3, d}, {4, d}, {15, d}, {16, d}, {17, d}, {18, d}, {19, d}, {20, d}, {25, d}, {9, b},       \
    {12, q}, {13, q}, {21, e}

/* A layout of one leaf of one record, stored packed: record, leaf, stream. */
#define SIMPLE(symbol, leaf_name, element_name, widths_text)                                            \
    static const InstCartType symbol##_types[3] = {                                                     \
        {.name = element_name, .kind = INST_CART_RECORD, .record = {.widths = widths_text}},            \
        {.name = leaf_name, .kind = INST_CART_LEAF, .inner = 0},                                        \
        {.name = leaf_name "Stream", .kind = INST_CART_PACKED, .inner = 1}};                            \
    static const InstCartLayout symbol = {.name = leaf_name, .types = symbol##_types, .type_count = 3, .root = 2}

/* Groups 17, 19, 2 and 10, 12, 14, 15 */
SIMPLE(layout_graphic_set_types, "GraphicSetTypes", "u32", "4");
SIMPLE(layout_link_group_types, "LinkGroupTypes", "u32", "4");
SIMPLE(layout_object_types, "SceneModelIdTable", "u16", "2");
SIMPLE(layout_dynamic_lights, "DynamicLights", "CROMDynamicLight_t", "2 2 1 1 1 1");
SIMPLE(layout_rumble_labels, "Table", "Record", "22");
SIMPLE(layout_rumble_keys, "Table", "Record", "4");

/* Group 20, stored as it is with no record in any cartridge, and group 22, whose one record is a name of 16 bytes. The game
 * reads neither. */
static const InstCartType empty_types[2] = {
    {.name = "u8", .kind = INST_CART_RECORD, .record = {.widths = "1"}},
    {.name = "Empty", .kind = INST_CART_LEAF, .inner = 0}};
static const InstCartLayout layout_empty = {.name = "Empty", .types = empty_types, .type_count = 2, .root = 1};
SIMPLE(layout_names, "Names", "Name", "1111 1111 1111 1111");

/* Group 1: CIntelligenceDirectory */
enum {
    IN_CIntelligenceDirectory, IN_CIntelligence_t_Static, IN_CIntelligence_t_Enemy, IN_CIntelligence_t_Platform,
    IN_CIntelligence_t_Generator, IN_CIntelligence_t_Turret, IN_CIntelligence_t_Throwable, IN_CIntelligence_t_Door,
    IN_CIntelligence_t_Destructible, IN_CIntelligence_t_Pickup, IN_CIntelligence_t_InteractiveAnim,
    IN_CIntelligence_t_Action, IN_CIntelligence_t_Player, IN_CIntelligence_t_Morpher, IN_CIntelligence_t_WarpEntrance,
    IN_CIntelligence_t_WeatherGenerator, IN_CIntelligenceDirectoryStream, IN_COUNT
};
static const InstCartType intelligence_types[IN_COUNT] = {
    TAGGED(IN, CIntelligenceDirectory, 0, 4, {0, IN_CIntelligence_t_Static}, {1, IN_CIntelligence_t_Enemy},
           {2, IN_CIntelligence_t_Platform}, {3, IN_CIntelligence_t_Generator}, {4, IN_CIntelligence_t_Turret},
           {5, IN_CIntelligence_t_Throwable}, {6, IN_CIntelligence_t_Door}, {7, IN_CIntelligence_t_Destructible},
           {8, IN_CIntelligence_t_Pickup}, {9, IN_CIntelligence_t_InteractiveAnim}, {10, IN_CIntelligence_t_Action},
           {11, IN_CIntelligence_t_Player}, {12, IN_CIntelligence_t_Morpher}, {13, IN_CIntelligence_t_WarpEntrance},
           {14, IN_CIntelligence_t_WeatherGenerator}),
    REC(IN, CIntelligence_t_Static, "4 4 4 2 1 1 1 1 1 1 4 4 4 4 4"),
    REC(IN, CIntelligence_t_Enemy,
        "4 4 4 2 1 1 1 1 1 1 4 4 4 4 4 4 4 4 4 4 4 1 1 2 2 1 1 1 1 1 1 4 4 4 4 4 4 1 1 1 "
        "1 1 1 1 1 1 1 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2"),
    REC(IN, CIntelligence_t_Platform,
        "4 4 4 2 1 1 1 1 1 1 4 2 2 4 4 4 4 4 4 4 4 1 1 1 1 4 4 4 4 4 4 4 4 4 4 4 4 4"),
    REC(IN, CIntelligence_t_Generator, "4 4 4 2 1 1 1 1 1 1 4 4 2 2 4 4 2 2 4 4 4 2 2"),
    REC(IN, CIntelligence_t_Turret,
        "4 4 4 2 1 1 1 1 1 1 4 4 4 4 4 4 4 4 4 4 4 1 1 2 2 1 1 1 1 1 1 4 4 4 4 4 4 4 4 4 4 4 4 4 4 1 1 1 1"),
    REC(IN, CIntelligence_t_Throwable, "4 4 4 2 1 1 1 1 1 1 4 4 4"),
    REC(IN, CIntelligence_t_Door, "4 4 4 2 1 1 1 1 1 1 4 4 1 1 1 1 4 4"),
    REC(IN, CIntelligence_t_Destructible,
        "4 4 4 2 1 1 1 1 1 1 4 2 2 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 2 2 1 1 1 1 1 1 1 1 1 1 1 1"),
    REC(IN, CIntelligence_t_Pickup, "4 4 4 2 1 1 1 1 1 1 4 4 4 4"),
    REC(IN, CIntelligence_t_InteractiveAnim, "4 4 4 2 1 1 1 1 1 1 4 4"),
    REC(IN, CIntelligence_t_Action, "4 4 4 2 1 1 1 1 1 1 4 4 4 2 1 1 4 2 2 2 1 1"),
    REC(IN, CIntelligence_t_Player,
        "4 4 4 2 1 1 1 1 1 1 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 "
        "4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4"),
    REC(IN, CIntelligence_t_Morpher, "4 4 4 2 1 1 1 1 1 1 4 4 4 4"),
    REC(IN, CIntelligence_t_WarpEntrance, "4 4 4 2 1 1 1 1 1 1 4 4 4 4"),
    REC(IN, CIntelligence_t_WeatherGenerator, "4 4 4 2 1 1 1 1 1 1 2 2 4 4 2 2 2 2 2 2 1 1 1 1 1 1 1 1 4 2 2 4"),
    PACKED(IN, CIntelligenceDirectoryStream, IN_CIntelligenceDirectory)};
static const InstCartLayout layout_intelligence = {.name = "CIntelligenceDirectory", .types = intelligence_types,
                                                   .type_count = IN_COUNT, .root = IN_CIntelligenceDirectoryStream};

/* Group 4: ParticleEffects */
enum {
    PE_ParticleEffects, PE_ParticleEffectWords, PE_ParticleEffectLeaf, PE_u32, PE_CROMParticleEffect_t,
    PE_CROMParticleImpact_t, PE_CROMParticleImpactSlots, PE_CEventValueWords, PE_CEventValueHalves,
    PE_CEventValueDamage, PE_CEventValueBytes, PE_CEventValueQuad, PE_CEventValueEmitter, PE_CEventValueNone,
    PE_CROMParticleOffset_t, PE_CROMParticleRot_t, PE_CROMParticleScale_t, PE_CROMParticleDir_t,
    PE_CROMParticleSineWave_t, PE_CROMParticlePhysics_t, PE_CROMParticleColor_t, PE_CROMParticleGeneral_t,
    PE_ParticleEffectsStream, PE_COUNT
};
static const InstCartType particle_types[PE_COUNT] = {
    DIR(PE, ParticleEffects, INST_CART_RAW, PE_ParticleEffectWords, PE_ParticleEffectLeaf),
    LEAF(PE, ParticleEffectWords, PE_u32),
    LEAF(PE, ParticleEffectLeaf, PE_CROMParticleEffect_t),
    REC(PE, u32, "4"),
    RECREFS(PE, CROMParticleEffect_t, "4 2 1 1 1 1 1 1 2 2 2 1 1 4 r r r r r r r r r", {0, PE_CROMParticleImpact_t},
            {0, PE_CROMParticleOffset_t}, {0, PE_CROMParticleRot_t}, {0, PE_CROMParticleScale_t},
            {0, PE_CROMParticleDir_t}, {0, PE_CROMParticleSineWave_t}, {0, PE_CROMParticlePhysics_t},
            {0, PE_CROMParticleColor_t}, {0, PE_CROMParticleGeneral_t}),
    SLOTS(PE, CROMParticleImpact_t, 14, 8, PE_CROMParticleImpactSlots, 140, 2, 2,
          EVENT_CASES(PE_CEventValueHalves, PE_CEventValueWords, PE_CEventValueDamage, PE_CEventValueBytes,
                      PE_CEventValueQuad, PE_CEventValueEmitter),
          {65535, PE_CEventValueNone}),
    REC(PE, CROMParticleImpactSlots, "2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2"),
    REC(PE, CEventValueWords, "4 4"),
    REC(PE, CEventValueHalves, "2 2 4"),
    REC(PE, CEventValueDamage, "2 2 1 1 1 1"),
    REC(PE, CEventValueBytes, "1 1 1 1 1 1 1 1"),
    REC(PE, CEventValueQuad, "2 2 2 2"),
    REC(PE, CEventValueEmitter, "4 2 1 1"),
    REC(PE, CEventValueNone, "1 1 1 1 1 1 1 1"),
    REC(PE, CROMParticleOffset_t, "4 4 4"),
    REC(PE, CROMParticleRot_t, "4 4 4 4 4 4"),
    REC(PE, CROMParticleScale_t, "4 4 4 4 4 4 4 4 4"),
    REC(PE, CROMParticleDir_t, "4 4 4"),
    REC(PE, CROMParticleSineWave_t, "4 4 4 4 4 4"),
    REC(PE, CROMParticlePhysics_t, "4 4 2 2 2 2 2 2 2"),
    REC(PE, CROMParticleColor_t, "1 1 1 1 1 1 1 1 1 1 1 1 1 1 1"),
    REC(PE, CROMParticleGeneral_t, "2 2 1 1 1 1 1 1 1 1 1 1 1 1"),
    PACKED(PE, ParticleEffectsStream, PE_ParticleEffects)};
static const InstCartLayout layout_particles = {.name = "ParticleEffects", .types = particle_types,
                                                .type_count = PE_COUNT, .root = PE_ParticleEffectsStream};

/* Group 18: CinemasIndex, stored as it is */
enum {
    CN_CinemasIndex, CN_CinemaTrackTable, CN_CinemaTrackEntry, CN_CinemaSequence, CN_CinemaSplineParts,
    CN_CinemaSplinePart, CN_CinemaSplinePoints, CN_CinemaSplinePoint, CN_CinemaSplineWeights, CN_CinemaSplineWeight,
    CN_CinemaRecordBlock, CN_CinemaRecord, CN_COUNT
};
#define CINEMA_SEQUENCES_8 CN_CinemaSequence, CN_CinemaSequence, CN_CinemaSequence, CN_CinemaSequence, \
                           CN_CinemaSequence, CN_CinemaSequence, CN_CinemaSequence, CN_CinemaSequence
static const InstCartType cinema_types[CN_COUNT] = {
    DIR(CN, CinemasIndex, CN_CinemaTrackTable, CINEMA_SEQUENCES_8, CINEMA_SEQUENCES_8, CINEMA_SEQUENCES_8,
        CINEMA_SEQUENCES_8, CN_CinemaSequence, CN_CinemaSequence, CN_CinemaSequence, CN_CinemaSequence,
        CN_CinemaSequence),
    LEAF(CN, CinemaTrackTable, CN_CinemaTrackEntry),
    REC(CN, CinemaTrackEntry, "4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4"),
    DIR(CN, CinemaSequence, CN_CinemaSplineParts, CN_CinemaRecordBlock, CN_CinemaRecordBlock, CN_CinemaRecordBlock),
    EACH(CN, CinemaSplineParts, CN_CinemaSplinePart),
    DIR(CN, CinemaSplinePart, CN_CinemaSplinePoints, CN_CinemaSplineWeights, CN_CinemaSplinePoints,
        CN_CinemaSplineWeights, INST_CART_RAW),
    LEAF(CN, CinemaSplinePoints, CN_CinemaSplinePoint),
    REC(CN, CinemaSplinePoint, "4 4 4"),
    LEAF(CN, CinemaSplineWeights, CN_CinemaSplineWeight),
    REC(CN, CinemaSplineWeight, "4"),
    LEAF(CN, CinemaRecordBlock, CN_CinemaRecord),
    REC(CN, CinemaRecord, "4 4")};
static const InstCartLayout layout_cinemas = {.name = "CinemasIndex", .types = cinema_types, .type_count = CN_COUNT,
                                              .root = CN_CinemasIndex};

/* Group 23: BloodlustWeapons */
enum { BW_BloodlustWeapons, BW_CollisionQuery, BW_BloodlustWeaponsStream, BW_COUNT };
static const InstCartType weapon_types[BW_COUNT] = {
    EACH(BW, BloodlustWeapons, BW_CollisionQuery),
    REC(BW, CollisionQuery, "4 4 4 4 4 4 4"),
    PACKED(BW, BloodlustWeaponsStream, BW_BloodlustWeapons)};
static const InstCartLayout layout_weapons = {.name = "BloodlustWeapons", .types = weapon_types,
                                              .type_count = BW_COUNT, .root = BW_BloodlustWeaponsStream};

/* Group 8: WarpDests */
enum { WD_WarpDests, WD_WarpIds, WD_u32, WD_WarpPoints, WD_CROMWarpPoint_t, WD_WarpDestsStream, WD_COUNT };
static const InstCartType warp_types[WD_COUNT] = {
    DIR(WD, WarpDests, WD_WarpIds, WD_WarpPoints),
    LEAF(WD, WarpIds, WD_u32),
    REC(WD, u32, "4"),
    LEAF(WD, WarpPoints, WD_CROMWarpPoint_t),
    REC(WD, CROMWarpPoint_t, "4 4 4 4 2 2"),
    PACKED(WD, WarpDestsStream, WD_WarpDests)};
static const InstCartLayout layout_warps = {.name = "WarpDests", .types = warp_types, .type_count = WD_COUNT,
                                            .root = WD_WarpDestsStream};

/* Group 0: ModelBundle */
enum {
    MD_ModelBundles, MD_ModelBundle, MD_ModelMetadata, MD_ModelFrames, MD_ModelFrameStream, MD_ModelFrame,
    MD_ModelVertices, MD_Vtx, MD_ModelMeshes, MD_ModelMesh, MD_PackedMeshMaterial, MD_ModelAnimations,
    MD_AnimationStream, MD_Animation, MD_AnimationAngles, MD_AnimationAngleHeader, MD_AnimationAngle,
    MD_AnimationBoneIndices, MD_AnimationBoneIndex, MD_AnimationOrientations, MD_AnimationOrientation,
    MD_AnimationRoot, MD_AnimationRootHeader, MD_AnimationEvents, MD_AnimationEvent, MD_AnimationEventWords,
    MD_AnimationEventDamage, MD_AnimationEventHalves, MD_AnimationEventQuad, MD_AnimationEventBytes,
    MD_AnimationEventEmitter, MD_AnimationMotion, MD_AnimationMotionHeader, MD_AnimationTrackBits, MD_AnimationWord,
    MD_AnimationBounds, MD_ModelBounds, MD_ModelBoundsHead, MD_ModelBoundsTail, MD_ModelBindings,
    MD_ModelAnimationKind, MD_ModelParts, MD_ModelNodes, MD_ModelSectionHead, MD_ModelPart, MD_CROMNode, MD_COUNT
};
static const InstCartType model_types[MD_COUNT] = {
    EACH(MD, ModelBundles, MD_ModelBundle),
    DIR(MD, ModelBundle, MD_ModelMetadata, MD_ModelFrames, MD_ModelAnimations, INST_CART_RAW),
    DIR(MD, ModelMetadata, MD_ModelBounds, MD_ModelBindings),
    EACH(MD, ModelFrames, MD_ModelFrameStream),
    PACKED(MD, ModelFrameStream, MD_ModelFrame),
    DIR(MD, ModelFrame, MD_ModelVertices, INST_CART_RAW, MD_ModelMeshes, MD_ModelParts, INST_CART_RAW, MD_ModelNodes),
    LEAF(MD, ModelVertices, MD_Vtx),
    REC(MD, Vtx, "2 2 2 2 2 2 1 1 1 1"),
    EACH(MD, ModelMeshes, MD_ModelMesh),
    DIR(MD, ModelMesh, MD_PackedMeshMaterial, INST_CART_RAW),
    REC(MD, PackedMeshMaterial, "4 4 2 1 1 1 1 1 1 1 1 1 1 2 2"),
    EACH(MD, ModelAnimations, MD_AnimationStream),
    PACKED(MD, AnimationStream, MD_Animation),
    DIR(MD, Animation, MD_AnimationAngles, MD_AnimationBoneIndices, MD_AnimationOrientations, MD_AnimationRoot,
        MD_AnimationEvents, MD_AnimationMotion, MD_AnimationBounds),
    COUNTED(MD, AnimationAngles, MD_AnimationAngleHeader, MD_AnimationAngle, COUNT1(6, 2, 1, 1)),
    REC(MD, AnimationAngleHeader, "4 2 2"),
    REC(MD, AnimationAngle, "2"),
    LEAF(MD, AnimationBoneIndices, MD_AnimationBoneIndex),
    REC(MD, AnimationBoneIndex, "2 2"),
    LEAF(MD, AnimationOrientations, MD_AnimationOrientation),
    REC(MD, AnimationOrientation, "4 4 4 2 2 2 2"),
    DIR(MD, AnimationRoot, MD_AnimationRootHeader, INST_CART_RAW),
    REC(MD, AnimationRootHeader, "2 2 1 1 1 1 4 4"),
    LEAF(MD, AnimationEvents, MD_AnimationEvent),
    VAR(MD, AnimationEvent, 2, 2,
        EVENT_CASES(MD_AnimationEventHalves, MD_AnimationEventWords, MD_AnimationEventDamage,
                    MD_AnimationEventBytes, MD_AnimationEventQuad, MD_AnimationEventEmitter)),
    REC(MD, AnimationEventWords, "2 2 2 2 4 4 4 4 4"),
    REC(MD, AnimationEventDamage, "2 2 2 2 4 4 4 2 2 1 1 1 1"),
    REC(MD, AnimationEventHalves, "2 2 2 2 4 4 4 2 2 4"),
    REC(MD, AnimationEventQuad, "2 2 2 2 4 4 4 2 2 2 2"),
    REC(MD, AnimationEventBytes, "2 2 2 2 4 4 4 1 1 1 1 1 1 1 1"),
    REC(MD, AnimationEventEmitter, "2 2 2 2 4 4 4 4 2 1 1"),
    DIR(MD, AnimationMotion, MD_AnimationMotionHeader, MD_AnimationTrackBits, MD_AnimationTrackBits),
    REC(MD, AnimationMotionHeader, "4 4 4 4 4 4 4 4"),
    TAIL(MD, AnimationTrackBits, MD_AnimationWord, MD_AnimationWord),
    REC(MD, AnimationWord, "4"),
    REC(MD, AnimationBounds, "4 4 4 4 4 4"),
    TAIL(MD, ModelBounds, MD_ModelBoundsHead, MD_ModelBoundsTail),
    REC(MD, ModelBoundsHead, "4 4"),
    /* The last two halves are the definition and the scale, the upper half of a float. */
    REC(MD, ModelBoundsTail, "4 4 4 4 1111 2 2"),
    LEAF(MD, ModelBindings, MD_ModelAnimationKind),
    REC(MD, ModelAnimationKind, "4"),
    TAIL(MD, ModelParts, MD_ModelSectionHead, MD_ModelPart),
    TAIL(MD, ModelNodes, MD_ModelSectionHead, MD_CROMNode),
    REC(MD, ModelSectionHead, "4 4"),
    REC(MD, ModelPart, "4 4 4 4 2 2"),
    REC(MD, CROMNode, "4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 1 1 1 1 4 4")};
static const InstCartLayout layout_models = {.name = "ModelBundle", .types = model_types, .type_count = MD_COUNT,
                                             .root = MD_ModelBundles};

/* Group 5 and the level arena */
enum {
    LV_Levels, LV_Level, LV_CROMLevel_t, LV_RegionsStream, LV_Regions, LV_CROMRegionSet_t, LV_CROMRegionSet_tPlanes,
    LV_CROMCorner_t, LV_CROMCorner_tPlanes, LV_CROMRegion_t, LV_CROMRegion_tPlanes, LV_CROMRegionBlock_t,
    LV_CROMRegionBlock_tPlanes, LV_UntypedStream, LV_Untyped, LV_ObjectInstancesStream, LV_CROMObjectInstance_t,
    LV_CROMObjectInstance_tPlanes, LV_GridStream, LV_Grid, LV_f32Leaf, LV_f32, LV_CROMGridBounds_tLeaf,
    LV_CROMGridBounds_t, LV_ModelSets, LV_ModelSetStream, LV_ModelSet, LV_CROMEfficientStaticInstance_t,
    LV_CROMEfficientStaticInstance_tPlanes, LV_CROMStaticInstance_t, LV_CROMStaticInstance_tPlanes,
    LV_CROMSimpleInstance_t, LV_CROMSimpleInstance_tPlanes, LV_Record76, LV_Record76Planes, LV_SkyLayersStream,
    LV_CROMSkyLayer_tLeaf, LV_CROMSkyLayer_t, LV_LinksStream, LV_Links, LV_u32Leaf, LV_u32, LV_CROMLink_tLeaf,
    LV_CROMLink_t, LV_CornersStream, LV_CROMCornerEnc_tLeaf, LV_CROMCornerEnc_t, LV_NavigationPortalsStream,
    LV_NavigationPortals, LV_NavigationPortal, LV_BytesStream, LV_u8Leaf, LV_u8, LV_Visibility, LV_VisibilityHeader,
    LV_COUNT
};
static const InstCartType level_types[LV_COUNT] = {
    EACH(LV, Levels, LV_Level),
    DIR(LV, Level, LV_CROMLevel_t, LV_RegionsStream, LV_UntypedStream, LV_ObjectInstancesStream, LV_GridStream,
        LV_ModelSets, LV_SkyLayersStream, LV_LinksStream, INST_CART_RAW, LV_CornersStream,
        LV_NavigationPortalsStream, LV_BytesStream, LV_Visibility),
    REC(LV, CROMLevel_t, "4 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1"),
    PACKED(LV, RegionsStream, LV_Regions),
    DIR(LV, Regions, LV_CROMRegionSet_tPlanes, LV_CROMCorner_tPlanes, LV_CROMRegion_tPlanes,
        LV_CROMRegionBlock_tPlanes),
    REC(LV, CROMRegionSet_t, "1 1 1 1 1 1 1 1 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 2 2 2 2 2 2 2 2 1 1 1 1 1 1 1 1 1 1 2"),
    PLANES(LV, CROMRegionSet_tPlanes, LV_CROMRegionSet_t),
    REC(LV, CROMCorner_t, "4 4 4 4"),
    PLANES(LV, CROMCorner_tPlanes, LV_CROMCorner_t),
    REC(LV, CROMRegion_t, "2 2 2 2 2 2 2 2 4"),
    PLANES(LV, CROMRegion_tPlanes, LV_CROMRegion_t),
    REC(LV, CROMRegionBlock_t, "4 4 4 4 4"),
    PLANES(LV, CROMRegionBlock_tPlanes, LV_CROMRegionBlock_t),
    PACKED(LV, UntypedStream, LV_Untyped),
    DIR_RAW(LV, Untyped),
    PACKED(LV, ObjectInstancesStream, LV_CROMObjectInstance_tPlanes),
    REC(LV, CROMObjectInstance_t, "4 4 4 4 4 4 4 2 2 2 2 2 1 1"),
    PLANES(LV, CROMObjectInstance_tPlanes, LV_CROMObjectInstance_t),
    PACKED(LV, GridStream, LV_Grid),
    DIR(LV, Grid, LV_f32Leaf, LV_f32Leaf, LV_f32Leaf, LV_f32Leaf, LV_CROMGridBounds_tLeaf),
    LEAF(LV, f32Leaf, LV_f32),
    REC(LV, f32, "4"),
    LEAF(LV, CROMGridBounds_tLeaf, LV_CROMGridBounds_t),
    REC(LV, CROMGridBounds_t, "4 4 4 4 4"),
    EACH(LV, ModelSets, LV_ModelSetStream),
    PACKED(LV, ModelSetStream, LV_ModelSet),
    DIR(LV, ModelSet, LV_CROMEfficientStaticInstance_tPlanes, LV_CROMStaticInstance_tPlanes,
        LV_CROMSimpleInstance_tPlanes, LV_Record76Planes, LV_Untyped),
    REC(LV, CROMEfficientStaticInstance_t, "4 4 2 2 2 2 2 1 1 1 1 1 1 1 1 1 1"),
    PLANES(LV, CROMEfficientStaticInstance_tPlanes, LV_CROMEfficientStaticInstance_t),
    REC(LV, CROMStaticInstance_t, "4 4 4 4 4 4 4 2 2 2 2 2 2 2 2 2 1 1 1 1 1 1"),
    PLANES(LV, CROMStaticInstance_tPlanes, LV_CROMStaticInstance_t),
    REC(LV, CROMSimpleInstance_t, "4 4 4 4 4 2 2 2 2 2 1 1"),
    PLANES(LV, CROMSimpleInstance_tPlanes, LV_CROMSimpleInstance_t),
    REC(LV, Record76, "4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4 4"),
    PLANES(LV, Record76Planes, LV_Record76),
    PACKED(LV, SkyLayersStream, LV_CROMSkyLayer_tLeaf),
    LEAF(LV, CROMSkyLayer_tLeaf, LV_CROMSkyLayer_t),
    REC(LV, CROMSkyLayer_t, "2 1 1 1 1 1 1 4 4 4 4 4 4 4 4 1 1 1 1"),
    PACKED(LV, LinksStream, LV_Links),
    DIR(LV, Links, LV_u32Leaf, LV_CROMLink_tLeaf, LV_u32Leaf, LV_CROMLink_tLeaf),
    LEAF(LV, u32Leaf, LV_u32),
    REC(LV, u32, "4"),
    LEAF(LV, CROMLink_tLeaf, LV_CROMLink_t),
    REC(LV, CROMLink_t, "4 2 2 2 2 2 1 1 1 1 1 1"),
    PACKED(LV, CornersStream, LV_CROMCornerEnc_tLeaf),
    LEAF(LV, CROMCornerEnc_tLeaf, LV_CROMCornerEnc_t),
    REC(LV, CROMCornerEnc_t, "4 4 4 4"),
    PACKED(LV, NavigationPortalsStream, LV_NavigationPortals),
    LEAF(LV, NavigationPortals, LV_NavigationPortal),
    REC(LV, NavigationPortal, "2 2 1 1"),
    PACKED(LV, BytesStream, LV_u8Leaf),
    LEAF(LV, u8Leaf, LV_u8),
    REC(LV, u8, "1"),
    DIR(LV, Visibility, LV_VisibilityHeader),
    REC(LV, VisibilityHeader, "4 4 4 4 4 4")};
static const InstCartLayout layout_level = {.name = "Level", .types = level_types, .type_count = LV_COUNT,
                                            .root = LV_Level};
static const InstCartLayout layout_levels = {.name = "Levels", .types = level_types, .type_count = LV_COUNT,
                                             .root = LV_Levels};
/* What each level section is as stored: a packed section gives its inner type. */
static const InstCartTypeId level_sections[INST_CART_LEVEL_SECTIONS] = {
    LV_CROMLevel_t, LV_Regions, LV_Untyped, LV_CROMObjectInstance_tPlanes, LV_Grid, LV_ModelSets,
    LV_CROMSkyLayer_tLeaf, LV_Links, INST_CART_RAW, LV_CROMCornerEnc_tLeaf, LV_NavigationPortals, LV_u8Leaf,
    LV_Visibility};

/* Group 11: Swooshes */
enum { SW_Swooshes, SW_Swoosh, SW_CROMSwoosh_t, SW_CROMSwooshPoint_t, SW_SwooshesStream, SW_COUNT };
static const InstCartType swoosh_types[SW_COUNT] = {
    EACH(SW, Swooshes, SW_Swoosh),
    TAIL(SW, Swoosh, SW_CROMSwoosh_t, SW_CROMSwooshPoint_t),
    REC(SW, CROMSwoosh_t, "4 4 4 4 2 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1"),
    REC(SW, CROMSwooshPoint_t, "4 4 2 2"),
    PACKED(SW, SwooshesStream, SW_Swooshes)};
static const InstCartLayout layout_swooshes = {.name = "Swooshes", .types = swoosh_types, .type_count = SW_COUNT,
                                               .root = SW_SwooshesStream};

/* Group 13: Curves */
enum { CV_Curves, CV_CROMCurve_t, CV_CROMCurve_t_Points, CV_CROMCurve_t_Random, CV_CurvesStream, CV_COUNT };
static const InstCartType curve_types[CV_COUNT] = {
    LEAF(CV, Curves, CV_CROMCurve_t),
    VAR(CV, CROMCurve_t, 0, 4, {0, CV_CROMCurve_t_Points}, {1, CV_CROMCurve_t_Random}),
    REC(CV, CROMCurve_t_Points, "4 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 4"),
    REC(CV, CROMCurve_t_Random, "4 4 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1"),
    PACKED(CV, CurvesStream, CV_Curves)};
static const InstCartLayout layout_curves = {.name = "Curves", .types = curve_types, .type_count = CV_COUNT,
                                             .root = CV_CurvesStream};

/* Group 21: BLLevels */
enum { BL_BLLevels, BL_BLLevelStream, BL_BLLevelData, BL_CROMBLLevelData_t, BL_s_BLLevelData, BL_COUNT };
static const InstCartType bloodlust_types[BL_COUNT] = {
    EACH(BL, BLLevels, BL_BLLevelStream),
    PACKED(BL, BLLevelStream, BL_BLLevelData),
    TAIL(BL, BLLevelData, BL_CROMBLLevelData_t, BL_s_BLLevelData),
    REC(BL, CROMBLLevelData_t, "1 1 2 1 1 2 2 2 2 2 2 2 2"),
    REC(BL, s_BLLevelData, "1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 2 1 1")};
static const InstCartLayout layout_bloodlust = {.name = "BLLevels", .types = bloodlust_types,
                                                .type_count = BL_COUNT, .root = BL_BLLevels};

/* Group 9: BinariesIndex */
enum { BI_BinariesIndex, BI_COUNT };
static const InstCartType binaries_types[BI_COUNT] = {DIR_RAW(BI, BinariesIndex)};
static const InstCartLayout layout_binaries = {.name = "BinariesIndex", .types = binaries_types,
                                               .type_count = BI_COUNT, .root = BI_BinariesIndex};

/* Group 3: Texture */
enum { TX_Textures, TX_TextureStream, TX_Texture, TX_CROMTextureFormat_t, TX_Untyped, TX_COUNT };
static const InstCartType texture_types[TX_COUNT] = {
    EACH(TX, Textures, TX_TextureStream),
    PACKED(TX, TextureStream, TX_Texture),
    DIR(TX, Texture, TX_CROMTextureFormat_t, TX_Untyped, TX_Untyped),
    REC(TX, CROMTextureFormat_t, "1 1 1 1 1 1"),
    DIR_RAW(TX, Untyped)};
static const InstCartLayout layout_textures = {.name = "Texture", .types = texture_types, .type_count = TX_COUNT,
                                               .root = TX_Textures};

/* Group 16: Sprites */
enum {
    SP_SpriteBundles, SP_SpriteStream, SP_Sprites, SP_SpriteHead, SP_Entry, SP_ColourEntry, SP_OpacityEntry,
    SP_ColourGrid, SP_OpacityGrid, SP_GridHead, SP_BlockHead, SP_COUNT
};
static const InstCartType sprite_types[SP_COUNT] = {
    EACH(SP, SpriteBundles, SP_SpriteStream),
    PACKED(SP, SpriteStream, SP_Sprites),
    COUNTED(SP, Sprites, SP_SpriteHead, SP_Entry, COUNT1(0, 2, 1, 1)),
    REC(SP, SpriteHead, "2 2 4"),
    VAR(SP, Entry, 4, 1, {0, SP_ColourEntry}, {1, SP_OpacityEntry}),
    RECREFS(SP, ColourEntry, "r 1111", {0, SP_ColourGrid}),
    RECREFS(SP, OpacityEntry, "r 1111", {0, SP_OpacityGrid}),
    CHAIN(SP, ColourGrid, SP_GridHead, SP_BlockHead, COUNT2(0, 2, 2, 2, 1, 1), COUNT2(0, 4, 4, 4, 5, 2)),
    CHAIN(SP, OpacityGrid, SP_GridHead, SP_BlockHead, COUNT2(0, 2, 2, 2, 1, 1), COUNT2(0, 4, 4, 4, 1, 2)),
    REC(SP, GridHead, "2 2 2 2"),
    REC(SP, BlockHead, "4 4")};
static const InstCartLayout layout_sprites = {.name = "Sprites", .types = sprite_types, .type_count = SP_COUNT,
                                              .root = SP_SpriteBundles};

/* Group 6: BitSetTree */
enum { BS_BitSetTree, BS_LevelBitSets, BS_BitSetGroup, BS_BitSet, BS_BitCount, BS_BitSetTreeStream, BS_COUNT };
static const InstCartType bit_set_types[BS_COUNT] = {
    DIR(BS, BitSetTree, BS_LevelBitSets, BS_BitSet),
    EACH(BS, LevelBitSets, BS_BitSetGroup),
    EACH(BS, BitSetGroup, BS_BitSet),
    DIR(BS, BitSet, BS_BitCount, INST_CART_RAW),
    REC(BS, BitCount, "4"),
    PACKED(BS, BitSetTreeStream, BS_BitSetTree)};
static const InstCartLayout layout_bit_sets = {.name = "BitSetTree", .types = bit_set_types,
                                               .type_count = BS_COUNT, .root = BS_BitSetTreeStream};

/* Group 7: LevelBitSetTree */
enum {
    LB_LevelBitSetTree, LB_LevelBitSetGroups, LB_LevelBitSetGroup, LB_BitSet, LB_BitCount, LB_LevelBitSetTreeStream,
    LB_COUNT
};
static const InstCartType level_bit_set_types[LB_COUNT] = {
    DIR(LB, LevelBitSetTree, LB_LevelBitSetGroups),
    EACH(LB, LevelBitSetGroups, LB_LevelBitSetGroup),
    DIR(LB, LevelBitSetGroup, LB_BitSet),
    DIR(LB, BitSet, LB_BitCount, INST_CART_RAW),
    REC(LB, BitCount, "4"),
    PACKED(LB, LevelBitSetTreeStream, LB_LevelBitSetTree)};
static const InstCartLayout layout_level_bit_sets = {.name = "LevelBitSetTree", .types = level_bit_set_types,
                                                     .type_count = LB_COUNT, .root = LB_LevelBitSetTreeStream};

/* The layout of each root group of the world, by group number. */
static const InstCartLayout *const root_layouts[] = {
    [0] = &layout_models,
    [1] = &layout_intelligence,
    [2] = &layout_object_types,
    [3] = &layout_textures,
    [4] = &layout_particles,
    [5] = &layout_levels,
    [6] = &layout_bit_sets,
    [7] = &layout_level_bit_sets,
    [8] = &layout_warps,
    [9] = &layout_binaries,
    [10] = &layout_object_types,
    [11] = &layout_swooshes,
    [12] = &layout_dynamic_lights,
    [13] = &layout_curves,
    [14] = &layout_rumble_labels,
    [15] = &layout_rumble_keys,
    [16] = &layout_sprites,
    [17] = &layout_graphic_set_types,
    [18] = &layout_cinemas,
    [19] = &layout_link_group_types,
    [20] = &layout_empty,
    [21] = &layout_bloodlust,
    [22] = &layout_names,
    [23] = &layout_weapons,
};

const InstCartLayout *inst_cart_root_layout(uint32_t group)
{
    return group < sizeof root_layouts / sizeof *root_layouts ? root_layouts[group] : nullptr;
}

const InstCartLayout *inst_cart_level_layout(void)
{
    return &layout_level;
}

InstCartTypeId inst_cart_level_section_type(uint32_t section)
{
    return section < INST_CART_LEVEL_SECTIONS ? level_sections[section] : INST_CART_RAW;
}

/**
 * Reads a big endian word.
 * @param p Four readable bytes.
 * @return The word.
 */
static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

/* True when the head counts every root group and ends at the size of the world. */
static bool world_head_ok(const uint8_t *world, size_t size)
{
    const size_t head = 4u * (INST_CART_ROOT_GROUPS + 2u);
    if (size < head) return false;
    const bool counted = be32(world) == INST_CART_ROOT_GROUPS && be32(world + 4u + 4u * INST_CART_ROOT_GROUPS) == size;
    return counted && be32(world + 4u) >= head;
}

int inst_cart_world_convert(const uint8_t *world, size_t size, InstCartWorld *out)
{
    if (!out) {
        errno = EINVAL;
        return -1;
    }
    *out = (InstCartWorld){0};
    if (!world) {
        errno = EINVAL;
        return -1;
    }
    if (!world_head_ok(world, size)) {
        errno = EILSEQ;
        return -1;
    }
    for (uint32_t g = 0; g < INST_CART_ROOT_GROUPS; ++g) {
        const uint32_t start = be32(world + 4u + 4u * g), end = be32(world + 8u + 4u * g);
        if (start > end || end > size) {
            errno = EILSEQ;
            return -1;
        }
    }
    for (uint32_t g = 0; g < INST_CART_ROOT_GROUPS; ++g) {
        const InstCartLayout *layout = inst_cart_root_layout(g);
        if (!layout) continue;
        const uint32_t start = be32(world + 4u + 4u * g), end = be32(world + 8u + 4u * g);
        if (inst_cart_convert(layout, layout->root, world + start, end - start, &out->group[g], &out->census)) return -1;
    }
    return 0;
}

void inst_cart_world_free(InstCartWorld *world)
{
    if (!world) return;
    for (uint32_t g = 0; g < INST_CART_ROOT_GROUPS; ++g) inst_cart_buffer_free(&world->group[g]);
    world->census = (InstCartCensus){0};
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The bodies of the dead: when one starts, what throws it, how long it lies and how it is drawn.
 *
 * A pack character falls with the ragdoll of its pack. A base character has none, so its ragdoll is made as it dies: each
 * bone of its cartridge model is the box around the skin it shows, and its own death animation pulls them.
 *
 * g_gibs at HIGH or EXTREME splits a fighter that is blown up or killed far past death into six parts instead: each is a
 * model of its own, cut from the one it showed by its gib sheet, and flies as a box in the same world. A pack character without
 * a sheet stays whole.
 *
 * A body that lies or flies bleeds when a hit reaches it or it strikes the level hard. At those levels it then comes apart by
 * the same rule, counted from its death, or when it strikes fast enough.
 *
 * The renderer glides a body and a part from tick to tick by the poses their draws publish under their addresses, and their
 * contact shadows by the step of their place. A new one is cut, as its memory may have held one that was drawn last tick.
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "PORT/MATCH_ROLES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ACTORRESOURCEHEADER.H"
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "PORT/CAREER_TALLY.H"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/FIGHTER_FALLEN.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/GAME_OPTIONS.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "SYSTEM/FX_SPAWNIMPACTMARK.H"
#include "WORLD/CONTACT_SHADOW.H"
#include "assets/pack_doll.h"
#include "fighter/death_takes.h"
#include "fighter/doll_hang.h"
#include "fighter/doll_skeleton.h"
#include "fighter/fighter_force.h"
#include "fighter/gib_cast.h"
#include "fighter/gib_split.h"
#include "fighter/gore.h"
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
#include "motech/status.h"
#include "qcommon/com_seat.h"
#include "renderer/r_interp.h"
#include "qcommon/com_opaque.h"

extern void GraphU64_PackFixedMatrix(float *source, void *record);
extern void Graphu64_UnpackFixedMatrix(float *matrix, void *record);
extern void **Gobjinst_RequestAnimatedModelVariant(void *actor, s32 variant);
extern s32 Gobjinst_BuildAnimatedPose(void *actor, s32 mode);
extern void Cache_UnlockResource(void *cache, void *resource);
extern s32 Visdata_TestBoxAgainstFrustum(void *planes, void *bounds);
extern void Scene_SampleWorldLighting(Shared_World *world, CVector3 *position, Shared_ParticleLighting *out);
extern void Geometry_InvalidateMaterialKeys(void);
extern void TextLoad_ResetTextureCache(void);
extern s32 g_playerSpecialModelIds[3];
extern s32 Player_GetMaxHealth(void *player);
extern CQuatern Graphu64_BuildDirectionQuaternion(f32 *direction);
extern struct RibbonWorld g_actorParticleScene;

enum {
    SEATS = COM_SEAT_MAX,
    BONES = MOTECH_RAGDOLL_MAX_JOINTS,
    KIND_PLACE = 0, /* a place in the world and nobody in it */
    KIND_ACTOR = 1,
    KIND_PARTICLE = 2,
    STATE_BIG_SWING = 8,    /* of a weapon: its second attack. The first is 4 */
    NODE_IN_USE = 0x600,    /* both use flags of a cache node, so marking it in use does nothing */
    CHARACTER_TAL_SET = 14, /* he rises from his death again */
    FIGURES = 16,           /* split fighters that lie at once */
    EFFECT_SPLASH = 31,     /* the splash of a hit on flesh */
    EFFECT_JET = 138,       /* the jet out of a neck that the Bore opened */
    SOUND_GIB = 2555
};
static constexpr uint32_t GIB_KEY = GEOMETRY_PACK_KEY + 0x200000u; /* model keys of the parts, above those of the menu */
static constexpr float LEAST_THROW = 4.0f; /* metres in a second a part gets */
static constexpr float MOST_THROW = 14.0f;
static constexpr float TRAIL_SPEED = 1.5f;  /* metres in a second a part sprays above */
static constexpr float MARK_SPEED = 2.0f;   /* the least change of velocity that leaves a splat */
static constexpr float MARK_REACH = 0.4f;   /* metres past the farthest corner of a part */
static constexpr float LAID_AROUND = 2.5f;  /* metres of level under a flying part */
static constexpr float BOUNDS_UNITS = 150.0f;
static constexpr float FALL_PER_SECOND = 9.81f;
static constexpr float DRIP_REACH = 12.0f;   /* metres a drop falls. The level is laid at its full height */
static constexpr float FAR_METRES = 900.0f;  /* from the origin: no level reaches there */
static constexpr uint32_t PLAYER_BITS = 0x300000u; /* of the flags of an actor */
static constexpr float UNITS = FIGHTER_UNITS_PER_METRE;
static constexpr float HALF_TURN = 3.14159265f; /* a model at rest faces away from the yaw of its actor */
static constexpr float SINK_SECONDS = 1.0f; /* a body sinks into the ground before it goes */
static constexpr float SINK_METRES = 0.7f;
static constexpr float LOST_METRES = 100.0f;  /* a body this far under its death fell out of the level */
static constexpr float CULL_UNITS = 60.0f;    /* the skin around a joint */
static constexpr float MIDDLE_METRES = 0.9f;  /* the middle of a fighter over its feet */
static constexpr float BLAST_METRES = 4.0f;   /* the least reach of a blast on a body */
static constexpr float BLAST_WIDER = 1.5f;    /* than the way to the one it killed */
static constexpr float BLAST_SPREAD = 1.5f;   /* metres a body reaches around its middle */
static constexpr float QUIET_SECONDS = 0.3f;  /* a swing strikes in several frames and throws once */
static constexpr float SHOT_WHOLE = 0.35f;    /* the share of a shot that moves a whole body */
static constexpr float BLAST_SHOT = 0.25f;    /* a rocket pushes as it hits, its blast does the rest */
static constexpr float BRUISE_SPEED = 6.0f;   /* metres in a second into the level that draw blood. A slump is slower */
static constexpr float SORE_SECONDS = 0.5f;   /* one crash bleeds once */
static constexpr float CRASH_REACH = 1.5f;    /* metres from the middle of a body to what it struck */
static constexpr float CRASH_THROW = 0.5f;    /* the share of that speed the parts keep */
/* The bones of a base character. */
static constexpr float BASE_LEAST = 0.03f; /* metres from the middle to a side */
/* Metres from the middle to a side, and from the joint to the middle. The physics starts no ragdoll with a longer side or a
 * joint much farther out, and the box of a grown fighter gets there. */
static constexpr float BASE_MOST = 2.0f;
static constexpr float BASE_LIGHTEST = 0.5f; /* kilograms */
static constexpr float BASE_HEIGHT = 1.85f;  /* metres of the fighter that weighs the nominal mass */
static constexpr float BASE_HEAVIEST = 6.0f; /* times the nominal mass, for a boss */

typedef uint32_t Record[16];

/* The ragdoll of a base character. The record of bone i is its place times shape[i], which holds the size of the model. */
typedef struct Base {
    Pack_Fighter source;
    MoTechSkeletonJoint joints[BONES];
    MoTechPose bind[BONES];
    MoTechPose stance[BONES];
    Pack_DollBone bones[BONES];
    char names[BONES][8];
    float shape[BONES][9];
} Base;

/* What the wounds of one fighter bleed. */
typedef struct Wounds {
    s32 blood;      /* the flags of its blood effects */
    float color[4]; /* of its cut flesh */
    bool oil;       /* its marks are oil */
    bool marks;     /* its blood marks the level */
} Wounds;

typedef struct Fallen {
    SharedPlayer *player; /* who died, until he plays on */
    FighterDoll *doll;
    FighterDeath look; /* the rig is NULL for a base character */
    Base *base;
    Shared_PlayerSettingsRecord record; /* as it was, for the parts the model shows */
    s8 variation;
    uint32_t key;
    uint32_t block[4];
    CacheResourceNode node;
    Record *records;
    MoTechPose *animation; /* the joints in the death animation now, from the feet and turned as in the world */
    MoTechVec3 feet;       /* of the dead player in the world, in metres */
    MoTechQuat heading;    /* of the fighter as it died */
    Shared_ParticleLighting lighting;
    Box bounds;
    float age, start_y;
    float quiet; /* seconds until a hit around it throws it again */
    bool still; /* it rests and its records show that */
    GibWho who;          /* of a base character, which names its sheet */
    float past, full;    /* points of damage since its death, with the overkill, and of full health */
    MoTechVec3 velocity; /* of its ragdoll a step ago */
    bool loose;          /* it was free of its animation then */
    float sore;          /* seconds until a strike against the level draws blood again */
} Fallen;

/* What a player was in the last frame, and what struck it in this one. */
typedef struct Life {
    const SharedPlayer *player;
    s32 health;
    CVector3 place;
    bool hidden; /* its body lies apart from its actor */
    bool struck;
    MoTechVec3 where, velocity;
    float most;
    MoTechBlast blast; /* no impulse means none */
    float taken;       /* points of health all hits of the frame cost */
    float worst;       /* of one hit, whose weapon says how the parts fly */
    GoreReaction reaction;
} Life;

/* One part of a split fighter. No body means it is not there. */
typedef struct Piece {
    MoTechBodyId body;
    uint32_t block[4];
    CacheResourceNode node;
    Record record;
    MoTechVec3 wound, velocity;
    Shared_ParticleLighting lighting;
    Box bounds;
    MoTechVec3 half; /* of the box of the part in metres, along its own axes */
    CVector3 foot;   /* under its middle at its lowest point */
    f32 reach;       /* half its widest extent over the ground, in units */
    bool still;      /* it rests and does not sink */
    bool landed;     /* it came to rest and left its mark there */
} Piece;

typedef struct Gibbed {
    SharedPlayer *player; /* who died, until he plays on */
    Shared_PlayerSettingsRecord record;
    s8 variation;
    GoreTier tier;
    Wounds wounds;
    uint32_t puff;   /* the number of the last puff of the trail */
    uint32_t frames; /* thirtieths of a second of its age */
    bool puffs;      /* this step leaves a puff of the trail */
    float age, start_y;
    Piece piece[GIB_PARTS];
} Gibbed;

static const MoTechPhysicsApi *s_physics;
static FighterDolls *s_dolls;
static Fallen *s_fallen[FIGHTER_DOLLS_MOST]; /* the oldest first */
static size_t s_count;
static Life s_lives[SEATS];
static Gibbed *s_gibbed[FIGURES];
static const FighterDoll *s_struck; /* the body that stopped a projectile last */
static MoTechRng s_rng; /* seeded anew for each level, so a replayed fight throws the same way */
static FighterRehearsal s_rehearsal; /* how the deaths of the death stage are played, when it is on */

static MoTechVec3 metres(CVector3 v) {
    return motech_vec3(v.x / UNITS, v.y / UNITS, v.z / UNITS);
}

static CVector3 units(MoTechVec3 v) {
    return (CVector3){v.x * UNITS, v.y * UNITS, v.z * UNITS};
}

static Life *life_of(const SharedPlayer *player) {
    if (player->playerIndex < 0 || player->playerIndex >= SEATS)
        G_Fatal("Fighter: player %d has no seat", player->playerIndex);
    return &s_lives[player->playerIndex];
}

static void check(int status, const char *what) {
    if (status < 0)
        G_Fatal("Fighter: %s of a body was refused (%s)", what, motech_status_name(status));
}

/* ---- the list of bodies ---- */

static void end_fallen(size_t at) {
    Fallen *fallen = s_fallen[at];
    if (s_struck == fallen->doll)
        s_struck = NULL;
    FighterDoll_End(fallen->doll);
    free(fallen->base);
    free(fallen->records);
    free(fallen->animation);
    free(fallen);
    s_count--;
    memmove((void *)&s_fallen[at], (void *)&s_fallen[at + 1], (s_count - at) * sizeof *s_fallen);
}

static uint32_t key_of(size_t slot, size_t part) {
    return GIB_KEY + (uint32_t)(slot * GIB_PARTS + part);
}

static void end_piece(size_t slot, size_t part) {
    Piece *piece = &s_gibbed[slot]->piece[part];
    if (piece->body == 0)
        return;
    const MoTechCharacterWorld world = FighterDolls_World(s_dolls);
    if (world.api->body_destroy(world.world, piece->body) != MOTECH_OK)
        G_Fatal("Fighter: a part of a body was not there to take away");
    Geometry_ModelDrop(key_of(slot, part));
    piece->body = 0;
}

static void end_gibbed(size_t slot) {
    if (s_gibbed[slot] == NULL)
        return;
    for (size_t part = 0; part < GIB_PARTS; ++part)
        end_piece(slot, part);
    free(s_gibbed[slot]);
    s_gibbed[slot] = NULL;
}

/* Takes the whole bodies away as ragdolls are switched off. Split fighters stay. */
static void end_corpses(void) {
    while (s_count > 0) {
        if (s_fallen[s_count - 1]->player != NULL)
            life_of(s_fallen[s_count - 1]->player)->hidden = false;
        end_fallen(s_count - 1);
    }
}

/* Makes room for one more: the oldest body that rests goes first, then the oldest. */
static void end_oldest(void) {
    for (size_t i = 0; i < s_count; ++i) {
        if (FighterDoll_Rests(s_fallen[i]->doll)) {
            end_fallen(i);
            return;
        }
    }
    end_fallen(0);
}

void Fighter_LevelLeft(void) {
    while (s_count > 0)
        end_fallen(s_count - 1);
    for (size_t slot = 0; slot < FIGURES; ++slot)
        end_gibbed(slot);
    motech_rng_seed(&s_rng, 1, 1);
    FighterDolls_Destroy(s_dolls);
    s_dolls = NULL;
    memset(s_lives, 0, sizeof s_lives);
}

void Fighter_FallenBind(const MoTechPhysicsApi *physics) {
    Fighter_LevelLeft();
    s_physics = physics;
}

FighterDolls *Fighter_FallenWorld(void) {
    if (s_dolls != NULL)
        return s_dolls;
    if (s_physics == NULL || FighterDolls_Create(s_physics, Fighter_Ground, &s_dolls) != MOTECH_OK)
        G_Fatal("Fighter: there is no ragdoll world");
    return s_dolls;
}

void Fighter_FallenDropLook(int number) {
    for (size_t i = s_count; i-- > 0;) {
        if (s_fallen[i]->look.rig != NULL && s_fallen[i]->look.number == number)
            end_fallen(i);
    }
}

bool Fighter_HasFallen(const SharedPlayer *player) {
    return life_of(player)->hidden && player->health == 0;
}

void Fighter_FallenLeave(SharedPlayer *player) {
    life_of(player)->hidden = false;
    life_of(player)->player = NULL;
    for (size_t i = s_count; i-- > 0;) {
        if (s_fallen[i]->player != player)
            continue;
        s_fallen[i]->player = NULL;
        if (G_OptionInt("g_corpsefade") == 0)
            end_fallen(i);
    }
    for (size_t slot = 0; slot < FIGURES; ++slot) {
        if (s_gibbed[slot] == NULL || s_gibbed[slot]->player != player)
            continue;
        s_gibbed[slot]->player = NULL;
        if (G_OptionInt("g_corpsefade") == 0)
            end_gibbed(slot);
    }
}

/* ---- the ragdoll of a base character ---- */

static MoTechVec3 limited(MoTechVec3 v, float most) {
    const float length = motech_vec3_length(v);
    return length > most ? motech_vec3_scale(v, most / length) : v;
}

/* The turn whose axes are the columns of a matrix, made square to each other. */
static MoTechQuat turn_of(const float m[16]) {
    const MoTechVec3 x = motech_vec3_normalize(motech_vec3(m[0], m[1], m[2]));
    const MoTechVec3 second = motech_vec3(m[4], m[5], m[6]);
    const MoTechVec3 y =
        motech_vec3_normalize(motech_vec3_sub(second, motech_vec3_scale(x, motech_vec3_dot(x, second))));
    const MoTechVec3 z = motech_vec3_cross(x, y);
    const float trace = x.x + y.y + z.z;
    if (trace > 0.0f) {
        const float s = sqrtf(trace + 1.0f) * 2.0f;
        return motech_quat_normalize(motech_quat((y.z - z.y) / s, (z.x - x.z) / s, (x.y - y.x) / s, 0.25f * s));
    }
    if (x.x > y.y && x.x > z.z) {
        const float s = sqrtf(1.0f + x.x - y.y - z.z) * 2.0f;
        return motech_quat_normalize(motech_quat(0.25f * s, (x.y + y.x) / s, (z.x + x.z) / s, (y.z - z.y) / s));
    }
    if (y.y > z.z) {
        const float s = sqrtf(1.0f + y.y - x.x - z.z) * 2.0f;
        return motech_quat_normalize(motech_quat((x.y + y.x) / s, 0.25f * s, (y.z + z.y) / s, (z.x - x.z) / s));
    }
    const float s = sqrtf(1.0f + z.z - x.x - y.y) * 2.0f;
    return motech_quat_normalize(motech_quat((z.x + x.z) / s, (y.z + z.y) / s, 0.25f * s, (x.y - y.x) / s));
}

/* The bone table of the model a player shows, NULL for a model without one. */
static const BoxContactPartTable *bones_of(SharedPlayer *player, uint32_t *key) {
    void **resource = Gobjinst_RequestAnimatedModelVariant(&player->actor, player->actor.team);
    if (resource == NULL)
        return NULL;
    *key = Geometry_ModelBlockKey(*resource);
    const BoxContactPartTable *table = Geometry_ModelHitboxes(*key);
    Cache_UnlockResource(0, (void *)resource);
    return table != NULL && table->count > 0 && table->count <= BONES ? table : NULL;
}

/* The bone records a player was drawn with last. One outside every view was not drawn, so its pose is built now. */
static const Record *records_of(SharedPlayer *player) {
    LevelActor *actor = &player->actor;
    if (actor->alternateAnimationMatrices != NULL)
        return (const Record *)actor->alternateAnimationMatrices;
    if (actor->animationMatrices == NULL)
        (void)Gobjinst_BuildAnimatedPose(actor, 1);
    return (const Record *)actor->animationMatrices;
}

static const BoxContactTransform *part_of(const BoxContactPartTable *table, uint32_t i) {
    return (const BoxContactTransform *)(const void *)((const uint8_t *)(table + 1) + (size_t)i * (size_t)table->stride);
}

/* Which parts of a model the dead fighter shows. The caller frees it. */
static bool *shown_parts(const Shared_PlayerSettingsRecord *record, const Pack_Model *model) {
    bool *shown = calloc(model->part_count, sizeof *shown);
    if (shown == NULL)
        G_Fatal("Fighter: no memory for the %u parts of a model", model->part_count);
    for (uint32_t i = 0; i < model->part_count; ++i)
        shown[i] = Geometry_FallenPartShows(record, model->parts[i].mode);
    return shown;
}

/* The skin that a base character shows: the bone of each vertex, and room for the vertices of one bone. */
typedef struct Skin {
    const Pack_Model *model;
    uint32_t *owners; /* BONES for a vertex that no shown part uses */
    MoTechSceneVertex *places;
} Skin;

static Skin skin_of(const Shared_PlayerSettingsRecord *record, const Pack_Model *model, uint32_t bones) {
    uint32_t *owners = malloc(model->vertex_count * sizeof *owners);
    MoTechSceneVertex *places = calloc(model->vertex_count, sizeof *places);
    if (owners == NULL || places == NULL)
        G_Fatal("Fighter: no memory for the skin of a body");
    const Skin skin = {.model = model, .owners = owners, .places = places};
    for (uint32_t v = 0; v < model->vertex_count; ++v)
        skin.owners[v] = BONES;
    bool *shown = shown_parts(record, model);
    for (uint32_t p = 0; p < model->part_count; ++p) {
        const Pack_ModelPart *part = &model->parts[p];
        for (uint32_t i = 0; shown[p] && i < part->index_count; ++i) {
            const uint16_t v = model->indices[part->first_index + i];
            const uint32_t bone = model->vertex_bones != NULL ? model->vertex_bones[v] : part->bone;
            if (bone >= bones)
                G_Fatal("Fighter: a model of %u bones has skin on bone %u", bones, bone);
            skin.owners[v] = bone;
        }
    }
    free(shown);
    return skin;
}

/* The box around the skin of a bone in the space of its joint, and how much room it takes. 0 for a joint without skin. */
static float base_box(Base *base, Pack_DollBone *bone, const Skin *skin) {
    const uint32_t i = bone->joint;
    const float *s = base->shape[i];
    size_t count = 0;
    for (uint32_t v = 0; v < skin->model->vertex_count; ++v) {
        if (skin->owners[v] != i)
            continue;
        const float *p = skin->model->vertices[v].position;
        skin->places[count++].position = motech_vec3((s[0] * p[0] + s[3] * p[1] + s[6] * p[2]) / UNITS,
                                                     (s[1] * p[0] + s[4] * p[1] + s[7] * p[2]) / UNITS,
                                                     (s[2] * p[0] + s[5] * p[1] + s[8] * p[2]) / UNITS);
    }
    if (count == 0)
        return 0.0f;
    const GibBox box = Gib_BoxAround(skin->places, count);
    bone->box = (MoTechPose){limited(box.center, BASE_MOST), box.rotation};
    bone->half = motech_vec3(fminf(fmaxf(box.half.x, BASE_LEAST), BASE_MOST), fminf(fmaxf(box.half.y, BASE_LEAST), BASE_MOST),
                             fminf(fmaxf(box.half.z, BASE_LEAST), BASE_MOST));
    return bone->half.x * bone->half.y * bone->half.z;
}

/* Reads where bone i stands, and the size that is left once its place is taken out of the record. */
static void base_place(const Record record, MoTechPose *place, float shape[9]) {
    float m[16];
    Graphu64_UnpackFixedMatrix(m, Com_Opaque(record));
    *place = (MoTechPose){motech_vec3(m[12] / UNITS, m[13] / UNITS, m[14] / UNITS), turn_of(m)};
    const MoTechQuat back = motech_quat_inverse(place->rotation);
    for (size_t column = 0; column < 3; ++column) {
        const MoTechVec3 at =
            motech_quat_rotate(back, motech_vec3(m[column * 4], m[column * 4 + 1], m[column * 4 + 2]));
        shape[column * 3] = at.x;
        shape[column * 3 + 1] = at.y;
        shape[column * 3 + 2] = at.z;
    }
}

/* Weighs a fighter by its height and shares that among its bones as a body does. */
static void base_weigh(Base *base) {
    float whole = 0.0f;
    for (uint32_t i = 0; i < base->source.bone_count; ++i)
        whole += DollSkeleton_Weight(i == 0 ? 0 : base->bones[i].anatomy);
    float low = INFINITY, high = -INFINITY;
    for (uint32_t i = 0; i < base->source.joint_count; ++i) {
        low = fminf(low, base->bind[i].position.y);
        high = fmaxf(high, base->bind[i].position.y);
    }
    const float height = (high - low) / BASE_HEIGHT;
    const float mass = FIGHTER_NOMINAL_MASS * fminf(fmaxf(height * height * height, 1.0f), BASE_HEAVIEST);
    for (uint32_t i = 0; i < base->source.bone_count; ++i)
        base->bones[i].mass = fmaxf(mass * DollSkeleton_Weight(i == 0 ? 0 : base->bones[i].anatomy) / whole, BASE_LIGHTEST);
}

/* Only what shows gets a body. The first joint of a cartridge model stands between the feet and shows nothing. A body there
 * would be a stiff pole under the hips that nobody sees, and it would hold them up. NULL for a model that shows no skin. */
static Base *make_base(const BoxContactPartTable *table, const Record *records, const Skin *skin) {
    Base *base = calloc(1, sizeof *base);
    if (base == NULL)
        G_Fatal("Fighter: no memory for a body");
    static Pack_DollBone limbs[BONES]; /* one for each joint, before it is known what hangs on what */
    float skins[BONES];
    int32_t parents[BONES];
    DollHang hangs[BONES];
    const uint32_t count = (uint32_t)table->count;
    for (uint32_t i = 0; i < count; ++i) {
        const s8 above = ((const ModelBoneRecord *)part_of(table, i))->parent;
        /* The game poses a bone whose parent does not come before it from the root, so it hangs on the first bone here. */
        int32_t parent = -1;
        if (i != 0)
            parent = above >= 0 && (uint8_t)above < i ? (int32_t)(uint8_t)above : 0;
        const int length = snprintf(base->names[i], sizeof base->names[i], "b%u", i);
        if (length < 0 || (size_t)length >= sizeof base->names[i])
            G_Fatal("Fighter: bone %u has no room for its name", i);
        base_place(records[i], &base->bind[i], base->shape[i]);
        base->joints[i] = (MoTechSkeletonJoint){.name = base->names[i], .parent = parent};
        parents[i] = parent;
        limbs[i] = (Pack_DollBone){.joint = i, .strength = 1.0f};
        skins[i] = base_box(base, &limbs[i], skin);
    }
    const DollSkeleton *skeleton = DollSkeleton_Find(parents, count);
    if (skeleton == NULL)
        G_Fatal("Fighter: a body of %u bones hangs together as no skeleton this game knows", count);
    if (!DollSkeleton_Stand(skeleton, base->bind, base->stance))
        G_Fatal("Fighter: a body of %u bones does not stand on its feet", count);
    for (uint32_t i = 1; i < count; ++i) /* the skin of a joint that no body has rides on the bone above */
        skins[i] = skeleton->anatomies[i] == 0 ? 0.0f : skins[i];
    const uint32_t bones = DollHang_List(parents, skins, count, hangs);
    if (bones == 0) {
        free(base);
        return NULL;
    }
    base->source = (Pack_Fighter){.joints = base->joints, .joint_count = count, .bind = base->bind, .stance = base->stance,
                                  .bones = base->bones, .bone_count = bones};
    for (uint32_t b = 0; b < bones; ++b) {
        Pack_DollBone *bone = &base->bones[b];
        *bone = limbs[hangs[b].joint];
        bone->parent = hangs[b].parent;
        bone->rise = hangs[b].rise;
        bone->anatomy = DollSkeleton_Anatomy(skeleton, bone->joint, bone->rise);
    }
    base_weigh(base);
    return base;
}

/* The death animation that the base body of a dead player still plays. */
static void base_animation(Fallen *fallen) {
    uint32_t key;
    const Record *records = records_of(fallen->player);
    if (records == NULL || bones_of(fallen->player, &key) == NULL || key != fallen->key)
        return; /* it was drawn as something else, so the ragdoll keeps the last places */
    const MoTechVec3 feet = metres(fallen->player->actor.position0);
    float shape[9];
    for (uint32_t i = 0; i < fallen->look.source->joint_count; ++i) {
        base_place(records[i], &fallen->animation[i], shape);
        fallen->animation[i].position = motech_vec3_sub(fallen->animation[i].position, feet);
    }
    fallen->feet = feet;
}

/* The death clip of a pack character, turned to where it faced. */
static void look_animation(Fallen *fallen) {
    const uint32_t count = fallen->look.source->joint_count;
    check(FighterRig_Death(fallen->look.rig, fallen->age, fallen->animation, count), "the death animation");
    if (fallen->player != NULL)
        fallen->feet = metres(fallen->player->actor.position0);
    for (uint32_t i = 0; i < count; ++i) {
        MoTechPose *place = &fallen->animation[i];
        place->position = motech_quat_rotate(fallen->heading, place->position);
        place->rotation = motech_quat_normalize(motech_quat_mul(fallen->heading, place->rotation));
    }
}

static void base_records(const Fallen *fallen, const MoTechPose *joints) {
    for (uint32_t i = 0; i < fallen->look.source->joint_count; ++i) {
        const float *s = fallen->base->shape[i];
        const CVector3 at = units(joints[i].position);
        float m[16] = {[12] = at.x, [13] = at.y, [14] = at.z, [15] = 1.0f};
        for (size_t column = 0; column < 3; ++column) {
            const MoTechVec3 axis = motech_quat_rotate(
                joints[i].rotation, motech_vec3(s[column * 3], s[column * 3 + 1], s[column * 3 + 2]));
            m[column * 4] = axis.x;
            m[column * 4 + 1] = axis.y;
            m[column * 4 + 2] = axis.z;
        }
        GraphU64_PackFixedMatrix(m, fallen->records[i]);
    }
}

static GoreTier tier_now(void);
static void show_parts(Gibbed *gibbed);
static Wounds wounds_of(const Fallen *fallen);
static void wound_fallen(size_t at, const GoreBlow *blow, MoTechVec3 place, float health);
static float part_speed(float speed, const GoreTier *tier);

/* ---- what throws a body ---- */

/* The player who strikes, or whose projectile does. NULL for a trap or a turret. */
static const SharedPlayer *striker_of(const LevelActor *damager) {
    const LevelActor *actor = damager->kind == KIND_PARTICLE ? ((const Shared_Particle *)(const void *)damager)->owner : damager;
    return actor != NULL && actor->kind == KIND_ACTOR && ((uint32_t)actor->flags & PLAYER_BITS) != 0
               ? (const SharedPlayer *)actor->behavior.animation
               : NULL;
}

static FighterForce force_of(const FighterHit *hit, bool *swing) {
    *swing = false;
    if (hit->damager->kind == KIND_PARTICLE) {
        const FighterForceRow *row = FighterForce_OfEffect(((const Shared_Particle *)(const void *)hit->damager)->inst.type);
        if (row != NULL)
            return row->force;
    }
    const SharedPlayer *striker = striker_of(hit->damager);
    FighterForce force;
    if (striker != NULL && FighterForce_OfSwing(striker->selectedWeapon,
                                                (uint8_t)striker->weapon.behavior.state == STATE_BIG_SWING, &force)) {
        *swing = true;
        return force;
    }
    return FighterForce_OfDamage(hit->health, hit->blast);
}

static GoreReaction reaction_of(const FighterHit *hit, const FighterForce *force, bool swing) {
    uint32_t effect = 0;
    int32_t weapon = -1;
    if (hit->damager->kind == KIND_PARTICLE) {
        effect = ((const Shared_Particle *)(const void *)hit->damager)->inst.type;
        const FighterForceRow *row = FighterForce_OfEffect(effect);
        if (row != NULL)
            weapon = row->weapon;
    }
    const SharedPlayer *striker = striker_of(hit->damager);
    if (weapon < 0 && striker != NULL)
        weapon = striker->selectedWeapon;
    return Gore_ReactionOf(effect, weapon, swing, force->blast);
}

/* The velocity a hit gives a fighter whose middle is at a place: along the flight of a projectile, and away from the one
 * who swings. */
static MoTechVec3 throw_of(const FighterHit *hit, const FighterForce *force, bool swing, MoTechVec3 middle) {
    MoTechVec3 way = {0.0f, 0.0f, 0.0f};
    if (hit->damager->kind == KIND_PARTICLE && !swing)
        way = motech_vec3_normalize(metres(((const Shared_Particle *)(const void *)hit->damager)->inst.velocity));
    if (motech_vec3_length(way) == 0.0f) {
        const SharedPlayer *striker = striker_of(hit->damager);
        const MoTechVec3 from = metres(striker != NULL ? striker->actor.position0 : hit->place);
        way = motech_vec3_normalize(motech_vec3(middle.x - from.x, 0.0f, middle.z - from.z));
    }
    way.y += force->lift;
    return motech_vec3_scale(way, force->speed);
}

static MoTechBlast blast_of(const FighterHit *hit, const FighterForce *force, float reach) {
    return (MoTechBlast){.center = metres(hit->place),
                         .up = {0.0f, 1.0f, 0.0f},
                         .radius = fmaxf(reach, BLAST_METRES),
                         .impulse = force->speed,
                         .lift = force->lift,
                         .max_impulse = force->speed * (1.0f + force->lift)};
}

static MoTechVec3 middle_of(const SharedPlayer *player) {
    MoTechVec3 middle = metres(player->actor.position0);
    middle.y += MIDDLE_METRES;
    return middle;
}

void Fighter_NoteHit(SharedPlayer *victim, const FighterHit *hit) {
    Life *life = life_of(victim);
    bool swing;
    const FighterForce force = force_of(hit, &swing);
    if (Fighter_HasFallen(victim))
        return;
    life->taken += hit->health;
    if (hit->health >= life->worst) {
        life->worst = hit->health;
        life->reaction = reaction_of(hit, &force, swing);
    }
    if (!(force.speed > 0.0f))
        return;
    const MoTechVec3 middle = middle_of(victim);
    life->struck = true;
    life->where = metres(hit->place);
    if (force.blast) {
        const float away = motech_vec3_length(motech_vec3_sub(middle, life->where));
        if (force.speed > life->blast.impulse)
            life->blast = blast_of(hit, &force, away * BLAST_WIDER);
        return;
    }
    life->most = fmaxf(life->most, force.most * (1.0f + force.lift));
    life->velocity = motech_vec3_add(life->velocity, throw_of(hit, &force, swing, middle));
}

void Fighter_PushFallen(const FighterHit *hit) {
    if (s_count == 0)
        return;
    bool swing;
    const FighterForce force = force_of(hit, &swing);
    const MoTechVec3 place = metres(hit->place);
    if (!(force.speed > 0.0f))
        return;
    for (size_t i = s_count; i-- > 0;) { /* one may come apart and leave the list */
        MoTechVec3 middle;
        if (s_fallen[i]->quiet > 0.0f)
            continue;
        check(FighterDoll_Middle(s_fallen[i]->doll, &middle), "the place");
        const float reach = hit->radius / UNITS + BLAST_SPREAD;
        if (motech_vec3_length(motech_vec3_sub(middle, place)) > reach)
            continue;
        s_fallen[i]->quiet = QUIET_SECONDS;
        GoreBlow blow = {.reaction = reaction_of(hit, &force, swing), .origin = place};
        if (force.blast) {
            const MoTechBlast blast = blast_of(hit, &force, reach);
            check(FighterDoll_Blast(s_fallen[i]->doll, &blast), "the blast");
            blow.direction = motech_vec3_sub(middle, place);
        } else {
            blow.direction = throw_of(hit, &force, swing, middle);
            check(FighterDoll_Push(s_fallen[i]->doll, blow.direction, &place), "the push");
        }
        if (hit->health > 0.0f) {
            const GoreTier tier = tier_now();
            blow.speed = part_speed(force.speed, &tier);
            wound_fallen(i, &blow, middle, hit->health);
        }
    }
}

bool Fighter_FallenStops(const Shared_Particle *shot, CVector3 from, CVector3 to, CVector3 *place) {
    if (s_count == 0)
        return false;
    const FighterHit hit = {.damager = (const LevelActor *)shot, .place = to};
    bool swing;
    FighterForce force = force_of(&hit, &swing);
    force.speed *= force.blast ? BLAST_SHOT : 1.0f;
    FighterStruck struck;
    const FighterShot flight = {metres(from), metres(to), force.speed};
    const int found = FighterDolls_Shoot(s_dolls, &flight, &struck);
    check(found, "the shot");
    if (found == 0)
        return false;
    force.speed *= SHOT_WHOLE;
    check(FighterDoll_Push(struck.doll, throw_of(&hit, &force, swing, struck.place), NULL), "the push");
    *place = units(struck.place);
    s_struck = struck.doll;
    return true;
}

void Fighter_WoundFallen(const Shared_Particle *shot, CVector3 place, float health) {
    size_t at = 0;
    while (at < s_count && s_fallen[at]->doll != s_struck)
        ++at;
    if (at == s_count)
        return;
    const FighterHit hit = {.damager = (const LevelActor *)shot, .place = place};
    bool swing;
    const FighterForce force = force_of(&hit, &swing);
    const GoreTier tier = tier_now();
    const Wounds wounds = wounds_of(s_fallen[at]);
    const GoreBlow blow = {.reaction = reaction_of(&hit, &force, swing),
                           .direction = motech_vec3_normalize(metres(shot->inst.velocity)),
                           .origin = metres(place),
                           .speed = part_speed(force.speed, &tier)};
    if (wounds.marks && G_OptionInt("g_blood") == BLOOD_LEVEL_HIGH) /* as on the living, onto the level behind */
        Fx_SpatterBlood(&g_actorParticleScene, place,
                        (CVector3){blow.direction.x, blow.direction.y, blow.direction.z}, wounds.oil);
    wound_fallen(at, &blow, metres(place), health);
}

/* ---- the life of a body ---- */

static GoreTier tier_now(void) {
    GoreTier tier;
    const int level = G_OptionInt("g_gibs");
    if (Gore_Tier(level, &tier) != MOTECH_OK)
        G_Fatal("g_gibs holds %d, which is no gib level", level);
    return tier;
}

/* One that carries the frag tag and one that rises again leave nothing behind. */
static bool mortal_body(const SharedPlayer *player) {
    const Shared_PlayerSettingsRecord *record = player->record;
    const u16 type = player->actor.type;
    if (type == g_fragTagModelId || type == g_playerSpecialModelIds[1] ||
        type == g_playerSpecialModelIds[2])
        return false;
    if (g_gameSettings.counters.enabled != 0 && record->character == CHARACTER_TAL_SET)
        return false;
    return !G_IsMonkey(record);
}

bool Fighter_KeepsGibBurst(const SharedPlayer *player) {
    const GoreTier tier = tier_now();
    const bool stays_whole = tier.split && !(mortal_body(player) && Fighter_ComesApart(player));
    return tier.stock || stays_whole;
}

/* What names the sheet of a base character: its body, its costume and its mesh. */
static GibWho who_of(const SharedPlayer *player, uint32_t joints, uint32_t key) {
    return (GibWho){.joints = joints,
                    .body = player->actor.team,
                    .costume = player->record->variant % GIB_COSTUMES, /* the pictures of a model go round the same way */
                    .triangles = Geometry_ModelPack(key)->index_count / 3};
}

/* Fills what a body falls with. False when the player shows no model that can. */
static bool dress_fallen(Fallen *fallen, SharedPlayer *player, CVector3 before) {
    if (player->record->look != 0) {
        if (!Fighter_DeathOf(player, before, &fallen->look))
            return false;
        fallen->key = GEOMETRY_PACK_KEY + (uint32_t)fallen->look.number;
        return true;
    }
    static MoTechPose previous[BONES];
    const BoxContactPartTable *table = bones_of(player, &fallen->key);
    const Record *records = records_of(player);
    if (table == NULL || records == NULL)
        return false;
    const Skin skin = skin_of(player->record, Geometry_ModelPack(fallen->key), (uint32_t)table->count);
    fallen->base = make_base(table, records, &skin);
    free(skin.owners);
    free(skin.places);
    if (fallen->base == NULL)
        return false;
    const MoTechVec3 moved = motech_vec3_sub(metres(player->actor.position0), metres(before));
    for (int32_t i = 0; i < table->count; ++i)
        previous[i] = (MoTechPose){motech_vec3_sub(fallen->base->bind[i].position, moved), fallen->base->bind[i].rotation};
    fallen->look = (FighterDeath){.source = &fallen->base->source, .previous = previous, .current = fallen->base->bind};
    fallen->who = who_of(player, fallen->base->source.joint_count, fallen->key);
    return true;
}

/* A base character has a release mark for each of its deaths. The clip of a pack character has none. */
static uint32_t clip_of(const Fallen *fallen, const SharedPlayer *player) {
    return fallen->base != NULL ? DeathTakes_Clip(player->actionState) : DEATH_CLIP_UNMARKED;
}

static int start_doll(Fallen *fallen, const SharedPlayer *player, const Life *life) {
    const FighterFall fall = {.source = fallen->look.source,
                              .previous = fallen->look.previous,
                              .current = fallen->look.current,
                              .rate = {1, (uint64_t)llround(g_tickSeconds * (double)MOTECH_NS_PER_SECOND)},
                              .struck = life->struck ? &life->where : NULL,
                              .marks = DeathTakes_Marks(),
                              .clip = clip_of(fallen, player)};
    int status = FighterDoll_Start(Fighter_FallenWorld(), &fall, &fallen->doll);
    while (status == MOTECH_ERR_FULL && s_count > 0) {
        end_oldest();
        status = FighterDoll_Start(Fighter_FallenWorld(), &fall, &fallen->doll);
    }
    return status;
}

static void throw_fallen(const Fallen *fallen, const Life *life) {
    if (life->blast.impulse > 0.0f)
        check(FighterDoll_Blast(fallen->doll, &life->blast), "the blast");
    if (motech_vec3_length(life->velocity) > 0.0f)
        check(FighterDoll_Push(fallen->doll, limited(life->velocity, life->most), &life->where), "the push");
}

/* Stops the game over a ragdoll that the physics refused. It lists each bone as the body stands and names the first whose joint no
 * body has. A list without one means that the pose of the death was refused. */
static void refuse_doll(const Fallen *fallen, int status) {
    const Pack_Fighter *source = fallen->look.source;
    const uint32_t wrong = Pack_DollCheck(source);
    for (uint32_t i = 0; i < source->bone_count; ++i) {
        const Pack_DollBone *bone = &source->bones[i];
        const MoTechPose at = source->stance[bone->joint];
        const MoTechVec3 box = bone->box.position, half = bone->half;
        (void)fprintf(stderr, "Fighter: bone %u joint %u on bone %d rise %u anatomy %u at %.3f %.3f %.3f turned %.3f %.3f %.3f %.3f"
                              " box %.3f %.3f %.3f half %.3f %.3f %.3f mass %.2f%s\n",
                      i, bone->joint, bone->parent, bone->rise, bone->anatomy, (double)at.position.x, (double)at.position.y,
                      (double)at.position.z, (double)at.rotation.x, (double)at.rotation.y, (double)at.rotation.z, (double)at.rotation.w,
                      (double)box.x, (double)box.y, (double)box.z, (double)half.x, (double)half.y, (double)half.z, (double)bone->mass,
                      i == wrong ? " REFUSED" : "");
    }
    G_Fatal("Fighter: the ragdoll of model %u did not start (%s), the first refused of its %u bones is %u", fallen->key,
            motech_status_name(status), source->bone_count, wrong);
}

static void fall(SharedPlayer *player, Life *life) {
    Fallen *fallen = calloc(1, sizeof *fallen);
    if (fallen == NULL)
        G_Fatal("Fighter: no memory for a body");
    if (!dress_fallen(fallen, player, life->place)) {
        free(fallen);
        return; /* its actor plays the death alone */
    }
    const int status = start_doll(fallen, player, life);
    if (status != MOTECH_OK)
        refuse_doll(fallen, status);
    const uint32_t count = fallen->look.source->joint_count;
    fallen->player = player;
    fallen->record = *player->record;
    fallen->variation = player->actor.renderPass;
    fallen->start_y = player->actor.position0.y;
    fallen->quiet = life->struck ? QUIET_SECONDS : 0.0f;
    const s32 full = Player_GetMaxHealth(player); /* in 256ths of a point */
    fallen->full = (float)full / 256.0f;
    fallen->past = fmaxf(life->taken - (float)life->health / 256.0f, 0.0f);
    fallen->records = calloc(count, sizeof *fallen->records);
    fallen->animation = calloc(count, sizeof *fallen->animation);
    if (fallen->records == NULL || fallen->animation == NULL)
        G_Fatal("Fighter: no memory for a body of %u bones", count);
    const MoTechVec3 feet = metres(player->actor.position0);
    for (uint32_t i = 0; i < count; ++i)
        fallen->animation[i] = (MoTechPose){motech_vec3_sub(fallen->look.current[i].position, feet),
                                            fallen->look.current[i].rotation};
    fallen->feet = feet;
    const float facing = 0.5f * (player->actor.yaw + HALF_TURN); /* half the angle, for the quaternion */
    fallen->heading = motech_quat(0.0f, sinf(facing), 0.0f, cosf(facing));
    Geometry_ModelBlockWrite(fallen->block, fallen->key);
    fallen->node = (CacheResourceNode){.data = fallen->block, .references = 1, .flags = NODE_IN_USE};
    s_fallen[s_count++] = fallen;
    R_InterpGlobalCutOwner((uint64_t)(uintptr_t)fallen);
    throw_fallen(fallen, life);
    life->hidden = true;
}

static void drive_fallen(Fallen *fallen) {
    if (FighterDoll_Limp(fallen->doll))
        return;
    const uint32_t count = fallen->look.source->joint_count;
    if (fallen->look.rig != NULL)
        look_animation(fallen);
    else if (fallen->player != NULL)
        base_animation(fallen);
    check(FighterDoll_Drive(fallen->doll, fallen->animation, fallen->feet, count), "the drive");
}

/* Writes what is drawn: the bone records, the box around them and the light of their place. */
static void show_fallen(Fallen *fallen, float sunk) {
    static MoTechPose joints[MOTECH_SKELETON_MAX_JOINTS];
    const uint32_t count = fallen->look.source->joint_count;
    check(FighterDoll_Joints(fallen->doll, joints, count), "the joints");
    CVector3 low = {INFINITY, INFINITY, INFINITY}, high = {-INFINITY, -INFINITY, -INFINITY};
    for (uint32_t i = 0; i < count; ++i) {
        joints[i].position.y -= sunk;
        const CVector3 at = units(joints[i].position);
        low = (CVector3){fminf(low.x, at.x - CULL_UNITS), fminf(low.y, at.y - CULL_UNITS), fminf(low.z, at.z - CULL_UNITS)};
        high = (CVector3){fmaxf(high.x, at.x + CULL_UNITS), fmaxf(high.y, at.y + CULL_UNITS), fmaxf(high.z, at.z + CULL_UNITS)};
    }
    fallen->bounds = (Box){low, high};
    if (fallen->look.rig != NULL)
        Fighter_LookRecords(&fallen->look, joints, fallen->records);
    else
        base_records(fallen, joints);
    CVector3 middle = {0.5f * (low.x + high.x), 0.5f * (low.y + high.y), 0.5f * (low.z + high.z)};
    Scene_SampleWorldLighting(&g_world, &middle, &fallen->lighting);
}

/* False once the body has to go: its time is over, it fell out of the level or a live reload took its model. */
static bool keep_fallen(Fallen *fallen, int fade) {
    MoTechVec3 middle;
    check(FighterDoll_Middle(fallen->doll, &middle), "the place");
    if (middle.y < fallen->start_y / UNITS - LOST_METRES || !Geometry_ModelHeld(fallen->key))
        return false;
    const float left = (float)fade - fallen->age;
    const bool goes = fade > 0;
    if (goes && left <= 0.0f)
        return false;
    const bool sinks = goes && left < SINK_SECONDS;
    const bool rests = FighterDoll_Rests(fallen->doll);
    if (!fallen->still || !rests || sinks)
        show_fallen(fallen, sinks ? SINK_METRES * (1.0f - left / SINK_SECONDS) : 0.0f);
    fallen->still = rests && !sinks;
    return true;
}

/* ---- split fighters ---- */

/* The blood comes from a place of its own with no owner. An effect with a player for its source may be carried by that player,
 * and then it shows before the eyes of the dead and not at the part. */
static void spray(const Wounds *wounds, s32 kind, MoTechVec3 at, MoTechVec3 way, MoTechVec3 velocity) {
    static LevelActor place = {.kind = KIND_PLACE};
    MoTechVec3 aim = {0.0f, 1.0f, 0.0f};
    if (motech_vec3_length(way) > 0.0f)
        aim = motech_vec3_normalize(way);
    f32 direction[3] = {aim.x, aim.y, aim.z};
    const CQuatern turn = Graphu64_BuildDirectionQuaternion(direction);
    place.position0 = units(at);
    (void)Particle_SpawnEffectGroup((struct EffectSystem *)&g_world.batchSlotPool, &place, NULL, 0, NULL, kind,
                                    units(velocity), turn, place.position0, 0, -1, wounds->blood);
}

/* The jet out of the wound of a part that stands at a place. One without a wound bleeds from its middle, behind it. */
static MoTechVec3 spurt(const Gibbed *gibbed, const Piece *piece, const MoTechBodyState *state) {
    const MoTechVec3 out = motech_quat_rotate(state->rotation, piece->wound);
    const MoTechVec3 from = motech_vec3_add(state->position, out);
    const bool wounded = motech_vec3_length(out) > 0.0f;
    spray(&gibbed->wounds, EFFECT_JET, from, wounded ? out : motech_vec3_scale(state->velocity, -1.0f), state->velocity);
    return from;
}

static void mark(const Wounds *wounds, const MoTechRayHit *hit, float scale) {
    const CVector3 normal = {hit->normal.x, hit->normal.y, hit->normal.z};
    if (!wounds->marks || scale <= 0.0f)
        return;
    /* A place whose level holds too many triangles for a mark takes none. */
    (void)Fx_LayMark(&g_actorParticleScene, units(hit->point), normal, Fx_BloodKind(wounds->oil), scale,
                     Fx_BloodInk(wounds->oil));
}

/* The colour of the cut flesh: that of the gib skin, else BLOOD COLOR, and dark with CENSORED MODELS. The marks are the blood of the
 * match, and oil for a machine or with CENSORED MODELS. The match shows no blood effect at NONE, so nothing marks the level then. */
static void paint_wounds(Wounds *wounds, const GibSkin *skin) {
    static const float colors[][4] = {[BLOOD_NONE] = {0.22f, 0.2f, 0.2f, 1.0f},
                                      [BLOOD_RED] = {0.45f, 0.02f, 0.02f, 1.0f},
                                      [BLOOD_GREEN] = {0.08f, 0.35f, 0.05f, 1.0f}};
    static const float oil_color[4] = {0.05f, 0.04f, 0.03f, 1.0f};
    const bool censored = G_OptionToggle("g_censoredModels") != 0;
    const u8 mode = g_gameSettings.bloodMode;
    if (mode > BLOOD_GREEN)
        G_Fatal("Fighter: %u is no blood color", mode);
    wounds->oil = censored || skin->oil;
    wounds->blood = wounds->oil ? 3 : 1;
    wounds->marks = mode != BLOOD_NONE;
    memcpy(wounds->color, censored ? oil_color : colors[mode], sizeof wounds->color);
    if (!censored && skin->colored)
        memcpy(wounds->color, skin->color, sizeof skin->color);
}

bool Fighter_BleedsOil(SharedPlayer *player) {
    if (G_OptionToggle("g_censoredModels"))
        return true;
    if (player->actor.type == g_fragTagModelId)
        return false; /* it is the monkey, whoever it was */
    const GibSheet *sheet;
    if (Fighter_LookSheet(player, &sheet))
        return sheet != NULL && sheet->skin.oil;
    uint32_t key;
    const BoxContactPartTable *table = bones_of(player, &key);
    if (table == NULL)
        return false;
    const GibWho who = who_of(player, (uint32_t)table->count, key);
    GibSkin skin;
    return GibCast_Skin(&who, &skin) && skin.oil;
}

/* The gib sheet of who dies, and the matrices from its model to the standing space of the sheet. False for a pack character that has
 * none. */
static bool sheet_of(const Fallen *shape, GibSheet *sheet, float (*standing)[16]) {
    const Pack_Fighter *source = shape->look.source;
    if (shape->look.rig != NULL) {
        if (source->gibs == NULL)
            return false;
        *sheet = *source->gibs;
        Pack_GibStance(source, Geometry_ModelPack(shape->key), standing);
        return true;
    }
    const GibWho *who = &shape->who;
    if (!GibCast_Sheet(who, sheet, standing))
        G_Fatal("Fighter: body %d of %u joints in costume %u has no gib sheet", who->body, who->joints, who->costume);
    return true;
}

/* The models of the parts, from the bone records a body shows. source holds the sheet and the standing space. */
static void cut_fighter(const Fallen *shape, const Record *shown, GibSource source, GibCut *cut) {
    static float posed[MOTECH_SKELETON_MAX_JOINTS][16];
    const uint32_t count = shape->look.source->joint_count;
    for (uint32_t i = 0; i < count; ++i)
        Graphu64_UnpackFixedMatrix(posed[i], Com_Opaque(shown[i]));
    source.model = Geometry_ModelPack(shape->key);
    bool *drawn = shown_parts(&shape->record, source.model);
    source.drawn = drawn;
    source.posed = (const float (*)[16])posed;
    source.bone_count = count;
    source.units = UNITS;
    const int status = Gib_Cut(&source, cut);
    free(drawn);
    check(status, "the cut");
}

/* The speed the parts get from a hit or a strike of a speed. */
static float part_speed(float speed, const GoreTier *tier) {
    return fminf(fmaxf(speed, LEAST_THROW), MOST_THROW) * tier->throw_scale;
}

static GoreBlow blow_of(const Life *life, const GoreTier *tier) {
    GoreBlow blow = {.reaction = life->reaction != 0 ? life->reaction : GORE_ALONG,
                     .direction = life->velocity,
                     .origin = life->blast.center};
    blow.speed = part_speed(fmaxf(motech_vec3_length(life->velocity), life->blast.impulse), tier);
    return blow;
}

/* Throws the parts that have a model and gives each its place in the draw. */
static void throw_parts(size_t slot, GibCut *cut, const GoreBlow *blow) {
    Gibbed *gibbed = s_gibbed[slot];
    const MoTechBodyDesc body = FighterDolls_PartBody();
    GoreThrows throws;
    check(Gore_Plan(blow, cut->boxes, &body, &s_rng, &throws), "the plan of the parts");
    const MoTechCharacterWorld world = FighterDolls_World(Fighter_FallenWorld());
    for (size_t i = 0; i < throws.count; ++i) {
        const size_t part = throws.part[i];
        Piece *piece = &gibbed->piece[part];
        check(motech_debris_spawn(world.api, world.world, &throws.list[i], &piece->body), "the throw of a part");
        R_InterpGlobalCutOwner((uint64_t)(uintptr_t)piece);
        piece->wound = cut->wounds[part];
        piece->half = cut->boxes[part].half;
        piece->velocity = motech_vec3_scale(throws.list[i].impulse, 1.0f / throws.list[i].body.mass);
        const uint32_t key = key_of(slot, part);
        Geometry_ModelAdopt(key, R_ModelRegister(&cut->models[part]), &cut->models[part]);
        Geometry_ModelBlockWrite(piece->block, key);
        piece->node = (CacheResourceNode){.data = piece->block, .references = 1, .flags = NODE_IN_USE};
    }
}

/* A splash and a jet at every part as it comes off. */
static void burst(const Gibbed *gibbed, const GibCut *cut) {
    for (size_t part = 0; part < GIB_PARTS; ++part) {
        const Piece *piece = &gibbed->piece[part];
        if (piece->body == 0)
            continue;
        const GibBox *box = &cut->boxes[part];
        const MoTechBodyState start = {.position = box->center, .rotation = box->rotation, .velocity = piece->velocity};
        const MoTechVec3 from = spurt(gibbed, piece, &start);
        spray(&gibbed->wounds, EFFECT_SPLASH, from, piece->velocity, piece->velocity);
    }
}

/* A free place, or that of the oldest split fighter. */
static size_t gib_slot(void) {
    size_t oldest = 0;
    for (size_t slot = 0; slot < FIGURES; ++slot) {
        if (s_gibbed[slot] == NULL)
            return slot;
        if (s_gibbed[slot]->age > s_gibbed[oldest]->age)
            oldest = slot;
    }
    end_gibbed(oldest);
    return oldest;
}

/* Puts the parts of a body in its place. shown holds the bone records it is cut from. */
static void split(const Fallen *shape, const Record *shown, const GoreTier *tier, const GibSheet *sheet,
                  float (*standing)[16], const GoreBlow *blow) {
    const size_t slot = gib_slot();
    Gibbed *gibbed = calloc(1, sizeof *gibbed);
    if (gibbed == NULL)
        G_Fatal("Fighter: no memory for the parts of a body");
    *gibbed = (Gibbed){.player = shape->player,
                       .record = shape->record,
                       .variation = shape->variation,
                       .tier = *tier,
                       .start_y = shape->start_y};
    s_gibbed[slot] = gibbed;
    paint_wounds(&gibbed->wounds, &sheet->skin);
    GibSource source = {.sheet = sheet, .standing = (const float (*)[16])standing};
    memcpy(source.color, gibbed->wounds.color, sizeof source.color);
    GibCut cut;
    cut_fighter(shape, shown, source, &cut);
    throw_parts(slot, &cut, blow);
    burst(gibbed, &cut);
    show_parts(gibbed); /* a hit between two steps may draw them before the next one */
}

/* False when the player shows no model that can come apart, or one without a gib sheet. */
static bool come_apart(SharedPlayer *player, Life *life, const GoreTier *tier) {
    Fallen shape = {0};
    static float standing[MOTECH_SKELETON_MAX_JOINTS][16];
    static Record records[MOTECH_SKELETON_MAX_JOINTS];
    GibSheet sheet;
    if (!dress_fallen(&shape, player, life->place) || !sheet_of(&shape, &sheet, standing)) {
        free(shape.base);
        return false;
    }
    shape.player = player;
    shape.record = *player->record;
    shape.variation = player->actor.renderPass;
    shape.start_y = player->actor.position0.y;
    const Record *shown = records;
    if (shape.look.rig != NULL)
        Fighter_LookRecords(&shape.look, shape.look.current, records);
    else
        shown = records_of(player);
    const GoreBlow blow = blow_of(life, tier);
    split(&shape, shown, tier, &sheet, standing, &blow);
    free(shape.base);
    if (player->roundResetWordB == 0 && !Fighter_PlayContact(player, "gib")) /* a heavy overkill had it already */
        G_SoundAt(SOUND_GIB, player->actor.position0, -1);
    life->hidden = true;
    return true;
}

/* Takes a body apart where it is. False for one that stays whole: a pack character without a gib sheet, or a model that is gone. */
static bool break_fallen(size_t at, const GoreTier *tier, const GoreBlow *blow) {
    Fallen *fallen = s_fallen[at];
    static float standing[MOTECH_SKELETON_MAX_JOINTS][16];
    GibSheet sheet;
    if (!Geometry_ModelHeld(fallen->key) || !sheet_of(fallen, &sheet, standing))
        return false;
    MoTechVec3 middle;
    check(FighterDoll_Middle(fallen->doll, &middle), "the place");
    show_fallen(fallen, 0.0f);
    split(fallen, (const Record *)fallen->records, tier, &sheet, standing, blow);
    G_SoundAt(SOUND_GIB, units(middle), -1);
    end_fallen(at);
    return true;
}

static Wounds wounds_of(const Fallen *fallen) {
    GibSkin skin = {0};
    if (fallen->look.rig == NULL) {
        if (!GibCast_Skin(&fallen->who, &skin))
            skin = (GibSkin){0};
    } else if (fallen->look.source->gibs != NULL) {
        skin = fallen->look.source->gibs->skin;
    }
    Wounds wounds;
    paint_wounds(&wounds, &skin);
    return wounds;
}

/* A hit on a body: it bleeds where it was struck, onto the level under that, and the damage counts toward the split. */
static void wound_fallen(size_t at, const GoreBlow *blow, MoTechVec3 place, float health) {
    Fallen *fallen = s_fallen[at];
    const GoreTier tier = tier_now();
    const Wounds wounds = wounds_of(fallen);
    spray(&wounds, EFFECT_SPLASH, place, blow->direction, blow->direction);
    if (tier.mark_scale > 0.0f) {
        const GoreDrop drop = {.position = place, .reach = DRIP_REACH, .mask = FighterDolls_LevelGroup()};
        check(FighterDolls_Near(s_dolls, place, LAID_AROUND), "the ground of a wound");
        const MoTechCharacterWorld world = FighterDolls_World(s_dolls);
        MoTechRayHit hit;
        const int found = Gore_Drip(&world, &drop, &hit);
        check(found, "the drip of a wound");
        if (found == 1)
            mark(&wounds, &hit, tier.mark_scale);
    }
    fallen->past += health;
    if (health > 0.0f && Gore_Splits(&tier, blow->reaction, fallen->past / fallen->full))
        (void)break_fallen(at, &tier, blow);
}

/* A body free of its animation that struck the level hard since the last step bleeds there, and comes apart when it was
 * fast enough. */
static void crash_fallen(size_t at) {
    Fallen *fallen = s_fallen[at];
    MoTechVec3 velocity;
    check(FighterDoll_Velocity(fallen->doll, &velocity), "the speed");
    const MoTechVec3 before = fallen->velocity;
    const bool was_loose = fallen->loose;
    fallen->velocity = velocity;
    fallen->loose = !FighterDoll_Held(fallen->doll);
    fallen->sore -= (float)g_tickSeconds;
    const bool flew = was_loose && fallen->loose;
    const bool ready = fallen->sore <= 0.0f;
    if (!flew || !ready || FighterDoll_Rests(fallen->doll))
        return;
    MoTechVec3 middle;
    check(FighterDoll_Middle(fallen->doll, &middle), "the place");
    const GoreBounce bounce = {.before = before,
                               .after = velocity,
                               .position = middle,
                               .fall = FALL_PER_SECOND * (float)g_tickSeconds,
                               .min_speed = MARK_SPEED,
                               .reach = CRASH_REACH,
                               .mask = FighterDolls_LevelGroup()};
    const MoTechCharacterWorld world = FighterDolls_World(s_dolls);
    MoTechRayHit hit;
    float speed = 0.0f;
    const int struck = Gore_Impact(&world, &bounce, &hit, &speed);
    check(struck, "the strike of a body");
    if (struck != 1 || speed < BRUISE_SPEED)
        return;
    fallen->sore = SORE_SECONDS;
    const GoreTier tier = tier_now();
    const Wounds wounds = wounds_of(fallen);
    spray(&wounds, EFFECT_SPLASH, hit.point, hit.normal, velocity);
    mark(&wounds, &hit, tier.mark_scale);
    if (!Gore_Smashes(&tier, speed))
        return;
    const GoreBlow blow = {.reaction = GORE_ALONG,
                           .direction = hit.normal,
                           .origin = hit.point,
                           .speed = part_speed(CRASH_THROW * speed, &tier)};
    (void)break_fallen(at, &tier, &blow);
}

static bool splits(SharedPlayer *player, const Life *life, const GoreTier *tier) {
    if (player->roundResetWordB != 0)
        return tier->split;
    const float past = life->taken * 256.0f - (float)life->health; /* health counts in 256ths of a point */
    return Gore_Splits(tier, life->reaction, past / (float)(Player_GetMaxHealth(player)));
}

/* Counts a body in pieces for whoever the fall was credited to. A fall that was credited to nobody counts for nobody. */
static void count_gib(const SharedPlayer *player) {
    if (player->record->counted != 0 && player->lastKiller != NULL)
        Career_CountGib(player->lastKiller->record, player->record);
}

static void die(SharedPlayer *player, Life *life, bool ragdoll) {
    if (!mortal_body(player))
        return;
    const GoreTier tier = tier_now();
    if (splits(player, life, &tier) && come_apart(player, life, &tier)) {
        count_gib(player);
        return;
    }
    const bool burst = player->roundResetWordB != 0 && Fighter_KeepsGibBurst(player);
    if (burst)
        count_gib(player);
    else if (ragdoll)
        fall(player, life);
}

/* Lays the level under every part that moves, before the world steps. */
static void lay_under_parts(void) {
    const MoTechCharacterWorld world = FighterDolls_World(s_dolls);
    for (size_t slot = 0; slot < FIGURES; ++slot) {
        for (size_t part = 0; s_gibbed[slot] != NULL && part < GIB_PARTS; ++part) {
            const MoTechBodyId body = s_gibbed[slot]->piece[part].body;
            MoTechBodyState state;
            if (body == 0)
                continue;
            check(world.api->body_state(world.world, body, &state), "the place of a part");
            if (motech_vec3_largest(state.position) >= FAR_METRES)
                end_piece(slot, part); /* it left every level */
            else if (state.resting == 0)
                check(FighterDolls_Near(s_dolls, state.position, LAID_AROUND), "the ground of a part");
        }
    }
}

/* The record the part is drawn with, from the turn and place of its body, and what its contact shadow takes. */
static void show_piece(Piece *piece, const MoTechBodyState *state, float sunk) {
    const CVector3 at = units(motech_vec3(state->position.x, state->position.y - sunk, state->position.z));
    float m[16] = {[12] = at.x, [13] = at.y, [14] = at.z, [15] = 1.0f};
    static const MoTechVec3 axes[3] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
    const float half[3] = {piece->half.x, piece->half.y, piece->half.z};
    MoTechVec3 extent = {0.0f, 0.0f, 0.0f}; /* half of the upright box round the turned one */
    for (size_t column = 0; column < 3; ++column) {
        const MoTechVec3 axis = motech_quat_rotate(state->rotation, axes[column]);
        m[column * 4] = axis.x;
        m[column * 4 + 1] = axis.y;
        m[column * 4 + 2] = axis.z;
        extent.x += fabsf(axis.x) * half[column];
        extent.y += fabsf(axis.y) * half[column];
        extent.z += fabsf(axis.z) * half[column];
    }
    GraphU64_PackFixedMatrix(m, piece->record);
    piece->foot = (CVector3){at.x, at.y - extent.y * UNITS, at.z};
    piece->reach = fmaxf(extent.x, extent.z) * UNITS;
    piece->still = state->resting != 0 && sunk == 0.0f;
    piece->bounds = (Box){{at.x - BOUNDS_UNITS, at.y - BOUNDS_UNITS, at.z - BOUNDS_UNITS},
                          {at.x + BOUNDS_UNITS, at.y + BOUNDS_UNITS, at.z + BOUNDS_UNITS}};
    CVector3 middle = at;
    Scene_SampleWorldLighting(&g_world, &middle, &piece->lighting);
}

/* Each part as its body stands now. */
static void show_parts(Gibbed *gibbed) {
    const MoTechCharacterWorld world = FighterDolls_World(s_dolls);
    for (size_t part = 0; part < GIB_PARTS; ++part) {
        Piece *piece = &gibbed->piece[part];
        if (piece->body == 0)
            continue;
        MoTechBodyState state;
        check(world.api->body_state(world.world, piece->body, &state), "the place of a part");
        show_piece(piece, &state, 0.0f);
    }
}

/* The trail of a flying part, and the drops it leaves on the level under it. */
static void trail(const Gibbed *gibbed, const Piece *piece, const MoTechBodyState *state) {
    const bool sprays = gibbed->age < gibbed->tier.spray_seconds && gibbed->puffs;
    if (!sprays || motech_vec3_length(state->velocity) <= TRAIL_SPEED)
        return;
    const MoTechVec3 from = spurt(gibbed, piece, state);
    if (!Gore_Drips(&gibbed->tier, gibbed->puff))
        return;
    const GoreDrop drop = {.position = from, .reach = DRIP_REACH, .mask = FighterDolls_LevelGroup()};
    const MoTechCharacterWorld world = FighterDolls_World(s_dolls);
    MoTechRayHit hit;
    const int found = Gore_Drip(&world, &drop, &hit);
    check(found, "the drip of a part");
    if (found == 1)
        mark(&gibbed->wounds, &hit, gibbed->tier.drip_scale);
}

/* How far from the middle of a part the level it touches can be. A fighter that comes apart in one piece is a large part. */
static float mark_reach(const Piece *piece) {
    return motech_vec3_length(piece->half) + MARK_REACH;
}

/* The splash and the mark where a flying part strikes. */
static void strike(const Gibbed *gibbed, const Piece *piece, const MoTechBodyState *state) {
    const GoreBounce bounce = {.before = piece->velocity,
                               .after = state->velocity,
                               .position = state->position,
                               .fall = FALL_PER_SECOND * (float)g_tickSeconds,
                               .min_speed = MARK_SPEED,
                               .reach = mark_reach(piece),
                               .mask = FighterDolls_LevelGroup()};
    const MoTechCharacterWorld world = FighterDolls_World(s_dolls);
    MoTechRayHit hit;
    const int struck = Gore_Splat(&world, &bounce, &hit);
    check(struck, "the splat of a part");
    if (struck != 1)
        return;
    spray(&gibbed->wounds, EFFECT_SPLASH, hit.point, hit.normal, state->velocity);
    mark(&gibbed->wounds, &hit, gibbed->tier.mark_scale);
}

/* The mark under a part as it comes to rest, once. */
static void land(const Gibbed *gibbed, Piece *piece, const MoTechBodyState *state) {
    if (piece->landed)
        return;
    piece->landed = true;
    const GoreDrop drop = {.position = state->position, .reach = mark_reach(piece), .mask = FighterDolls_LevelGroup()};
    const MoTechCharacterWorld world = FighterDolls_World(s_dolls);
    MoTechRayHit hit;
    const int found = Gore_Drip(&world, &drop, &hit);
    check(found, "the rest of a part");
    if (found == 1)
        mark(&gibbed->wounds, &hit, gibbed->tier.mark_scale);
}

/* The parts lie as long as whole bodies do, and sink the same way. */
static void keep_gibbed(size_t slot, int fade) {
    Gibbed *gibbed = s_gibbed[slot];
    gibbed->age += (float)g_tickSeconds;
    /* The trail is laid by thirtieths of a second, so it is as dense at any tick rate. */
    const uint32_t frames = (uint32_t)(gibbed->age * ((float)GAME_TIME_UNITS_PER_SECOND / GAME_AUTHORED_STEP) + 0.001f);
    gibbed->puffs = frames != gibbed->frames && (frames - 1u) % gibbed->tier.spray_every == 0;
    if (gibbed->puffs)
        gibbed->puff = (frames - 1u) / gibbed->tier.spray_every;
    gibbed->frames = frames;
    const float left = (float)fade - gibbed->age;
    if (fade > 0 && left <= 0.0f) {
        end_gibbed(slot);
        return;
    }
    const float sunk = fade > 0 && left < SINK_SECONDS ? SINK_METRES * (1.0f - left / SINK_SECONDS) : 0.0f;
    const MoTechCharacterWorld world = FighterDolls_World(s_dolls);
    bool any = false;
    for (size_t part = 0; part < GIB_PARTS; ++part) {
        Piece *piece = &gibbed->piece[part];
        if (piece->body == 0)
            continue;
        MoTechBodyState state;
        check(world.api->body_state(world.world, piece->body, &state), "the place of a part");
        if (state.position.y < gibbed->start_y / UNITS - LOST_METRES || !Geometry_ModelHeld(key_of(slot, part))) {
            end_piece(slot, part);
            continue;
        }
        if (state.resting == 0) {
            trail(gibbed, piece, &state);
            strike(gibbed, piece, &state);
        } else {
            land(gibbed, piece, &state);
        }
        piece->velocity = state.velocity;
        show_piece(piece, &state, sunk);
        any = true;
    }
    if (!any)
        end_gibbed(slot);
}

static bool any_gibbed(void) {
    for (size_t slot = 0; slot < FIGURES; ++slot) {
        if (s_gibbed[slot] != NULL)
            return true;
    }
    return false;
}

/* Starts the bodies of those who died in this frame and keeps what the next one compares with. */
static void watch_players(bool ragdoll) {
    for (SharedPlayer *player = g_transientPlayerList; player != NULL; player = player->next) {
        Life *life = life_of(player);
        if (life->player == player && life->health > 0 && player->health == 0)
            die(player, life, ragdoll);
        *life = (Life){.player = player, .health = player->health, .place = player->actor.position0,
                       .hidden = life->hidden && player->health == 0, .reaction = GORE_ALONG};
    }
}

void Fighter_FallenRehearse(const FighterRehearsal *rehearsal) {
    s_rehearsal = *rehearsal;
}

void Fighter_FallenStep(void) {
    const bool on = s_rehearsal.on ? !s_rehearsal.clip_alone : G_OptionToggle("g_ragdoll");
    const int fade = s_rehearsal.on ? 0 : G_OptionInt("g_corpsefade");
    if (!on)
        end_corpses();
    watch_players(on);
    if (s_count == 0 && !any_gibbed())
        return;
    const float seconds = (float)g_tickSeconds; /* a tick builds one frame */
    for (size_t i = 0; i < s_count; ++i) {
        drive_fallen(s_fallen[i]);
        s_fallen[i]->age += seconds;
        s_fallen[i]->quiet -= seconds;
    }
    lay_under_parts();
    check(FighterDolls_Step(s_dolls, seconds), "the step");
    for (size_t i = s_count; i-- > 0;)
        crash_fallen(i);
    for (size_t i = s_count; i-- > 0;) {
        if (!keep_fallen(s_fallen[i], fade))
            end_fallen(i);
    }
    for (size_t slot = 0; slot < FIGURES; ++slot) {
        if (s_gibbed[slot] != NULL)
            keep_gibbed(slot, fade);
    }
}

/* The contact shadow of a body or a part. It glides over the ground by the step of its place since the tick before. The
 * height is left out: the shadow lies on the floor however high its body flies. */
static void shade(const void *owner, CVector3 base, bool resting, f32 radius) {
    void *const floor = Scene_FindFloorPolygon(&g_world, &base);
    float step[3];
    R_InterpGlobalRecordPlace((uint64_t)(uintptr_t)owner, 0, (const float[3]){base.x, 0.0f, base.z});
    (void)R_InterpGlobalStep((uint64_t)(uintptr_t)owner, step);
    Geometry_StepSet(step);
    ContactShadow_Add(base, floor, resting, radius);
    Geometry_StepSet(NULL);
}

static void draw_gibbed(GameplayCamera *view, Gibbed *gibbed) {
    for (size_t part = 0; part < GIB_PARTS; ++part) {
        Piece *piece = &gibbed->piece[part];
        if (piece->body == 0 || Visdata_TestBoxAgainstFrustum((void *)&view->clipPlanes, &piece->bounds) == 0)
            continue;
        Geometry_InvalidateMaterialKeys();
        TextLoad_ResetTextureCache();
        Geometry_PoseOwner(piece);
        Geometry_DrawFallenParts((void **)&piece->node, &gibbed->record, piece->record, &piece->lighting,
                                 gibbed->variation);
        Geometry_PoseOwner(NULL);
        shade(piece, piece->foot, piece->still, piece->reach);
    }
}

/* The contact shadow of a body, round the middle of its joints and at the lowest of them. */
static void shade_fallen(const Fallen *fallen) {
    const Box box = fallen->bounds;
    const CVector3 base = {0.5f * (box.min.x + box.max.x), box.min.y + CULL_UNITS,
                           0.5f * (box.min.z + box.max.z)};
    const float half = 0.5f * fmaxf(box.max.x - box.min.x, box.max.z - box.min.z);
    shade(fallen, base, fallen->still, half - 0.5f * CULL_UNITS);
}

void Fighter_DrawFallen(GameplayCamera *view) {
    for (size_t i = 0; i < s_count; ++i) {
        Fallen *fallen = s_fallen[i];
        if (Visdata_TestBoxAgainstFrustum((void *)&view->clipPlanes, &fallen->bounds) == 0)
            continue;
        Geometry_InvalidateMaterialKeys();
        TextLoad_ResetTextureCache();
        Geometry_PoseOwner(fallen);
        Geometry_DrawFallenParts((void **)&fallen->node, &fallen->record, fallen->records, &fallen->lighting,
                                 fallen->variation);
        Geometry_PoseOwner(NULL);
        shade_fallen(fallen);
    }
    for (size_t slot = 0; slot < FIGURES; ++slot) {
        if (s_gibbed[slot] != NULL)
            draw_gibbed(view, s_gibbed[slot]);
    }
}

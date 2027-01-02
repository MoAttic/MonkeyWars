#include "PORT/VALUE_BITS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "include_asm.h"
#include "ENGINE/GHOT.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/PLAYER_TIME_SCALE.H"
#include "COMMON/LEVEL_ACTOR.H"

/* Attachment event dispatch. Reference logic/order adapted to current symbols and shared types. */
#include "FX/EXTERNS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "FX/ATTACHMENT_EFFECT_ARGS.H"
#include "COMMON/OBJRECAT4V7.H"
#include "ENGINE/GHOT.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "TYPES.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "PORT/FIGHTER_BODY.H"

extern u32 g_gameFrameCounter;
extern void Graphu64_ScaleVector(void *, void *, f32);
extern void InstHdr_CopyActorPositionAndModel(void *, Triple, Triple *, void **, s32, s32);
extern CQuatern Graphu64_BuildDirectionQuaternion(Triple *);
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
/* The callee takes the position as a CVector3, in XMM registers. The Triple holds the same three words. */
#include "SYSTEM/EVENTS_DELIVERCONTACTEFFECT.H"

#define Events_DeliverContactEffect(a, b, c, d, position, args) \
    Events_DeliverContactEffect(a, b, c, d, *(CVector3 *)&(position), VALUE_BITS(ContactEffectStyle, args))
#line 21

/** A lifetime as the signed halfword of the effect. A model of no particle scale divides to infinity, which takes the
 *  longest life, and to no number at all, which takes none. */
s16 Ghot_ParticleLifetime(f32 lifetime);
s16 Ghot_ParticleLifetime(f32 lifetime) {
    if (!(lifetime > (f32)INT16_MIN)) {
        return lifetime != lifetime ? 0 : INT16_MIN;
    }
    return lifetime < (f32)INT16_MAX ? (s16)(s32)lifetime : INT16_MAX;
}

/* Effect masks of the two places a model names, which follow every step. */
enum { AIM_PLACE = 64, MUZZLE_PLACE = 0x10000000 };

typedef struct MaskValue {
    u32 mask;
    s32 value;
} MaskValue;

/* The barrel effect each mask spawns. */
static const MaskValue k_barrelEffects[] = {
    {2, 81}, {8, 92}, {128, 172}, {0x100, 173}, {0x200, 174}, {0x400, 175}, {0x800, 176}, {0x1000, 177},
    {0x2000, 178}, {0x4000, 179}, {0x8000, 180}, {0x10000, 181}, {0x20000, 182}, {0x40000, 183}, {0x80000, 184},
    {0x100000, 185}, {0x200000, 186}, {0x400000, 187}, {0x20000000, 489}, {0x40000000, 490}, {0x80000000, 491},
    {0x8000000, 284},
};

/* The particle life range each mask sends. */
static const MaskValue k_lifeRanges[] = {{0x800000, 5}, {0x1000000, 10}, {0x2000000, 15}, {0x4000000, 20}};

/* The value of the mask in a table, 0 when the table does not list it. */
static s32 mask_value(const MaskValue *table, size_t count, u32 mask) {
    for (size_t i = 0; i < count; i++) {
        if (table[i].mask == mask) {
            return table[i].value;
        }
    }
    return 0;
}

static s32 actor_aims(const LevelActor *actor) {
    const s32 kind = *((const s32 *)(actor->definition));
    const s32 enemy = kind == 1 && actor->behavior.state == 33;
    if (enemy) {
        return 1;
    }
    return kind == 11 && ((const SharedPlayer *)(actor->behavior.animation))->actionState == 38;
}

static void spawn_aim_particle(LevelActor *actor, s32 effect, CQuatern rotation, Triple mapped, s32 flags) {
    Triple zero = {0};
    Particle_SpawnEffectGroup((struct EffectSystem *)&g_world.batchSlotPool, actor, actor, 0, 0, effect,
                              *(CVector3 *)&zero, rotation, *(CVector3 *)&mapped, 0, -1, (s32)((u32)flags | 1U));
}

static void aim_at(LevelActor *actor, Triple pos, s32 flags, bool sends) {
    Triple direction;
    Triple mapped;
    void *room;
    CQuatern rotation;

    __builtin_memcpy(&actor->behavior.attachmentPosition, &pos, sizeof pos);
    const s32 aims = actor_aims(actor);
    if (!sends || !aims) {
        return;
    }
    InstHdr_CopyActorPositionAndModel(actor, pos, &mapped, &room, 0, 1);
    __builtin_memcpy(&direction, &actor->behavior.attachmentDirection, sizeof direction);
    rotation = Graphu64_BuildDirectionQuaternion(&direction);
    if (actor->behavior.stateTimer < g_attachmentParticleEmissionThreshold) {
        spawn_aim_particle(actor, 230, rotation, mapped, flags);
    }
    spawn_aim_particle(actor, 138, rotation, mapped, flags);
}

static void send_life_particles(LevelActor *actor, s32 range, Triple pos) {
    AttachmentEffectArgs params;
    const f32 scale = Gobjinst_GetModelParticleScale(actor);
    f32 lifetime;

    params.fields.lifeRange = (s16)(range * 256);
    params.fields.countRange = 0;
    params.fields.countBase = 0;
    params.fields.modifier = 0;
    params.fields.chance = 0;
    lifetime = g_attachmentParticleLifetimeBase;
    lifetime /= scale;
    lifetime *= g_attachmentParticleLifetimeScale;
    params.fields.lifeBase = Ghot_ParticleLifetime(lifetime);
    Events_DeliverContactEffect(actor, actor, 3, -1, pos, params);
}

static void send_attachment(LevelActor *actor, u32 mask, Triple pos, s32 flags, bool sends) {
    if (mask == AIM_PLACE) {
        aim_at(actor, pos, flags, sends);
        return;
    }
    if (mask == MUZZLE_PLACE) {
        __builtin_memcpy(&actor->behavior.muzzle, &pos, sizeof pos);
        return;
    }
    const s32 effect = mask_value(k_barrelEffects, sizeof k_barrelEffects / sizeof k_barrelEffects[0], mask);
    if (effect != 0) {
        Barrel_SpawnActorEffect(actor, effect, pos, flags);
        return;
    }
    const s32 range = mask_value(k_lifeRanges, sizeof k_lifeRanges / sizeof k_lifeRanges[0], mask);
    if (range != 0) {
        send_life_particles(actor, range, pos);
    }
}

void Ghot_DispatchAttachmentEffects(ModelAttachmentEffect *effectAttachments, s32 attachmentsRemaining, struct MatrixF *attachmentMatrices, LevelActor *actor, AttachmentTable *attachmentNodes) {
    /* The flags stay up while an effect lasts and every pose finds them, so what they send goes out thirty times a
     * second in the time of the actor. A second pose in one frame answers as the first. The two places they name follow
     * every step. */
    if (actor->behavior.sendBuild != g_gameFrameCounter) {
        actor->behavior.sendBuild = g_gameFrameCounter;
        const f32 seconds = Game_StepSeconds(Actor_FrameStep(actor, g_frameElapsedTime));
        actor->behavior.sendDue = Game_TimerStep(&actor->behavior.sendSeconds, seconds, 1.0f / 30.0f);
    }
    const bool sends = actor->behavior.sendDue;

    for (attachmentsRemaining -= 1; attachmentsRemaining != -1; attachmentsRemaining -= 1, effectAttachments++) {
        const AttachmentEffectBinding *binding = (void *)&effectAttachments->effectMask;
        if ((binding->effectMask & (u32)actor->renderFlags) == 0U) {
            continue;
        }
        const u16 boneIndex = binding->boneIndex;
        const u8 *node = attachmentNodes->bytes + (ptrdiff_t)boneIndex * attachmentNodes->stride;
        const s32 flags = (*node == 5) * 2;
        Triple pos;
        Graphu64_TransformPoint(&attachmentMatrices[boneIndex], effectAttachments, &pos);
        Graphu64_ScaleVector(&pos, &pos, 0.000015258789f);
        /* A place on the gun bone moves with the gun of a pack character. */
        CVector3 moved;
        __builtin_memcpy(&moved, &pos, sizeof moved);
        moved = Fighter_GunPlace(actor, boneIndex, moved);
        __builtin_memcpy(&pos, &moved, sizeof pos);
        u32 mask = binding->effectMask;
        const s32 place = mask == AIM_PLACE || mask == MUZZLE_PLACE;
        if (!sends && !place) {
            mask = 0;
        }
        send_attachment(actor, mask, pos, flags, sends);
    }
}

/* ROM-grounded data: src/g_Ghot_DispatchAttachmentEffectsConstantWords_Ghot.c */
const float g_Ghot_DispatchAttachmentEffectsConstantWords[3] = {
    15.0f, 5.0f, 256.0f,
};



#include "PORT/VALUE_BITS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "include_asm.h"
#include "ENGINE/GHOT.H"
#include "COMMON/FIXED_STEP.H"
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

void Ghot_DispatchAttachmentEffects(ModelAttachmentEffect *effectAttachments, s32 attachmentsRemaining, struct MatrixF *attachmentMatrices, LevelActor *actor, AttachmentTable *attachmentNodes) {
    Triple pos;
    Triple direction;
    Triple mapped;
    Triple zero;
    CQuatern rotation;
    AttachmentEffectArgs params;
    void *room;
    f32 actorParticleScale;
    f32 lifetime;
    s32 actorDefinitionKind;
    s32 attachmentEffectFlags;
    s32 particleLifeRange;
    u16 attachmentNodeIndex;
    u32 attachmentMask;
    u8 *node;
    AttachmentEffectBinding *effectBinding;

    /* The flags stay up while an effect lasts and every pose finds them, so what they send goes out once an authored
     * frame. The two places they name follow every step. */
    enum { AIM_PLACE = 64, MUZZLE_PLACE = 0x10000000 };
    const bool sends = Game_AuthoredFrameDue();
    attachmentsRemaining = attachmentsRemaining - 1;
    if (attachmentsRemaining != -1) {
        do {
            effectBinding = (void *)&effectAttachments->effectMask;
            if ((effectBinding->effectMask & (u32)actor->renderFlags) != 0U) {
                attachmentNodeIndex = effectBinding->boneIndex;
                node = attachmentNodes->bytes + (ptrdiff_t)attachmentNodeIndex * attachmentNodes->stride;
                attachmentEffectFlags = (*node == 5) * 2;
                Graphu64_TransformPoint(&attachmentMatrices[attachmentNodeIndex], effectAttachments, &pos);
                Graphu64_ScaleVector(&pos, &pos, 0.000015258789f);
                /* A place on the gun bone moves with the gun of a pack character. */
                CVector3 moved;
                __builtin_memcpy(&moved, &pos, sizeof moved);
                moved = Fighter_GunPlace(actor, attachmentNodeIndex, moved);
                __builtin_memcpy(&pos, &moved, sizeof pos);
                particleLifeRange = 0;
                attachmentMask = effectBinding->effectMask;
                if (!sends && attachmentMask != AIM_PLACE && attachmentMask != MUZZLE_PLACE) {
                    attachmentMask = 0;
                }
                switch (attachmentMask) {                  /* irregular */
                case 2:
                    Barrel_SpawnActorEffect(actor, 81, pos, attachmentEffectFlags);
                    break;
                case 8:
                    Barrel_SpawnActorEffect(actor, 92, pos, attachmentEffectFlags);
                    break;
                case 1:
                case 4:
                case 16:
                case 32:
                    break;
                case AIM_PLACE:
                    __builtin_memcpy(&actor->behavior.attachmentPosition, &pos, sizeof pos);
                    actorDefinitionKind = *((s32 *)(actor->definition));
#line 68
                    if (sends && (((actorDefinitionKind == 1) && (actor->behavior.state == 33)) || ((actorDefinitionKind == 11) && (((SharedPlayer *)(actor->behavior.animation))->actionState == 38)))) {
#line 69
                        InstHdr_CopyActorPositionAndModel(actor, pos, &mapped, &room, 0, 1);
                        __builtin_memcpy(&direction, &actor->behavior.attachmentDirection, sizeof direction);
                        rotation = Graphu64_BuildDirectionQuaternion(&direction);
                        zero.x = 0;
                        zero.y = 0;
                        zero.z = 0;
                        if (actor->behavior.stateTimer <
                            g_attachmentParticleEmissionThreshold
                        ) {
                            Particle_SpawnEffectGroup((struct EffectSystem *)&g_world.batchSlotPool, actor, actor, 0, 0, 230, *(CVector3 *)&zero, *(CQuatern *)&rotation, *(CVector3 *)&mapped, 0, -1, (s32)((u32)attachmentEffectFlags | 1U));
                        }
                        Particle_SpawnEffectGroup((struct EffectSystem *)&g_world.batchSlotPool, actor, actor, 0, 0, 138, *(CVector3 *)&zero, *(CQuatern *)&rotation, *(CVector3 *)&mapped, 0, -1, (s32)((u32)attachmentEffectFlags | 1U));
                    }
                    break;
                case 128:
                    Barrel_SpawnActorEffect(actor, 172, pos, attachmentEffectFlags);
                    break;
                case 0x100:
                    Barrel_SpawnActorEffect(actor, 173, pos, attachmentEffectFlags);
                    break;
                case 0x200:
                    Barrel_SpawnActorEffect(actor, 174, pos, attachmentEffectFlags);
                    break;
                case 0x400:
                    Barrel_SpawnActorEffect(actor, 175, pos, attachmentEffectFlags);
                    break;
                case 0x800:
                    Barrel_SpawnActorEffect(actor, 176, pos, attachmentEffectFlags);
                    break;
                case 0x1000:
                    Barrel_SpawnActorEffect(actor, 177, pos, attachmentEffectFlags);
                    break;
                case 0x2000:
                    Barrel_SpawnActorEffect(actor, 178, pos, attachmentEffectFlags);
                    break;
                case 0x4000:
                    Barrel_SpawnActorEffect(actor, 179, pos, attachmentEffectFlags);
                    break;
                case 0x8000:
                    Barrel_SpawnActorEffect(actor, 180, pos, attachmentEffectFlags);
                    break;
                case 0x10000:
                    Barrel_SpawnActorEffect(actor, 181, pos, attachmentEffectFlags);
                    break;
                case 0x20000:
                    Barrel_SpawnActorEffect(actor, 182, pos, attachmentEffectFlags);
                    break;
                case 0x40000:
                    Barrel_SpawnActorEffect(actor, 183, pos, attachmentEffectFlags);
                    break;
                case 0x80000:
                    Barrel_SpawnActorEffect(actor, 184, pos, attachmentEffectFlags);
                    break;
                case 0x100000:
                    Barrel_SpawnActorEffect(actor, 185, pos, attachmentEffectFlags);
                    break;
                case 0x200000:
                    Barrel_SpawnActorEffect(actor, 186, pos, attachmentEffectFlags);
                    break;
                case 0x400000:
                    Barrel_SpawnActorEffect(actor, 187, pos, attachmentEffectFlags);
                    break;
                case 0x20000000:
                    Barrel_SpawnActorEffect(actor, 489, pos, attachmentEffectFlags);
                    break;
                case 0x40000000:
                    Barrel_SpawnActorEffect(actor, 490, pos, attachmentEffectFlags);
                    break;
                case 0x80000000:
                    Barrel_SpawnActorEffect(actor, 491, pos, attachmentEffectFlags);
                    break;
                case 0x8000000:
                    Barrel_SpawnActorEffect(actor, 284, pos, attachmentEffectFlags);
                    break;
                case MUZZLE_PLACE:
                    __builtin_memcpy(&actor->behavior.muzzle, &pos, sizeof pos);
                    break;
                case 0x800000:
                    particleLifeRange = 5;
                    break;
                case 0x1000000:
                    particleLifeRange = 10;
                    break;
                case 0x2000000:
                    particleLifeRange = 15;
                    break;
                case 0x4000000:
                    particleLifeRange = 20;
                    break;
                default:
                    break;
                }
                if (particleLifeRange != 0) {
                    actorParticleScale = Gobjinst_GetModelParticleScale(actor);
                    params.fields.lifeRange = (s16)(particleLifeRange * 256);
                    params.fields.countRange = 0;
                    params.fields.countBase = 0;
                    params.fields.modifier = 0;
                    params.fields.chance = 0;
                    lifetime = g_attachmentParticleLifetimeBase;
                    lifetime /= actorParticleScale;
                    lifetime *= g_attachmentParticleLifetimeScale;
                    params.fields.lifeBase = Ghot_ParticleLifetime(lifetime);
                    Events_DeliverContactEffect(actor, actor, 3, -1, pos, params);
                }
            }
            effectAttachments++;
            attachmentsRemaining -= 1;
        } while (attachmentsRemaining != -1);
    }
}

/* ROM-grounded data: src/g_Ghot_DispatchAttachmentEffectsConstantWords_Ghot.c */
const float g_Ghot_DispatchAttachmentEffectsConstantWords[3] = {
    15.0f, 5.0f, 256.0f,
};



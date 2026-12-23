#include <string.h>
#include "PORT/GAME_AUDIO.H"
#include "PORT/VALUE_BITS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/WORLD.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "TYPES.H"
#include "RESMGR/X_PLUS.H"

/* Returns whether any of the 22 records in g_weaponInfoByType holds, in either of its two three-entry lists, an entry of kind 1 whose id matches the given object's id. */







#include "COMMON/RESOURCELOADSTATE.H"

/* Whether a weapon record lists, in its primary three modes or its three computer classes, an entry of the given kind for the id. */
static s32 weaponListsKind(const WeaponRecord *weapon, u16 id, s32 kind) {
    void *entries[6];
    ParticleKindIdEntry *entry;
    s32 j;

    entries[0] = weapon->classes.weaponClass;
    entries[1] = weapon->classes.alternateClass;
    entries[2] = weapon->classes.thirdClass;
    entries[3] = weapon->classes.computerClasses[0];
    entries[4] = weapon->classes.computerClasses[1];
    entries[5] = weapon->classes.computerClasses[2];
    for (j = 0; j < 6; j++) {
        entry = (ParticleKindIdEntry *)entries[j];
        if (entry != 0 && entry->id == id && entry->kind == kind) {
            return 1;
        }
    }
    return 0;
}

static s32 anyWeaponListsKind(u16 id, s32 kind) {
    s32 i;

    for (i = 0; i < 22; i++) {
        if (weaponListsKind(g_weaponInfoByType[i], id, kind)) {
            return 1;
        }
    }
    return 0;
}

s32 Particle_HasKindOneEntry(LevelActor *obj) {
    return anyWeaponListsKind((u16)obj->modelIndex, 1);
}

/* Accepts special id 0x427 or an id found in either record list with entry kind zero. */








s32 Particle_HasKindZeroEntry(LevelActor *obj) {
    if ((u16)obj->modelIndex == 1063) return 1;
    return anyWeaponListsKind((u16)obj->modelIndex, 0);
}

/* Returns whether any of the 22 records in g_weaponInfoByType holds, in either of its two three-entry lists, an entry of kind 2 whose id matches the given object's id. Adapted from Particle_HasKindOneEntry with the entry kind changed from 1 to 2. */








s32 Particle_HasKindTwoEntry(LevelActor *obj) {
    return anyWeaponListsKind((u16)obj->modelIndex, 2);
}





extern void Playerai_StartDamageTimer(void *, f32, f32, void *, s32);
extern void CScene_StartEventClips(void *, void *, s32, CVector3, f32, f32);
#line 109

#include "SYSTEM/EVENTS_DELIVERCONTACTEFFECT.H"

extern void Particle_SpawnChildEffect(void *, s32, int, s32);
extern void Particle_Release(void *, void *);















void Particle_HandlePlayerContact(void *particle, void *player) {
    Triple scratch;
    struct IntPair pair;
    s32 eventHalfwordOffset;
    struct Shared_ParticleEvents *events;
    s32 contactEventIndex;
    s32 contactEffectId;
    s32 model;
    s32 contactSoundId;
    EffectEntry *particleDescription;
    void *eventParameterAddress;
    void *eventHalfwordAddress;

    memset(&scratch, 0, 12);
    if (((Shared_Particle *)particle)->inst.type == 1039) {
        G_SoundAt(3290, ((SharedPlayer *)player)->actor.position0, -1);
#line 145
        Playerai_StartDamageTimer(player, 30.0f, 3.0f,
                     ((Shared_Particle *)particle)->owner, 0);
#line 147
        CScene_StartEventClips(&g_world,
                      &(((ControllerProfile *)(((SharedPlayer *)player)->controller)))->effectPool,
#line 149
                      20, *(CVector3 *)&scratch, g_particleOwnerImpactRadiusAndStrength[1], g_particleOwnerImpactDuration[0]);
#line 150
        ((SharedPlayer *)player)->glowDuration = g_particleOwnerImpactDuration[1];
    }

    particleDescription = ((EffectEntry *)(((Shared_Particle *)particle)->desc));
#line 154
    if (Particle_HasSurfaceFlag(particle) != 0) {
        contactEventIndex = 12;
    } else {
        contactEventIndex = 10;
    }
    eventHalfwordOffset = contactEventIndex * 2;
    events = ((struct Shared_ParticleEvents *)(Effect_PackRef(g_world.batchSlotPool.resource, particleDescription->impactRef)));
#line 161
    eventHalfwordAddress = (char *)events + eventHalfwordOffset;
    model = events->particles[contactEventIndex];
    contactEffectId = events->effects[contactEventIndex];
    eventParameterAddress = (char *)events + (contactEventIndex * 8);
    pair = events->parameters[contactEventIndex];
    contactSoundId = events->sounds[contactEventIndex];
#line 167
    if (contactEffectId != 0xFFFF) {
        Events_DeliverContactEffect(particle, particle, contactEffectId, -1,
                     ((Shared_Particle *)particle)->inst.pos, VALUE_BITS(ContactEffectStyle, pair));
    }
    if (model != 0xFFFF) {
        Particle_SpawnChildEffect(particle, model, ((Shared_Particle *)particle)->space, 1);
    }
    if (contactSoundId != 0xFFFF) {
        G_SoundAt((s16)contactSoundId, ((Shared_Particle *)particle)->inst.pos, -1);
    }
    Particle_Release(&g_world.batchSlotPool, particle);
    Particle_StopSound(particle);
}





void Particle_EncodeRenderLayer(void *actor, s32 *renderFlags) {
    s32 result;

    result = 0;
    if ((((EffectEntry *)(((Shared_Particle *)actor)->desc))->flags) & 0x02000000) {
#line 190
        if (((Shared_Particle *)actor)->flags & 2) {
            result = 2;
        } else if (g_gameSettings.bloodMode == 2) {
            result = 1;
        }
    }
    *renderFlags |= (s32)((u32)result << 30);
}

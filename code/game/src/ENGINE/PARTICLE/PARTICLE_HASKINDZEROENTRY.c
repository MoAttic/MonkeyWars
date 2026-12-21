#include "PORT/STORAGE_VIEW.H"
#include "PORT/VALUE_BITS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/WORLD.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "TYPES.H"
#include "RESMGR/X_PLUS.H"

/* Returns whether any of the 22 records in g_weaponInfoByType holds, in either of its two three-entry lists, an entry of kind 1 whose id matches the given object's id. */







#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_weaponInfoByType[];
#else
#line 20
extern ParticleKindEntrySets *g_weaponInfoByType[];
#endif

s32 Particle_HasKindOneEntry(ParticleKindListView *obj) {
    s32 i;
    s32 j;
    ParticleKindIdEntry *entry;

    for (i = 0; i < 22; i++) {
        for (j = 0; j < 3; j++) {
#if __SIZEOF_POINTER__ > 4
            entry = GUEST_GET(GUEST_GET(g_weaponInfoByType[i], ParticleKindEntrySets *)->first[j], ParticleKindIdEntry *);
#else
#line 29
            entry = g_weaponInfoByType[i]->first[j];
#endif
#line 30
            if (entry != 0 && entry->id == obj->kind && entry->kind == 1) {
                return 1;
            }
#if __SIZEOF_POINTER__ > 4
            entry = GUEST_GET(GUEST_GET(g_weaponInfoByType[i], ParticleKindEntrySets *)->second[j], ParticleKindIdEntry *);
#else
#line 33
            entry = g_weaponInfoByType[i]->second[j];
#endif
#line 34
            if (entry != 0 && entry->id == obj->kind && entry->kind == 1) {
                return 1;
            }
        }
    }
    return 0;
}

/* Accepts special id 0x427 or an id found in either record list with entry kind zero. */








s32 Particle_HasKindZeroEntry(ParticleKindListView *obj) {
    s32 i;
    s32 j;
    ParticleKindIdEntry *entry;

    if (obj->kind == 1063) return 1;
    for (i = 0; i < 22; i++) {
        for (j = 0; j < 3; j++) {
#if __SIZEOF_POINTER__ > 4
            entry = GUEST_GET(GUEST_GET(g_weaponInfoByType[i], ParticleKindEntrySets *)->first[j], ParticleKindIdEntry *);
#else
#line 59
            entry = g_weaponInfoByType[i]->first[j];
#endif
#line 60
            if (entry != 0 && entry->id == obj->kind && entry->kind == 0) {
                return 1;
            }
#if __SIZEOF_POINTER__ > 4
            entry = GUEST_GET(GUEST_GET(g_weaponInfoByType[i], ParticleKindEntrySets *)->second[j], ParticleKindIdEntry *);
#else
#line 63
            entry = g_weaponInfoByType[i]->second[j];
#endif
#line 64
            if (entry != 0 && entry->id == obj->kind && entry->kind == 0) {
                return 1;
            }
        }
    }
    return 0;
}

/* Returns whether any of the 22 records in g_weaponInfoByType holds, in either of its two three-entry lists, an entry of kind 2 whose id matches the given object's id. Adapted from Particle_HasKindOneEntry with the entry kind changed from 1 to 2. */








s32 Particle_HasKindTwoEntry(ParticleKindListView *obj) {
    s32 i;
    s32 j;
    ParticleKindIdEntry *entry;

    for (i = 0; i < 22; i++) {
        for (j = 0; j < 3; j++) {
#if __SIZEOF_POINTER__ > 4
            entry = GUEST_GET(GUEST_GET(g_weaponInfoByType[i], ParticleKindEntrySets *)->first[j], ParticleKindIdEntry *);
#else
#line 88
            entry = g_weaponInfoByType[i]->first[j];
#endif
#line 89
            if (entry != 0 && entry->id == obj->kind && entry->kind == 2) {
                return 1;
            }
#if __SIZEOF_POINTER__ > 4
            entry = GUEST_GET(GUEST_GET(g_weaponInfoByType[i], ParticleKindEntrySets *)->second[j], ParticleKindIdEntry *);
#else
#line 92
            entry = g_weaponInfoByType[i]->second[j];
#endif
#line 93
            if (entry != 0 && entry->id == obj->kind && entry->kind == 2) {
                return 1;
            }
        }
    }
    return 0;
}


extern unsigned char g_actorParticleEffectSystem[];
#define g_actorParticleEffectSystem STORAGE_VIEW(g_actorParticleEffectSystem, char)



extern s32 SoundElement_PlaySoundAtPosition(s16, CVector3, s32, s32);
extern void Playerai_StartDamageTimer(void *, f32, f32, int, s32);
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
    struct Shared_ParticleDesc *particleDescription;
    void *eventParameterAddress;
    void *eventHalfwordAddress;

    XPlus_FillMemory(&scratch, 0, 12);
    if (((Shared_Particle *)particle)->inst.type == 1039) {
        SoundElement_PlaySoundAtPosition(3290, ((Shared_ActorView *)player)->position.vector,
#if __SIZEOF_POINTER__ > 4
                      GUEST_WORD(s32, &((Shared_ActorView *)player)->position.vector), -1);
#else
#line 144
                      (s32)&((Shared_ActorView *)player)->position.vector, -1);
#endif
#line 145
        Playerai_StartDamageTimer(player, 30.0f, 3.0f,
#if __SIZEOF_POINTER__ > 4
                     GUEST_GET_WORD(((Shared_Particle *)particle)->owner), 0);
#else
#line 146
                     GUEST_WORD(int, ((Shared_Particle *)particle)->owner), 0);
#endif
#line 147
        CScene_StartEventClips(&g_world,
#if __SIZEOF_POINTER__ > 4
                      &(GUEST_GET(((Shared_ActorView *)player)->controller, ControllerProfile *))->effectPool,
#else
#line 148
                      &((ControllerProfile *)((Shared_ActorView *)player)->controller)->effectPool,
#endif
#line 149
                      20, *(CVector3 *)&scratch, g_particleOwnerImpactRadiusAndStrength[1], g_particleOwnerImpactDuration[0]);
#line 150
        ((Shared_ActorView *)player)->impactTimer = g_particleOwnerImpactDuration[1];
    }

#if __SIZEOF_POINTER__ > 4
    particleDescription = GUEST_GET(((Shared_Particle *)particle)->desc, struct Shared_ParticleDesc *);
#else
#line 153
    particleDescription = ((Shared_Particle *)particle)->desc;
#endif
#line 154
    if (Particle_HasSurfaceFlag(particle) != 0) {
        contactEventIndex = 12;
    } else {
        contactEventIndex = 10;
    }
    eventHalfwordOffset = contactEventIndex * 2;
#if __SIZEOF_POINTER__ > 4
    events = GUEST_GET(particleDescription->events, struct Shared_ParticleEvents *);
#else
#line 160
    events = particleDescription->events;
#endif
#line 161
    eventHalfwordAddress = (char *)events + eventHalfwordOffset;
    model = events->particles[contactEventIndex];
    contactEffectId = events->effects[contactEventIndex];
    eventParameterAddress = (char *)events + (contactEventIndex * 8);
    pair = events->parameters[contactEventIndex];
#if __SIZEOF_POINTER__ > 4
    contactSoundId = GUEST_GET(particleDescription->events, struct Shared_ParticleEvents *)->sounds[contactEventIndex];
#else
#line 166
    contactSoundId = particleDescription->events->sounds[contactEventIndex];
#endif
#line 167
    if (contactEffectId != 0xFFFF) {
        Events_DeliverContactEffect(particle, particle, contactEffectId, -1,
                     ((Shared_Particle *)particle)->inst.pos, VALUE_BITS(ContactEffectStyle, pair));
    }
    if (model != 0xFFFF) {
        Particle_SpawnChildEffect(particle, model, ((Shared_Particle *)particle)->space, 1);
    }
    if (contactSoundId != 0xFFFF) {
        SoundElement_PlaySoundAtPosition((s16)contactSoundId, ((Shared_Particle *)particle)->inst.pos, 0, -1);
    }
    Particle_Release(&g_actorParticleEffectSystem, particle);
    Particle_StopSound(particle);
}





void Particle_EncodeRenderLayer(void *actor, s32 *renderFlags) {
    s32 result;

    result = 0;
#if __SIZEOF_POINTER__ > 4
    if ((GUEST_GET(((Shared_Particle *)actor)->desc, struct Shared_ParticleDesc *)->flags) & 0x02000000) {
#else
#line 189
    if ((((Shared_Particle *)actor)->desc->flags) & 0x02000000) {
#endif
#line 190
        if (((Shared_Particle *)actor)->flags & 2) {
            result = 2;
        } else if (g_gameSettings.bloodMode == 2) {
            result = 1;
        }
    }
    *renderFlags |= (s32)((u32)result << 30);
}

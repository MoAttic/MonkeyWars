#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "TYPES.H"
#include "particle/PARTICLE_RECYCLERELEASEDEFFECTS.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"


extern void Particle_FinishActorEffects(void *actor);
extern void Particle_UpdateMatrix(void *);
extern void Fx_DetachParticleSwooshes(void *effectWorld, void *detachedEntity);










void Particle_RecycleReleasedEffects(void *recycleSystem) {
    EffectSystem *sys = (EffectSystem *)recycleSystem;
    s32 *referenceCount;
    void *lightHandle;
    s32 flags;
    s32 i;
    s32 clear_mask;
    s32 active_mask;
    Shared_Particle *effect;
    Shared_Particle *next;

    i = 0;
    clear_mask = 0xFDFFFEFF;
    active_mask = 0x01000000;
    do {
        next = (Shared_Particle *)sys->lists[i].head;
        if (next != 0) {
            do {
                effect = next;
                next = (Shared_Particle *)(next->next);
                flags = effect->flags;
                if (flags & 0x100) {
                  if (!(flags & 0x800)) {
                    Particle_FinishActorEffects(effect);
                    if (effect->activeSwooshes != 0) {
                        Particle_UpdateMatrix(effect);
                        Fx_DetachParticleSwooshes(&g_actorParticleScene, effect);
                    }
                    lightHandle = effect->handle;
                    if (lightHandle != 0) {
                        Gdynlight_ReleaseLight(&g_world.resources.dynamicLightPool, (struct CDLight_t *)lightHandle);
                        effect->handle = NULL;
                    }
                    referenceCount = effect->ownerId;
                    if (referenceCount != 0) {
                        *referenceCount -= 1;
                    }
                    effect->flags = effect->flags & clear_mask;
                    List_RemoveIntrusive(effect->list, effect);
                    effect->list = NULL;
                    List_PrependIntrusive(&sys->free, effect);
                    if (effect->flags & active_mask) {
                        List_RemoveIntrusive(&sys->groups, effect);
                    }
                  }
                }
            } while (next != 0);
        }
        i += 1;
    } while (i < 3);
}

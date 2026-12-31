#ifndef PARTICLE_SHOOTER_H
#define PARTICLE_SHOOTER_H

#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/SHAREDPLAYER.H"

/** Gives the player that a particle belongs to, or null. */
static inline const struct SharedPlayer *Particle_Shooter(const Shared_Particle *particle) {
    const LevelActor *owner = ((const LevelActor *)(particle->owner));
    if (owner == 0 || owner->kind != 1 || !(owner->flags & 0x300000)) {
        return 0;
    }
    return ((const struct SharedPlayer *)(owner->behavior.animation));
}

#endif

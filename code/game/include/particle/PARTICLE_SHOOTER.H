#ifndef PARTICLE_SHOOTER_H
#define PARTICLE_SHOOTER_H

#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/SHAREDPLAYER.H"

/** Gives the player that a particle belongs to, or null. */
static inline const struct SharedPlayer *Particle_Shooter(const Shared_Particle *particle) {
    const LevelActor *owner = ((const LevelActor *)(particle->owner));
    if (owner == 0 || owner->kind != 1 || ((u32)owner->flags & 0x300000u) == 0U) {
        return 0;
    }
    return ((const struct SharedPlayer *)(owner->behavior.animation));
}

/**
 * Gives the player whose shot a particle is, the shooter of its sounds. A shot is what a fighter spawns itself, and a
 * child of a shot that hits actors too, as a grenade that goes on under water does.
 * @param particle The particle.
 * @return The player, null for a blast, a spark or a fire where a shot landed: those are heard at their place.
 */
static inline const struct SharedPlayer *Particle_ShotShooter(const Shared_Particle *particle) {
    if (particle->source != 0 && particle->desc->instanceBehavior == 0) {
        return 0;
    }
    return Particle_Shooter(particle);
}

/**
 * Plays the sound a particle starts with. A few kinds keep it as a loop that follows them.
 * @param particle The particle, placed and with its owner.
 * @param cue Cue id.
 */
void Particle_PlaySpawnSound(Shared_Particle *particle, s32 cue);

#endif

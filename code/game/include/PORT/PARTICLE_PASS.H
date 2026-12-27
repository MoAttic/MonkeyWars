#ifndef PORT_PARTICLE_PASS_H
#define PORT_PARTICLE_PASS_H
#include "TYPES.H"

/* Which of a view's world particles one draw call emits, and the lens it builds them with. The held weapon is drawn
 * with its own lens, so its first-person effects (muzzle flash, smoke) are drawn in a second pass with that lens and
 * the first pass leaves them out. The pass is a value with no pointer in it: it crosses the 32 bit word interface of
 * the scene code as it is.
 *   PARTICLE_PASS_ALL     every particle, through the view's own lens (the cartridge's single pass);
 *   PARTICLE_PASS_WORLD   every particle but the first-person weapon effects of the view's player;
 *   PARTICLE_PASS_WEAPON  only those effects, built with lensFovY. */
typedef enum ParticlePassKind {
    PARTICLE_PASS_ALL,
    PARTICLE_PASS_WORLD,
    PARTICLE_PASS_WEAPON
} ParticlePassKind;

typedef struct ParticlePass {
    ParticlePassKind kind;
    f32 lensFovY; /* the vertical field of view the WEAPON pass sizes its particles by, in degrees */
} ParticlePass;

/* The pass that draws every particle through the view's own lens. */
static inline ParticlePass ParticlePass_All(void)
{
    ParticlePass pass = {PARTICLE_PASS_ALL, 0.0f};
    return pass;
}

/* Whether the pass splits the view's weapon effects from the rest, so each particle must be classified. */
static inline int ParticlePass_Splits(ParticlePass pass)
{
    return pass.kind != PARTICLE_PASS_ALL;
}

/* Whether the pass draws a particle, given whether it is a first-person weapon effect of the pass's view. */
static inline int ParticlePass_Draws(ParticlePass pass, int isWeaponEffect)
{
    return pass.kind == PARTICLE_PASS_ALL || (pass.kind == PARTICLE_PASS_WEAPON) == (isWeaponEffect != 0);
}

/* The field of view a pass builds a particle's matrix with, given the view's own. */
static inline f32 ParticlePass_FovY(ParticlePass pass, f32 viewFovY)
{
    return pass.kind == PARTICLE_PASS_WEAPON ? pass.lensFovY : viewFovY;
}

#endif

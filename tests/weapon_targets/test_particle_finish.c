/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Particle_FinishActorEffects stops the voices of an ending effect when its events 11 or 13 carry a sound. It finds the
 * events through the effect record's own section offset. The real function runs, the calls it makes are recorded here. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_AUDIO.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "test_check.h"

#include <stddef.h>
#include <string.h>

extern void Particle_FinishActorEffects(void *actor);

enum { NO_SOUND = 0xFFFF, CUE = 7, EVENTS = 14 };

Shared_World g_world;

static struct {
    u32 unused;
    struct Shared_ParticleEvents events;
} section;
static Shared_Particle particle;
static intptr_t stopped;
static int stops, own_sound_stops;

void *GetPackSection(void *table, s32 index)
{
    Test_Check(table == &section && index == 0, "the events come from the first section of the effect pack");
    return &section;
}
void G_SoundStopOwner(intptr_t owner)
{
    stopped = owner;
    ++stops;
}
void Particle_StopSound(void *effect)
{
    Test_Check(effect == &particle, "the effect stops its own sound");
    ++own_sound_stops;
}

/* What the function calls for the player bound effects, which no case here is. */
void *Particle_GetEffectResource(void *effect) { return ((Shared_Particle *)effect)->owner; }
s32 Playerai_IsPlayerInactive(void *player) { (void)player; return 1; }
void Player_GiveAmmoWithMessage(void *player, s32 type, s32 amount) { (void)player; (void)type; (void)amount; }
s32 Player_SetPlayerState(SharedPlayer *player, void *body, s32 state)
{
    (void)player; (void)body; (void)state;
    return 0;
}

/** Ends an effect with a sound on one event, or on none for -1, and returns how often its voices were stopped. */
static int finish(int event)
{
    /* The offsets beside the events' one are set too, as in every record of the cartridge. */
    static struct EffectEntry effect;
    effect = (struct EffectEntry){.impactRef = offsetof(typeof(section), events), .offsetRef = 0x3024,
                                  .rotationRef = 0x15C, .scaleRef = 0x3024};
    for (int i = 0; i < EVENTS; ++i)
        section.events.sounds[i] = i == event ? CUE : NO_SOUND;
    memset(&particle, 0, sizeof particle);
    particle.inst.kind = 2;
    particle.desc = &effect;
    g_world.batchSlotPool.resource = &section;
    stops = own_sound_stops = 0;
    stopped = 0;
    Particle_FinishActorEffects(&particle);
    Test_Check(own_sound_stops == 1, "an ending effect stops its own sound once");
    Test_Check(stops == 0 || stopped == (intptr_t)&particle, "only the effect's own voices stop");
    return stops;
}

int main(void)
{
    for (int event = -1; event < EVENTS; ++event)
        Test_Check((finish(event) > 0) == (event == 11 || event == 13), "events 11 and 13 and no other stop the voices");
    puts("particle_finish: ok");
    return 0;
}

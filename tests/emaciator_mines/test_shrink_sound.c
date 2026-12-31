/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The charged shot of the Emaciator plays its shrink cue on each victim it hits. The real hit handler runs, and the cues
 * and the drains it asks for are recorded here. */
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PLAYER_CALLS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "PORT/GAME_AUDIO.H"
#include "test_check.h"

#include <string.h>

enum { SHRINK_CUE = 2470, HEALTH = 50 };

extern void Playerai_ApplyProjectileStatus(void *playerObject, void *projectileEvent);

struct Shared_Game g_gameSettings;

static SharedPlayer victim;
static int cues, drains;

s32 Playerai_IsRoundEndState(void *actorObject) {
    (void)actorObject;
    return 0;
}

uint32_t G_SoundAt(uint32_t cue, CVector3 position, intptr_t owner) {
    Test_Check(cue == SHRINK_CUE, "the shrink cue");
    Test_Check(position.x == 1.0f && position.y == 2.0f && position.z == 3.0f, "the cue is heard at the victim");
    Test_Check(owner == -1, "no owner can cut the cue off");
    ++cues;
    return 1;
}

void Player_DrainReserveAndDamage(void *actor, f32 amount, void *damageSource) {
    (void)amount;
    (void)damageSource;
    Test_Check(actor == &victim, "the victim is drained");
    ++drains;
}

/* The hit handler also serves other weapons, whose shots this test never fires. */
void Playerai_StartDamageTimer(void *obj, float target, float rate, void *source, int tag) {
    (void)obj, (void)target, (void)rate, (void)source, (void)tag;
    Test_Check(false, "no damage over time");
}
void Playerai_AddReactionReserve(SharedPlayer *actor, f32 amount, void *source) {
    (void)actor, (void)amount, (void)source;
    Test_Check(false, "no inflation");
}
void Player_StartSourceEffect(void *actor, void *effectSource) {
    (void)actor, (void)effectSource;
    Test_Check(false, "no source effect");
}
s32 Player_SetPlayerState(SharedPlayer *player, void *stateContext, s32 state) {
    (void)player, (void)stateContext, (void)state;
    Test_Check(false, "no change of state");
    return 0;
}

static void hit(u16 type) {
    Shared_Particle shot;
    memset(&shot, 0, sizeof shot);
    shot.inst.type = type;
    Playerai_ApplyProjectileStatus(&victim, &shot);
}

static void reset(void) {
    memset(&victim, 0, sizeof victim);
    victim.health = HEALTH;
    victim.actor.position0 = (CVector3){1.0f, 2.0f, 3.0f};
    cues = drains = 0;
}

int main(void) {
    static const u16 charged[] = {1022, 1232}, uncharged[] = {1019, 1021, 1229, 1231};

    for (size_t i = 0; i < sizeof charged / sizeof charged[0]; ++i) {
        reset();
        hit(charged[i]);
        Test_Check(cues == 1 && drains == 1, "a charged hit is heard");
        hit(charged[i]);
        Test_Check(cues == 2 && drains == 2, "each charged hit is heard");
    }
    for (size_t i = 0; i < sizeof uncharged / sizeof uncharged[0]; ++i) {
        reset();
        hit(uncharged[i]);
        Test_Check(cues == 0 && drains == 1, "the other shots of the Emaciator drain in silence");
    }
    reset();
    victim.shield = 1.0f;
    hit(1022);
    Test_Check(cues == 0 && drains == 0, "a shielded fighter is not hit");
    return 0;
}

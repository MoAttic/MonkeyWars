/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A weapon that wears its victim down hurts it through a damage packet each callback fills on its own stack. The packet
 * took 20 bytes on the Nintendo 64 and takes 32 with 64 bit addresses. The Emaciator reaches the packet from the hit of its
 * shot, the Cerebral Bore from the state its victim is in, the others from the timers of a player. The real callbacks fill
 * the packet and the damage they deal is recorded here, so the address sanitizer sees a packet that outgrows its place. */
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/VIEWFLAGS.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "test_check.h"

#include <string.h>

int Runner_BotPilot(void) { return 0; }

extern void Player_DrainReserveAndDamage(void *actor, f32 amount, void *damageSource);
extern void Playerai_AddReactionReserve(SharedPlayer *actor, f32 amount, void *source);
extern void Playerai_UpdateDamageTimers(void *actor);
extern void Playerai_UpdateDelayedDamage(SharedPlayer *player);
extern void Playerai_UpdateHazardDamage(SharedPlayer *player, struct LevelActor *body);

enum { PLAYER_KIND = 1, PLAYER_ACTOR = 0x300000, EMPOWERED = 0x200, HEALTH = 50, KILLS_OUTRIGHT = 6400 };

Shared_Game g_gameSettings;
GameSession g_gameSession;
float g_frameElapsedTime;

static SharedPlayer victim, shooter;
static CDamageInfo dealt;
static int hits, state;

void Playerai_ApplyDamagePacket(struct LevelActor *actor, struct Dest *behavior, struct CDamageInfo_t *damage) {
    Test_Check(actor == &victim.actor && behavior == &victim.actor.behavior, "the victim takes the damage");
    dealt = *damage;
    ++hits;
}
s32 Player_SetPlayerState(SharedPlayer *player, void *body, s32 next) {
    Test_Check(player == &victim && body == &victim, "the victim changes its state");
    state = next;
    return 1;
}
/* What a victim with a view sees, which none has here. */
f32 Graphu64_RandomFloat(f32 range) { (void)range; return 0.0f; }
void Gsky_StartFade(struct GameplayCamera *view, s32 red, s32 green, s32 blue, s32 mode, s32 alpha, s32 duration, s32 delay) {
    (void)view; (void)red; (void)green; (void)blue; (void)mode; (void)alpha; (void)duration; (void)delay;
}
void Gsky_StartEmitter(char *object, f32 x, f32 y, f32 z, f32 scale, s32 value, CVector3 position) {
    (void)object; (void)x; (void)y; (void)z; (void)scale; (void)value; (void)position;
}

static void reset(void) {
    memset(&victim, 0, sizeof victim);
    memset(&shooter, 0, sizeof shooter);
    memset(&dealt, 0xA5, sizeof dealt);
    victim.actor.kind = shooter.actor.kind = PLAYER_KIND;
    victim.actor.flags = shooter.actor.flags = PLAYER_ACTOR;
    victim.health = victim.actor.behavior.health = HEALTH;
    g_frameElapsedTime = 1.0f;
    hits = state = 0;
}

static void check_packet(s32 damage, s32 flags) {
    Test_Check(hits == 1, "the victim is hurt once");
    Test_Check(dealt.target == &shooter, "the packet names the shooter");
    Test_Check(dealt.m_Hits == damage, "the packet holds the damage");
    Test_Check(dealt.m_Radius == 25.599998f, "the packet holds the radius");
    Test_Check(dealt.flags == flags, "the packet holds its flags");
    Test_Check(dealt.m_pNode == nullptr, "the packet names no bone");
}

/* The Emaciator: a hit empties the reserve of its victim, and an empty reserve kills. */
static void emaciator(void) {
    reset();
    victim.reserve = 1.0f;
    Player_DrainReserveAndDamage(&victim, 0.1f, &shooter);
    Test_Check(hits == 0 && victim.reserve == 0.9f, "a hit drains the reserve first");
    Player_DrainReserveAndDamage(&victim, 1.0f, &shooter);
    check_packet(HEALTH + KILLS_OUTRIGHT, 128);
}

/* The Cerebral Bore: the bore works until its time is up, then the state kills the victim and lets it go. */
static void cerebral_bore(void) {
    reset();
    victim.held = &shooter;
    victim.actor.behavior.cueTimer = 2.0f;
    Playerai_UpdateHazardDamage(&victim, &victim.actor);
    Test_Check(hits == 0 && victim.held == &shooter, "the bore works while it has time left");
    Playerai_UpdateHazardDamage(&victim, &victim.actor);
    check_packet(17920, 128);
    Test_Check(victim.held == nullptr && state == 2, "the bore lets its victim go");

    reset();
    victim.held = &shooter;
    shooter.fxFlags = EMPOWERED;
    Playerai_UpdateHazardDamage(&victim, &victim.actor);
    check_packet(0x30200, 128);
}

/* The Inflator: a full reserve bursts the victim. */
static void inflator(void) {
    reset();
    Playerai_AddReactionReserve(&victim, 0.25f, &shooter);
    Test_Check(hits == 0 && victim.reserve == 0.25f, "a hit fills the reserve first");
    Playerai_AddReactionReserve(&victim, 100.0f, &shooter);
    check_packet(0x40000, 128);
}

/* Damage over time, and the death that comes some time after its cause. */
static void timers(void) {
    reset();
    victim.damageTimers[0].m_FramesRemaining = 5.0f;
    victim.damageTimers[0].m_DamagePerFrame = 1.0f;
    victim.damageTimers[0].m_pDamageSource = &shooter;
    Playerai_UpdateDamageTimers(&victim);
    check_packet(256, 0x100080);

    reset();
    victim.pendingTime = 0.5f;
    victim.parent = &shooter;
    Playerai_UpdateDelayedDamage(&victim);
    check_packet(HEALTH + KILLS_OUTRIGHT, 0x4000);
}

int main(int argc, char **argv) {
    static const struct { const char *name; void (*run)(void); } cases[] = {
        {"emaciator", emaciator}, {"cerebral_bore", cerebral_bore}, {"inflator", inflator}, {"timers", timers}};

    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i)
        if (argc < 2 || strcmp(argv[1], cases[i].name) == 0)
            cases[i].run();
    puts("damage_packet: ok");
    return 0;
}

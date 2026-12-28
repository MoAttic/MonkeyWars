/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Firing and damage: rounds spent by every weapon until it is dry, the reload of the one weapon
 * that has a charge time, direct, credited and timed damage, and the effects of projectiles. */
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "fixture.h"

#include <math.h>

extern s32 Weaponai_CanStartFiring(void *owner, void *slot);
extern void Weaponai_UpdateCallbacksAndTimers(struct LevelActor *actor, struct Dest *controller);
extern void Weapon_InitializeChargeForWeaponFive(struct LevelActor *actor, struct Dest *fireState);
extern void Weapon_SupplyAmmoClasses(SharedPlayer *actor, s32 weapon);
extern void Playerai_DispatchWeaponFireEffect(SharedPlayer *player, s32 effect);
extern void Player_ApplyPlayerDamage(void *player, void *attacker, s32 amount, s32 damageFlags,
                                     s32 kind);
extern void Barrel_FillDamagePacket(CDamageInfo *packet, void *source, s32 damage, f32 radius,
                                    s32 flags, void *shield);
extern void Playerai_ApplyDamagePacket(struct LevelActor *actor, struct Dest *behavior,
                                       struct CDamageInfo_t *damage);
extern void Playerai_ApplyProjectileStatus(void *player, void *projectile);
extern void Playerai_StartDamageTimer(void *player, f32 target, f32 rate, void *source, int tag);
extern void Playerai_UpdateDamageTimers(void *player, f32 frameStep);
extern void Player_AddSlowMotion(void *player, f32 amount);
extern f32 g_playerDamageTimerConstants[];
extern f32 g_frameElapsedTime;
extern s32 g_playerCountedShots[];
extern int g_playerHitCounts[];

enum { WEAPON_WARHAMMER = 0, WEAPON_RAPTOR_CLAW = 16, WEAPON_BORE = 18, ICONS_LOCKED_ON = 2 };

/** Takes a weapon in hand with its classes full and fires until the game refuses. */
static void empty_weapon(Det *det, s32 weapon) {
    SharedPlayer *player = &g_fixPlayers[0];
    const s16 *primary = (const s16 *)g_weaponInfoByType[weapon]->classes.weaponClass;

    player->selectedWeapon = (s16)weapon;
    player->requestedWeapon = (s16)weapon;
    player->icons = ICONS_LOCKED_ON;
    player->weapon.behavior.fireMode = 1;
    player->weapon.behavior.fireEnabled = 1;
    memset(player->ammo, 0, sizeof player->ammo);
    Weapon_SupplyAmmoClasses(player, weapon);
    Test_Check(primary != nullptr, "a metered weapon names its class");
    const s32 ammoClass = primary[0];
    const s32 effect = primary[2];
    const s32 cost = primary[3];
    const s32 supply = player->ammo[ammoClass];
    s32 shots = 0;
    Det_Int(det, ammoClass);
    Det_Int(det, supply);
    Det_Int(det, cost);
    Det_Int(det, effect);
    while (shots < 1000 && Weaponai_CanStartFiring(&player->weapon, &player->weapon.behavior)) {
        const s32 before = player->ammo[ammoClass];
        Playerai_DispatchWeaponFireEffect(player, effect);
        Test_Check(player->ammo[ammoClass] == (before > cost ? before - cost : 0),
                   "a shot spends the cost of its row");
        Test_Check(Stub_Last(STUB_PARTICLE) == effect, "a shot spawns its projectile");
        shots++;
    }
    /* The boomerang is in the air after one throw. Weapons 3 and 4 want spare rounds, weapon 9
     * spare energy. */
    if (weapon == 1) {
        Test_Check(shots == 1, "one boomerang flies at a time");
    } else if (weapon != 3 && weapon != 4 && weapon != 9) {
        Test_Check(shots == supply / cost, "the clip holds its whole number of shots");
    }
    Det_Int(det, shots);
    Det_Int(det, g_playerCountedShots[0]);
    Det_Int(det, player->slots[weapon].category);
}

static void check_ammunition(Det *det) {
    SharedPlayer *player = &g_fixPlayers[0];
    for (s32 weapon = 1; weapon < 22; weapon++) {
        if (weapon != WEAPON_RAPTOR_CLAW &&
            g_weaponInfoByType[weapon]->classes.weaponClass != nullptr && weapon != 17) {
            empty_weapon(det, weapon);
        }
    }
    Test_Check(player->slots[WEAPON_BORE].category == -1 && player->slots[WEAPON_BORE].kind == 0,
               "a dry power weapon leaves the wheel");

    static const s32 unmetered[] = {WEAPON_WARHAMMER, WEAPON_RAPTOR_CLAW};
    memset(player->ammo, 0, sizeof player->ammo);
    for (size_t i = 0; i < sizeof unmetered / sizeof unmetered[0]; i++) {
        player->selectedWeapon = (s16)unmetered[i];
        Playerai_DispatchWeaponFireEffect(player, 1);
        for (int ammoClass = 0; ammoClass < AMMO_CLASS_COUNT; ammoClass++) {
            Test_Check(player->ammo[ammoClass] == 0, "a close weapon spends nothing");
        }
    }
    player->actionState = 16;
    const int spawned = Stub_Count(STUB_PARTICLE);
    Playerai_DispatchWeaponFireEffect(player, 1);
    Test_Check(Stub_Count(STUB_PARTICLE) == spawned, "a player out of play fires nothing");
    player->actionState = FIX_STATE_ALIVE;
    Fixture_Digest(det, player);
}

/** Fires the Cerebral Bore over five seconds, waiting out its charge time between shots. */
static void check_cadence(Det *det, u32 hz) {
    SharedPlayer *player = &g_fixPlayers[1];
    const s16 *primary = (const s16 *)g_weaponInfoByType[WEAPON_BORE]->classes.weaponClass;
    u32 last = 0;
    u32 shots = 0;

    player->selectedWeapon = WEAPON_BORE;
    player->requestedWeapon = WEAPON_BORE;
    player->icons = ICONS_LOCKED_ON;
    memset(player->ammo, 0, sizeof player->ammo);
    Weapon_SupplyAmmoClasses(player, WEAPON_BORE);
    for (u32 tick = 0; tick < 9u * hz; tick++) {
        Weaponai_UpdateCallbacksAndTimers(&player->weapon, &player->weapon.behavior);
        if (Weaponai_CanStartFiring(&player->weapon, &player->weapon.behavior)) {
            Playerai_DispatchWeaponFireEffect(player, primary[2]);
            Weapon_InitializeChargeForWeaponFive(&player->weapon, &player->weapon.behavior);
            if (shots > 0u) {
                const f32 seconds = (f32)(tick - last) / (f32)hz;
                Test_Check(fabsf(seconds - 4.0f) < 0.1f,
                           "the bore reloads in four seconds at every rate");
            }
            last = tick;
            shots++;
            Det_Int(det, tick);
        }
        Det_Float(det, player->weapon.behavior.chargeReserve);
    }
    Test_Check(shots == 3u, "nine seconds hold three shots");
    Fixture_Digest(det, player);
}

static void heal(SharedPlayer *player) {
    player->health = FIX_MAX_HEALTH;
    player->actionState = FIX_STATE_ALIVE;
}

static void hit(SharedPlayer *victim, void *source, s32 damage, s32 flags) {
    CDamageInfo packet;
    Barrel_FillDamagePacket(&packet, source, damage, 25.6f, flags, nullptr);
    Playerai_ApplyDamagePacket(&victim->actor, &victim->actor.behavior, &packet);
}

static void check_direct_damage(Det *det) {
    SharedPlayer *victim = &g_fixPlayers[0];
    SharedPlayer *attacker = &g_fixPlayers[1];
    static struct EffectSlot mount;
    const s32 amount = 20 * 256;

    heal(victim);
    Player_ApplyPlayerDamage(victim, attacker, amount, 0, -1);
    Test_Check(victim->health == FIX_MAX_HEALTH - amount, "damage comes off the health");
    heal(victim);
    victim->mount = (LevelActor *)&mount;
    Player_ApplyPlayerDamage(victim, attacker, amount, 0, -1);
    Test_Check(victim->health == FIX_MAX_HEALTH - (amount / 5), "a mounted player takes a fifth");
    victim->mount = nullptr;

    heal(victim);
    victim->shield = 1.0f;
    Player_ApplyPlayerDamage(victim, attacker, amount, 0, -1);
    Test_Check(victim->health == FIX_MAX_HEALTH, "a shield stops damage");
    Player_ApplyPlayerDamage(victim, attacker, amount, 0, 32);
    Test_Check(victim->health == FIX_MAX_HEALTH - amount, "kind 32 damage passes a shield");
    victim->shield = 0.0f;

    heal(victim);
    g_world.frozen = 1;
    Player_ApplyPlayerDamage(victim, attacker, amount, 0, -1);
    g_world.frozen = 0;
    victim->actionState = 1;
    Player_ApplyPlayerDamage(victim, attacker, amount, 0, -1);
    Test_Check(victim->health == FIX_MAX_HEALTH,
               "a frozen world and a player not yet in play take nothing");

    heal(victim);
    Player_ApplyPlayerDamage(victim, attacker, 10 * FIX_MAX_HEALTH, 0, -1);
    Test_Check(victim->health == 0 && Stub_Count(STUB_DEATH) == 1,
               "overkill stops at zero and kills once");
    Player_ApplyPlayerDamage(victim, attacker, amount, 0, -1);
    Test_Check(Stub_Count(STUB_DEATH) == 1, "the dead do not die again");
    Fixture_Digest(det, victim);
}

static void check_credited_damage(Det *det) {
    SharedPlayer *victim = &g_fixPlayers[0];
    SharedPlayer *attacker = &g_fixPlayers[1];
    const s32 amount = 40 * 256;

    /* A computer player hits as hard as its difficulty says. */
    attacker->computerControlled = 1;
    for (s32 difficulty = 0; difficulty < 3; difficulty++) {
        heal(victim);
        g_fixRecords[1].team = (u8)difficulty;
        hit(victim, &attacker->actor, amount, 0);
        Test_Check(victim->health < FIX_MAX_HEALTH, "a computer player does damage");
        Det_Int(det, victim->health);
    }
    attacker->computerControlled = 0;

    heal(victim);
    g_gameSettings.counters.teams = 1;
    hit(victim, &attacker->actor, amount, 0);
    Test_Check(victim->health == FIX_MAX_HEALTH, "a team mate does no damage");
    g_gameSettings.counters.teams = 0;

    static union {
        Shared_Particle particle;
        LevelActor actor;
    } room;
    LevelActor *body = &room.actor;
    memset(&room, 0, sizeof room);
    body->kind = 2;
    body->modelIndex = 1000;
    room.particle.owner = attacker;
    static const f32 side[2] = {100.0f, -100.0f};
    for (int i = 0; i < 2; i++) {
        heal(victim);
        body->position0 = victim->actor.position0;
        body->position0.z += side[i];
        hit(victim, body, amount, 0);
        Test_Check(victim->health == FIX_MAX_HEALTH - amount, "a projectile does its damage");
        Det_Int(det, victim->specialState);
    }
    Test_Check(g_playerHitCounts[1] > 0, "a projectile hit is counted for its owner");

    heal(victim);
    hit(victim, nullptr, 10 * FIX_MAX_HEALTH, 0);
    Test_Check(victim->health == 0 && g_fixRecords[0].total == 1,
               "damage of no source counts as one's own death");
    Det_Int(det, g_fixRecords[0].killsNormal[0]);
    Det_Int(det, g_playerHitCounts[1]);
    Fixture_Digest(det, victim);
}

static void check_timed_damage(Det *det, u32 hz) {
    SharedPlayer *victim = &g_fixPlayers[2];
    const s32 total = (s32)(80.0f * g_playerDamageTimerConstants[1]);

    heal(victim);
    Playerai_StartDamageTimer(victim, 80.0f, 2.0f, nullptr, 0);
    for (u32 tick = 0; tick < 3u * hz; tick++) {
        Playerai_UpdateDamageTimers(victim, g_frameElapsedTime);
        Det_Int(det, victim->health);
    }
    /* The last step is not cut to what is left of the timer, so it may take up to one step more. */
    const s32 step =
        (s32)(80.0f / 30.0f * g_frameElapsedTime * g_playerDamageTimerConstants[1]) + 1;
    const s32 lost = FIX_MAX_HEALTH - victim->health;
    Test_Check(lost >= total && lost <= total + step, "timed damage reaches its total");

    /* A full set of five timers takes no sixth. */
    for (int i = 0; i < 6; i++) {
        Playerai_StartDamageTimer(victim, (f32)(i + 1), 1.0f, nullptr, 0);
    }
    Test_Check(victim->damageTimers[4].m_TotalDamage == 5.0f, "the sixth timer is dropped");
    Fixture_Digest(det, victim);
}

static void check_projectile_effects(Det *det) {
    static const u16 drains[] = {1019, 1021, 1022, 1032, 1074, 297};
    static Shared_Particle shot;
    SharedPlayer *victim = &g_fixPlayers[2];

    for (size_t i = 0; i < sizeof drains / sizeof drains[0]; i++) {
        heal(victim);
        victim->reserve = 1.0f;
        memset(&victim->damageTimers, 0, sizeof victim->damageTimers);
        memset(&shot, 0, sizeof shot);
        shot.inst.type = drains[i];
        int hits = 0;
        while (hits < 40 && victim->health > 0) {
            Playerai_ApplyProjectileStatus(victim, &shot);
            hits++;
        }
        Det_Int(det, hits);
        Det_Float(det, victim->damageTimers[0].m_TotalDamage);
        Fixture_Digest(det, victim);
    }
    heal(victim);
    victim->shield = 1.0f;
    victim->reserve = 1.0f;
    shot.inst.type = 1022;
    Playerai_ApplyProjectileStatus(victim, &shot);
    Test_Check(victim->reserve == 1.0f, "a shield stops the effect of a projectile");
    victim->shield = 0.0f;

    Player_AddSlowMotion(victim, 2.0f);
    Test_Check((victim->fxFlags & 0x2000u) != 0u, "an impulse slows the player");
    Fixture_Digest(det, victim);
}

static uint64_t run(const DetConfig *config, uint8_t fill) {
    Det det = Det_Begin();
    Fixture_Begin(fill, config->hz);
    check_ammunition(&det);
    check_cadence(&det, config->hz);
    check_direct_damage(&det);
    check_credited_damage(&det);
    check_timed_damage(&det, config->hz);
    check_projectile_effects(&det);
    Det_Int(&det, (int64_t)Stub_Digest());
    return det.hash;
}

/**
 * Runs the firing and damage checks over the tick rates.
 *
 * @return 0 when every check holds.
 */
int main(void) {
    Det_CheckRates(run);
    puts("weapon fire and damage determinism: ok");
    return 0;
}

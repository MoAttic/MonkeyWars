/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The ammunition tables and lookups of every weapon, the recoil shake of an axis and the turn of a
 * barrel at odd tick rates, over the real game library. */
#include "COMMON/AIPROFILE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/STATERECAT10.H"
#include "COMMON/WEAPON_RECORD.H"
#include "digest.h"

extern float g_frameElapsedTime;
extern int g_baseAmmoCapacities[AMMO_CLASS_COUNT];
extern short g_ammoClassIconIds[8];
extern u32 Weapon_UpdateShakeAxis(CShakeAxis *state);
extern f32 Graphu64_DecayToZero(f32 value, f32 rate, f32 frameStep);
extern void Barrel_ApplyClampedTurn(void *actor, void *state, f32 turnLimit, f32 desiredTurn);
extern int Player_GetAmmoCapacity(SharedPlayer *player, int slot);
extern s16 Playerai_GetWeaponClassId(SharedPlayer *player, s32 weaponId);
extern s16 Playerai_GetWeaponAmmo(void *actor, s32 weaponId);
extern s32 Playerai_GetSelectedAmmoIcon(void *player);

enum { WEAPONS = 22 };

static void sample_ammo(unsigned char poison) {
    static struct Character character;
    static SharedPlayer player;
    const s32 mode = g_gameSettings.controllerMode;

    memset(&character, poison, sizeof character);
    memset(&player, poison, sizeof player);
    for (int slot = 0; slot < AMMO_CLASS_COUNT; ++slot) {
        character.caps[slot] = 37 * (slot + 1);
        player.ammo[slot] = (s16)(984 - slot * 60);
        digest_u32((uint32_t)g_baseAmmoCapacities[slot]);
    }
    for (int i = 0; i < 8; ++i) {
        digest_u32((uint32_t)g_ammoClassIconIds[i]);
    }
    player.actor.definition = (void *)&character;
    player.playerIndex = 2;
    g_localPlayerProfiles[2].bonus0 = 7;
    g_localPlayerProfiles[2].bonus1 = 11;
    g_localPlayerProfiles[2].bonus2 = 13;
    for (int controller = 0; controller < 2; ++controller) {
        for (int computer = 0; computer < 2; ++computer) {
            g_gameSettings.controllerMode = controller;
            player.computerControlled = computer;
            for (int slot = -1; slot < AMMO_CLASS_COUNT; ++slot) {
                digest_u32((uint32_t)Player_GetAmmoCapacity(&player, slot));
            }
        }
    }
    g_gameSettings.controllerMode = 1;
    player.computerControlled = 0;
    Test_Check(Player_GetAmmoCapacity(&player, 0) == g_baseAmmoCapacities[0] + 7,
               "a profile bonus adds to its class");
    for (int weapon = 0; weapon < WEAPONS; ++weapon) {
        for (int fire = 0; fire < 3; ++fire) {
            player.weapon.behavior.fireMode = fire;
            player.selectedWeapon = (s16)weapon;
            player.slots[1].kind = (s8)(fire % 2);
            digest_u32((uint32_t)Playerai_GetWeaponClassId(&player, weapon));
            digest_u32((uint32_t)Playerai_GetWeaponAmmo(&player, weapon));
            digest_u32((uint32_t)Playerai_GetSelectedAmmoIcon(&player));
        }
    }
    g_gameSettings.controllerMode = mode;
    g_localPlayerProfiles[2].bonus0 = g_localPlayerProfiles[2].bonus1 =
        g_localPlayerProfiles[2].bonus2 = 0;
}

static void sample_shake(unsigned char poison, int rate) {
    CShakeAxis axes[3];
    int settled = 0;

    memset(axes, poison, sizeof axes);
    for (int a = 0; a < 3; ++a) {
        axes[a].mode = a; /* idle, active and a mode that does neither */
        axes[a].value = 0.0f;
        axes[a].m_LastShake = 0.0f;
        axes[a].m_Amp = 0.0f;
        axes[a].m_Angle = 0.0f;
    }
    for (int tick = 0; tick < rate * 3 + 40; ++tick) {
        for (int a = 0; a < 3; ++a) {
            if (tick % (rate + 7) == a) {
                axes[a].value = 0.25f + (float)(a + tick % 5);
            }
            const u32 rest = Weapon_UpdateShakeAxis(&axes[a]);

            settled += rest != 0;
            digest_u32(rest);
            digest_f32(axes[a].value);
            digest_f32(axes[a].m_LastShake);
            digest_f32(axes[a].m_Amp);
            digest_f32(axes[a].m_Angle);
        }
    }
    Test_Check(settled > 0 || rate > 1, "a slow tick lets an axis come to rest");
}

static void sample_turn(unsigned char poison, int rate) {
    static LevelActor actor;
    float decaying = 1337.0f;
    float rising = -419.0f;

    memset(&actor, poison, sizeof actor);
    actor.yaw = 0.5f;
    for (int tick = 0; tick < rate * 2 + 20; ++tick) {
        const float desired = (float)(tick % 41 - 20) * 0.37f;

        Barrel_ApplyClampedTurn(&actor, NULL, (float)(tick % 7) * 0.5f, desired);
        digest_f32(actor.yaw);
        decaying = Graphu64_DecayToZero(decaying, 777.0f, g_frameElapsedTime);
        rising = Graphu64_DecayToZero(rising, 60.0f, g_frameElapsedTime);
        digest_f32(decaying);
        digest_f32(rising);
    }
}

static void scenario(unsigned char poison) {
    static const int rates[] = {1, 37, 60, 984};
    const float elapsed = g_frameElapsedTime;

    sample_ammo(poison);
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        g_frameElapsedTime = 1.0f / (float)rates[r];
        sample_shake(poison, rates[r]);
        sample_turn(poison, rates[r]);
    }
    g_frameElapsedTime = elapsed;
}

int main(void) {
    digest_runs("weapons_determinism", scenario);
    return 0;
}

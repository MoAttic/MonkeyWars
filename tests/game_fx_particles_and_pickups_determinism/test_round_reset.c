/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Player_ResetRespawnedPlayer on a poisoned player record: every field the reset owns comes out the
 * same, whatever the record held. The real unit runs; what it calls is stubbed. */
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "input/in_players.h"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/VECTOR4F.H"
#include "determinism.h"

extern void Player_ResetRespawnedPlayer(SharedPlayer *player);

Shared_Game g_gameSettings;
struct Profile g_localPlayerProfiles[IN_PLAYERS];
short g_playerStateDialogGroups[8] = {0, 299, 299, 299, 299, 299, 299, 299};
float g_respawnPlayerInitialFade = 0.5f, g_respawnPlayerInitialBob = 0.25f;
unsigned int g_gameLoopFrameCount;

static uint32_t calls;

uint32_t G_SoundFlat(uint32_t cue) {
    calls = (calls * 31u) + cue;
    return 0;
}

int IsModeThirteen(void) {
    return 1;
}
void Playerai_ClearDamageTimers(SharedPlayer *player) {
    (void)player;
}
void PackArms_LetGo(const SharedPlayer *player) {
    (void)player;
}
void Control_SetProfileMode(void *profile, int mode) {
    (void)profile;
    calls = (calls * 31u) + (uint32_t)mode;
}
void Playerai_InitializePlayerHealth(SharedPlayer *player) {
    (void)player;
}
void Playerai_InitializeMovementAndAim(void *player) {
    (void)player;
}
void Player_ResetPlayerWeapons(SharedPlayer *player) {
    (void)player;
    calls += 7u;
}
void Nav_ResetPlayerState(void *state) {
    (void)state;
    calls += 11u;
}
void Barrel_StopActorLoopingSound(LevelActor *actor, s32 *state) {
    (void)actor;
    (void)state;
    calls += 13u;
}
void Animpool_ReleaseSceneEffect(LevelActor *effect) {
    (void)effect;
    calls += 17u;
}

static void round_reset(const DetRun *run, Digest *digest) {
    static SharedPlayer player;
    static LevelActor carried;

    calls = 0;
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    g_gameSettings.local = run->hz % 2u;
    g_gameLoopFrameCount = run->width;
    for (int round = 0; round < 8; ++round) {
        memset(&player, run->poison, sizeof player);
        memset(&carried, 0, sizeof carried);
        carried.flags = (s32)(0x2100u + run->height % 0x100u);
        carried.behavior.flags = round;
        player.playerIndex = round - 2;
        player.runType = (s16)round;
        player.computerControlled = (round / 2) % 2 != 0;
        player.controller = 0;
        player.aiController = 0;
        player.health = 0;
        player.actor.behavior.health = 0;
        player.attachedEffect = round % 2 != 0 ? (void *)&carried : 0;
        for (int i = 0; i < 22; ++i) {
            player.slots[i].category = (s8)((i + round) % 9);
            player.slots[i].kind = (s8)i;
        }
        if (round - 2 >= 0 && round - 2 < 4) {
            g_localPlayerProfiles[round - 2].progress = (s32)run->height;
        }
        Player_ResetRespawnedPlayer(&player);
        DET_ADD(digest, player.actor.motionState);
        DET_ADD(digest, player.actor.behavior.health);
        DET_ADD(digest, player.health);
        DET_ADD(digest, player.reserve);
        DET_ADD(digest, player.shield);
        DET_ADD(digest, player.jumpCooldown);
        DET_ADD(digest, player.zoom);
        DET_ADD(digest, player.glowDuration);
        DET_ADD(digest, player.pendingTime);
        Det_Int(digest, player.held == 0);
        DET_ADD(digest, player.toggleState);
        DET_ADD(digest, player.locked);
        DET_ADD(digest, player.frozen);
        DET_ADD(digest, player.roundResetWordB);
        Det_Int(digest, player.parent == 0 && player.marker == 0 && player.attachedEffect == 0);
        for (int i = 0; i < 22; ++i) {
            DET_ADD(digest, player.slots[i].category);
            DET_ADD(digest, player.slots[i].kind);
        }
        DET_ADD(digest, carried.flags);
        DET_ADD(digest, carried.behavior.flags);
        DET_ADD(digest, calls);
    }
}

int main(void) {
    Det_Check("round reset", round_reset);
    puts("determinism round_reset: ok");
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "fixture.h"

#include <string.h>

extern void Player_ResetPlayerWeapons(SharedPlayer *player);
extern void TeamSelect_ResetWeaponWheel(CBarrel *menu);
extern void Playerai_ClearDamageTimers(void *player);
extern f32 g_frameElapsedTime;
extern s32 g_playerCountedShots[];
extern int g_playerHitCounts[];
extern s32 g_gameLoopFrameCount;

const s32 g_fixLoadout[FIX_WHEEL_PLACES] = {0, 3, 4, 19, 6, 8, 12, 18};

SharedPlayer g_fixPlayers[FIX_PLAYERS];
Shared_PlayerSettingsRecord g_fixRecords[FIX_PLAYERS];
struct ControllerProfile g_fixPads[FIX_PLAYERS];

/* The character definition as the pack holds it: max health and one ammunition capacity per class.
 */
static union {
    ActorHealthDefinition health;
    struct Character record;
    u8 model[512]; /* the sway reads the height of the model from the same definition */
} s_character;

/** Fills every field that a reset function of the game owns, so that one it forgets shows in the
 * digest. */
static void poison_reset_fields(SharedPlayer *player, u8 fill) {
    memset(player->ammo, fill, sizeof player->ammo);
    for (int i = 0; i < 22; i++) {
        memset(&player->slots[i].kind, fill, sizeof player->slots[i].kind);
        memset(&player->slots[i].category, fill, sizeof player->slots[i].category);
    }
    memset(&player->requestedWeapon, fill, sizeof player->requestedWeapon);
    memset(&player->selectedWeapon, fill, sizeof player->selectedWeapon);
    memset(&player->queuedAction, fill, sizeof player->queuedAction);
    memset(&player->lastAction, fill, sizeof player->lastAction);
    memset(&player->weaponWheel, fill, sizeof player->weaponWheel);
    for (int i = 0; i < 5; i++) {
        memset(&player->damageTimers[i].m_FramesRemaining, fill,
               sizeof player->damageTimers[i].m_FramesRemaining);
    }
}

void Fixture_Begin(u8 fill, u32 hz) {
    Stub_Reset();
    memset(g_fixPlayers, 0, sizeof g_fixPlayers);
    memset(g_fixRecords, 0, sizeof g_fixRecords);
    memset(g_fixPads, 0, sizeof g_fixPads);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_world, 0, sizeof g_world);
    memset(&g_gameSession.players, 0, sizeof g_gameSession.players);
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    memset(g_playerCountedShots, 0, FIX_PLAYERS * sizeof g_playerCountedShots[0]);
    memset(g_playerHitCounts, 0, FIX_PLAYERS * sizeof g_playerHitCounts[0]);
    g_transientPlayerList = 0;
    g_gameLoopFrameCount = 0;
    g_frameElapsedTime = FIX_UNITS_PER_SECOND / (f32)hz;
    g_gameSession.menu[0].m_Players = g_fixPlayers;
    g_gameSession.menu[0].count = FIX_PLAYERS;
    g_gameSettings.local = 1;

    s_character.health.health = FIX_MAX_HEALTH / 256;
    for (int i = 0; i < AMMO_CLASS_COUNT; i++) {
        s_character.record.caps[i] = FIX_CAPACITY;
    }

    for (int p = 0; p < FIX_PLAYERS; p++) {
        SharedPlayer *player = &g_fixPlayers[p];
        Shared_PlayerSettingsRecord *record = &g_fixRecords[p];
        record->enabled = 1;
        for (int place = 0; place < FIX_WHEEL_PLACES; place++) {
            record->weapons[g_fixLoadout[place]] = 1;
            record->loadout[g_fixLoadout[place]] = place;
        }
        player->record = record;
        player->playerIndex = p;
        player->controller = &g_fixPads[p];
        player->actor.kind = 1;
        player->actor.type = 1120; /* a body model with no special powers */
        player->actor.flags = 0x300000;
        player->actor.definition = &s_character;
        player->actor.behavior.animation = player;
        player->weapon.behavior.animation = player;
        player->actionState = FIX_STATE_ALIVE;
        poison_reset_fields(player, fill);
        Player_ResetPlayerWeapons(player);
        TeamSelect_ResetWeaponWheel(&player->weaponWheel);
        Playerai_ClearDamageTimers(player);
        player->weapon.behavior.fireMode = 1;
        player->weapon.behavior.fireEnabled = 1;
        player->health = FIX_MAX_HEALTH;
    }
}

void Fixture_Digest(Det *det, const SharedPlayer *player) {
    Det_Int(det, player->health);
    Det_Int(det, player->fraction);
    Det_Int(det, player->runType);
    for (int i = 0; i < AMMO_CLASS_COUNT; i++) {
        Det_Int(det, player->ammo[i]);
    }
    for (int i = 0; i < 22; i++) {
        Det_Int(det, player->slots[i].kind);
        Det_Int(det, player->slots[i].category);
    }
    Det_Int(det, player->selectedWeapon);
    Det_Int(det, player->requestedWeapon);
    Det_Int(det, player->weapon.behavior.fireMode);
    Det_Int(det, player->weaponWheel.m_Mode);
    Det_Int(det, player->weaponWheel.m_DisplaySlot);
    Det_Int(det, player->specialState);
    Det_Int(det, (s64)player->fxFlags);
    Det_Float(det, player->shield);
    Det_Float(det, player->reserve);
    Det_Float(det, player->timeScale);
    Det_Float(det, player->timeScaleCountdown);
    Det_Float(det, player->powerupCountdown);
}

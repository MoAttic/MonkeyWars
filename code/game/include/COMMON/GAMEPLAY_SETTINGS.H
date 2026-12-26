#ifndef COMMON_GAMEPLAY_SETTINGS_H
#define COMMON_GAMEPLAY_SETTINGS_H
#include <stddef.h>
#include "TYPES.H"
/* 0x9A-byte player-settings records based at Game+0xD4.
 * ROM joining-player stores (+0x78/+0x7F) and exact transition caller
 * reads (+0x80/+0x95) corroborate the shared record, watched follows them. */
typedef struct Shared_PlayerSettingsRecord Shared_PlayerSettingsRecord;
struct Shared_PlayerSettingsRecord {
    s16 total; /* +0x00: total statistic, Frontend_AwardMatchAchievements */
    s16 unknown02; /* +0x02: results halfword, Player_FormatPlayerResultHalfword */
    s16 score; /* +0x04: end-of-match reward statistic */
    s16 resultScore; /* +0x06: results ordering score */
    s16 resultAlternate; /* +0x08: alternate results ordering score */
    s16 rewardStatistic; /* +0x0A: end-of-match reward statistic */
    u16 killsSpecial[8]; /* +0x0C: special kills by opponent slot */
    u16 deathsSpecial[8]; /* +0x1C: special deaths by opponent slot */
    u16 killsNormal[8]; /* +0x2C: normal kills by opponent slot */
    u16 deathsNormal[8]; /* +0x3C: normal deaths by opponent slot */
    u8 weapons[22]; /* +0x4C: owned flag per weapon id (results weapon menu) */
    u8 loadout[22]; /* +0x62: loadout value per weapon id */
    u8 enabled; /* +0x78: Frontend_ApplyModeChoice ROM joining-player stores */
    u8 yawSensitivity; /* +0x79: yaw sensitivity option */
    u8 sensitivity; /* +0x7A: sensitivity option */
    s8 profileMode; /* +0x7B: profile control mode option */
    u8 remap; /* +0x7C: button remap option */
    u8 pitchMode; /* +0x7D: pitch mode option */
    u8 aimActive; /* +0x7E: aim controller active flag */
    u8 slot; /* +0x7F: Frontend_ApplyModeChoice ROM slot-number stores */
    s8 character; /* +0x80: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
    u8 variant; /* +0x81: selected costume, Menu_ConfirmPlayerCharacter */
    u8 controllerFlag; /* +0x82: controller option flag */
    u8 selection; /* +0x83: selection byte of the control view */
    union {
        u8 name[13]; /* +0x84: localized player label, through +0x90. */
        struct {
            u8 labelReserved[9];
            u8 counted; /* +0x8D: the result of this player was counted */
            u8 roundEnded; /* +0x8E: the round ended for this player */
            u8 fragTagEnabled; /* +0x8F: frag tag flag of the player */
            s8 assigned; /* +0x90: frag tag assignment of the player */
        };
    };
    u8 locked; /* +0x91: results-screen human/bot selector */
    u8 rank; /* +0x92: joining request byte 2 (request kind+1, team, rank) */
    u8 team; /* +0x93: team index 0..2, joinTeamName(team * 17 + ...) */
    u8 controlMode; /* +0x94: set by opponent kind when stage opponents are placed */
    u8 active; /* +0x95: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
    u8 watched; /* +0x96: a bot with a view of its own */
    u16 look; /* +0x98: 0 for none, else 1 plus the place of a pack character in the cast (PORT/FIGHTER_SEAT.H) */

};
/* The record holds no pointer, so every target lays it out alike. */
_Static_assert(sizeof(Shared_PlayerSettingsRecord) == 0x9A, "player settings record size");
_Static_assert(offsetof(Shared_PlayerSettingsRecord, watched) == 0x96, "player settings record");
_Static_assert(offsetof(Shared_PlayerSettingsRecord, look) == 0x98, "player settings record");
_Static_assert(offsetof(Shared_PlayerSettingsRecord, killsSpecial) == 0x0C, "player settings record");
_Static_assert(offsetof(Shared_PlayerSettingsRecord, deathsSpecial) == 0x1C, "player settings record");
_Static_assert(offsetof(Shared_PlayerSettingsRecord, killsNormal) == 0x2C, "player settings record");
_Static_assert(offsetof(Shared_PlayerSettingsRecord, deathsNormal) == 0x3C, "player settings record");
_Static_assert(offsetof(Shared_PlayerSettingsRecord, weapons) == 0x4C, "player settings record");
_Static_assert(offsetof(Shared_PlayerSettingsRecord, loadout) == 0x62, "player settings record");
_Static_assert(offsetof(Shared_PlayerSettingsRecord, enabled) == 0x78, "player settings record");
_Static_assert(offsetof(Shared_PlayerSettingsRecord, yawSensitivity) == 0x79, "player settings record");
_Static_assert(offsetof(Shared_PlayerSettingsRecord, aimActive) == 0x7E, "player settings record");
_Static_assert(offsetof(Shared_PlayerSettingsRecord, slot) == 0x7F, "player settings record");
_Static_assert(offsetof(Shared_PlayerSettingsRecord, controllerFlag) == 0x82, "player settings record");
_Static_assert(offsetof(Shared_PlayerSettingsRecord, selection) == 0x83, "player settings record");
_Static_assert(offsetof(Shared_PlayerSettingsRecord, name) == 0x84, "player settings record");
_Static_assert(offsetof(Shared_PlayerSettingsRecord, counted) == 0x8D, "player settings record");
_Static_assert(offsetof(Shared_PlayerSettingsRecord, assigned) == 0x90, "player settings record");
_Static_assert(offsetof(Shared_PlayerSettingsRecord, locked) == 0x91, "player settings record");
_Static_assert(offsetof(Shared_PlayerSettingsRecord, active) == 0x95, "player settings record");
#if defined(__has_include)
#endif
#endif

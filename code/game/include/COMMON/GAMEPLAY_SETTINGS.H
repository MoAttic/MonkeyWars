#ifndef COMMON_GAMEPLAY_SETTINGS_H
#define COMMON_GAMEPLAY_SETTINGS_H
#include <stddef.h>
#include "TYPES.H"
#include "qcommon/com_seat.h"
/* The player settings records, one for each seat. The offsets in the notes are those of the cartridge, whose four tables by
 * opponent held eight seats. */
/* What a round counts for the career of a player (PORT/CAREER_TALLY.H). */
typedef struct CareerTally {
    u16 killed, gibbed, monkeys; /* enemies: all, those that burst and the monkeys of Frag Tag */
    u16 streak, longest; /* the kills since the last fall, and the most of them in this round */
    u16 chickens; /* the wandering chickens shot (PORT/CHICKEN.H) */
} CareerTally;
typedef struct Shared_PlayerSettingsRecord Shared_PlayerSettingsRecord;
struct Shared_PlayerSettingsRecord {
    s16 total; /* +0x00: total statistic, Frontend_AwardMatchAchievements */
    s16 unknown02; /* +0x02: results halfword */
    s16 score; /* +0x04: end-of-match reward statistic */
    s16 resultScore; /* +0x06: results ordering score */
    s16 resultAlternate; /* +0x08: alternate results ordering score */
    s16 rewardStatistic; /* +0x0A: end-of-match reward statistic */
    u16 killsSpecial[COM_SEAT_MAX]; /* +0x0C: special kills by opponent slot */
    u16 deathsSpecial[COM_SEAT_MAX]; /* +0x1C: special deaths by opponent slot */
    u16 killsNormal[COM_SEAT_MAX]; /* +0x2C: normal kills by opponent slot */
    u16 deathsNormal[COM_SEAT_MAX]; /* +0x3C: normal deaths by opponent slot */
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
        u8 name[12]; /* +0x84: localized player label, over the marks below. */
        struct {
            u8 labelReserved[9];
            u8 counted; /* +0x8D: the result of this player was counted */
            u8 roundEnded; /* +0x8E: the round ended for this player */
            s8 assigned; /* +0x90: frag tag assignment of the player */
        };
    };
    u8 locked; /* +0x91: results-screen human/bot selector */
    u8 rank; /* +0x92: joining request byte 2 (request kind+1, team, rank) */
    u8 team; /* +0x93: team index 0..2, joinTeamName(team * 17 + ...) */
    u8 controlMode; /* +0x94: set by opponent kind when stage opponents are placed */
    u8 active; /* +0x95: src/Playerai_HandlePlayerDeath_GameplaySettings.c */
    u8 watched; /* +0x96: a bot with a view of its own */
    u8 drawnRack; /* +0x97: the weapons are a drawn Quickmatch rack, so a spawn also brings their ammunition */
    u16 look; /* +0x98: 0 for none, else 1 plus the place of a pack character in the cast (PORT/FIGHTER_SEAT.H) */
    u8 partner; /* +0x9A: a bot on the side of the humans of a Trial, a TrialPartner (PORT/TRIAL_PARTNER.H) */
    u8 stamina; /* +0x9B: how many times the health of its character a fighter has on top of it, for a champion of a run */
    s16 packWeapons[8]; /* the pack weapon number at each place of the wheel, 0 for none */
    CareerTally career;
};
#if defined(__has_include)
#endif
#endif

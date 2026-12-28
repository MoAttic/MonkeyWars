#ifndef COMMON_SHARED_GAMESLOT_H
#define COMMON_SHARED_GAMESLOT_H
#include "TYPES.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "motech/status.h"
typedef struct Shared_Game Shared_Game;
/* The values of bloodMode. */
typedef enum BloodMode { BLOOD_NONE, BLOOD_RED, BLOOD_GREEN } BloodMode;
struct Shared_Game {
    u32 flags;
    s32 unlockedLevels; /* one bit per level, tested with levelBit() */
    u32 sceneMask; /* bits tested against each actor definition */
    u8 autoSlopePitch;
    u8 controllerMode;
    u8 gammaAlignmentPadding[2];
    u32 lightingGamma;
    u16 packedOptions;
    u8 hudFade;
    u8 stereo;
    u8 volume[3]; /* the three audio option bytes */
    u8 bloodMode; /* a BloodMode */
    u8 debugMode;
    u8 local;
    u8 mode1E;
    u8 twoPlayerScreenPreference;
    f32 speedFactor;
    s8 laps;
    s8 players;
    s8 trialOther; /* Random_StartFragTagMatch */
    s8 trialScore;
    u8 multiplayerRuleBytes[3];
    u8 bonusIcon; /* shows the 0x2DA HUD icon */
    u8 firstMultiplayerWeaponEnabled;
    u8 menuToggles[9]; /* on/off rows 2..9 of the options list */
    u8 trainingLevelAndLapOptions[4];
    Shared_PlayerSettingsRecord defaults; /* the record a new player starts from */
    Shared_PlayerSettingsRecord playerSettings[COM_SEAT_MAX];
    u8 resolution;
    u8 language;
    s32 state;
    s32 talsetSpawnPoint;
    CGameStatus counters; /* g_matchRoundCounters */
};
extern struct Shared_Game g_gameSettings;

/**
 * Sets the blood color of a match from a choice of the BLOOD row, the value the g_bloodColor cvar holds.
 * @param game The match settings.
 * @param choice The choice, in the order of the labels of the row.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID when no label has that place.
 */
static inline int Shared_BloodChoiceTake(Shared_Game *game, int choice) {
    static const u8 modes[] = {BLOOD_RED, BLOOD_GREEN, BLOOD_NONE};
    if (choice < 0 || choice >= (int)sizeof modes) {
        return MOTECH_ERR_INVALID;
    }
    game->bloodMode = modes[choice];
    return MOTECH_OK;
}

#endif

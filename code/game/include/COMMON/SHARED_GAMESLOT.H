#ifndef COMMON_SHARED_GAMESLOT_H
#define COMMON_SHARED_GAMESLOT_H
#include "TYPES.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RENDERCOUNTERS.H"
typedef struct Shared_Game Shared_Game;
/* The values of bloodMode. */
typedef enum BloodMode { BLOOD_NONE, BLOOD_RED, BLOOD_GREEN } BloodMode;
/* The values of the g_blood cvar, in the order of the labels of the BLOOD row. */
typedef enum BloodLevel { BLOOD_LEVEL_OFF, BLOOD_LEVEL_ORIGINAL, BLOOD_LEVEL_HIGH, BLOOD_LEVELS } BloodLevel;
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
    s16 laps; /* the time limit in minutes */
    s16 players; /* the frag limit */
    s16 trialOther; /* the flag limit */
    s16 trialScore; /* the tag limit */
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
    CGameStatus counters; /* g_matchRoundCounters */
};
extern struct Shared_Game g_gameSettings;

/**
 * Sets the blood of a match from the choices of the BLOOD COLOR and BLOOD rows, the values the g_bloodColor and g_blood cvars
 * hold. BLOOD at OFF shows none in any color.
 * @param game The match settings.
 * @param color The color, in the order of the labels of its row.
 * @param level A BloodLevel value.
 * @return 1 when the blood is set, 0 when a row has no label in that place.
 */
static inline int Shared_BloodTake(Shared_Game *game, int color, int level) {
    static const u8 modes[] = {BLOOD_RED, BLOOD_GREEN, BLOOD_NONE};
    if (color < 0 || color >= (int)sizeof modes || level < 0 || level >= BLOOD_LEVELS) {
        return 0;
    }
    game->bloodMode = level == BLOOD_LEVEL_OFF ? (u8)BLOOD_NONE : modes[color];
    return 1;
}

#endif

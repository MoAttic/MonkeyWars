#include "include_asm.h"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ACTIVE.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "TYPES.H"
#include "FRONTEND/RANDOM_CHOOSERANDOMCHARACTER.H"
#include "RESMGR/X_PLUS.H"
#include "PORT/GAME_FAIL.H"

extern s32 Graphu64_NextRandom(void);

extern struct StateFlags *Scene_GetBlLevelData(void *, s32);

/* Returns 3010 plus ten times the stage number: the one the level data of g_selectedLevelId names in a one player trial,
   else g_selectedLevelId itself. A pack with no level data for the trial stops the run. */
s32 Random_GetStageTransitionResource(void) {
    s32 stage = g_selectedLevelId;
    if (g_gameSettings.controllerMode == 1) {
        const struct StateFlags *level = Scene_GetBlLevelData(&g_world, stage);
        if (level == nullptr) {
            G_Fatal("stage start: level %d has no level data", (int)stage);
        }
        stage = level->flags;
    }
    return stage * 10 + 3010;
}



/* Characters 0 and 5 may appear only once among the enabled players. */
static inline s32 characterAvailable(s32 character, s32 firstUniqueCharacter, s32 secondUniqueCharacter) {
    s32 available;
    s32 i;
    Shared_PlayerSettingsRecord *players = g_gameSettings.playerSettings;
    if (character == firstUniqueCharacter || character == secondUniqueCharacter) {
        for (available = 1, i = 0; i < COM_SEAT_MAX; i++) {
            if (players[i].enabled && players[i].character == character) {
                available = 0;
            }
        }
    } else {
        available = 1;
    }
    return available;
}

s32 Random_ChooseRandomCharacter(void) {
    s32 character;
    do {
        character = Graphu64_NextRandom() % 11;
    } while (!characterAvailable(character, 0, 5));
    return character;
}


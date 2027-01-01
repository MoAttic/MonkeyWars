#include <string.h>

#include "include_asm.h"
#include "MENU/HOLDERRECAT1CV2.H"
#include "TYPES.H"
#include "MENU/ITEMS/GAME_AND_PLAYER_OPTIONS.H"

#if !(defined(VERSION_DE))
/* Resets the options record g_gameSettings to its defaults: sound, opacity, cheats, battle limits, the
   multiplayer weapons, the training levels and every player's options. */
void Items_ResetGameOptions(Shared_Game *game) {
    enum { LIMIT = 10, TRAINING_LAPS = 3 };
    game->stereo = 1;
    game->volume[0] = 128; /* music */
    game->volume[1] = 250; /* effects */
    game->volume[2] = 0xFF; /* speech */
    game->packedOptions = 128;
    game->hudFade = 128;
    game->lightingGamma = 0;
    game->sceneMask = 16;
    game->flags = 0x04000000;
    game->unlockedLevels = -1;
    game->bloodMode = BLOOD_RED;
    game->debugMode = 0;
    game->twoPlayerScreenPreference = 0;
    game->resolution = 0;
    game->laps = LIMIT;
    game->players = LIMIT;
    game->trialOther = LIMIT;
    game->trialScore = LIMIT;
    game->multiplayerRuleBytes[0] = 1; /* friendly fire */
    game->multiplayerRuleBytes[1] = 0; /* level */
    game->multiplayerRuleBytes[2] = 0; /* level texture set */
    game->bonusIcon = 1; /* crosshairs */
    game->speedFactor = 1.0f;
    game->firstMultiplayerWeaponEnabled = 1;
    for (size_t i = 0; i < sizeof game->menuToggles; i++) {
        game->menuToggles[i] = 1;
    }
    /* A level and its laps, for one player and then for several. */
    for (size_t i = 0; i < sizeof game->trainingLevelAndLapOptions; i += 2) {
        game->trainingLevelAndLapOptions[i] = 0;
        game->trainingLevelAndLapOptions[i + 1] = TRAINING_LAPS;
    }
    for (s32 i = 0; i < COM_SEAT_MAX; i++) {
        PlayerOptions_Reset((CPlayerOptions *)&game->playerSettings[i], (s8)i);
    }
    PlayerOptions_Reset((CPlayerOptions *)&game->defaults, 0);
    game->defaults.enabled = 1;
    game->local = 0;
    game->mode1E = 1;
    game->controllerMode = 0;
}
#endif

/* The out-of-line copy of CPlayerOptions_t's reset (PlayerOptions_Reset). */
void Items_ResetPlayerSettings(CPlayerOptions *player, s8 controller) {
    PlayerOptions_Reset(player, controller);
}

#if !(defined(VERSION_EU) || defined(VERSION_EU_X))
#include "TYPES.H"

/* Gives a record the default name of its controller. Controllers 1 to 3 have their own, a seat past the four controllers
   keeps the name it has, and any other value takes the first. */
extern void *g_defaultPlayerNameOne;
extern void *g_defaultPlayerNameTwo;
extern void *g_defaultPlayerNameThree;
extern void *g_defaultPlayerNameFour;

void Items_SetDefaultPlayerName(u8 *record) {
    enum { CONTROLLERS = 4 };
    CPlayerOptions *player = (CPlayerOptions *)(void *)record;
    const void *const names[CONTROLLERS] = {g_defaultPlayerNameOne, g_defaultPlayerNameTwo, g_defaultPlayerNameThree,
                                            g_defaultPlayerNameFour};

    if (player->controller >= CONTROLLERS) {
        return;
    }
    memcpy(player->name, names[player->controller > 0 ? player->controller : 0], sizeof player->name);
}
#endif

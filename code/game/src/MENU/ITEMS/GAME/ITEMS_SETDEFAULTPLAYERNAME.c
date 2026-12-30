#include <string.h>

#include "include_asm.h"
#include "MENU/HOLDERRECAT1CV2.H"
#include "TYPES.H"
#include "MENU/ITEMS/GAME_AND_PLAYER_OPTIONS.H"

#if !(defined(VERSION_DE))
/* Resets the options record g_gameSettings (COptions_t) to its defaults: sound, opacity, cheats, battle
   limits, the ten multiplayer weapons, the training levels and every player's options. */
void Items_ResetGameOptions(COptions *options) {
    s32 i;
    options->stereo = 1;
    options->musicVolume = 128;
    options->sfxVolume = 250;
    options->speechVolume = 0xFF;
    options->realOpacity = 128;
    options->opacity = (u8)options->realOpacity;
    options->lightingGamma = 0;
    options->difficulty = 16;
    options->cheatFlags = 0;
    options->cheatEnabledFlags = 0;
    options->cheatFlags = 0x04000000;
    options->cheatEnabledFlags = 0x04000000;
#if defined(VERSION_DE)
    options->blood = 0;
#else
    options->blood = 1;
#endif
    options->debug = 0;
    options->cheatEnabledFlags = 0xFFFFFFFF;
    options->twoPlayerScreenPref = 0;
    options->resolution = 0;
    options->blTimedGame = 10;
    options->blFragLimit = 10;
    options->blFlagLimit = 10;
    options->blTagLimit = 10;
    options->blFriendlyFire = 1;
    options->blLevel = 0;
    options->blLevelTextureSet = 0;
    options->blCrosshairs = 1;
    options->multiplayerSpeedScaler = 1.0f;
    for (i = 0; i < 10; i++) {
        options->multiWeapon[i] = 1;
    }
    options->singleTrainingLevel = 0;
    options->singleTrainingNoOfLaps = 3;
    options->multiTrainingLevel = 0;
    options->multiTrainingNoOfLaps = 3;
    for (i = 0; i < COM_SEAT_MAX; i++) {
        PlayerOptions_Reset(&options->multiPlayerOptions[i], (s8)i);
    }
    PlayerOptions_Reset(&options->singlePlayerOptions, 0);
    options->singlePlayerOptions.active = 1;
    options->multiPlayer = 0;
    options->maxPlayers = 1;
    options->overallGameType = 0;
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

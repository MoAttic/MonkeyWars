#include "PORT/STORAGE_VIEW.H"
#include <stddef.h>
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "include_asm.h"

#include "COMMON/MENURECAT20V1.H"
#include "MULTI/SETUP_SETUPNAMESPINNER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "MULTI/SETUP_HASACTIVEGAMECOUNTERS.H"

/* Deletes the final character of the selected player's text entry: resets its cursor and, when the entry holds characters, decrements the count and length and clears the character at the new end. */







extern int g_multiplayerNameEntryStates[];
#define g_multiplayerNameEntryStates STORAGE_VIEW(g_multiplayerNameEntryStates, PlayerNameTextEntry [])

/* Copies a player label with spaces for empty characters and refreshes the entry. */




#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern void Menu_TryCreateMenu(s32,NameEditMenuContext *,s32), Items_CopyDefaultLocalizedPlayerName(void *);
#else
extern s32 Menu_TryCreateMenu(void *first, void *second, void *third);
extern void Items_SetDefaultPlayerName(void *);
#endif

extern s32 Player_GetPlayerIndex(void *table, void *player);
extern u8 g_playerViewRenderContext[];
/* Returns 1 when any of the words at 0x28, 0x1C or 0x20 of g_matchRoundCounters is nonzero, else 0. */




s32 Setup_DeleteNameCharacter(s32 unused, NameEditMenuContext *menuEntry) {
    s32 i;
    s32 count;

#if __SIZEOF_POINTER__ > 4
    i = Player_GetPlayerIndex(g_playerViewRenderContext, GUEST_GET(menuEntry->profileOwner, void *));
#else
#line 47
    i = Player_GetPlayerIndex(g_playerViewRenderContext, menuEntry->profileOwner);
#endif
#line 48
    count = g_multiplayerNameEntryStates[i].count;
    g_multiplayerNameEntryStates[i].cursor = 0;
    if (count == 0) {
        return 0;
    }
    g_multiplayerNameEntryStates[i].count = count - 1;
    g_multiplayerNameEntryStates[i].length--;
    g_multiplayerNameEntryStates[i].text[g_multiplayerNameEntryStates[i].length] = 0;
    return 0;
}

s32 Setup_CommitPlayerName(s32 first, NameEditMenuContext *second, s32 third) {
    s32 playerIndexResult;
    s32 characterIndex;
    s32 nonemptyCharacters;
    u8 *sourceName;
    u8 *destinationName;
    u8 character;
    PlayerNameProfileView *player;

#if __SIZEOF_POINTER__ > 4
    player = GUEST_GET(second->profileOwner, PlayerNameProfileView *);
#else
#line 68
    player = second->profileOwner;
#endif
#line 69
    playerIndexResult = Player_GetPlayerIndex(g_playerViewRenderContext, player);
    sourceName = (playerIndexResult * sizeof(SavedPlayerName)) + g_multiplayerSavedPlayerNames;
    destinationName = (playerIndexResult * sizeof(Shared_PlayerSettingsRecord)) + (g_playerViewRenderContext + ((ptrdiff_t)offsetof(Shared_MenuData, game.playerSettings[0].name)));
    nonemptyCharacters = 0;
    characterIndex = 0;
    do {
        character = *sourceName;
        sourceName += 1;
        if (character == 0) {
            character = 32;
        } else {
            nonemptyCharacters += 1;
        }
        *destinationName = character;
        characterIndex += 1;
        destinationName += 1;
    } while (characterIndex < 8);
    *destinationName = 0;
    if (nonemptyCharacters == 0) {

#if defined(VERSION_EU) || defined(VERSION_EU_X)
Items_CopyDefaultLocalizedPlayerName
#else
Items_SetDefaultPlayerName
#endif
#if __SIZEOF_POINTER__ > 4
(GUEST_GET(player->profile, void *));
#else
#line 94
(player->profile);
#endif
#line 95
    }
    Menu_TryCreateMenu(GUEST_PTR(first, void *), second, GUEST_PTR(third, void *));
#line 97
    return 1;
}

s32 Setup_HasActiveGameCounters(void) {
    CGameStatus *s = &g_gameSettings.counters;
    s32 ret;

    ret = 0;
    if (s->round != 0 || s->elapsed != 0 || s->state != 0) {
        ret = 1;
    }
    return ret;
}
#if VERSION_US
unsigned int func_8044609C_us_padding_1AA09C[1] = { 0x43436163 };
#endif

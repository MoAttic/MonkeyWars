#include <string.h>
#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"

extern unsigned int g_rewardItemTiers[102];
#define g_rewardItemTiers STORAGE_VIEW(g_rewardItemTiers, struct TextEntry [][17])
#if defined(VERSION_EU) || defined(VERSION_EU_X)
struct JoinNameEntry { void *names; s32 pad; };
extern struct JoinNameEntry g_joinPlayerNamesLocalized[];
#endif

/* Seats the three join requests in free player settings slots, searching down from slot 7. */
void Join_SeatJoinRequests(void) {
    Shared_PlayerSettingsRecord *player;
    s32 slot = 7;
    s32 i = 0;
    Shared_Game *g = &g_gameSettings;
    Shared_PlayerSettingsRecord *settings = g->playerSettings;
    do {
        if (slot <= 0) return;
        if (g_joinRequestEntries[i].id >= 0) {
            while (slot > 0 && g->playerSettings[slot].enabled == 1) {
                slot--;
            }
            if (slot >= 0) {
                player = &settings[slot];
                player->locked = 1;
                player->enabled = 1;
                player->slot = slot;
                player->character = g_joinRequestEntries[i].id;
                player->team = g_joinRequestEntries[i].variant;
                player->rank = g_joinRequestEntries[i].word8;
                player->variant = g_joinRequestEntries[i].variantC;
                strcpy((char *)player->name, g_joinRequestEntries[i].name);
                slot--;
            }
        }
        i++;
    } while (i < 3);
}

#include "PORT/QUICKMATCH.H"
/* Gives a human the model and costume of the first join request. The request dealer only deals models the game offers. */
void Join_TakeFirstJoinRequestModel(Shared_PlayerSettingsRecord *player) {
    if (g_joinRequestEntries[0].id >= 0) {
        player->character = g_joinRequestEntries[0].id;
        player->variant = g_joinRequestEntries[0].variantC;
    }
}

/* Applies Quickmatch rolled character ids to the pending join requests, refreshing each bot name from the full
 * 17 character table regardless of tier or profile unlock state. */
void Join_ApplyQuickmatchBotCharacters(const int *characters, s32 count) {
    s32 i;
    if (Quickmatch_BotsOrStop(count) < 0) {
        return;
    }
    for (i = 0; i < count; i++) {
        s32 id = characters[i];
        s32 tier = Quickmatch_TierOrStop(g_joinRequestEntries[i].variant);
        s32 col = Key_FindKeyIndex(id);
        if (tier < 0) {
            return;
        }
        g_joinRequestEntries[i].id = id;
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        strcpy(g_joinRequestEntries[i].name,
               (const char *)((void **)g_joinPlayerNamesLocalized[tier * 17 + col].names)[g_gameSettings.language]);
#else
        strcpy(g_joinRequestEntries[i].name,
               (const char *)((char *)(*((void **)(g_rewardItemTiers[tier][col].text)))));
#endif
    }
}

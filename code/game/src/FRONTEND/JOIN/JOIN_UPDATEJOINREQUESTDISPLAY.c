#include <stdio.h>
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/RUNNER_MATCH.H"
#include "assets/pack_cast.h"

#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "FRONTEND/JOIN/JOIN_UPDATEJOINREQUESTDISPLAY.H"
#if defined(VERSION_EU) || defined(VERSION_EU_X)
struct JoinNameEntry { void *names; s32 pad; };
extern struct JoinNameEntry g_joinPlayerNamesLocalized[];
#endif

/* Seats the join requests in the free seats, in the order bots take them: from slot 7 down, then the slots past it. A full table
 * seats no more bots. */
void Join_SeatJoinRequests(void) {
    s32 order = 0;

    for (s32 i = 0; i < JOIN_REQUESTS; i++) {
        const struct PlayerJoinRequestEntry *entry = &g_joinRequestEntries[i];
        if (entry->id < 0) {
            continue;
        }
        while (order < RUNNER_SLOTS && g_gameSettings.playerSettings[Runner_JoinSlot(order)].enabled == 1) {
            order++;
        }
        if (order == RUNNER_SLOTS) {
            return;
        }
        const s32 slot = Runner_JoinSlot(order);
        Shared_PlayerSettingsRecord *player = &g_gameSettings.playerSettings[slot];
        player->locked = 1;
        player->enabled = 1;
        player->slot = (u8)slot;
        player->team = (u8)entry->variant;
        player->rank = (u8)entry->word8;
        player->variant = (u8)entry->variantC;
        (void)snprintf((char *)player->name, sizeof player->name, "%s", entry->name);
        /* After the name: a pack character names its seat itself. */
        Fighter_Seat(player, entry->id);
    }
}

#include "PORT/QUICKMATCH.H"
/* Gives a human the model and costume of the first join request. The request dealer only deals models the game offers. */
void Join_TakeFirstJoinRequestModel(Shared_PlayerSettingsRecord *player) {
    if (g_joinRequestEntries[0].id >= 0) {
        Fighter_Seat(player, g_joinRequestEntries[0].id);
        player->variant = (u8)g_joinRequestEntries[0].variantC;
    }
}

/* Applies Quickmatch rolled character ids to the pending join requests, refreshing each bot name from the full
 * 17 character table by the skin it was dealt, regardless of tier or profile unlock state. */
void Join_ApplyQuickmatchBotCharacters(const int *characters, s32 count) {
    s32 i;
    if (Quickmatch_BotsOrStop(count) < 0) {
        return;
    }
    for (i = 0; i < count; i++) {
        s32 id = characters[i];
        const s32 skin = g_joinRequestEntries[i].variantC;
        s32 col;
        if (Quickmatch_TierOrStop(g_joinRequestEntries[i].variant) < 0) {
            return;
        }
        g_joinRequestEntries[i].id = id;
        /* A pack character has no row in the base table, and Fighter_Seat names its seat. */
        if (id >= PACK_CHARACTER_FIRST) {
            g_joinRequestEntries[i].name[0] = '\0';
            continue;
        }
        col = Fighter_RosterRow(id);
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        (void)snprintf(g_joinRequestEntries[i].name, sizeof g_joinRequestEntries[i].name, "%s",
                       (const char *)((void **)g_joinPlayerNamesLocalized[skin * 17 + col].names)[g_gameSettings.language]);
#else
        (void)snprintf(g_joinRequestEntries[i].name, sizeof g_joinRequestEntries[i].name, "%s",
                       g_rewardItemTiers[skin * 17 + col].text[g_gameSettings.language]);
#endif
    }
}

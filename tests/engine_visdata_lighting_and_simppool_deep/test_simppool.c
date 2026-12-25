/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The idle prompt request and the reset of effects and controllers.
 */
#include <limits.h>

#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "deep_check.h"

extern s32 Simppool_CheckSequencePromptRequest(GameSession *request);
extern void Simppool_ResetEffectsAndControllers(void);

GameSession g_gameSession;
struct Shared_Game g_gameSettings;
struct RumbleNodePoolView g_controllerRumblePool;

static s32 g_messages;
static s32 g_inWindow;
static s32 g_request;
static unsigned int g_paused;
static int g_refreshes;
static int g_frees;
static int g_resets;

s32 Menu_CountLiveNodes(void *list) {
    CHECK(list == &g_gameSession.match.messages);
    return g_messages;
}
s32 Cinema_IsSequenceInWindow(void) {
    return g_inWindow;
}
unsigned int Cinema_GetPlaybackPauseState(void) {
    return g_paused;
}
s32 Cinema_GetSequenceRequest(void) {
    return g_request;
}
void Track_RequestCameraRefresh(void) {
    g_refreshes++;
}
s32 Rumble_FreeAllPoolNodes(s32 *pool) {
    CHECK(pool == (s32 *)&g_controllerRumblePool && g_resets == g_frees);
    g_frees++;
    return 0;
}
void Playerai_ResetPlayerControllers(CPlayerPool *players) {
    CHECK(players == &g_gameSession.menu[0]);
    g_resets++;
}

int main(void) {
    static GameSession request;
    const s32 messages[] = {0, 1, -1, INT_MAX};
    const s32 sequences[] = {0, 119, 120, 121, INT_MIN};
    const unsigned int pauses[] = {0, 1, UINT_MAX};
    for (int m = 0; m < 4; m++) {
        for (int w = 0; w < 2; w++) {
            for (int q = 0; q < 5; q++) {
                for (int p = 0; p < 3; p++) {
                    for (int shown = 0; shown < 2; shown++) {
                        for (int clock = 0; clock < 2; clock++) {
                            g_messages = messages[m];
                            g_inWindow = w;
                            g_request = sequences[q];
                            g_paused = pauses[p];
                            g_gameSettings.counters.first = shown;
                            request.clockPaused = clock;
                            g_refreshes = 0;
                            const int asks = messages[m] == 0 && w != 0 && sequences[q] == 120;
                            const int opens = asks && !shown && !clock;
                            const s32 result = Simppool_CheckSequencePromptRequest(&request);
                            CHECK(g_refreshes == opens);
                            CHECK(g_gameSettings.counters.first == (shown || opens));
                            CHECK(result == ((shown || opens) && pauses[p] != 0));
                        }
                    }
                }
            }
        }
    }
    for (int i = 0; i < 984; i++) {
        Simppool_ResetEffectsAndControllers();
    }
    CHECK(g_frees == 984 && g_resets == 984);
    return Deep_Report("simppool");
}

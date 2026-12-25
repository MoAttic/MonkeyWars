/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The team wheel from closed to open to confirmed to closed, at slow and fast tick rates. */
#include "COMMON/CHANNEL.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "MENU/TEAMMENU.H"
#include "PORT/GAME_AUDIO.H"
#include "test_check.h"

#include <math.h>
#include <string.h>

struct Shared_Game g_gameSettings;
GameSession g_gameSession;
float g_frameElapsedTime;
float g_teamWheelChoiceScale = 1.5f;
float g_teamWheelInitialSlotScale = 0.75f;
void *g_team0SelectedNotice, *g_team1SelectedNotice, *g_team2SelectedNotice, *g_team3SelectedNotice;

void Cteamselect_UpdateTeamWheel(TeamMenu *menu, SharedPlayer *player, void *unused);
void Cteamselect_InitTeamChoices(TeamMenu *menu);

static s32 paused;
static s32 stick;
static int closes, messages;
static u32 cue;

s32 Cinema_IsSequenceActive(void) {
    return paused;
}
void TeamSelect_CloseTeamWheel(TeamMenu *menu) {
    (void)menu, ++closes;
}
s32 Cteamselect_GetFourWayStickSlot(SharedPlayer *player) {
    (void)player;
    return stick;
}
CCameraText *Camera_PostScreenMessage(struct ScreenMessageOwner *owner, GameplayCamera *view,
                                      u8 *text) {
    (void)owner, (void)view, (void)text;
    ++messages;
    return nullptr;
}
uint32_t G_SoundFlat(uint32_t sound) {
    cue = sound;
    return 0;
}

static SharedPlayer player;
static Shared_PlayerSettingsRecord record;
static struct ControllerProfile pad;
static TeamMenu menu;

static void reset(void) {
    memset(&player, 0, sizeof player);
    memset(&record, 0, sizeof record);
    memset(&pad, 0, sizeof pad);
    memset(&menu, 0, sizeof menu);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    player.record = &record;
    player.controller = &pad;
    record.rank = 0xFF;
    g_gameSettings.counters.teams = 1;
    g_frameElapsedTime = 1.0f;
    paused = 0;
    stick = -1;
    closes = messages = 0;
    cue = 0;
}

static void step(void) {
    Cteamselect_UpdateTeamWheel(&menu, &player, nullptr);
}

static void test_choices(void) {
    reset();
    menu.cursor = 3;
    Cteamselect_InitTeamChoices(&menu);
    Test_Check(menu.cursor == -1, "no cursor yet");
    for (int i = 0; i < 4; ++i)
        Test_Check(menu.slots[i].team == i && menu.slots[i].enabled == 1 &&
                       menu.slots[i].image == 0 && menu.slots[i].scale == 0.75f &&
                       menu.slots[i].angle == 1.5f * (float)i,
                   "the four choices");
}

static void test_when_it_stays_shut(void) {
    reset();
    paused = 1;
    step();
    Test_Check(menu.state == 0 && player.locked == 0, "a paused game");
    paused = 0;
    g_gameSettings.counters.teams = 0;
    step();
    Test_Check(menu.state == 0 && player.locked == 0, "no team game");
    g_gameSettings.counters.teams = 1;
    record.rank = 0;
    step();
    Test_Check(menu.state == 0 && player.frozen == 0, "a player with a team");

    int menuOpen;
    g_gameSession.match.messages.list.head = (void *)&menuOpen;
    record.rank = 0xFF;
    menu.state = 2;
    step();
    Test_Check(closes == 1 && menu.state == 2, "an ending game closes an open wheel");
}

static void test_tick_rates(void) {
    const int rates[] = {1, 37, 60, 984};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        reset();
        g_frameElapsedTime = 60.0f / (float)rates[r];
        const int expected = (int)ceilf(4.0f / g_frameElapsedTime);
        int ticks = 0;
        do {
            step();
            ++ticks;
            Test_Check(menu.open >= 0.0f && menu.open <= 1.0f,
                       "the slide stays between shut and open");
        } while (menu.state != 2 && ticks < 200);
        Test_Check(menu.open == 1.0f && abs(ticks - expected) <= 1, "four frames of time open it");
        Test_Check(player.locked == 1 && player.frozen == 1 && player.shield == 2.0f,
                   "the chooser is held");
        Test_Check(menu.spin > 0.0f, "the wheel turns");

        record.rank = 2;
        pad.buttons = 0x8000;
        step();
        Test_Check(messages == 1 && cue == 744 && player.locked == 0 && player.frozen == 0,
                   "confirm releases");
        for (ticks = 1; menu.state != 0 && ticks < 200; ++ticks)
            step();
        Test_Check(menu.open == 0.0f && abs(ticks - expected) <= 1 && messages == 1,
                   "it shuts once");
    }
}

static void test_stick(void) {
    reset();
    step();
    menu.hover = -1;
    menu.slots[1].enabled = 0;
    stick = 1;
    step();
    Test_Check(record.rank == 0xFF && menu.cursor == -1 && menu.hover == -1, "a disabled choice");
    menu.slots[2].team = 0x8000;
    stick = 2;
    step();
    Test_Check(record.rank == 0xFF && menu.cursor == -1 && menu.hover == -1,
               "a choice flagged as no team");
    stick = 3;
    step();
    Test_Check(record.rank == 3 && menu.cursor == 3 && menu.hover == 3, "an open choice");
    stick = -1;
    step();
    Test_Check(record.rank == 3 && menu.cursor == 3 && menu.hover == -1,
               "letting go keeps the choice");
}

static void test_confirm_needs_both(void) {
    const u32 sounds[] = {742, 740, 744, 748};
    reset();
    menu.state = 2;
    record.rank = 1;
    step();
    Test_Check(menu.state == 2 && messages == 0, "a team without accept");
    reset();
    step();
    menu.state = 2;
    pad.buttons = 0x8000;
    step();
    Test_Check(menu.state == 2 && messages == 0, "accept without a team");
    for (int team = 0; team < 4; ++team) {
        reset();
        menu.state = 2;
        record.rank = (u8)team;
        pad.buttons = 0x8000;
        step();
        Test_Check(messages == 1 && cue == sounds[team], "each team its sound");
    }
}

int main(void) {
    test_choices();
    test_when_it_stays_shut();
    test_tick_rates();
    test_stick();
    test_confirm_needs_both();
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The main menu's Back and Quit run the whoosh sweep before they leave:
   1. Back starts the sweep and sounds the cue, one image frame a game tick, frame 0 to 12 once each.
   2. When the sweep ends Back enters the title fade and swaps the main menu for the title backdrop.
   3. A fade already in flight refuses the exit: the sweep holds and offers it again the next tick.
   4. Quit waits for the cue to end before it asks the frame loop to stop, and never enters the title fade.
   5. Rows pressed during the sweep change nothing.
   6. Every main menu row opens its page, the six choice sets its Pak page and the paired choices reset or keep.
   7. Press fades the title out, opens the main menu once the cover is whole and fades back in, through UI_SceneFade.
   8. The press prompt blinks while its page is the top of the menu layer and starts over once it is not.
   The real whoosh and the real G_MenuTitleAction run. The screen registry, the audio events, the frame loop and the game
   state the rows seat are faked. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "PORT/MENU_SEAM.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "ui/screens/title_state.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

enum { OPEN_MAX = 16, WHOOSH_CUE = 3715, VOICE = 7 };

static int closed[OPEN_MAX], closed_count;
static int opened[OPEN_MAX], opened_count;
static int refreshes;
static int cue_plays, last_cue;
static int voice_sounding;
static int quit_calls;
static int fade_calls, fade_answer;
static int stats_profiles, resets;
static int press_refreshes;
static int menu_top = -1;
static int scene_fades;
static float last_level;

int UI_ScreenOpen(int owner) {
    assert(opened_count < OPEN_MAX);
    opened[opened_count++] = owner;
    return MOTECH_OK;
}
int UI_ScreenClose(int owner) {
    assert(closed_count < OPEN_MAX);
    closed[closed_count++] = owner;
    return MOTECH_OK;
}
int UI_ScreenRefresh(int owner) {
    assert(owner == TITLE_OWNER_MAIN || owner == TITLE_OWNER_PRESS);
    if (owner == TITLE_OWNER_PRESS) {
        ++press_refreshes;
    } else {
        ++refreshes;
    }
    return MOTECH_OK;
}
int UI_ScreenTop(int layer) {
    if (layer == UI_LAYER_HUD) {
        return TITLE_OWNER_BACKDROP;
    }
    assert(layer == UI_LAYER_MENU);
    return menu_top;
}
void UI_SceneFade(float level) {
    ++scene_fades;
    last_level = level;
}
int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    assert(source && voice);
    ++cue_plays;
    last_cue = (int)cue;
    *voice = VOICE;
    voice_sounding = 1;
    return MOTECH_OK;
}
int S_EventState(uint32_t voice) {
    assert(voice == VOICE);
    return voice_sounding;
}
void Sys_FrameRequestQuit(void) { ++quit_calls; }
void Frontend_EnsureStatsProfile(void) { ++stats_profiles; }
void Frontend_ResetPlayedLevels(void) { ++resets; }
int Frontend_BeginTitleFade(void) {
    ++fade_calls;
    return fade_answer;
}
void G_MenuTitleEnter(void) {}
static int boot_presses;
void G_BootPress(void) { ++boot_presses; }

static void reset_world(void) {
    closed_count = opened_count = refreshes = cue_plays = quit_calls = fade_calls = 0;
    stats_profiles = resets = 0;
    last_cue = 0;
    boot_presses = 0;
    voice_sounding = 0;
    fade_answer = 1;
    press_refreshes = scene_fades = 0;
    menu_top = -1;
    last_level = 0.0f;
    TitleWhoosh_Reset();
    TitleFade_Reset();
    TitlePrompt_Reset();
}

static MwuiAction press(int id) { return (MwuiAction){.kind = MWUI_ACT_ACTIVATE, .id = id}; }
static MwuiAction back(void) { return (MwuiAction){.kind = MWUI_ACT_BACK}; }

/* Back starts the sweep and the sweep shows each frame once. */
static void test_back_sweeps_frame_by_frame(void) {
    reset_world();
    const MwuiAction action = back();
    assert(G_MenuTitleAction(TITLE_OWNER_MAIN, &action) == MOTECH_OK);
    assert(cue_plays == 1 && last_cue == WHOOSH_CUE);
    assert(TitleWhoosh_Phase() == TITLE_WHOOSH_SWEEP && TitleWhoosh_Frame() == 0);
    for (int tick = 1; tick < TITLE_WHOOSH_LAST_FRAME; ++tick) {
        G_MenuTitleTick();
        assert(TitleWhoosh_Frame() == tick);
        assert(fade_calls == 0);
    }
    assert(opened_count == 0 && closed_count == 0 && boot_presses == 0);
    puts("ok: back sweeps one frame a tick");
}

/* The last frame enters the title fade and swaps the screens. */
static void test_back_enters_title(void) {
    reset_world();
    const MwuiAction action = back();
    assert(G_MenuTitleAction(TITLE_OWNER_MAIN, &action) == MOTECH_OK);
    for (int tick = 0; tick < TITLE_WHOOSH_LAST_FRAME; ++tick) {
        G_MenuTitleTick();
    }
    assert(fade_calls == 1 && quit_calls == 0);
    assert(closed_count == 1 && closed[0] == TITLE_OWNER_MAIN);
    assert(opened_count == 1 && opened[0] == TITLE_OWNER_PRESS);
    assert(TitleWhoosh_Phase() == TITLE_WHOOSH_IDLE);
    assert(TitleFade_Phase() == TITLE_FADE_IN && scene_fades >= 1);
    puts("ok: back enters the title fade");
}

/* A refused fade holds the sweep and retries. */
static void test_refused_fade_retries(void) {
    reset_world();
    fade_answer = 0;
    const MwuiAction action = back();
    assert(G_MenuTitleAction(TITLE_OWNER_MAIN, &action) == MOTECH_OK);
    for (int tick = 0; tick < TITLE_WHOOSH_LAST_FRAME; ++tick) {
        G_MenuTitleTick();
    }
    assert(fade_calls == 1 && opened_count == 0);
    assert(TitleWhoosh_Phase() == TITLE_WHOOSH_HOLD);
    G_MenuTitleTick();
    assert(fade_calls == 2 && opened_count == 0);
    fade_answer = 1;
    G_MenuTitleTick();
    assert(fade_calls == 3 && opened_count == 1 && opened[0] == TITLE_OWNER_PRESS);
    puts("ok: a refused fade holds and retries");
}

/* Quit waits for the cue. */
static void test_quit_waits_for_cue(void) {
    reset_world();
    const MwuiAction action = press(TITLE_ID_MAIN_QUIT);
    assert(G_MenuTitleAction(TITLE_OWNER_MAIN, &action) == MOTECH_OK);
    for (int tick = 0; tick < TITLE_WHOOSH_LAST_FRAME + 4; ++tick) {
        G_MenuTitleTick();
    }
    assert(quit_calls == 0 && fade_calls == 0);
    assert(TitleWhoosh_Phase() == TITLE_WHOOSH_HOLD);
    voice_sounding = 0;
    G_MenuTitleTick();
    assert(quit_calls == 1 && fade_calls == 0);
    G_MenuTitleTick();
    assert(quit_calls == 1);
    puts("ok: quit waits for the whoosh cue");
}

/* Rows pressed in the sweep change nothing. */
static void test_rows_ignored_in_sweep(void) {
    reset_world();
    const MwuiAction quit = press(TITLE_ID_MAIN_QUIT);
    assert(G_MenuTitleAction(TITLE_OWNER_MAIN, &quit) == MOTECH_OK);
    const MwuiAction trials = press(TITLE_ID_MAIN_TRIALS);
    assert(G_MenuTitleAction(TITLE_OWNER_MAIN, &trials) == MOTECH_OK);
    assert(opened_count == 0 && cue_plays == 1);
    puts("ok: rows are ignored during the sweep");
}

/* Each main menu row opens its page. */
static void test_main_rows(void) {
    static const struct {
        int id, page;
    } rows[] = {{TITLE_ID_MAIN_TRIALS, 20020}, {TITLE_ID_MAIN_ARCADE, 20018}, {TITLE_ID_MAIN_STATS, 16},
                {TITLE_ID_MAIN_OPTIONS, 20001}};
    int total_stats_profiles = 0;
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        reset_world();
        const MwuiAction action = press(rows[i].id);
        assert(G_MenuTitleAction(TITLE_OWNER_MAIN, &action) == MOTECH_OK);
        assert(closed_count == 0);
        assert(opened_count == 1 && opened[0] == rows[i].page);
        total_stats_profiles += stats_profiles;
    }
    assert(total_stats_profiles == 1);
    const MwuiAction unknown = press(9999);
    assert(G_MenuTitleAction(TITLE_OWNER_MAIN, &unknown) == MOTECH_ERR_INVALID);
    puts("ok: every main menu row opens its page");
}

/* Six choice and paired choices. */
static void test_choice_screens(void) {
    reset_world();
    MwuiAction action = press(TITLE_ID_SIX_FIRST + 2);
    assert(G_MenuTitleAction(TITLE_OWNER_SIX, &action) == MOTECH_OK);
    assert(opened_count == 1 && opened[0] == 19);
    reset_world();
    action = press(TITLE_ID_SIX_FIRST + 5);
    assert(G_MenuTitleAction(TITLE_OWNER_SIX, &action) == MOTECH_OK);
    assert(opened_count == 0 && closed_count == 1 && closed[0] == TITLE_OWNER_SIX);
    reset_world();
    action = press(TITLE_ID_PAIR_RESET);
    assert(G_MenuTitleAction(TITLE_OWNER_PAIR, &action) == MOTECH_OK);
    assert(resets == 1 && opened_count == 1 && opened[0] == 7);
    reset_world();
    action = press(TITLE_ID_PAIR_KEEP);
    assert(G_MenuTitleAction(TITLE_OWNER_PAIR, &action) == MOTECH_OK);
    assert(resets == 0 && opened_count == 0 && closed_count == 1 && closed[0] == TITLE_OWNER_PAIR);
    puts("ok: six choice and paired choices");
}

/* Boot, press any button and refusals. */
static void test_boot_and_refusals(void) {
    reset_world();
    MwuiAction action = press(TITLE_ID_LEGAL_CONTINUE);
    assert(G_MenuTitleAction(TITLE_OWNER_BOOT, &action) == MOTECH_OK);
    assert(closed[0] == TITLE_OWNER_BOOT && opened[0] == TITLE_OWNER_BACKDROP && opened[1] == TITLE_OWNER_PRESS);
    assert(G_MenuTitleAction(TITLE_OWNER_MAIN, NULL) == MOTECH_ERR_INVALID);
    assert(G_MenuTitleAction(1, &action) == MOTECH_ERR_NOT_FOUND);
    puts("ok: boot, press and refusals");
}

/* Press fades the title out, opens the main menu once covered, then fades in. */
static void test_press_fades_into_main(void) {
    reset_world();
    const MwuiAction action = press(TITLE_ID_PRESS);
    assert(G_MenuTitleAction(TITLE_OWNER_PRESS, &action) == MOTECH_OK);
    assert(boot_presses == 1 && opened_count == 0 && closed_count == 0);
    assert(TitleFade_Phase() == TITLE_FADE_OUT && last_level == 0.0f);
    assert(G_MenuTitleAction(TITLE_OWNER_PRESS, &action) == MOTECH_OK);
    assert(boot_presses == 1);
    for (int tick = 1; tick < TITLE_FADE_TICKS; ++tick) {
        G_MenuTitleTick();
        assert(last_level == (float)tick / (float)TITLE_FADE_TICKS);
        assert(opened_count == 0);
    }
    G_MenuTitleTick();
    assert(closed_count == 2 && closed[0] == TITLE_OWNER_PRESS && closed[1] == TITLE_OWNER_BACKDROP);
    assert(opened_count == 1 && opened[0] == TITLE_OWNER_MAIN);
    assert(TitleFade_Phase() == TITLE_FADE_IN && last_level == 1.0f);
    for (int tick = 0; tick < TITLE_FADE_TICKS; ++tick) {
        G_MenuTitleTick();
    }
    assert(TitleFade_Phase() == TITLE_FADE_IDLE && last_level == 0.0f);
    puts("ok: press fades out, opens the main menu and fades in");
}

/* The fade counters on their own. */
static void test_fade_counters(void) {
    reset_world();
    assert(!TitleFade_Start(TITLE_FADE_IDLE) && !TitleFade_Start(TITLE_FADE_COVERED));
    assert(TitleFade_Start(TITLE_FADE_OUT) && !TitleFade_Start(TITLE_FADE_OUT) && !TitleFade_Start(TITLE_FADE_IN));
    for (int tick = 1; tick < TITLE_FADE_TICKS; ++tick) {
        assert(TitleFade_Step() == 0);
    }
    assert(TitleFade_Step() == 1 && TitleFade_Phase() == TITLE_FADE_COVERED && TitleFade_Level() == 1.0f);
    assert(TitleFade_Step() == 0 && TitleFade_Phase() == TITLE_FADE_COVERED);
    assert(!TitleFade_Start(TITLE_FADE_OUT) && TitleFade_Start(TITLE_FADE_IN));
    for (int tick = 0; tick < TITLE_FADE_TICKS; ++tick) {
        assert(TitleFade_Step() == 0);
    }
    assert(TitleFade_Phase() == TITLE_FADE_IDLE && TitleFade_Level() == 0.0f);
    assert(TitleFade_Start(TITLE_FADE_IN) && TitleFade_Level() == 1.0f);
    puts("ok: fade counters");
}

/* The press prompt pulses smoothly while its page is on top and starts over off it. */
static void test_prompt_blink(void) {
    reset_world();
    menu_top = TITLE_OWNER_PRESS;
    assert(TitlePrompt_Shown());
    const float peak = TitlePrompt_Alpha();
    assert(peak > 0.95f && peak <= 1.0f);
    float lowest = peak;
    float prev = peak;
    for (int tick = 1; tick <= 40; ++tick) {
        G_MenuTitleTick();
        const float a = TitlePrompt_Alpha();
        assert(TitlePrompt_Shown() && press_refreshes == 0);
        assert(a >= 0.18f && a <= 1.0f);
        assert(prev - a < 0.12f && a - prev < 0.12f); /* continuous smooth step, no binary jump */
        if (a < lowest)
            lowest = a;
        prev = a;
    }
    assert(lowest < 0.25f); /* reached cartridge cosine trough (~50/255) */
    for (int tick = 41; tick <= 80; ++tick) {
        G_MenuTitleTick();
    }
    assert(TitlePrompt_Alpha() > 0.85f); /* rose smoothly back toward peak */
    menu_top = TITLE_OWNER_MAIN;
    G_MenuTitleTick();
    assert(TitlePrompt_Alpha() > 0.95f); /* reset cleanly off the Press screen */
    puts("ok: the press prompt pulses smoothly and starts over");
}

int main(void) {
    test_press_fades_into_main();
    test_fade_counters();
    test_prompt_blink();
    test_back_sweeps_frame_by_frame();
    test_back_enters_title();
    test_refused_fade_retries();
    test_quit_waits_for_cue();
    test_rows_ignored_in_sweep();
    test_main_rows();
    test_choice_screens();
    test_boot_and_refusals();
    return 0;
}

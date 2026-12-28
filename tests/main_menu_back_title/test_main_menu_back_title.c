/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The main menu's Back and Quit run the whoosh sweep before they leave:
   1. Back starts the sweep and sounds the cue, one frame a game tick, frame 0 to 12 once each.
   2. When the sweep ends Back enters the title fade and changes no screen: frame 12 stands until mode 8 init cuts to the
      press page.
   3. A fade already in flight refuses the exit: the sweep holds frame 12 and offers it again the next tick.
   4. Quit waits on frame 12 for the cue to end before it asks the frame loop to stop, and never enters the title fade.
   5. Rows pressed during the sweep change nothing.
   6. Every main menu row opens its page, the six choice sets its Pak page and the paired choices reset or keep.
   7. Press ends the fade in of the title and cuts to a main menu that stands open on the same tick. The skipped intro
      enters it the same way. The legal Continue runs the mode 20 fade and opens the title backdrop on the tick the mode
      changes.
   8. The press prompt blinks while its page is the top of the menu layer and starts over once it is not.
   9. The press page left idle for 20 seconds starts the demo once. A press or another page starts the wait over, and a
      refused demo is offered again the next tick.
   10. At every display rate the sweep shows the frame of the game tick and the prompt breathes smoothly between ticks.
   The real whoosh and the real G_MenuTitleAction run. The screen registry, the audio events, the frame loop and the game
   state the rows seat are faked. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../test_matrix.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MENU_SEAM.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "ui/screens/title_state.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

/* No play mode is set, so page 9 is the one of the campaign of the cartridge. */
Shared_Game g_gameSettings;

/* The length of one built frame of the game, thirty a second. */
#define SWEEP_FRAME (1.0 / 30.0)
/* The built frame on which a sweep's screen changes: its darkening and its half second of black. */
#define SWEEP_STEPS(sweep) ((int)lround(menu_sweep_seconds(sweep) * 30.0))
/* The built frames a sweep has stood for. */
#define SWEPT(seconds) ((int)lround((seconds) * 30.0))

enum { OPEN_MAX = 16, WHOOSH_CUE = 3715, VOICE = 7 };

static int closed[OPEN_MAX], closed_count;
static int opened[OPEN_MAX], opened_count;
static int refreshes;
static int shown[OPEN_MAX * 2];
static int cuts, cut_owner;
static UI_CutHow cut_how;
static int cue_plays, last_cue;
static int voice_sounding;
static int quit_calls;
static int fade_calls, fade_answer;
static int stats_profiles, resets;
static int press_refreshes;
static int menu_top = -1;
static int hud_top = TITLE_OWNER_BACKDROP;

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
static int selections, selection_status, played_levels;
static int continues, continue_status;
/* The one opener of character select, which creates the state its rows act on. */
int G_MenuOpenCharacterSelect(void) {
    ++selections;
    return selection_status == MOTECH_OK ? UI_ScreenOpen(7) : selection_status;
}
/* Seats the character of the profile and opens the trial map. */
int G_MenuContinueTrials(void) {
    ++continues;
    return continue_status == MOTECH_OK ? UI_ScreenOpen(10) : continue_status;
}
int UI_ScreenRefresh(int owner) {
    assert(owner == TITLE_OWNER_MAIN || owner == TITLE_OWNER_PRESS);
    if (owner == TITLE_OWNER_PRESS) {
        ++press_refreshes;
    } else {
        assert(refreshes < (int)(sizeof shown / sizeof shown[0]));
        shown[refreshes++] = SWEPT(TitleWhoosh_Seconds());
    }
    return MOTECH_OK;
}
int UI_ScreenCut(int owner, UI_CutHow how) {
    ++cuts;
    cut_owner = owner;
    cut_how = how;
    return MOTECH_OK;
}
int UI_ScreenTop(int layer) {
    if (layer == UI_LAYER_HUD) {
        return hud_top;
    }
    assert(layer == UI_LAYER_MENU);
    return menu_top;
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
int Frontend_HasPlayedLevels(void) { return played_levels; }
int Frontend_BeginTitleFade(void) {
    ++fade_calls;
    return fade_answer;
}
enum { TITLE_MODE = 8 };
static int mode_fade_calls, mode_fade_target, mode_fade_answer, landed;
int Frontend_BeginModeFade(int target) {
    ++mode_fade_calls;
    mode_fade_target = target;
    return mode_fade_answer;
}
int Frontend_ModeFadeLanded(int target) {
    assert(target == TITLE_MODE);
    return landed;
}
static int fade_ends, fade_end_answer;
int Frontend_EndTitleFade(void) {
    ++fade_ends;
    return fade_end_answer;
}
void G_MenuTitleEnter(void) {}
static int demo_calls, demo_answer;
int Frontend_StartAttractDemo(void) {
    ++demo_calls;
    return demo_answer;
}
static int boot_presses;
void G_BootPress(void) { ++boot_presses; }

static void reset_world(void) {
    closed_count = opened_count = refreshes = cue_plays = quit_calls = fade_calls = 0;
    stats_profiles = resets = 0;
    selections = continues = played_levels = 0;
    selection_status = continue_status = MOTECH_OK;
    cuts = cut_owner = 0;
    last_cue = 0;
    boot_presses = 0;
    voice_sounding = 0;
    fade_answer = 1;
    press_refreshes = 0;
    menu_top = -1;
    hud_top = TITLE_OWNER_BACKDROP;
    mode_fade_calls = mode_fade_target = landed = 0;
    mode_fade_answer = 1;
    fade_ends = 0;
    fade_end_answer = 1;
    demo_calls = 0;
    demo_answer = 1;
    TitleWhoosh_Reset();
    TitlePrompt_Reset();
}

static MwuiAction press(int id) { return (MwuiAction){.kind = MWUI_ACT_ACTIVATE, .id = id}; }
static MwuiAction back(void) { return (MwuiAction){.kind = MWUI_ACT_BACK}; }

/* The screen calls of the mode 8 init, which this test stands in for: cut to the press page, then forget the sweep. */
static void fake_mode8_init(void) {
    assert(UI_ScreenCut(TITLE_OWNER_PRESS, UI_CUT_SETTLED) == MOTECH_OK);
    TitleWhoosh_Reset();
}

/* Back starts the sweep and the sweep shows built frames 0 to 26 once each. */
static void test_back_sweeps_frame_by_frame(void) {
    reset_world();
    const MwuiAction action = back();
    assert(G_MenuTitleAction(TITLE_OWNER_MAIN, &action) == MOTECH_OK);
    assert(cue_plays == 1 && last_cue == WHOOSH_CUE);
    assert(TitleWhoosh_Phase() == TITLE_WHOOSH_SWEEP && SWEPT(TitleWhoosh_Seconds()) == 0);
    for (int tick = 1; tick < SWEEP_STEPS(MENU_SWEEP_MATCH); ++tick) {
        G_MenuTitleTick(SWEEP_FRAME);
        assert(SWEPT(TitleWhoosh_Seconds()) == tick);
        assert(fade_calls == 0);
    }
    G_MenuTitleTick(SWEEP_FRAME);
    assert(SWEEP_STEPS(MENU_SWEEP_MATCH) == 26 && refreshes == 27);
    for (int frame = 0; frame <= SWEEP_STEPS(MENU_SWEEP_MATCH); ++frame) {
        assert(shown[frame] == frame);
    }
    assert(opened_count == 0 && closed_count == 0 && boot_presses == 0);
    puts("ok: back shows built frames 0 to 26 once each");
}

/* The last frame enters the title fade and stands until mode 8 init cuts to the press page. */
static void test_back_enters_title(void) {
    reset_world();
    const MwuiAction action = back();
    assert(G_MenuTitleAction(TITLE_OWNER_MAIN, &action) == MOTECH_OK);
    for (int tick = 0; tick < SWEEP_STEPS(MENU_SWEEP_MATCH); ++tick) {
        G_MenuTitleTick(SWEEP_FRAME);
    }
    for (int tick = 0; tick < 5; ++tick) {
        G_MenuTitleTick(SWEEP_FRAME);
        assert(TitleWhoosh_Phase() == TITLE_WHOOSH_DONE && SWEPT(TitleWhoosh_Seconds()) == SWEEP_STEPS(MENU_SWEEP_MATCH));
    }
    assert(fade_calls == 1 && quit_calls == 0 && cuts == 0);
    assert(closed_count == 0 && opened_count == 0);
    assert(mode_fade_calls == 0); /* Back keeps the whoosh and Frontend_BeginTitleFade, not the mode 20 fade out */
    fake_mode8_init();
    assert(cuts == 1 && cut_owner == TITLE_OWNER_PRESS && cut_how == UI_CUT_SETTLED);
    assert(closed_count == 0 && opened_count == 0);
    assert(TitleWhoosh_Phase() == TITLE_WHOOSH_IDLE);
    puts("ok: back holds the solid frame until the cut");
}

/* A refused fade holds the sweep and retries. */
static void test_refused_fade_retries(void) {
    reset_world();
    fade_answer = 0;
    const MwuiAction action = back();
    assert(G_MenuTitleAction(TITLE_OWNER_MAIN, &action) == MOTECH_OK);
    for (int tick = 0; tick < SWEEP_STEPS(MENU_SWEEP_MATCH); ++tick) {
        G_MenuTitleTick(SWEEP_FRAME);
    }
    assert(fade_calls == 1 && opened_count == 0);
    assert(TitleWhoosh_Phase() == TITLE_WHOOSH_HOLD && SWEPT(TitleWhoosh_Seconds()) == SWEEP_STEPS(MENU_SWEEP_MATCH));
    G_MenuTitleTick(SWEEP_FRAME);
    assert(fade_calls == 2 && SWEPT(TitleWhoosh_Seconds()) == SWEEP_STEPS(MENU_SWEEP_MATCH));
    fade_answer = 1;
    G_MenuTitleTick(SWEEP_FRAME);
    assert(fade_calls == 3 && TitleWhoosh_Phase() == TITLE_WHOOSH_DONE);
    G_MenuTitleTick(SWEEP_FRAME);
    assert(fade_calls == 3 && opened_count == 0 && closed_count == 0);
    puts("ok: a refused fade holds and retries");
}

/* Quit waits for the cue. */
static void test_quit_waits_for_cue(void) {
    reset_world();
    const MwuiAction action = press(TITLE_ID_MAIN_QUIT);
    assert(G_MenuTitleAction(TITLE_OWNER_MAIN, &action) == MOTECH_OK);
    for (int tick = 0; tick < SWEEP_STEPS(MENU_SWEEP_MATCH) + 4; ++tick) {
        G_MenuTitleTick(SWEEP_FRAME);
    }
    assert(quit_calls == 0 && fade_calls == 0);
    assert(TitleWhoosh_Phase() == TITLE_WHOOSH_HOLD && SWEPT(TitleWhoosh_Seconds()) == SWEEP_STEPS(MENU_SWEEP_MATCH));
    assert(shown[refreshes - 1] == SWEEP_STEPS(MENU_SWEEP_MATCH));
    voice_sounding = 0;
    G_MenuTitleTick(SWEEP_FRAME);
    assert(quit_calls == 1 && fade_calls == 0);
    G_MenuTitleTick(SWEEP_FRAME);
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
    assert(resets == 1 && selections == 1 && opened_count == 1 && opened[0] == 7);
    assert(closed_count == 2 && closed[0] == TITLE_OWNER_PAIR && closed[1] == TITLE_OWNER_NEW_GAME);
    reset_world();
    action = press(TITLE_ID_PAIR_KEEP);
    assert(G_MenuTitleAction(TITLE_OWNER_PAIR, &action) == MOTECH_OK);
    assert(resets == 0 && opened_count == 0 && closed_count == 1 && closed[0] == TITLE_OWNER_PAIR);
    puts("ok: six choice and paired choices");
}

/* A loaded player plays its trials on or starts them over, and a player who finished any is asked before they are lost. */
static void test_new_game(void) {
    reset_world();
    const MwuiAction go_on = press(TITLE_ID_NEW_CONTINUE);
    assert(G_MenuTitleAction(TITLE_OWNER_NEW_GAME, &go_on) == MOTECH_OK);
    assert(resets == 0 && selections == 0 && continues == 1 && closed_count == 1 && closed[0] == TITLE_OWNER_NEW_GAME);
    assert(opened_count == 1 && opened[0] == 10); /* the trial map, with no character select between */
    reset_world();
    continue_status = MOTECH_ERR_INVALID;
    assert(G_MenuTitleAction(TITLE_OWNER_NEW_GAME, &go_on) == MOTECH_ERR_INVALID);
    assert(opened_count == 1 && opened[0] == TITLE_OWNER_NEW_GAME); /* the player keeps a page */
    reset_world();
    const MwuiAction fresh = press(TITLE_ID_NEW_GAME);
    assert(G_MenuTitleAction(TITLE_OWNER_NEW_GAME, &fresh) == MOTECH_OK);
    assert(selections == 1 && resets == 0 && closed_count == 1); /* nothing to lose, nothing to ask */
    reset_world();
    played_levels = 1;
    assert(G_MenuTitleAction(TITLE_OWNER_NEW_GAME, &fresh) == MOTECH_OK);
    assert(selections == 0 && resets == 0 && closed_count == 0 && opened_count == 1 && opened[0] == TITLE_OWNER_PAIR);
    const MwuiAction outs[] = {press(TITLE_ID_NEW_BACK), {.kind = MWUI_ACT_BACK}};
    for (size_t i = 0; i < sizeof outs / sizeof outs[0]; ++i) {
        reset_world();
        assert(G_MenuTitleAction(TITLE_OWNER_NEW_GAME, &outs[i]) == MOTECH_OK);
        assert(selections == 0 && closed_count == 1 && opened_count == 1 && opened[0] == 20045);
    }
    puts("ok: new game or continue");
}

/* The legal Continue runs the mode 20 fade toward the title and opens the backdrop when the mode lands. */
static void test_boot_and_refusals(void) {
    reset_world();
    MwuiAction action = press(TITLE_ID_LEGAL_CONTINUE);
    assert(G_MenuTitleAction(TITLE_OWNER_BOOT, &action) == MOTECH_OK);
    assert(mode_fade_calls == 1 && mode_fade_target == TITLE_MODE);
    assert(opened_count == 0 && closed_count == 0);
    G_MenuTitleTick(SWEEP_FRAME);
    assert(opened_count == 0 && closed_count == 0);
    landed = 1;
    hud_top = -1;
    G_MenuTitleTick(SWEEP_FRAME);
    assert(closed_count == 0 && opened_count == 1 && opened[0] == TITLE_OWNER_BACKDROP);
    G_MenuTitleTick(SWEEP_FRAME);
    assert(opened_count == 1);
    assert(G_MenuTitleAction(TITLE_OWNER_MAIN, NULL) == MOTECH_ERR_INVALID);
    assert(G_MenuTitleAction(1, &action) == MOTECH_ERR_NOT_FOUND);
    puts("ok: boot, press and refusals");
}

/* The skipped intro takes the press itself and lands on the main menu. */
static void test_skip_lands_on_main(void) {
    reset_world();
    assert(G_MenuTitleSkip() == MOTECH_OK);
    assert(fade_ends == 1 && closed_count == 1 && closed[0] == TITLE_OWNER_BACKDROP && opened_count == 0);
    assert(cuts == 1 && cut_owner == TITLE_OWNER_MAIN && cut_how == UI_CUT_OPENING);
    reset_world();
    hud_top = -1;
    assert(G_MenuTitleSkip() == MOTECH_OK && closed_count == 0 && cuts == 1);
    reset_world();
    fade_end_answer = 0;
    assert(G_MenuTitleSkip() == MOTECH_ERR_CONTRACT && cuts == 0 && closed_count == 0);
    puts("ok: the skipped intro lands on the main menu");
}

/* Press enters the main menu on its own tick: no fade starts, the title's fade in ends and the menu unfolds. */
static void test_press_enters_main_at_once(void) {
    reset_world();
    const MwuiAction action = press(TITLE_ID_PRESS);
    assert(G_MenuTitleAction(TITLE_OWNER_PRESS, &action) == MOTECH_OK);
    assert(boot_presses == 1 && fade_ends == 1 && mode_fade_calls == 0 && fade_calls == 0);
    assert(closed_count == 1 && closed[0] == TITLE_OWNER_BACKDROP && opened_count == 0);
    assert(cuts == 1 && cut_owner == TITLE_OWNER_MAIN && cut_how == UI_CUT_OPENING);
    /* the opening of the menu sounds its own cue */
    assert(cue_plays == 0);
    landed = 1;
    for (int tick = 0; tick < 60; ++tick) {
        G_MenuTitleTick(SWEEP_FRAME);
    }
    assert(closed_count == 1 && cuts == 1 && opened_count == 0);
    puts("ok: press enters the main menu at once");
}

/* A mode change in flight refuses the press: nothing is armed and nothing opens. */
static void test_fade_in_flight_refuses_press(void) {
    reset_world();
    fade_end_answer = 0;
    const MwuiAction action = press(TITLE_ID_PRESS);
    assert(G_MenuTitleAction(TITLE_OWNER_PRESS, &action) == MOTECH_OK);
    assert(fade_ends == 1 && boot_presses == 0 && cue_plays == 0);
    landed = 1;
    G_MenuTitleTick(SWEEP_FRAME);
    assert(opened_count == 0 && closed_count == 0 && cuts == 0);
    puts("ok: a fade in flight refuses the press");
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
        G_MenuTitleTick(SWEEP_FRAME);
        const float a = TitlePrompt_Alpha();
        assert(TitlePrompt_Shown() && press_refreshes == 0);
        assert(a >= 0.18f && a <= 1.0f);
        assert(prev - a < 0.12f && a - prev < 0.12f); /* continuous smooth step, no binary jump */
        if (a < lowest)
            lowest = a;
        prev = a;
    }
    assert(lowest < 0.25f); /* reached cartridge cosine trough (~50/255) */
    for (int tick = 41; tick <= 73; ++tick) {
        G_MenuTitleTick(SWEEP_FRAME);
    }
    assert(TitlePrompt_Alpha() > 0.85f); /* rose smoothly back toward peak */
    menu_top = TITLE_OWNER_MAIN;
    G_MenuTitleTick(SWEEP_FRAME);
    assert(TitlePrompt_Alpha() > 0.95f); /* reset cleanly off the Press screen */
    puts("ok: the press prompt pulses smoothly and starts over");
}

/* The idle press page starts the demo after the whole wait and never the main menu. */
static void test_idle_press_page_starts_demo(void) {
    reset_world();
    menu_top = TITLE_OWNER_PRESS;
    for (int tick = 1; tick < TITLE_ATTRACT_IDLE_TICKS; ++tick) {
        G_MenuTitleTick(SWEEP_FRAME);
    }
    assert(TITLE_ATTRACT_IDLE_TICKS == 600 && demo_calls == 0);
    G_MenuTitleTick(SWEEP_FRAME);
    assert(demo_calls == 1 && cuts == 0 && opened_count == 0);
    G_MenuTitleTick(SWEEP_FRAME);
    assert(demo_calls == 1);
    menu_top = TITLE_OWNER_MAIN;
    G_MenuTitleTick(SWEEP_FRAME);
    menu_top = TITLE_OWNER_PRESS;
    for (int tick = 1; tick < TITLE_ATTRACT_IDLE_TICKS; ++tick) {
        G_MenuTitleTick(SWEEP_FRAME);
    }
    assert(demo_calls == 1);
    demo_answer = 0;
    G_MenuTitleTick(SWEEP_FRAME);
    G_MenuTitleTick(SWEEP_FRAME);
    assert(demo_calls == 3);
    puts("ok: the idle press page starts the demo");
}

/* The title ticks once a built frame, two retraces of 60 Hz. */
enum { BUILT_HZ = 30 };

/* Draws between two ticks never move the sweep, at any display rate. */
static void test_sweep_at_every_rate(void) {
    const MwuiAction action = back();
    for (size_t r = 0; r < TEST_MATRIX_RATE_COUNT; ++r) {
        const unsigned hz = test_matrix_rates[r].hz;
        reset_world();
        assert(G_MenuTitleAction(TITLE_OWNER_MAIN, &action) == MOTECH_OK);
        unsigned ticks = 0;
        for (unsigned draw = 0; draw <= hz; ++draw) {
            while (ticks < draw * BUILT_HZ / hz) {
                G_MenuTitleTick(SWEEP_FRAME);
                ++ticks;
            }
            const unsigned frame = ticks < (unsigned)SWEEP_STEPS(MENU_SWEEP_MATCH) ? ticks : (unsigned)SWEEP_STEPS(MENU_SWEEP_MATCH);
            assert(SWEPT(TitleWhoosh_Seconds()) == (int)frame);
        }
        assert(ticks == BUILT_HZ && fade_calls == 1 && refreshes == SWEEP_STEPS(MENU_SWEEP_MATCH) + 1);
    }
    puts("ok: the sweep follows the game tick at every rate");
}

/* A draw between two built frames reads the pulse of its own instant, so it steps less the faster the display runs. */
static void test_prompt_at_every_rate(void) {
    for (size_t r = 0; r < TEST_MATRIX_RATE_COUNT; ++r) {
        const unsigned hz = test_matrix_rates[r].hz;
        reset_world();
        menu_top = TITLE_OWNER_PRESS;
        unsigned ticks = 0;
        float prev = 0.0f;
        for (unsigned draw = 0; draw <= 3u * hz; ++draw) { /* three seconds, past two pulses */
            while (ticks < draw * BUILT_HZ / hz) {
                G_MenuTitleTick(SWEEP_FRAME);
                ++ticks;
            }
            const double phase = (double)(draw * BUILT_HZ % hz) / (double)hz;
            TitlePrompt_PhaseSet(phase);
            const float alpha = TitlePrompt_Alpha();
            /* The pulse shows the time one tick back: a breath every 73.1 frames of the original. */
            const double since = ticks > 0 ? (double)ticks - 1.0 + phase : 0.0;
            assert(fabs((double)alpha - (cos(since * 6.283185307179586 / TITLE_PROMPT_PERIOD_TICKS) * 100.0 + 150.0) / 255.0) < 1e-5);
            assert(draw == 0 || fabsf(alpha - prev) <= (float)BUILT_HZ / (float)hz * (100.0f / 255.0f * (float)(6.283185307179586 / TITLE_PROMPT_PERIOD_TICKS)) + 1e-5f);
            prev = alpha;
        }
    }
    TitlePrompt_PhaseSet(1.0);
    puts("ok: the press prompt pulses the same at every rate");
}

int main(void) {
    test_sweep_at_every_rate();
    test_prompt_at_every_rate();
    test_idle_press_page_starts_demo();
    test_press_enters_main_at_once();
    test_fade_in_flight_refuses_press();
    test_skip_lands_on_main();
    test_prompt_blink();
    test_back_sweeps_frame_by_frame();
    test_back_enters_title();
    test_refused_fade_retries();
    test_quit_waits_for_cue();
    test_rows_ignored_in_sweep();
    test_main_rows();
    test_choice_screens();
    test_new_game();
    test_boot_and_refusals();
    return 0;
}

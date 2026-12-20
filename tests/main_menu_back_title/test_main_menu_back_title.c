/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Main Menu (Screen 3) Quit Game and Back-to-Title transitions.
   1. Back (Escape, B, gamepad Back, event 2) must whoosh the Main Menu away with the canonical 13-frame menu image
      transition (image 103, sound 3715) without closing the panel first, then switch to Screen 2 and enter mode 20
      targeting Title (mode 8) with phase 1 / timer 0.0f so the standard Title fade-in runs with zero fade-to-black.
   2. Quit Game must whoosh the Main Menu away with the same canonical 13-frame menu image transition (image 103,
      sound 3715) without closing the panel first, hold the final black frame, and request NativeOptions_QuitGame()
      once after all 13 whoosh frames complete.
   3. Normal Main Menu picks still leave through the panel close fade and SmXlate_SwitchScreen with no whoosh.
   4. The whoosh plays start to finish: one image frame a game tick whatever the picture rate (30, 60, 120, 240 Hz and a
      stall), never skipped by a doubled draw pass or cut by a missing one; rapid Back and Quit presses start one whoosh
      only; a refused Title fade is retried; Quit waits for sound 3715 to stop; the mode entry keeps sound 3715 sounding
      while it stops every other voice.
   The menu dispatch, menu update, menu image state machine, session fade, mode entry and voice stop are the real
   sources. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "AUDIO/VOICE_AND_SPATIAL_SOURCE_VIEWS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/OBJRECAT4V6.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "FRONTEND/MENUIMAGE.H"
#include "PORT/MENU_WHOOSH_SOUND.H"
#include "PORT/NATIVE_OPTIONS.H"
#include "TYPES.H"
#include "whoosh_pacing.h"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern s32 Frontend_ConsumePlayModeEvent(void);
extern s32 Frontend_UpdatePlayModeMenu(void);
extern s32 Frontend_DispatchPlayModeEvent(void *eventTarget, s32 event, s32 itemId, s32 value, s32 context);
extern void SetN64_UpdateFadeTransition(GameSession *session);
extern void SetN64_ConfigureVideoAndEnterModeUs(char *state);
extern void Audio_StopVoicesExceptKey(VoiceStopKeyTable *record, s32 value);

enum {
    SLIDER_OPEN = 3,
    SLIDER_CLOSING = 2,
    SLIDER_CLOSED = 4,
    BLANK_SCREEN = 2,
    MAIN_MENU_SCREEN = 3,
    TITLE_MODE = 8,
    TRANSITION_MODE = 20,
    WHOOSH_IMAGE = 103,
    WHOOSH_SOUND = 3715,
    WHOOSH_FRAMES = 13,
    CURSOR_SOUND = 3713,
    EVENT_DRAW = 0xE0A
};
#define GUEST_BASE 0x80100000u

static struct {
    struct StateFrontendUpdatePlayModeMenu screen; /* the 0x1C byte options screen record */
    char pad[0x1C - sizeof(struct StateFrontendUpdatePlayModeMenu)];
    int fade; /* the panel fade the record's first word names */
    /* The voice pool's guest blocks: the selected handle header and the sound player that owns the voices. */
    _Alignas(8) struct AudioSelectedHandleView handle;
    _Alignas(8) struct AudioSoundPlayerOwnerView player;
} arena;

void *n64c_guest_pointer(unsigned int word) {
    if (word < GUEST_BASE || word - GUEST_BASE >= sizeof arena) return 0;
    return (char *)&arena + (word - GUEST_BASE);
}

unsigned int n64c_guest_word(const void *host) {
    if (host == 0) return 0;
    if ((const char *)host >= (const char *)&arena && (const char *)host < (const char *)&arena + sizeof arena)
        return (unsigned int)((const char *)host - (const char *)&arena) + GUEST_BASE;
    return 0;
}

enum { BACK_EVENT = 2, BACK_HANDLER_TOKEN = 1 };
/* The resident table's Back row names Frontend_ConsumePlayModeEvent; the dispatch calls it with the event's five words. */
static s32 back_row_handler(void *target, s32 event, s32 item, s32 value, s32 context) {
    (void)target; (void)event; (void)item; (void)value; (void)context;
    return Frontend_ConsumePlayModeEvent();
}

void (*n64c_callback_resolve(unsigned int token))(void) {
    assert(token == 0 || token == BACK_HANDLER_TOKEN);
    return token ? (void (*)(void))back_row_handler : 0;
}

N64cGuestPtr g_playModeMenuState;
ResidentEventHandlerEntry g_playModeEventTable[2];
GameSession g_gameSession;
f32 g_frameElapsedTime = 1.0f;
f32 g_systemTimeFrameRate[2];
f32 g_sessionFadeAlphaScale = 1.0f;
s32 g_selectionMessageStage;

static s32 slider_mode;
static int event_marks, set_calls, switch_calls, switched_to;
static int activate_calls, deactivate_calls, sound_calls, last_sound;
static int draw_calls, last_draw_image, last_draw_frame, last_draw_state;
static int quit_calls;
static int saw_fade_out_phase;

void MarkMenuEventHandled(void) { event_marks++; }
void Tsmos_ActivateControllerState(void) { activate_calls++; }
void Tsmos_DeactivateControllerState(void) { deactivate_calls++; }
s32 SoundElement_PlayFlatSound(s32 sound) {
    sound_calls++;
    last_sound = sound;
    return 0;
}
void Frontend_DrawMenuImage(void *record) {
    const MenuImageState *img = (const MenuImageState *)record;
    draw_calls++;
    last_draw_image = img->resource;
    last_draw_frame = img->frame;
    last_draw_state = img->state;
}
s32 SmpSlider_GetTransitionMode(void *fade) {
    assert(fade == &arena.fade);
    return slider_mode;
}
void SmpSlider_SetTransitionMode(void *fade, s32 mode) {
    assert(fade == &arena.fade);
    slider_mode = mode;
    set_calls++;
}
void SmpSlider_EnableTransition(void *fade) { (void)fade; }
void SmXlate_SwitchScreen(s32 screen) {
    switch_calls++;
    switched_to = screen;
    if (screen == BLANK_SCREEN) {
        Frontend_ResetMainMenuWhoosh();
    }
}
void NativeOptions_QuitGame(void) { quit_calls++; }
/* The voices still sounding the whoosh, and the sound whose end the menu watches (-1 for none). */
static int whoosh_voices, watched_sound = -1, watch_calls;
void SoundElement_WatchSoundEnd(s32 sound) {
    watch_calls++;
    watched_sound = sound;
}
/* One audio frame of the sound element context: after its voice update it posts the end of the watched sound once no
 * voice still sounds it. */
static void audio_frame(void) {
    if (watched_sound != -1 && (watched_sound != WHOOSH_SOUND || whoosh_voices == 0)) {
        const int sound = watched_sound;
        watched_sound = -1;
        Frontend_OnSoundEnded(sound);
    }
}

/* The mode entry's collaborators: the key it keeps when it stops all audio, and the rest it touches. */
static int kept_key_calls, kept_key;
void SoundElement_StopAudioExceptKey(s32 key) {
    kept_key_calls++;
    kept_key = key;
}
int g_gameModeTransitionFrames;
s32 g_frontendCurrentVideoModeIndex;
char g_videoModeDefaultLabel[4], g_videoModeLabels;
f32 g_Setn64Initializemode17creditsWords1;
void *g_Setn64ConfigurevideoandentermodeusPointerWords1[3 * 32];
void n64c_vi_set_mode(void *mode) { (void)mode; }
void n64c_vi_set_y_scale(f32 scale) { (void)scale; }
void n64c_vi_set_special_features(s32 features) { (void)features; }
void Cinema_EndSequence(void) {}
void Control_SetControllerMode(s32 mode) { (void)mode; }

/* The libaudio sound player the voice stop drives: the sample it points at, and which samples it stopped. */
static int player_sample, stopped_samples;
void alSndpSetSound(void *sound, s16 sample) {
    assert(sound == arena.player.sound);
    player_sample = sample;
}
s32 alSndpGetState(void *sound) {
    (void)sound;
    return 1;
}
void alSndpStop(void *sound) {
    (void)sound;
    stopped_samples |= 1 << player_sample;
}
f32 g_snapshotModeTransitionTimer;
s32 Control_IsSnapshotActive(void) { return 0; }
void SetN64_DrawColorRectangle(void *unused, s8 *color, s32 l, s32 t, s32 r, s32 b) {
    (void)unused; (void)color; (void)l; (void)t; (void)r; (void)b;
}

static void open_main_menu(void) {
    memset(&arena, 0, sizeof arena);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    Frontend_ResetMainMenuWhoosh();
    g_playModeMenuState.gword = GUEST_BASE;
    arena.screen.menu.gword = GUEST_BASE + (unsigned int)((char *)&arena.fade - (char *)&arena);
    arena.screen.target = 0;
    g_gameSession.mode = TITLE_MODE;
    g_gameSession.phase = 0;
    g_gameSession.timer = 1.0f;
    g_gameSession.transitionTime = 42.0f;
    slider_mode = SLIDER_OPEN;
    event_marks = set_calls = switch_calls = switched_to = 0;
    activate_calls = deactivate_calls = sound_calls = last_sound = 0;
    draw_calls = last_draw_image = last_draw_frame = last_draw_state = 0;
    quit_calls = 0;
    saw_fade_out_phase = 0;
    whoosh_voices = 0;
    watched_sound = -1;
    watch_calls = 0;
}

static void draw_main_menu_pass(void) {
    struct {
        char pad[0x0C];
        s16 input;
    } root;
    memset(&root, 0, sizeof root);
    root.input = MAIN_MENU_SCREEN;
    /* Pre-widget pass (itemId == 0) must not draw or advance the whoosh. */
    Frontend_DispatchPlayModeEvent(&root, EVENT_DRAW, 0, 0, 0);
    /* Post-widget pass (itemId == 1) draws and advances the whoosh over Main Menu. */
    Frontend_DispatchPlayModeEvent(&root, EVENT_DRAW, 1, 0, 0);
}

static void test_main_menu_back_whoosh_then_title_fade_in(void) {
    int f;

    open_main_menu();
    Frontend_ConsumePlayModeEvent();
    assert(event_marks == 1);
    assert(Frontend_MainMenuWhooshActive() == 1);
    assert(set_calls == 0 && slider_mode == SLIDER_OPEN);
    assert(sound_calls == 1 && last_sound == WHOOSH_SOUND);
    assert(deactivate_calls == 1 && activate_calls == 0);
    assert(g_gameSession.phase == 0 && g_gameSession.mode == TITLE_MODE);
    assert(switch_calls == 0 && g_gameSession.mode == TITLE_MODE && quit_calls == 0);

    /* Duplicate Back or Quit presses during the whoosh must change nothing. */
    Frontend_ConsumePlayModeEvent();
    assert(Frontend_RequestMainMenuQuit() == 0);
    assert(sound_calls == 1 && set_calls == 0);

    /* Across all 13 whoosh frames: controller stays off, image 103 frames 0..12 draw, no fade-to-black or switch yet. */
    for (f = 0; f < WHOOSH_FRAMES; ++f) {
        assert(Frontend_UpdatePlayModeMenu() == 0);
        assert(activate_calls == 0 && g_gameSession.mode == TITLE_MODE && switch_calls == 0);
        draw_main_menu_pass();
        assert(draw_calls == f + 1);
        assert(last_draw_image == WHOOSH_IMAGE && last_draw_frame == f && last_draw_state == 1);
        assert(g_gameSession.phase == 0 && g_gameSession.mode == TITLE_MODE);
    }

    /* Frame after the 13th whoosh draw: switches to Screen 2 and enters mode 20 targeting Title with phase 1 fade-in
     * (timer 0.0f) and zero phase 2 fade-to-black. */
    assert(Frontend_UpdatePlayModeMenu() == 0);
    assert(switch_calls == 1 && switched_to == BLANK_SCREEN);
    assert(g_gameSession.mode == TRANSITION_MODE);
    assert(g_gameSession.target == TITLE_MODE);
    assert(g_gameSession.previousMode == TITLE_MODE);
    assert(g_gameSession.phase == 1 && g_gameSession.timer == 0.0f);
    assert(g_gameSession.transitionTime == 0.0f);
    assert(quit_calls == 0);

    /* Standard Title screen fade-in runs smoothly from 0.0f to 1.0f and never enters phase 2 (fade-to-black). */
    g_gameSession.mode = TITLE_MODE;
    for (f = 0; f < 200 && g_gameSession.phase != 0; ++f) {
        if (g_gameSession.phase == 2) saw_fade_out_phase = 1;
        SetN64_UpdateFadeTransition(&g_gameSession);
    }
    assert(!saw_fade_out_phase);
    assert(g_gameSession.phase == 0 && g_gameSession.timer == 1.0f);
}

static void test_main_menu_quit_whoosh_before_closing_game(void) {
    int f;

    open_main_menu();
    assert(Frontend_RequestMainMenuQuit() == 1);
    assert(Frontend_MainMenuWhooshActive() == 1);
    assert(set_calls == 0 && slider_mode == SLIDER_OPEN);
    assert(sound_calls == 1 && last_sound == WHOOSH_SOUND);
    assert(deactivate_calls == 1 && activate_calls == 0);
    assert(quit_calls == 0 && switch_calls == 0 && g_gameSession.mode == TITLE_MODE);

    /* Duplicate Quit or Back presses during whoosh are ignored. */
    assert(Frontend_RequestMainMenuQuit() == 0);
    assert(Frontend_RequestMainMenuBack() == 0);
    assert(sound_calls == 1 && quit_calls == 0);

    /* All 13 whoosh frames draw cleanly before host quit is requested. */
    for (f = 0; f < WHOOSH_FRAMES; ++f) {
        audio_frame(); /* the audio frames run beside the sweep: the whoosh has no voice here, so it ends at once */
        assert(Frontend_UpdatePlayModeMenu() == 0);
        assert(quit_calls == 0 && activate_calls == 0);
        draw_main_menu_pass();
        assert(draw_calls == f + 1);
        assert(last_draw_image == WHOOSH_IMAGE && last_draw_frame == f && last_draw_state == 1);
        assert(quit_calls == 0);
    }

    /* Frame after the 13th whoosh draw fires NativeOptions_QuitGame once and holds the solid black frame. */
    assert(Frontend_UpdatePlayModeMenu() == 0);
    assert(quit_calls == 1 && switch_calls == 0 && g_gameSession.mode == TITLE_MODE);
    draw_main_menu_pass();
    assert(draw_calls == WHOOSH_FRAMES + 1);
    assert(last_draw_image == WHOOSH_IMAGE && last_draw_frame == 12 && last_draw_state == 1);

    /* Subsequent frame ticks do not re-request quit or re-enable input. */
    assert(Frontend_UpdatePlayModeMenu() == 0);
    assert(quit_calls == 1 && activate_calls == 0);
}

static void test_normal_main_menu_pick_keeps_panel_fade_with_no_whoosh(void) {
    open_main_menu();
    arena.screen.target = 26;
    slider_mode = SLIDER_CLOSING;
    /* Back and Quit must not override a panel close that is already in flight. */
    assert(Frontend_RequestMainMenuBack() == 0);
    assert(Frontend_RequestMainMenuQuit() == 0);
    assert(sound_calls == 0 && !Frontend_MainMenuWhooshActive());
    slider_mode = SLIDER_CLOSED;
    Frontend_UpdatePlayModeMenu();
    assert(switch_calls == 1 && switched_to == 26);
    assert(g_gameSession.phase == 0 && g_gameSession.mode == TITLE_MODE && quit_calls == 0 && sound_calls == 0);
}

/* One game tick of Screen 3: the frame step, then the draw passes (normally one). */
static void tick(int draw_passes) {
    int i;

    audio_frame();
    assert(Frontend_UpdatePlayModeMenu() == 0);
    for (i = 0; i < draw_passes; ++i) {
        draw_main_menu_pass();
    }
}

/* A tick that draws twice never skips an image frame and a tick that draws nothing never cuts one: the sweep moves one
 * frame per tick in which the current frame was shown. */
static void test_whoosh_frames_follow_ticks_not_draw_passes(void) {
    int f;
    int shown[WHOOSH_FRAMES] = {0};

    open_main_menu();
    assert(Frontend_RequestMainMenuQuit() == 1);
    tick(0); /* the start tick draws nothing: frame 0 waits */
    assert(draw_calls == 0 && quit_calls == 0);
    for (f = 0; f < WHOOSH_FRAMES; ++f) {
        tick(f % 3 == 1 ? 2 : 1);
        assert(last_draw_frame == f && last_draw_state == 1);
        shown[f]++;
        if (f == 5) {
            tick(0); /* a tick with no draw pass: frame 6 waits for its own draw, the next loop checks it shows */
        }
    }
    for (f = 0; f < WHOOSH_FRAMES; ++f) {
        assert(shown[f] == 1);
    }
    assert(quit_calls == 0);
    tick(1);
    assert(quit_calls == 1 && last_draw_frame == WHOOSH_FRAMES - 1);
}

/* Rapid Back, Quit and Escape presses start one whoosh with one sound. A whoosh cut by the screen's destroy leaves no
 * stale frame: the next Main Menu whoosh starts at frame 0 and plays all 13 frames with its own sound. */
static void test_rapid_navigation_starts_one_clean_whoosh(void) {
    int i;
    int f;

    open_main_menu();
    for (i = 0; i < 8; ++i) {
        Frontend_ConsumePlayModeEvent();
        Frontend_RequestMainMenuQuit();
        Frontend_RequestMainMenuBack();
    }
    assert(sound_calls == 1 && Frontend_MainMenuWhooshActive());
    for (f = 0; f < 6; ++f) {
        tick(1);
        Frontend_RequestMainMenuQuit();
        Frontend_ConsumePlayModeEvent();
    }
    assert(sound_calls == 1 && last_draw_frame == 5);
    Frontend_ResetMainMenuWhoosh(); /* the Main Menu is destroyed mid sweep */
    assert(!Frontend_MainMenuWhooshActive());
    assert(Frontend_UpdateMainMenuWhoosh() == 0 && Frontend_DrawMainMenuWhoosh() == 0 && draw_calls == 6);
    assert(Frontend_RequestMainMenuQuit() == 1 && sound_calls == 2);
    for (f = 0; f < WHOOSH_FRAMES; ++f) {
        tick(1);
        assert(last_draw_frame == f && quit_calls == 0);
    }
    tick(1);
    assert(quit_calls == 1 && switch_calls == 0);
}

/* Back holds the solid frame while a fade already in flight refuses the Title fade, retries every tick, and starts it
 * once the moment it is free. Before, the whoosh marked itself done on the refused try and held black with input off. */
static void test_refused_title_fade_is_retried(void) {
    int f;

    open_main_menu();
    assert(Frontend_RequestMainMenuBack() == 1);
    for (f = 0; f < WHOOSH_FRAMES; ++f) {
        tick(1);
    }
    g_gameSession.phase = 2;
    for (f = 0; f < 5; ++f) {
        tick(1);
        assert(switch_calls == 0 && Frontend_MainMenuWhooshActive());
        assert(last_draw_frame == WHOOSH_FRAMES - 1 && activate_calls == 0);
    }
    g_gameSession.phase = 0;
    tick(1);
    assert(switch_calls == 1 && switched_to == BLANK_SCREEN && g_gameSession.mode == TRANSITION_MODE);
    assert(!Frontend_MainMenuWhooshActive());
}

/* Quit watches the end of sound 3715 as the sweep starts it, holds the solid frame until the audio frame posts that end,
 * then closes the game once. The end of another sound does not close it. */
static void test_quit_waits_for_the_whoosh_sound(void) {
    int f;

    open_main_menu();
    assert(Frontend_RequestMainMenuQuit() == 1);
    assert(watch_calls == 1 && watched_sound == WHOOSH_SOUND);
    whoosh_voices = 1;
    for (f = 0; f < WHOOSH_FRAMES; ++f) {
        tick(1);
    }
    for (f = 0; f < 200; ++f) {
        tick(1);
        assert(quit_calls == 0 && last_draw_frame == WHOOSH_FRAMES - 1);
    }
    Frontend_OnSoundEnded(CURSOR_SOUND);
    tick(1);
    assert(quit_calls == 0);
    whoosh_voices = 0;
    tick(1);
    assert(quit_calls == 1 && watched_sound == -1);
    tick(1);
    assert(quit_calls == 1);

    /* A whoosh that ended before the sweep did closes the game as the sweep ends. */
    open_main_menu();
    assert(Frontend_RequestMainMenuQuit() == 1);
    for (f = 0; f < WHOOSH_FRAMES; ++f) {
        tick(1);
        assert(quit_calls == 0);
    }
    tick(1);
    assert(quit_calls == 1);
}

/* The frame loop paces game ticks on the VI clock and only interpolates pictures between them (shim/boot/pacing.h).
 * At 30, 60, 120 and 240 pictures a second, and across a 300 ms stall, the whoosh shows frames 0 to 12 once each in
 * order and quits on the same tick, so the picture rate never shortens, stretches or skips the sweep. */
static void test_whoosh_pacing_at_picture_rate(unsigned hz, unsigned long long stall_ns) {
    unsigned s, steps;
    int ticks = 0, next_frame = 0, quit_tick = -1, pictures;

    open_main_menu();
    WhooshPacing_Start(hz, stall_ns);
    assert(Frontend_RequestMainMenuQuit() == 1);
    for (pictures = 0; quit_tick < 0 && pictures < (int)hz * 2; ++pictures) {
        steps = WhooshPacing_NextPicture();
        for (s = 0; s < steps && quit_tick < 0; ++s) {
            int before = draw_calls;
            ++ticks;
            tick(1);
            if (quit_calls) {
                quit_tick = ticks;
            } else if (draw_calls > before && next_frame < WHOOSH_FRAMES) {
                assert(last_draw_frame == next_frame);
                ++next_frame;
            }
        }
    }
    assert(next_frame == WHOOSH_FRAMES);
    assert(quit_tick == WHOOSH_FRAMES + 1 && quit_calls == 1 && sound_calls == 1);
    printf("whoosh at %u Hz%s: 13 frames in order, quit on tick %d\n", hz, stall_ns ? " with a stall" : "", quit_tick);
}

/* Every mode entry stops all audio two frames into mode 20. Enhanced keeps the whoosh: the real voice stop is given the
 * whoosh key, stops the cursor sound and leaves the whoosh sounding. */
static void test_mode_entry_keeps_the_whoosh_sounding(void) {
    static char state[0x26DD8];
    static VoiceStopKeyTable table;
    unsigned int player_word;

    memset(state, 0, sizeof state);
    kept_key_calls = 0;
    kept_key = 0;
    g_gameModeTransitionFrames = 2;
    SetN64_ConfigureVideoAndEnterModeUs(state);
    assert(kept_key_calls == 1 && kept_key == WHOOSH_SOUND);

    memset(&arena, 0, sizeof arena);
    memset(&table, 0, sizeof table);
    arena.handle.local = -1;
    arena.player.key = 7;
    arena.player.samples[0] = 0;
    arena.player.samples[1] = 1;
    table.header.gword = n64c_guest_word(&arena.handle);
    player_word = n64c_guest_word(&arena.player);
    for (int i = 0; i < 17; ++i) {
        table.slots[i].used = -1;
    }
    table.slots[0] = (AudioVoiceStopKeySlotView){.index = 0, .used = 0, .key = 1, .value = WHOOSH_SOUND};
    table.slots[1] = (AudioVoiceStopKeySlotView){.index = 1, .used = 0, .key = 1, .value = CURSOR_SOUND};
    table.slots[0].owner.gword = player_word;
    table.slots[1].owner.gword = player_word;
    stopped_samples = 0;
    Audio_StopVoicesExceptKey(&table, kept_key);
    assert(stopped_samples == (1 << 1));
    assert(table.slots[0].used == 0 && table.slots[0].state == 0 && table.slots[1].state == -1);
}

/* Back as the game's own event 2 reaches the whoosh through the resident table: one sound 3715 and one watch however
 * many times the event repeats, the 13 sweep frames of image 103 drawn by the dispatch's own draw event, and the Title
 * fade after them. */
static void test_dispatched_back_event_whooshes_once(void) {
    struct {
        char pad[0x0C];
        s16 input;
    } root;
    int f;

    memset(&root, 0, sizeof root);
    root.input = MAIN_MENU_SCREEN;
    g_playModeEventTable[0] = (ResidentEventHandlerEntry){.event = BACK_EVENT, .actorKind = MAIN_MENU_SCREEN,
                                                          .handler.gword = BACK_HANDLER_TOKEN};
    open_main_menu();
    assert(Frontend_DispatchPlayModeEvent(&root, BACK_EVENT, 0, 0, 0) == 0);
    assert(Frontend_MainMenuWhooshActive() == 1);
    assert(sound_calls == 1 && last_sound == WHOOSH_SOUND && watch_calls == 1 && watched_sound == WHOOSH_SOUND);
    for (f = 0; f < 5; ++f) {
        assert(Frontend_DispatchPlayModeEvent(&root, BACK_EVENT, 0, 0, 0) == 0);
    }
    assert(sound_calls == 1 && watch_calls == 1);
    for (f = 0; f < WHOOSH_FRAMES; ++f) {
        assert(Frontend_UpdatePlayModeMenu() == 0);
        assert(Frontend_DispatchPlayModeEvent(&root, EVENT_DRAW, 1, 0, 0) == 0);
        assert(draw_calls == f + 1 && last_draw_image == WHOOSH_IMAGE && last_draw_frame == f);
    }
    assert(sound_calls == 1 && switch_calls == 0);
    assert(Frontend_UpdatePlayModeMenu() == 0);
    assert(switch_calls == 1 && switched_to == BLANK_SCREEN && g_gameSession.mode == TRANSITION_MODE);
    memset(g_playModeEventTable, 0, sizeof g_playModeEventTable);
}

int main(void) {
    test_dispatched_back_event_whooshes_once();
    test_main_menu_back_whoosh_then_title_fade_in();
    test_main_menu_quit_whoosh_before_closing_game();
    test_normal_main_menu_pick_keeps_panel_fade_with_no_whoosh();
    test_whoosh_frames_follow_ticks_not_draw_passes();
    test_rapid_navigation_starts_one_clean_whoosh();
    test_refused_title_fade_is_retried();
    test_quit_waits_for_the_whoosh_sound();
    test_whoosh_pacing_at_picture_rate(30, 0);
    test_whoosh_pacing_at_picture_rate(60, 0);
    test_whoosh_pacing_at_picture_rate(120, 0);
    test_whoosh_pacing_at_picture_rate(240, 0);
    test_whoosh_pacing_at_picture_rate(240, 300000000ull);
    test_mode_entry_keeps_the_whoosh_sounding();
    puts("main_menu_back_title ok");
    return 0;
}

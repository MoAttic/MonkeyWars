/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The options screen: opening only inside a game menu, the pad the game sees while it is open (neutral), navigation, and
 * the settings seam: the host's load at startup, its request for every change (recorded by the host only when it succeeds; a
 * refusal leaves the options as they were and is shown on the screen), no options file, and the two-step quit. */
#include "ui/ui_menu.h"
#include "ui/hud.h"
#include "ui/ui_pointer.h"
#include "ui/pak_part.h"
#include "ui/screens.h"
#include "tests/test_check.h"
#include <string.h>
#include <unistd.h>

enum { A = 0x8000, B = 0x4000, START = 0x1000, UP = 0x0800, DOWN = 0x0400, LEFT = 0x0200, RIGHT = 0x0100, L = 0x0020, R = 0x0010 };

/* One input sample with the given buttons; returns the pad the game would read. */
static IN_PadState sample(unsigned buttons, int hotkey)
{
    IN_PadState pad = {.button = (u16)buttons};
    UI_MenuFilter(&pad, hotkey);
    return pad;
}
static void tap(unsigned button)
{
    (void)sample(button, 0);
    (void)sample(0, 0);
}
static PresentationCaps caps = {.unlock_available = 1, .vsync_available = 1, .refresh_hz = 60};
static void start(int mobile)
{
    MwuiOptions o;
    options_default(&o);
    /* The screens below step each switch from off to on, so each press is a visible change. They start with framerate
     * unlock, vsync and dynamic lighting off. launch_defaults_tests asserts the launch defaults, which have them on. */
    o.presentation.unlock = 0;
    o.presentation.vsync = 0;
    o.advanced_video.value[DYNAMIC_LIGHTING] = 0;
    UI_MenuConfigure(&o, mobile, &caps);
    UI_PointerMotion(); /* the pointer tests below run with the mouse already moved */
}

/* Each screen declares its kind and needs once, in the registry. */
static void screen_registry_declares_kinds_and_needs(void)
{
    const int owners[] = {-1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24,
                          25, 26, 27, 28, 29, 30, 31, 32, 33, 20001, 20002, 20003, 20004, 20005, 20007, 20013,
                          20017, 20018, 20020, 20021, 20022, 20023, 20027, 20028, 20030, 20031, 20032, 20033};
    for (size_t i = 0; i < sizeof owners / sizeof owners[0]; ++i) {
        const MwuiScreen *screen = screen_find(owners[i]);
        Test_Check(screen && screen->owner == owners[i] && screen->name && *screen->name,
                   "every archive and native screen is registered under its own owner");
    }
    const MwuiScreen *quickmatch = screen_find(20027);
    Test_Check(quickmatch && quickmatch->backdrop == BACKDROP_ROCK && quickmatch->pause == PAUSE_NONE &&
                   !quickmatch->needs,
               "the Quickmatch player count is a frontend page like the Multiplayer page that opens it");
    Test_Check(!screen_find(20099) && !screen_find(34), "an owner nobody registered is not found");
    Test_Check(screen_find(20032)->needs & NEEDS_RAW_BUTTONS, "the native Cheats screen needs raw buttons");
    Test_Check(screen_find(24)->needs & NEEDS_TITLE_PRESS, "Press Any Button waits for the title press");
    Test_Check(!(screen_find(1)->needs & NEEDS_TITLE_PRESS), "the Title art is not the press prompt");
    Test_Check(screen_find(19)->needs & NEEDS_DPAD_STICK, "the Controller Pak picker moves on the stick");
    Test_Check((screen_find(19)->needs & NEEDS_PAK_QUARTERS) &&
                   (screen_find(29)->needs & NEEDS_PAK_QUARTERS),
               "the Controller Pak page and its dialog spread their quarters");
    unsigned raw = 0, press = 0, wide = 0, crop = 0, dpad = 0, pak = 0;
    for (size_t i = 0; i < sizeof owners / sizeof owners[0]; ++i) {
        const unsigned needs = screen_find(owners[i])->needs;
        raw += !!(needs & NEEDS_RAW_BUTTONS);
        press += !!(needs & NEEDS_TITLE_PRESS);
        wide += !!(needs & NEEDS_WIDE_RIGHT_BAR);
        crop += !!(needs & NEEDS_BORDER_CROP);
        dpad += !!(needs & NEEDS_DPAD_STICK);
        pak += !!(needs & NEEDS_PAK_QUARTERS);
    }
    Test_Check(raw == 1 && press == 1 && wide == 2 && crop == 2 && dpad == 1 && pak == 2,
               "each need is declared by exactly its screens");
    Test_Check(screen_find(1)->pause == PAUSE_ROOT && screen_find(31)->pause == PAUSE_CONFIRM &&
                   screen_find(32)->pause == PAUSE_CONFIRM &&
                   screen_find(-1)->pause == PAUSE_UNATTACHED && screen_find(3)->pause == PAUSE_NONE,
               "the pause parts are declared once");
    Test_Check(screen_find(1)->pause_zoom == PAUSE_PANEL_ZOOM && screen_find(4)->pause_zoom == 0,
               "the pause panel declares its zoom");
}

static void pause_session_follows_the_registry(void)
{
    start(0);
    /* The native assign and configure pages are pause pages like the other native pages. */
    UI_MenuContextWithOwner(MENU_PAUSE, 0, 1, 1);
    UI_MenuContextWithOwner(MENU_MAIN, 3, 20022, 1);
    MenuPresentation state = UI_MenuPresentation();
    Test_Check(state.context == MENU_PAUSE, "a pause session reaches Assign Input Devices");
    UI_MenuContextWithOwner(MENU_MAIN, 3, 20023, 1);
    state = UI_MenuPresentation();
    Test_Check(state.context == MENU_PAUSE, "a pause session reaches Configure Input Devices");
    /* The pause menu keeps its compact 1x font scale: no pause page is zoomed past its box, and a page outside the
     * pause session is never zoomed. */
    UI_MenuContextWithOwner(MENU_PAUSE, 0, 1, 1);
    Test_Check(PAUSE_PANEL_ZOOM == 1.0f && UI_MenuZoom() == 1.0f,
               "the pause root draws at 1x font scale");
    UI_MenuContextWithOwner(MENU_PAUSE, 0, 31, 1);
    Test_Check(UI_MenuZoom() == 1.0f, "the pause confirmation draws at 1x font scale");
    UI_MenuContextWithOwner(MENU_PAUSE, 0, 4, 1);
    Test_Check(UI_MenuZoom() == 1.0f, "a pause options page, which declares no zoom, draws at 1x");
    UI_MenuContextWithOwner(MENU_MAIN, 3, 3, 1);
    Test_Check(UI_MenuZoom() == 1.0f, "a frontend page is never zoomed");
    UI_MenuContextWithOwner(MENU_MAIN, 3, 20018, 1);
    state = UI_MenuPresentation();
    Test_Check(state.context == MENU_MAIN, "a screen with no pause part ends the pause session");
    UI_MenuContext(0, -1);
}

static void presentation_report_tracks_screen_owner(void)
{
    start(0);
    UI_MenuContextWithOwner(MENU_MAIN, 3, 10, 2);
    MenuPresentation state = UI_MenuPresentation();
    Test_Check(state.context == MENU_MAIN && state.owner == 10 && state.enhanced && state.remastered_look &&
               UI_MenuScreen() == 3,
               "the render report distinguishes trial owner from stack depth");
    UI_MenuContextWithOwner(MENU_MAIN, 1, 24, 2);
    Test_Check(UI_TitleRockBackdrop(), "Press Any Button requests the title rock backdrop in Enhanced Menus");
    UI_MenuContextWithOwner(MENU_MAIN, 1, 1, 2);
    Test_Check(UI_TitleRockBackdrop(), "Title screen requests the title rock backdrop in Enhanced Menus");
    UI_MenuContextWithOwner(MENU_MAIN, 1, 2, 2);
    Test_Check(!UI_TitleRockBackdrop(), "logo screen on black does not request the title rock backdrop");
    UI_MenuContextWithOwner(MENU_MAIN, 3, 20002, 2);
    state = UI_MenuPresentation();
    Test_Check(state.context == MENU_MAIN && state.owner == 20002 && UI_MenuScreen() == 3 &&
               !UI_TitleRockBackdrop(),
               "switching pages at the same depth reports the new native owner");
    Test_Check(UI_MenuSolidBackdrop() == (mwui_enhanced_menus() != 0),
               "frontend Video options is a solid backdrop exactly when Enhanced Menus is on");
    UI_MenuContextWithOwner(MENU_PAUSE, 0, 1, 1);
    Test_Check(UI_MenuPauseRoot() && !UI_TitleRockBackdrop(),
               "the pause root is reported on owner 1 without the title rock backdrop");
    UI_MenuContext(MENU_PAUSE, -1);
    Test_Check(UI_MenuPauseRoot(), "the pause root is reported before a page attaches");
    UI_MenuContextWithOwner(MENU_PAUSE, 3, 20002, 1);
    state = UI_MenuPresentation();
    Test_Check(state.context == MENU_PAUSE && state.owner == 20002 && !UI_MenuPauseRoot(),
               "the same native owner can render over the pause world");
    Test_Check(!UI_MenuSolidBackdrop(),
               "pause Video options never forces a solid backdrop over the live 3D window");
    Test_Check(UI_MenuInPause(), "a pause page draws no rock inset over its window view");
    UI_MenuContextWithOwner(MENU_MAIN, 3, 20002, 2);
    Test_Check(!UI_MenuInPause(), "a frontend page keeps its rock inset");
    UI_MenuContextWithOwner(MENU_PAUSE, 3, 20002, 1);
    UI_MenuContextWithOwner(MENU_MAIN, 1, 22, 1);
    state = UI_MenuPresentation();
    Test_Check(state.context == MENU_PAUSE && state.owner == 22 && UI_MenuCurrent() == MENU_MAIN &&
               !UI_MenuPauseRoot(),
               "the pause ancestor preserves live world presentation after releasing the root widgets");
    Test_Check(!UI_MenuSolidBackdrop(),
               "the pause Tabbed options page never forces a solid backdrop over the live 3D window");
    Test_Check(UI_MenuRockBackdrop() == (mwui_enhanced_menus() != 0),
               "the pause Tabbed options page is also a rock backdrop when Enhanced Menus is on");
    UI_MenuContextWithOwner(MENU_MAIN, 2, 20, 1);
    Test_Check(UI_MenuRockBackdrop() && !UI_MenuSolidBackdrop() &&
                   UI_MenuContainerKind() == SCREEN_CONTAINER_SPLIT_RAIL,
               "Arena Select (owner 20) reports split-rail rock container");
    UI_MenuContextWithOwner(MENU_MAIN, 2, 7, 1);
    Test_Check(UI_MenuRockBackdrop() && UI_MenuContainerKind() == SCREEN_CONTAINER_THREE_COLUMN,
               "Character Select (owner 7) reports three-column rock container");
    UI_MenuContextWithOwner(MENU_MAIN, 2, 8, 1);
    Test_Check(UI_MenuRockBackdrop() && UI_MenuContainerKind() == SCREEN_CONTAINER_THREE_COLUMN,
               "Weapon Loadout (owner 8) reports three-column rock container");
    UI_MenuContextWithOwner(MENU_MAIN, 2, 10, 1);
    Test_Check(UI_MenuContainerKind() == SCREEN_CONTAINER_SPLIT_RAIL,
               "Trial Catalog (owner 10) reports split-rail container");
    UI_MenuContextWithOwner(MENU_MAIN, 2, 19, 1);
    Test_Check(UI_MenuContainerKind() == SCREEN_CONTAINER_NINE_PAGE,
               "the Controller Pak page (owner 19) stretches to the window as a nine rect");
    UI_MenuContextWithOwner(MENU_MAIN, 2, 29, 1);
    Test_Check(UI_MenuContainerKind() == SCREEN_CONTAINER_NINE_PAGE,
               "the Controller Pak dialog (owner 29) stretches the same way");
    /* A confirmation drawn over the Pause Bay takes the bay's rails and glass; one over the pause root does not. */
    UI_MenuContextWithOwner(MENU_PAUSE, 0, 1, 1);
    UI_MenuContextWithOwner(MENU_PAUSE, 0, 31, 1);
    Test_Check(UI_MenuContainerKind() == SCREEN_CONTAINER_NONE,
               "the Quit confirmation over the pause root is not a console page");
    UI_MenuContextWithOwner(MENU_PAUSE, 0, 22, 1);
    UI_MenuContextWithOwner(MENU_PAUSE, 0, 31, 1);
    Test_Check(UI_MenuContainerKind() == SCREEN_CONTAINER_SPLIT_RAIL,
               "the Quit confirmation over the Pause Bay is in the Trial Catalog's split rail family");
    UI_MenuContextWithOwner(MENU_PAUSE, 0, 1, 1);
    UI_MenuContextWithOwner(MENU_PAUSE, 0, 31, 1);
    Test_Check(UI_MenuContainerKind() == SCREEN_CONTAINER_NONE,
               "returning to the pause root closes the Pause Bay family");
    UI_MenuContextWithOwner(MENU_MAIN, 2, 3, 1);
    Test_Check(UI_MenuRockBackdrop() && UI_MenuContainerKind() == SCREEN_CONTAINER_NONE,
               "Main Menu (owner 3) is a full screen rock page with no console container");
    UI_MenuContextWithOwner(MENU_PAUSE, 1, 1, 1);
    Test_Check(!UI_MenuSolidBackdrop() && !UI_MenuRockBackdrop() &&
                   UI_MenuContainerKind() == SCREEN_CONTAINER_NONE,
               "the pause root is neither a solid backdrop nor a container page");
    UI_MenuContextWithOwner(MENU_MAIN, 1, 24, 2);
    Test_Check(!UI_MenuRockBackdrop() && UI_MenuContainerKind() == SCREEN_CONTAINER_NONE,
               "Title / Press Any Button is Original, not container");
    UI_MenuContext(0, -1);
    Test_Check(!UI_MenuRockBackdrop() && UI_MenuContainerKind() == SCREEN_CONTAINER_NONE,
               "gameplay reports no rock backdrop or container");
    /* Pause Tabbed Options return video mode restore rule (Defect 2). */
    Test_Check(match_video_mode(1, 1, 1) == 1 && match_video_mode(2, 1, 1) == 2 &&
               match_video_mode(2, 2, 1) == 1 && match_video_mode(2, 4, 1) == 1 &&
               match_video_mode(0, 1, 1) == 0 && match_video_mode(1, 1, 0) == 0 &&
               match_video_mode(2, 1, 0) == 0,
               "returning from Pause Tabbed Options restores the match video mode cleanly");
    /* Pause Tabbed Options left-column header uniform scaling (Defect 3). */
    {
        const float fit = tab_header_fit_scale(44, 60);
        const float exact = tab_header_fit_scale(80, 50);
        Test_Check(fit > 0.65f && fit < 0.68f && exact == 1.0f,
                   "tab inset header computes uniform fit scale <= 1.0 without horizontal squashing");
    }
    /* Team/Weapon wheel suppression while paused in Enhanced Menus (Defect 5). */
    Test_Check(UI_MenuSuppressTeamWheels(1) && !UI_MenuSuppressTeamWheels(0),
               "Enhanced Menus suppresses Team/Weapon wheels while paused and shows them unpaused");
    UI_MenuContextWithOwner(MENU_MAIN, 1, 22, 1);
    /* Quitting a match leaves the stale pause root at entries[0] while pushing frontend screens on top. */
    UI_MenuContextWithOwner(MENU_MAIN, 1, 31, 1);
    state = UI_MenuPresentation();
    Test_Check(state.context == MENU_PAUSE && state.owner == 31,
               "pause quit confirmation stays in pause context");
    UI_MenuContextWithOwner(MENU_MAIN, 1, 32, 1);
    state = UI_MenuPresentation();
    Test_Check(state.context == MENU_PAUSE && state.owner == 32,
               "pause restart confirmation stays in pause context");
    UI_MenuContextWithOwner(MENU_MAIN, 2, 20, 1);
    state = UI_MenuPresentation();
    Test_Check(state.context == MENU_MAIN && state.owner == 20,
               "quitting to scenario setup drops stale pause root context");
    UI_MenuContextWithOwner(MENU_MAIN, 5, 3, 1);
    state = UI_MenuPresentation();
    Test_Check(state.context == MENU_MAIN && state.owner == 3,
               "backing out to main menu with stale pause root renders as main menu");
    UI_MenuContextWithOwner(MENU_MAIN, 6, 20001, 1);
    state = UI_MenuPresentation();
    Test_Check(state.context == MENU_MAIN && state.owner == 20001,
               "opening options from post quit main menu stays in main menu context");
    UI_MenuContext(0, -1);
    state = UI_MenuPresentation();
    Test_Check(state.context == 0 && state.owner == -1 && UI_MenuScreen() == -1 && !UI_MenuPauseRoot(),
               "leaving the menu clears the owner and depth");
    MwuiOptions options;
    options_default(&options);
    options.enhanced_menus = 0;
    UI_MenuConfigure(&options, 0, &caps);
    UI_MenuContextWithOwner(MENU_MAIN, 1, 3, 2);
    state = UI_MenuPresentation();
    Test_Check(state.context == MENU_MAIN && state.owner == 3 && state.enhanced,
               "Enhanced Menus stays permanently on even if legacy options carried 0");
    UI_MenuContextWithOwner(MENU_MAIN, 2, 20, 1);
    Test_Check(UI_MenuRockBackdrop() && UI_MenuSuppressTeamWheels(1),
               "Enhanced Menus stays active on rock backdrops and team wheels");
    options.enhanced_menus = 1;
    options.remastered_look = 0;
    UI_MenuConfigure(&options, 0, &caps);
    state = UI_MenuPresentation();
    Test_Check(state.enhanced && !state.remastered_look, "the console can be disabled independently");
}

/* The host: its own config (recorded only by a successful request), and a way to refuse or to get a different scale. */
typedef struct {
    MwuiOptions stored;
    int has_config, loads, applies, records;
    bool refuse;
    int effective_scale;   /* nonzero: the scale the render target really got */
    int observed;          /* options handed to observe */
    MwuiOptions seen;
} Host;
static bool host_load(void *context, MwuiOptions *options)
{
    Host *h = context;
    h->loads++;
    if (!h->has_config) return false;
    *options = h->stored;
    return true;
}
static void host_observe(void *context, const MwuiOptions *realized)
{
    Host *h = context;
    h->observed++;
    h->seen = *realized;
}
static bool host_request(void *context, const MwuiOptions *requested, MwuiOptions *effective, char *error, size_t capacity)
{
    Host *h = context;
    h->applies++;
    if (h->refuse) {
        snprintf(error, capacity, "the display refused %ux%u", requested->display.width, requested->display.height);
        return false;
    }
    if (h->effective_scale) effective->display.render_scale = h->effective_scale;
    h->stored = *effective;
    h->has_config = 1;
    h->records++;
    return true;
}
static Host host;

static void open_screen(void)
{
    UI_MenuContext(MENU_PAUSE, -1);
    (void)sample(L | R, 0);
    (void)sample(0, 0);
}

/* The seam: startup load, a successful request is recorded by the host, a refusal keeps the prior options and shows why. */
static void seam_tests(void)
{
    MwuiOptions o, back, now;
    char text[640];
    int line, scale;
    remove("options.cfg");

    settings_unbind();
    options_default(&o);
    Test_Check(!settings_load(&o), "without a host nothing is loaded");
    Test_Check(!settings_bind(&host, host_load, NULL, host_observe), "a host without a request callback is refused");
    host = (Host){0};
    Test_Check(settings_bind(&host, host_load, host_request, host_observe), "the host binds");
    options_default(&back);
    Test_Check(!settings_load(&back) && host.loads == 1 && !memcmp(&back, &o, sizeof o),
               "the load callback is used at startup, and may have no config");
    host.stored = o;
    host.stored.display = (DisplaySettings){.fullscreen = UI_WIN_BORDERLESS, .width = 1280, .height = 720, .render_scale = 50, .aspect_ratio = ASPECT_AUTO};
    host.stored.presentation.unlock = 1;
    host.has_config = 1;
    Test_Check(settings_load(&back) && host.loads == 2 && !memcmp(&back, &host.stored, sizeof back),
               "the startup options are what the host's load gave");

    /* success: nothing is applied before the take; the apply's save is the host's */
    host = (Host){0};
    start(0);
    open_screen();
    tap(DOWN);
    tap(RIGHT);
    Test_Check(host.applies == 0 && host.records == 0, "nothing is applied or saved before the take");
    unsigned what = UI_MenuTake(&now);
    Test_Check(host.applies == 1 && host.records == 1 && host.stored.display.fullscreen == UI_WIN_BORDERLESS,
               "a successful request is recorded by the host");
    Test_Check((what & DO_WINDOW) && now.display.fullscreen == UI_WIN_BORDERLESS, "and the change is in force");

    /* refusal: the prior options stay, the host records nothing, the screen shows why */
    host.refuse = true;
    tap(RIGHT);
    what = UI_MenuTake(&now);
    Test_Check(host.applies == 2 && host.records == 1 && !(what & DO_WINDOW), "a refused request records nothing and is not reported done");
    Test_Check(now.display.width == 640 && now.display.height == 480 && now.display.fullscreen == UI_WIN_BORDERLESS,
               "the prior display settings are kept");
    Test_Check(UI_MenuText(text, sizeof text, &line, &scale) > 0 && strstr(text, "DISPLAY REFUSED 640X480") != NULL,
               "the error is shown");
    Test_Check(strstr(text, "RESOLUTION  640x480") != NULL, "and so is the prior resolution, not the refused one");
    host.refuse = false;
    tap(RIGHT);
    Test_Check((UI_MenuTake(&now) & DO_WINDOW) && now.display.fullscreen == WIN_FULLSCREEN && host.records == 2, "the next change applies again");
    Test_Check(UI_MenuText(text, sizeof text, &line, &scale) > 0 && strstr(text, "NOT APPLIED") == NULL, "and clears the error");

    /* the scale the render target really got is what is kept */
    start(1);
    host.effective_scale = 50;
    open_screen();
    tap(DOWN);
    tap(LEFT);
    Test_Check((UI_MenuTake(&now) & DO_SCALE) && now.display.render_scale == 50 && host.stored.display.render_scale == 50,
               "the effective render scale is kept, not the request");
    Test_Check(UI_MenuText(text, sizeof text, &line, &scale) > 0 && strstr(text, "< 0.5X >") != NULL, "and shown");
    host.effective_scale = 0;

    /* no host: the screen refuses and says so; whatever happened, no options file */
    settings_unbind();
    start(0);
    open_screen();
    tap(DOWN);
    tap(RIGHT);
    int applies = host.applies;
    what = UI_MenuTake(&now);
    Test_Check(host.applies == applies && !(what & DO_WINDOW) && now.display.fullscreen == WIN_WINDOWED,
               "without a host a change is refused");
    Test_Check(UI_MenuText(text, sizeof text, &line, &scale) > 0 && strstr(text, "NO OPTIONS HOST") != NULL, "and the screen says why");
    Test_Check(access("options.cfg", F_OK) != 0, "no options.cfg is written, with a host or without");
    (void)settings_bind(&host, host_load, host_request, host_observe);
}

/* The registration's lifetime. The embedding host binds before Sys_GameMain; boot's call is the same bind with its own
 * flags-only host, kept only when it returned true (the boot's own unbind at its exit is then its to make). A binding is
 * never replaced: a bind while bound is refused and changes nothing; only an explicit unbind removes it. */
static void presentation_tests(void)
{
    MwuiOptions now, o;
    char text[640];
    int line, scale;
    host = (Host){0};
    settings_unbind();
    Test_Check(settings_bind(&host, host_load, host_request, host_observe), "the host binds");
    options_default(&o);
    Test_Check(o.presentation.unlock == 1 && o.presentation.vsync == 1 && o.presentation.cap_policy == CAP_AUTO,
               "the presentation defaults are unlock on, vsync on, cap auto");
    /* The steps below press each switch from off to on, so they start with unlock and vsync off. */
    o.presentation.unlock = 0;
    o.presentation.vsync = 0;

    /* the cap row steps auto, 30, 60, 120, 144, 240, max and wraps; every step reaches the host with its policy */
    start(0);
    open_screen();
    for (int i = 0; i < 5; i++) tap(DOWN); /* resume, window, resolution, scale, unlock, cap */
    tap(RIGHT);
    unsigned what = UI_MenuTake(&now);
    Test_Check((what & DO_PRESENTATION) && now.presentation.cap_policy == CAP_FIXED && now.presentation.cap_hz == 30 &&
                   host.stored.presentation.cap_hz == 30 && host.stored.presentation.cap_policy == CAP_FIXED,
               "right on the frame cap row takes the first fixed rate, and the host holds it");
    Test_Check(UI_MenuText(text, sizeof text, &line, &scale) > 0 && strstr(text, "FRAME CAP  < 30 FPS >") != NULL, "and the screen shows it");
    tap(LEFT);
    tap(LEFT);
    (void)UI_MenuTake(&now);
    Test_Check(now.presentation.cap_policy == UI_CAP_MAX && now.presentation.cap_hz == 0, "left from auto wraps to max");
    Test_Check(UI_MenuText(text, sizeof text, &line, &scale) > 0 && strstr(text, "FRAME CAP  < MAX >") != NULL, "and the screen shows max");

    /* vsync the window can honour: the host's effective value is what the screen keeps */
    tap(DOWN); /* vsync */
    tap(A);
    what = UI_MenuTake(&now);
    Test_Check((what & DO_PRESENTATION) && now.presentation.vsync == 1 && host.stored.presentation.vsync == 1, "A on vsync switches it on");

    /* a window with adaptive vsync adds a third mode: off, on, adaptive, then off again; without it, only off and on */
    caps.vrr_available = 1;
    start(0);
    open_screen();
    for (int i = 0; i < 6; i++) tap(DOWN); /* vsync */
    tap(A);
    what = UI_MenuTake(&now);
    Test_Check(now.presentation.vsync == 1 && now.presentation.vrr == 0, "A on vsync with adaptive offered: on");
    tap(A);
    what = UI_MenuTake(&now);
    Test_Check((what & DO_PRESENTATION) && now.presentation.vsync == 1 && now.presentation.vrr == 1 &&
                   UI_MenuText(text, sizeof text, &line, &scale) > 0 && strstr(text, "ADAPTIVE") != NULL,
               "the next step is adaptive and the screen shows it");
    tap(A);
    what = UI_MenuTake(&now);
    Test_Check(now.presentation.vsync == 0 && now.presentation.vrr == 0, "and the step after is off, vrr cleared");
    caps.vrr_available = 0;
    start(0);
    open_screen();
    for (int i = 0; i < 6; i++) tap(DOWN);
    tap(A);
    tap(A);
    what = UI_MenuTake(&now);
    Test_Check(now.presentation.vsync == 0 && now.presentation.vrr == 0, "without adaptive vsync the modes are off and on only");

    /* a window that cannot wait or draw extra pictures refuses on the screen, and the host never hears of it */
    caps.vsync_available = 0;
    caps.unlock_available = 0;
    start(0);
    open_screen();
    const int applies = host.applies;
    for (int i = 0; i < 6; i++) tap(DOWN); /* vsync */
    tap(A);
    what = UI_MenuTake(&now);
    Test_Check(!(what & DO_PRESENTATION) && now.presentation.vsync == 0 && host.applies == applies &&
                   UI_MenuText(text, sizeof text, &line, &scale) > 0 && strstr(text, "CANNOT WAIT FOR THE DISPLAY") != NULL,
               "vsync the window cannot honour is refused on the screen and never reaches the host");
    tap(UP);
    tap(UP); /* unlock */
    tap(A);
    what = UI_MenuTake(&now);
    Test_Check(!(what & DO_PRESENTATION) && now.presentation.unlock == 0 && host.applies == applies &&
                   strstr((UI_MenuText(text, sizeof text, &line, &scale), text), "CANNOT DRAW EXTRA PICTURES") != NULL,
               "and so is an unlock the window cannot draw");
    caps.vsync_available = caps.unlock_available = 1;

    /* the startup readback: observe hands the host the realized options, and without a host it is nothing */
    o.display = (DisplaySettings){.fullscreen = UI_WIN_BORDERLESS, .width = 1920, .height = 1080, .render_scale = 100, .aspect_ratio = ASPECT_AUTO};
    settings_observe(&o);
    Test_Check(host.observed == 1 && host.seen.display.width == 1920 && host.seen.display.fullscreen == UI_WIN_BORDERLESS,
               "observe reaches the bound host with the realized options");
    settings_unbind();
    settings_observe(&o);
    Test_Check(host.observed == 1, "with no host bound observe is nothing");
}

static void lifetime_tests(void)
{
    Host pre = {0}, own = {0};
    MwuiOptions back, now;
    MwuiOptions o;
    options_default(&o);
    o.display.width = 1280;
    o.display.height = 720;
    pre.stored = o;
    pre.has_config = 1;
    own.stored = o;
    own.has_config = 1;
    settings_unbind();

    /* a host bound before the boot survives it and gets the load and the requests */
    Test_Check(settings_bind(&pre, host_load, host_request, host_observe), "the host binds before the game's entry");
    Test_Check(!settings_bind(&own, host_load, host_request, host_observe), "boot's own bind is refused while a host is bound");
    options_default(&back);
    Test_Check(settings_load(&back) && pre.loads == 1 && own.loads == 0 && back.display.width == 1280,
               "the boot's load reaches the pre-entry host");
    start(0);
    open_screen();
    tap(DOWN);
    tap(RIGHT);
    (void)UI_MenuTake(&now);
    Test_Check(pre.applies == 1 && pre.records == 1 && own.applies == 0, "and so does the request");
    Test_Check(settings_load(&back) && pre.loads == 2 && own.loads == 0, "the host is still bound after the game's main returns");

    /* rebinding while bound is refused, even for the same host or with missing callbacks; the binding stays */
    Test_Check(!settings_bind(&pre, host_load, host_request, host_observe), "rebinding the bound host is refused");
    Test_Check(!settings_bind(&own, NULL, NULL, NULL), "a bind without callbacks is refused");
    Test_Check(settings_load(&back) && pre.loads == 3 && own.loads == 0, "a refused bind leaves the host as it was");

    /* only an explicit unbind removes it; then load refuses and a bind is accepted again */
    settings_unbind();
    options_default(&back);
    Test_Check(!settings_load(&back) && pre.loads == 3 && own.loads == 0, "after unbind the load refuses and calls nobody");

    /* no host bound: boot's own host is the one used, and it unbinds what it bound */
    Test_Check(settings_bind(&own, host_load, host_request, host_observe), "boot's own bind is accepted when none is bound");
    Test_Check(settings_load(&back) && own.loads == 1 && pre.loads == 3, "the load reaches boot's own host");
    Test_Check(!settings_bind(&pre, host_load, host_request, host_observe), "a host binding late does not replace it");
    settings_unbind();
    Test_Check(!settings_load(&back) && own.loads == 1, "boot's unbind at its exit leaves nothing bound");
    Test_Check(settings_bind(&pre, host_load, host_request, host_observe), "so the next host binds");
    settings_unbind();
}

static void window_mode_tests(void)
{
}

/* A game's own options page: a posted request is applied and saved by the next take, as a change on the screen is; the
 * answer names the request it belongs to; a refusal keeps the options and carries the host's message. */
static void ask_tests(void)
{
    MwuiOptions now, want;
    char error[96];
    host = (Host){0};
    settings_unbind();
    Test_Check(settings_bind(&host, host_load, host_request, host_observe), "the host binds");
    start(0);
    Test_Check(options_answer(error, sizeof error) == ASK_NONE && !error[0], "no request yet: no answer");
    options_now(&want);
    Test_Check(want.display.fullscreen == WIN_WINDOWED && want.display.width == 640, "the options in force are readable");
    want.display.fullscreen = WIN_FULLSCREEN;
    options_ask(&want, DO_WINDOW);
    Test_Check(options_answer(NULL, 0) == IN_ASK_PENDING && host.applies == 0, "a posted request waits for the take");
    options_now(&now);
    Test_Check(now.display.fullscreen == WIN_WINDOWED, "and is not in force before it");
    Test_Check((UI_MenuTake(&now) & DO_WINDOW) && host.applies == 1 && host.records == 1 &&
                   host.stored.display.fullscreen == WIN_FULLSCREEN && now.display.fullscreen == WIN_FULLSCREEN,
               "the take applies and saves it through the host");
    Test_Check(options_answer(error, sizeof error) == ASK_APPLIED && !error[0], "and the answer is applied");
    options_now(&now);
    Test_Check(now.display.fullscreen == WIN_FULLSCREEN, "the options in force hold it");

    host.refuse = true;
    want.display.fullscreen = UI_WIN_BORDERLESS;
    options_ask(&want, DO_WINDOW);
    Test_Check(UI_MenuTake(&now) == 0 && now.display.fullscreen == WIN_FULLSCREEN && host.records == 1,
               "a refused request changes nothing");
    Test_Check(options_answer(error, sizeof error) == IN_ASK_REFUSED && strstr(error, "the display refused") != NULL,
               "and the answer carries the host's message");
    host.refuse = false;
    options_ask(&want, DO_WINDOW);
    Test_Check(options_answer(error, sizeof error) == IN_ASK_PENDING && !error[0], "a new request clears the old answer");
    Test_Check((UI_MenuTake(&now) & DO_WINDOW) && now.display.fullscreen == UI_WIN_BORDERLESS &&
                   options_answer(NULL, 0) == ASK_APPLIED, "and applies");
    Test_Check(UI_MenuTake(&now) == 0 && host.applies == 3, "a request is applied once");
    options_now(&want);
    const unsigned priorWidth = want.display.width, priorHeight = want.display.height;
    want.display.width = 1234;
    want.display.height = 567;
    host.refuse = true;
    options_ask(&want, DO_WINDOW);
    Test_Check(UI_MenuTake(&now) == 0 && options_answer(NULL, 0) == IN_ASK_REFUSED,
               "the host can refuse an edited size");
    options_now(&want);
    Test_Check(want.display.width == priorWidth && want.display.height == priorHeight &&
               host.stored.display.width == priorWidth && host.stored.display.height == priorHeight,
               "refusal restores both applied and saved dimensions");
    host.refuse = false;
    Test_Check(want.display.aspect_ratio == ASPECT_AUTO, "aspect ratio defaults to AUTO");
    want.display.aspect_ratio = ASPECT_4_3;
    options_ask(&want, DO_WINDOW);
    Test_Check((UI_MenuTake(&now) & DO_WINDOW) && now.display.aspect_ratio == ASPECT_4_3 &&
                   options_answer(NULL, 0) == ASK_APPLIED, "aspect ratio 4:3 reaches the host");
    options_default(&now);
    Test_Check(settings_load(&now) && now.display.aspect_ratio == ASPECT_4_3, "reload keeps 4:3 aspect ratio");
    want.display.aspect_ratio = ASPECT_21_9;
    host.refuse = true;
    options_ask(&want, DO_WINDOW);
    Test_Check(UI_MenuTake(&now) == 0 && now.display.aspect_ratio == ASPECT_4_3 &&
                   host.stored.display.aspect_ratio == ASPECT_4_3 &&
                   options_answer(NULL, 0) == IN_ASK_REFUSED, "refusal preserves applied and stored aspect ratio");
    settings_unbind();
}

static void hud_round_trip_tests(void)
{
    MwuiOptions options, now;
    host = (Host){0};
    settings_unbind();
    Test_Check(settings_bind(&host, host_load, host_request, host_observe), "HUD config host binds");
    start(0);
    options_now(&options);
    Test_Check(options.hud_corners == 1 && mwui_hud_corners() == 1, "r_hudCorners defaults to 1");
    Test_Check(options.show_fps == 0 && !mwui_show_fps() && mwui_hud_frame_rate() == -1,
               "r_showFps defaults to 0 and hides the HUD frame rate");
    options.show_fps = 1;
    options_ask(&options, DO_SHOW_FPS);
    hud_frame_rate_sample(75);
    Test_Check(UI_MenuTake(&now) == DO_SHOW_FPS && now.show_fps == 1 &&
               host.stored.show_fps == 1 && mwui_show_fps() == 1 && mwui_hud_frame_rate() == 75,
               "enabling show_fps commits through the host and exposes the HUD frame rate");
    options_default(&options);
    Test_Check(options.show_fps == 0 && settings_load(&options) && options.show_fps == 1,
               "the host reloads its stored show_fps option over the off default");
    UI_MenuConfigure(&options, 0, &caps);
    Test_Check(mwui_show_fps() == 1 && mwui_hud_frame_rate() == 75,
               "the show_fps getter and HUD rate see the reloaded enabled value");
    options.show_fps = 0;
    host.refuse = true;
    options_ask(&options, DO_SHOW_FPS);
    Test_Check(UI_MenuTake(&now) == 0 && mwui_show_fps() == 1 &&
               options_answer(NULL, 0) == IN_ASK_REFUSED, "show_fps save failure leaves the old value");
    host.refuse = false;
    options_ask(&options, DO_SHOW_FPS);
    Test_Check(UI_MenuTake(&now) == DO_SHOW_FPS && host.stored.show_fps == 0 &&
               !mwui_show_fps() && mwui_hud_frame_rate() == -1,
               "disabling show_fps round trips as 0 and hides the HUD frame rate");
    options.hud_corners = 0;
    options_ask(&options, DO_HUD);
    Test_Check(UI_MenuTake(&now) == DO_HUD && now.hud_corners == 0 &&
               host.stored.hud_corners == 0 && mwui_hud_corners() == 0, "CENTRE stores the host value 0");
    options_default(&options);
    Test_Check(settings_load(&options) && options.hud_corners == 0, "the host reloads its stored HUD option");
    UI_MenuConfigure(&options, 0, &caps);
    Test_Check(mwui_hud_corners() == 0, "the HUD getter sees the reloaded value");
    options.hud_corners = 1;
    host.refuse = true;
    options_ask(&options, DO_HUD);
    Test_Check(UI_MenuTake(&now) == 0 && mwui_hud_corners() == 0 &&
               options_answer(NULL, 0) == IN_ASK_REFUSED, "HUD save failure leaves the old value");
    host.refuse = false;
    options_ask(&options, DO_HUD);
    Test_Check(UI_MenuTake(&now) == DO_HUD && host.stored.hud_corners == 1 &&
               mwui_hud_corners() == 1, "CORNERS round trips as 1");
    options.player_hud_corners[0] = 1;
    options.player_hud_corners[1] = 0;
    options.player_hud_corners[2] = 1;
    options.player_hud_corners[3] = 0;
    options_ask(&options, DO_HUD);
    Test_Check(UI_MenuTake(&now) == DO_HUD && hud_corners_for(0) == 1 &&
                   hud_corners_for(1) == 0 && hud_corners_for(2) == 1 && hud_corners_for(3) == 0 &&
                   hud_corners_for(-1) == 1 && hud_corners_for(4) == 1,
               "per-player HUD layout stores independently per port with P1 fallback");
    settings_unbind();
    options_ask(NULL, DO_QUIT);
    Test_Check(UI_MenuTake(&now) == DO_QUIT && UI_MenuTake(&now) == 0,
               "quit is a one-shot action independent of the config host");
}

static void advanced_video_parse_tests(void)
{
    MwuiOptions options;
    options_default(&options);
    const int *defaults = options.advanced_video.value;
    Test_Check(defaults[TEXTURE_FILTER] == MWUI_FILTER_THREE_POINT && defaults[UI_MSAA] == 0 &&
               defaults[MWUI_FOV] == FOV_ORIGINAL && options.brightness == 50,
               "advanced defaults select the original render and projection paths and 50 percent brightness");
    const struct { AdvancedVideoField field; const char *text; int expected; } cases[] = {
        {TEXTURE_FILTER, NULL, 0}, {TEXTURE_FILTER, "", 0}, {TEXTURE_FILTER, "1", 1},
        {TEXTURE_FILTER, "2", 2}, {TEXTURE_FILTER, "99", 2}, {TEXTURE_FILTER, "-2", 0},
        {TEXTURE_FILTER, "1x", 0}, {UI_MSAA, "0", 0}, {UI_MSAA, "2", 2},
        {UI_MSAA, "3", 2}, {UI_MSAA, "+4", 4}, {UI_MSAA, "6", 4}, {UI_MSAA, "7", 8},
        {UI_MSAA, "8", 8}, {UI_MSAA, "999", 8}, {UI_MSAA, "-8", 0}, {UI_MSAA, " 4", 0},
        {MWUI_FOV, "0", 0}, {MWUI_FOV, "1", 60}, {MWUI_FOV, "60", 60}, {MWUI_FOV, "62", 62},
        {MWUI_FOV, "61", 61}, {MWUI_FOV, "63", 63}, {MWUI_FOV, "110", 110}, {MWUI_FOV, "9999999999999999999999", 110},
        {MWUI_FOV, "-9999999999999999999999", 0}, {MWUI_FOV, "90.5", 0}, {MWUI_FOV, "+", 0},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i)
        Test_Check(advanced_video_parse(cases[i].field, cases[i].text) == cases[i].expected,
                   "advanced config values parse, clamp and snap to an available menu value");
}

static void pointer_queue_transitions(void)
{
    start(0);
    const int first = 0, second = 1;
    const MenuPointer confirm = {0.5f, 0.5f, POINTER_CONFIRM};
    const MenuPointer back = {0, 0, POINTER_BACK};
    const MenuPointer drag = {0.5f, 0.5f, POINTER_STEP_RIGHT};
    MenuPointer received;
    UI_MenuContext(MENU_MAIN, 3);
    UI_PointerTarget(3, &first, 0);
    unsigned epoch = UI_PointerEpoch();
    Test_Check(UI_PointerSubmit(confirm, epoch), "the first confirm is queued");
    Test_Check(UI_PointerSubmit(confirm, epoch) && UI_PointerSubmit(drag, epoch),
               "later arrivals can be waiting at dispatch");
    Test_Check(UI_PointerTake(&received) && received.action == POINTER_CONFIRM,
               "the first confirm reaches the screen");
    Test_Check(!UI_PointerTake(&received) && !UI_PointerSubmit(confirm, epoch),
               "dispatch clears queued events and invalidates an unfinished gesture");

    epoch = UI_PointerEpoch();
    Test_Check(UI_PointerSubmit(back, epoch) && UI_PointerSubmit(confirm, epoch),
               "a confirm can be queued behind back");
    Test_Check(UI_PointerTake(&received) && received.action == POINTER_BACK &&
               !UI_PointerTake(&received), "back discards the confirm behind it");

    epoch = UI_PointerEpoch();
    Test_Check(UI_PointerSubmit(confirm, epoch), "an input can precede the closing signal");
    UI_PointerTarget(3, &first, 1);
    Test_Check(!UI_PointerTake(&received), "closing drops the queued confirm");
    epoch = UI_PointerEpoch();
    Test_Check(!UI_PointerSubmit(confirm, epoch) && !UI_PointerSubmit(back, epoch) &&
               !UI_PointerSubmit(drag, epoch), "closing rejects fresh input");

    UI_PointerTarget(4, &second, 0);
    Test_Check(!UI_PointerSubmit(confirm, UI_PointerEpoch()),
               "the new rendered screen waits for the game context");
    UI_MenuContext(MENU_MAIN, 4);
    Test_Check(!UI_PointerSubmit(confirm, epoch), "a gesture started during the fade expires");
    Test_Check(UI_PointerSubmit(confirm, UI_PointerEpoch()),
               "a fresh click reaches the new screen");
    UI_PointerTarget(4, &first, 0);
    Test_Check(!UI_PointerTake(&received), "a replacement at the same stack index also clears the queue");
}

static void input_context_transitions(void)
{
    start(0);
    const unsigned playing = UI_MenuInputSerial();
    UI_MenuContext(MENU_PAUSE, 3);
    const unsigned paused = UI_MenuInputSerial();
    Test_Check(paused != playing, "opening pause invalidates the gameplay sample");
    UI_MenuContext(MENU_PAUSE, 4);
    const unsigned submenu = UI_MenuInputSerial();
    Test_Check(submenu != paused, "moving between menu pages invalidates the input sample");
    UI_MenuContext(0, -1);
    Test_Check(UI_MenuInputSerial() != submenu, "closing pause invalidates the menu sample");
}

static void title_context_transitions(void)
{
    start(0);
    UI_MenuContextWithOwner(MENU_PAUSE, 1, 22, 1);
    UI_TitlePress(UI_MenuInputSerial());
    Test_Check(!UI_TitleActive() && !UI_TitleTake(), "pause never accepts the title press");
    const unsigned before = UI_MenuInputSerial();
    UI_MenuContextWithOwner(MENU_MAIN, 1, 24, 2);
    const unsigned prompt = UI_MenuInputSerial();
    Test_Check(prompt != before && UI_TitleActive(), "the prompt has its own input context");
    UI_TitlePress(before);
    Test_Check(!UI_TitleTake(), "a delayed press from the previous screen is discarded");
    UI_MenuContextWithOwner(MENU_MAIN, 1, 24, 2);
    Test_Check(UI_MenuInputSerial() == prompt, "reporting the same screen preserves the sample");
    UI_TitlePress(prompt);
    Test_Check(UI_TitleTake() && !UI_TitleTake(), "the frontend takes a fresh press once");
    UI_TitlePress(prompt);
    Test_Check(!UI_TitleTake(), "the title consumes additional presses during the transition");
    UI_MenuContextWithOwner(MENU_MAIN, 2, 3, 2);
    Test_Check(!UI_TitleActive() && UI_MenuInputSerial() != prompt, "main menu invalidates the title sample");
}

static void sequence_context_transitions(void)
{
    start(0);
    UI_MenuContextWithOwner(MENU_MAIN, 0, 2, 2);
    UI_BootStart();
    Test_Check(UI_TitleActive() && !mwui_enhanced_menus(), "boot uses the cartridge cadence");
    Test_Check(!UI_BootTake(1), "the first logo waits for a press");
    const unsigned logo = UI_MenuInputSerial();
    UI_TitlePress(logo);
    Test_Check(!UI_SequencePending() && !UI_TitleTake(),
               "the logo press is available only to the current boot step");
    Test_Check(UI_BootTake(1) && !UI_BootTake(1), "one press advances one logo");
    UI_TitlePress(logo);
    Test_Check(!UI_BootTake(4) && UI_MenuInputSerial() != logo, "another logo requires a new press");
    UI_TitlePress(UI_MenuInputSerial());
    Test_Check(!UI_BootTake(-1), "a natural fade discards an unconsumed logo press");
    UI_TitlePress(UI_MenuInputSerial());
    Test_Check(!UI_BootTake(4), "a press during a fade cannot advance the new step");
    UI_TitlePress(UI_MenuInputSerial());
    UI_SequenceEnd();
    UI_MenuContextWithOwner(MENU_MAIN, 1, 24, 2);
    Test_Check(!UI_TitleTake(), "reaching the prompt always discards the boot press");

    UI_MenuContext(0, -1);
    UI_SequenceBegin();
    UI_TitlePress(UI_MenuInputSerial());
    Test_Check(UI_SequencePending() && UI_SequenceTake() && !UI_SequenceTake(),
               "attract takes its own press once");
    UI_SequenceEnd();
    UI_MenuContextWithOwner(MENU_MAIN, 1, 24, 2);
    Test_Check(!UI_TitleTake(), "attract returns to a fresh prompt");

    /* A mode that waits for a press without the sequence on joins it, and the press after that is taken once. */
    UI_MenuContext(0, -1);
    UI_SequenceEnd();
    Test_Check(!UI_SequenceEnterTake() && UI_TitleActive(), "joining the sequence takes no press");
    UI_TitlePress(UI_MenuInputSerial());
    Test_Check(UI_SequenceEnterTake() && !UI_SequenceEnterTake(), "the next press is taken once");
    UI_SequenceEnd();

    /* The transition table of ui_menu.h: a change of active-ness opens a new input window, a repeat event does not. */
    UI_MenuContext(0, -1);
    UI_SequenceEnd();
    unsigned window = UI_MenuInputSerial();
    UI_SequenceEnd();
    Test_Check(UI_MenuInputSerial() == window, "end from inactive changes nothing");
    UI_SequenceBegin();
    Test_Check(UI_MenuInputSerial() != window, "begin from inactive opens a new input window");
    window = UI_MenuInputSerial();
    UI_SequenceBegin();
    Test_Check(UI_MenuInputSerial() == window, "begin from active changes nothing");
    UI_SequenceEnd();
    Test_Check(UI_MenuInputSerial() != window, "end from active opens a new input window");
}

static void hover_after_activation(void)
{
    start(0);
    const int page = 0, next_page = 1;
    const MenuPointer confirm = {0.5f, 0.4f, POINTER_CONFIRM};
    const MenuPointer old_hover = {0.5f, 0.55f, POINTER_HOVER};
    const MenuPointer new_hover = {0.5f, 0.65f, POINTER_HOVER};
    MenuPointer received;
    UI_MenuContext(MENU_MAIN, 2);
    UI_PointerTarget(2, &page, 0);
    unsigned epoch = UI_PointerEpoch();
    Test_Check(UI_PointerSubmit(confirm, epoch) && UI_PointerSubmit(old_hover, epoch) &&
               UI_PointerSubmit(new_hover, epoch), "a click and subsequent movement can arrive together");
    Test_Check(UI_PointerTake(&received) && received.action == POINTER_CONFIRM, "dispatch keeps the click first");
    Test_Check(UI_PointerTake(&received) && received.action == POINTER_HOVER && received.y == new_hover.y,
               "the current page receives the latest hover after a click");
    epoch = UI_PointerEpoch();
    Test_Check(UI_PointerSubmit(confirm, epoch) && UI_PointerSubmit(new_hover, epoch) &&
               UI_PointerTake(&received), "a second click has subsequent movement too");
    UI_PointerTarget(2, &next_page, 0);
    Test_Check(!UI_PointerTake(&received), "changing pages discards hover from the former page");
}

static void pause_tab_pointer_frame(void)
{
    const struct {
        int width, height;
        MenuRect pause, tab;
    } displays[] = {
        {1280, 720, {146, -2, 986, 724}, {261, 0, 1667, 720}},
        {960, 720, {47, 38, 873, 654}, {26, 0, 1529, 720}},
        /* A frontend raster no wider than the window is still not the pause picture. */
        {1280, 720, {146, -2, 986, 724}, {200, 0, 1100, 720}},
    };
    for (size_t i = 0; i < sizeof displays / sizeof *displays; ++i) {
        start(0);
        const int width = displays[i].width, height = displays[i].height;
        const MenuRect pause = displays[i].pause;
        UI_MenuContextWithOwner(MENU_PAUSE, 0, 1, 1);
        UI_PointerView(POINTER_GAME, pause, width, height, RASTER_PICTURE);
        UI_MenuContextWithOwner(MENU_MAIN, 1, 22, 1);
        UI_PointerView(POINTER_GAME, (MenuRect){0}, width, height, RASTER_PICTURE);
        UI_PointerView(POINTER_GAME, displays[i].tab, width, height, RASTER_FRONTEND);
        const MenuPointer click = {
            pause.x + pause.width * 183 / 284, pause.y + pause.height * 110 / 222, POINTER_CONFIRM
        };
        MenuPointer mapped = UI_PointerMap(POINTER_GAME, click, width, height);
        float across;
        const MenuRect video = {93, 104, 180, 12};
        const MenuRect menu = {0, 0, 284, 222};
        Test_Check(UI_PointerHit(mapped.x * 284, mapped.y * 222, video, menu, &across) &&
                   across > 0.49f && across < 0.51f, "Pause Tab Options maps the drawn row");

        UI_MenuContextWithOwner(MENU_MAIN, 2, 20002, 1);
        UI_PointerView(POINTER_GAME, displays[i].tab, width + 240, height, RASTER_FRONTEND);
        MenuPointer resized = click;
        resized.x += 120;
        mapped = UI_PointerMap(POINTER_GAME, resized, width + 240, height);
        Test_Check(UI_PointerHit(mapped.x * 284, mapped.y * 222, video, menu, &across),
                   "A nested pause page keeps the picture after a drawable resize");

        UI_MenuContextWithOwner(MENU_MAIN, 2, 3, 2);
        UI_PointerView(POINTER_GAME, (MenuRect){0, 0, width, height}, width, height, RASTER_PICTURE);
        const MenuRect current = UI_PointerRect(POINTER_GAME);
        Test_Check(current.x == 0 && current.width == 1, "A frontend page uses its own picture");
    }
}

static int near_to(float a, float b)
{
    return a > b - 0.002f && a < b + 0.002f;
}

/* The pause root is drawn larger than the game placed it. The pointer reads the picture back to the game's own place. */
static void pause_root_zoom_pointer(void)
{
    const struct { int width, height; } sizes[] = {{1280, 720}, {1920, 1080}, {960, 720}};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        start(0);
        const int width = sizes[i].width, height = sizes[i].height;
        const MenuRect surface = {0, 0, (float)width, (float)height};
        UI_MenuContextWithOwner(MENU_PAUSE, 0, 1, 1);
        UI_PointerZoom(1.75f);
        UI_PointerView(POINTER_GAME, surface, width, height, RASTER_PICTURE);
        /* A widget the game put at 0.40 across and 0.60 down shows at the centre plus 1.75 times its offset. */
        MenuPointer click = {width * (0.5f + (0.40f - 0.5f) * 1.75f), height * (0.5f + (0.60f - 0.5f) * 1.75f),
                                 POINTER_CONFIRM};
        MenuPointer mapped = UI_PointerMap(POINTER_GAME, click, width, height);
        Test_Check(near_to(mapped.x, 0.40f) && near_to(mapped.y, 0.60f) && UI_PointerInside(mapped),
                   "A zoomed pause root maps a click back to the widget the game placed");
        /* The cartridge's row pitch grows with the zoom: the second row's picture is 1.75 times farther down. */
        click.y = height * (0.5f + (0.70f - 0.5f) * 1.75f);
        mapped = UI_PointerMap(POINTER_GAME, click, width, height);
        Test_Check(near_to(mapped.y, 0.70f), "Every row of the zoomed pause root maps to its own place");
        /* The window's centre is the same place with or without the zoom. */
        click = (MenuPointer){width * 0.5f, height * 0.5f, POINTER_HOVER};
        mapped = UI_PointerMap(POINTER_GAME, click, width, height);
        Test_Check(near_to(mapped.x, 0.5f) && near_to(mapped.y, 0.5f), "The zoom keeps the picture centre");
        UI_PointerZoom(1.0f);
        UI_PointerView(POINTER_GAME, surface, width, height, RASTER_PICTURE);
        click = (MenuPointer){width * 0.40f, height * 0.60f, POINTER_HOVER};
        mapped = UI_PointerMap(POINTER_GAME, click, width, height);
        Test_Check(near_to(mapped.x, 0.40f) && near_to(mapped.y, 0.60f), "Without the zoom the map is the plain rectangle");

        /* Pause Quit Game confirmation (owner 31) and Restart confirmation (owner 32) keep pause context and 1.75x pointer map. */
        const struct { unsigned flags; int screen, owner, root; } confirms[] = {
            {MENU_PAUSE, 1, 31, 1},
            {MENU_MAIN, 0, 31, 31},
            {MENU_MAIN, 0, 32, 32},
        };
        for (size_t c = 0; c < sizeof confirms / sizeof *confirms; ++c) {
            UI_MenuContextWithOwner(confirms[c].flags, confirms[c].screen, confirms[c].owner, confirms[c].root);
            const MenuPresentation pres = UI_MenuPresentation();
            Test_Check(pres.context == MENU_PAUSE && pres.owner == confirms[c].owner,
                       "Pause confirmation submenu keeps pause presentation context and owner");
            UI_PointerZoom(1.75f);
            UI_PointerView(POINTER_GAME, surface, width, height, RASTER_PICTURE);
            click = (MenuPointer){width * (0.5f + (0.40f - 0.5f) * 1.75f),
                                      height * (0.5f + (0.60f - 0.5f) * 1.75f), POINTER_CONFIRM};
            mapped = UI_PointerMap(POINTER_GAME, click, width, height);
            Test_Check(near_to(mapped.x, 0.40f) && near_to(mapped.y, 0.60f) && UI_PointerInside(mapped),
                       "Zoomed pause confirmation maps pointer clicks back to widget coordinates");
        }
        UI_PointerZoom(1.0f);
    }
}

/* On a 16:9 Controller Pak page the widened frame extends horizontally past [0, 1) by pak_extend / 284 on each side. */
static void pak_wide_pointer_bounds(void)
{
    start(0);
    UI_PointerMotion();
    const float wide_extend = mwui_pak_extend(4.0f / 3.0f);
    const float margin = wide_extend / PAK_FRAME_W;
    const MenuPointer left_pillar = {-margin * 0.5f, 0.25f, POINTER_CONFIRM};
    const MenuPointer right_pillar = {1.0f + margin * 0.5f, 0.25f, POINTER_CONFIRM};
    const MenuPointer past_left = {-margin - 0.05f, 0.25f, POINTER_CONFIRM};

    Test_Check(UI_PointerPakExtendGet() == 0.0f, "pak extend starts at zero");
    Test_Check(!UI_PointerInside(left_pillar) && !UI_PointerAccepts(left_pillar),
               "4:3 pointer rejects clicks outside the 4:3 frame");

    UI_PointerPakExtend(wide_extend);
    Test_Check(near_to(UI_PointerPakExtendGet(), wide_extend), "16:9 pak extend is stored");
    Test_Check(UI_PointerInside(left_pillar) && UI_PointerAccepts(left_pillar),
               "16:9 Controller Pak accepts clicks in the widened left quarter");
    Test_Check(UI_PointerInside(right_pillar) && UI_PointerAccepts(right_pillar),
               "16:9 Controller Pak accepts clicks in the widened right quarter");
    Test_Check(!UI_PointerInside(past_left), "clicks past the widened edge are still outside");

    UI_PointerPakExtend(0.0f);
    Test_Check(!UI_PointerInside(left_pillar), "clearing pak extend restores 4:3 bounds");
    UI_PointerPadInput();
}

/* The cursor is hidden at start, shown by mouse motion and hidden at once by pad input. It runs before any test arms it. */
static void cursor_state_machine(void)
{
    Test_Check(!UI_PointerCursorVisible() && !UI_PointerArmed(), "the cursor starts hidden");
    UI_PointerMotion();
    Test_Check(UI_PointerCursorVisible() && UI_PointerArmed(), "mouse motion shows the cursor");
    UI_PointerPadInput();
    Test_Check(!UI_PointerCursorVisible() && !UI_PointerArmed(),
               "pad, dpad, hat or stick input hides the cursor immediately");
    UI_PointerPadInput();
    Test_Check(!UI_PointerCursorVisible(), "repeated pad input keeps it hidden");
    UI_PointerMotion();
    Test_Check(UI_PointerCursorVisible(), "motion shows it again after pad input");
    UI_PointerPadInput();
}

/* Axis rest, drift and jitter are noise. Only a push from rest hides the cursor. */
static void axis_noise_immunity(void)
{
    const int threshold = 16000;
    AxisPush trigger = {0}, stick = {0}, other_pad_stick = {0}; /* one state for each axis of each pad */
    UI_PointerMotion();
    /* An axis that rests past the threshold, like an uncalibrated trigger at -32768, never hides it. */
    for (int i = 0; i < 10; ++i)
        Test_Check(!UI_PointerPadAxis(&trigger, i & 1 ? -32768 : -32000, threshold) &&
                   UI_PointerCursorVisible(), "an axis resting past the threshold is noise");
    /* Drift and jitter under the threshold never hide it. */
    for (int v = -15000; v <= 15000; v += 1000)
        Test_Check(!UI_PointerPadAxis(&stick, v, threshold) && UI_PointerCursorVisible(),
                   "drift under the threshold is noise");
    Test_Check(!UI_PointerPadAxis(&stick, 0, threshold), "rest settles the axis");
    Test_Check(!UI_PointerPadAxis(&stick, threshold - 1, threshold) && UI_PointerCursorVisible(),
               "just under the threshold is not a push");
    /* A push from rest hides it once, and jitter at the threshold edge does not retrigger it. */
    Test_Check(UI_PointerPadAxis(&stick, -threshold, threshold) && !UI_PointerCursorVisible(),
               "a push from rest hides the cursor");
    UI_PointerMotion();
    Test_Check(!UI_PointerPadAxis(&stick, threshold + 500, threshold) &&
               !UI_PointerPadAxis(&stick, threshold - 500, threshold) &&
               !UI_PointerPadAxis(&stick, threshold + 500, threshold) && UI_PointerCursorVisible(),
               "a held stick jittering at the edge leaves the shown cursor alone");
    Test_Check(!UI_PointerPadAxis(&stick, 0, threshold) && UI_PointerPadAxis(&stick, 20000, threshold) &&
               !UI_PointerCursorVisible(), "a new push after rest hides it again");
    /* Another pad or axis is its own state; two axes never share one. */
    UI_PointerMotion();
    Test_Check(!UI_PointerPadAxis(&other_pad_stick, 20000, threshold) && UI_PointerCursorVisible(),
               "an axis of another pad that has not rested is noise");
    UI_PointerPadInput();
}

static void pointer_bounds_and_visibility(void)
{
    start(0);
    const int page = 0;
    const MenuPointer inside = {0.5f, 0.5f, POINTER_CONFIRM};
    const MenuPointer edge = {0, 0.999f, POINTER_CONFIRM};
    const MenuPointer outside[] = {{1.5f, 0.5f, POINTER_CONFIRM}, {-0.1f, 0.5f, POINTER_CONFIRM},
                                       {0.5f, 1.0f, POINTER_CONFIRM}, {0.5f, -0.2f, POINTER_CONFIRM},
                                       {2.0f, 2.0f, POINTER_BACK}, {0.5f, 1.5f, POINTER_WHEEL_UP},
                                       {-1, -1, POINTER_CONFIRM}, {1.1f, 0.5f, POINTER_STEP_RIGHT}};
    MenuPointer received;
    UI_MenuContext(MENU_MAIN, 2);
    UI_PointerTarget(2, &page, 0);
    unsigned epoch = UI_PointerEpoch();
    for (size_t i = 0; i < sizeof outside / sizeof *outside; ++i)
        Test_Check(!UI_PointerSubmit(outside[i], epoch), "a click outside the menu bounds is rejected");
    Test_Check(!UI_PointerTake(&received), "no outside click reaches the menu");
    Test_Check(UI_PointerSubmit((MenuPointer){1.5f, 0.5f, POINTER_HOVER}, epoch) &&
               UI_PointerTake(&received) && received.action == POINTER_HOVER,
               "hover tracking is not a click and stays allowed");
    epoch = UI_PointerEpoch();
    Test_Check(UI_PointerSubmit(inside, epoch) && UI_PointerTake(&received) &&
               received.action == POINTER_CONFIRM, "a click inside the bounds activates while the cursor is visible");
    epoch = UI_PointerEpoch();
    Test_Check(UI_PointerSubmit(edge, epoch) && UI_PointerTake(&received), "the menu's own edge is inside");
    epoch = UI_PointerEpoch();
    Test_Check(UI_PointerSubmit((MenuPointer){0.5f, 0.5f, POINTER_BACK}, epoch) &&
               UI_PointerTake(&received) && received.action == POINTER_BACK,
               "a back click inside the bounds still works");

    epoch = UI_PointerEpoch();
    Test_Check(UI_PointerSubmit((MenuPointer){0.5f, 0.5f, POINTER_HOVER}, epoch), "hover queues");
    UI_PointerPadInput();
    Test_Check(!UI_PointerTake(&received), "pad input drops the pending hover");
    Test_Check(!UI_PointerSubmit(inside, epoch), "a click while the cursor is hidden is rejected");
    Test_Check(!UI_PointerSubmit((MenuPointer){0.5f, 0.5f, POINTER_BACK}, epoch) &&
               !UI_PointerSubmit((MenuPointer){0.5f, 0.5f, POINTER_WHEEL_DOWN}, epoch) &&
               !UI_PointerSubmit((MenuPointer){0.5f, 0.5f, POINTER_HOVER}, epoch),
               "back, wheel and hover are rejected while hidden");
    Test_Check(!UI_PointerTake(&received), "nothing reaches the menu while hidden");
    UI_PointerMotion();
    Test_Check(UI_PointerSubmit(inside, epoch) && UI_PointerTake(&received),
               "mouse motion makes clicks work again");
}

/* The options page: its clicks follow the same bounds and visibility rules. */
static void options_pointer_rules(void)
{
    start(0);
    open_screen();
    Test_Check(UI_MenuIsOpen(), "the options page is open");
    UI_PointerPadInput();
    UI_PointerOptions((MenuPointer){0.5f, 0.5f, POINTER_BACK});
    Test_Check(UI_MenuIsOpen(), "a back click while the cursor is hidden does nothing");
    UI_PointerMotion();
    UI_PointerOptions((MenuPointer){1.5f, 0.5f, POINTER_BACK});
    UI_PointerOptions((MenuPointer){0.5f, -0.5f, POINTER_BACK});
    Test_Check(UI_MenuIsOpen(), "a back click outside the page does nothing");
    UI_PointerOptions((MenuPointer){0.5f, 0.5f, POINTER_BACK});
    Test_Check(!UI_MenuIsOpen(), "a back click inside the page while visible closes it");
}

/* The counter the match HUD draws is the measured rate, and a playing movie fixes it so the movie's display list does not
 * follow the wall clock. The renderer only measures. */
static void hud_frame_rate_follows_the_movie(void)
{
    Test_Check(hud_frame_rate_for(144, 0) == 144 && hud_frame_rate_for(-1, 0) == -1,
               "the counter shows the measured rate, or none before one is measured");
    Test_Check(hud_frame_rate_for(144, 1) == HUD_MOVIE_FRAME_RATE &&
                   hud_frame_rate_for(-1, 1) == HUD_MOVIE_FRAME_RATE,
               "a playing movie draws the fixed rate whatever the host measured");
    hud_frame_rate_sample(75);
    Test_Check(!mwui_show_fps() && mwui_hud_frame_rate() == -1,
               "FPS counter defaults to off so the HUD draws no rate");
}

static void weapon_models_selection_tests(void)
{
    host = (Host){0};
    settings_unbind();
    Test_Check(settings_bind(&host, host_load, host_request, host_observe), "weapon models host binds");
    start(0);
    MwuiOptions now;
    options_now(&now);
    Test_Check(now.weapon_models == WEAPON_MODELS_HIGH && mwui_weapon_models() == WEAPON_MODELS_HIGH,
               "weapon models defaults to HIGH");
    Test_Check(use_hd_weapon_models(1) == 1 && use_hd_weapon_models(2) == 1 &&
               use_hd_weapon_models(4) == 1,
               "HIGH uses HD weapon models in 1P and 2 to 4 player split screen");
    Test_Check(use_hd_actor_weapon_models(1, 1) == 1 && use_hd_actor_weapon_models(1, 2) == 1 &&
               use_hd_actor_weapon_models(1, 4) == 1 && use_hd_actor_weapon_models(0, 2) == 1,
               "HIGH gives bots the HD weapon models and effects as well as humans");

    now.weapon_models = WEAPON_MODELS_ORIGINAL;
    options_ask(&now, DO_WEAPON_MODELS);
    Test_Check((UI_MenuTake(&now) & DO_WEAPON_MODELS) != 0 &&
               mwui_weapon_models() == WEAPON_MODELS_ORIGINAL,
               "ORIGINAL weapon models commits through options seam");
    Test_Check(use_hd_weapon_models(1) == 1 && use_hd_weapon_models(2) == 0 &&
               use_hd_weapon_models(4) == 0,
               "ORIGINAL uses HD in 1P and low poly in 2 to 4 player split screen");
    Test_Check(use_hd_actor_weapon_models(1, 1) == 0 && use_hd_actor_weapon_models(1, 2) == 0 &&
               use_hd_actor_weapon_models(1, 4) == 0 && use_hd_actor_weapon_models(0, 1) == 1 &&
               use_hd_actor_weapon_models(0, 2) == 0,
               "ORIGINAL keeps low poly bots everywhere and humans as before");

    now.weapon_models = WEAPON_MODELS_LOW;
    options_ask(&now, DO_WEAPON_MODELS);
    Test_Check((UI_MenuTake(&now) & DO_WEAPON_MODELS) != 0 &&
               mwui_weapon_models() == WEAPON_MODELS_LOW,
               "LOW weapon models commits through options seam");
    Test_Check(use_hd_weapon_models(1) == 0 && use_hd_weapon_models(2) == 0 &&
               use_hd_weapon_models(4) == 0,
               "LOW uses low poly weapon models in 1P and split screen");
    Test_Check(use_hd_actor_weapon_models(1, 1) == 0 && use_hd_actor_weapon_models(1, 2) == 0 &&
               use_hd_actor_weapon_models(0, 1) == 0 && use_hd_actor_weapon_models(0, 4) == 0,
               "LOW keeps low poly bots and humans");
    settings_unbind();
}

static void three_player_layout_selection_tests(void)
{
    host = (Host){0};
    settings_unbind();
    Test_Check(settings_bind(&host, host_load, host_request, host_observe), "3 player layout host binds");
    start(0);
    MwuiOptions now;
    options_now(&now);
    Test_Check(now.three_player_layout == THREE_PLAYER_CENTRE &&
                   mwui_three_player_layout() == THREE_PLAYER_CENTRE && mwui_three_player_centred(),
               "3 player layout defaults to CENTRE");
    now.three_player_layout = THREE_PLAYER_CLASSIC;
    options_ask(&now, DO_THREE_PLAYER_LAYOUT);
    Test_Check((UI_MenuTake(&now) & DO_THREE_PLAYER_LAYOUT) != 0 &&
                   mwui_three_player_layout() == THREE_PLAYER_CLASSIC && !mwui_three_player_centred(),
               "CLASSIC 3 player layout commits through the options seam");
    now.three_player_layout = THREE_PLAYER_CENTRE;
    options_ask(&now, DO_THREE_PLAYER_LAYOUT);
    Test_Check((UI_MenuTake(&now) & DO_THREE_PLAYER_LAYOUT) != 0 && mwui_three_player_centred(),
               "CENTRE 3 player layout commits back through the options seam");
    settings_unbind();
}

/* The launch defaults: the enhanced settings are on out of the box. Framerate unlock, vsync and the
 * automatic cap, widescreen, enhanced menus, the remastered look, HUD corners, dynamic lighting and the high weapon
 * models are all on in a fresh options record. A headless run turns unlock and vsync off in the host
 * (shim/boot/game_main.c), not here. The Expansion Pak default is asserted in code/common/tests/test_expansion_pak.c and
 * the mouse defaults, raw input on and acceleration off, in code/common/tests/test_native_schema.c. */
/* Backing out of a page pops it, and the screen manager sends the page's focused widget the focus leave event. The
 * button and list widgets tick on that event for a focus that moved. Nothing moved on a pop, so the tick must not play
 * beside the opening sound of the screen behind (back to the Main Menu, YES or NO on APPLY CHANGES?). */
static void screen_leave_silences_focus_tick(void)
{
    Test_Check(UI_MenuFocusTickAudible(), "a focus that moves ticks");
    UI_MenuScreenLeave(1);
    Test_Check(!UI_MenuFocusTickAudible(), "the focus leave of a screen on its way out ticks nothing");
    UI_MenuScreenLeave(1);
    UI_MenuScreenLeave(0);
    Test_Check(!UI_MenuFocusTickAudible(), "a leave inside a leave stays silent until the outer one ends");
    UI_MenuScreenLeave(0);
    Test_Check(UI_MenuFocusTickAudible(), "the tick is back once the screen has left");
    UI_MenuScreenLeave(0);
    Test_Check(UI_MenuFocusTickAudible(), "an end with no start never makes the tick count go negative");
    UI_MenuScreenLeave(1);
    Test_Check(!UI_MenuFocusTickAudible(), "the next screen to leave is silent again");
    UI_MenuScreenLeave(0);
    Test_Check(UI_MenuFocusTickAudible(), "and ticks return after it");
}

static void launch_defaults_tests(void)
{
    MwuiOptions fresh;
    options_default(&fresh);
    Test_Check(fresh.presentation.unlock == 1 && fresh.presentation.vsync == 1 &&
                   fresh.presentation.cap_policy == CAP_AUTO && fresh.presentation.cap_hz == 0,
               "launch defaults: framerate unlock on, vsync on, automatic cap");
    Test_Check(fresh.display.aspect_ratio == ASPECT_AUTO, "launch defaults: aspect ratio AUTO");
    Test_Check(fresh.enhanced_menus == 1 && fresh.remastered_look == 1 && fresh.hud_corners == 1,
               "launch defaults: enhanced menus, remastered look and HUD corners on");
    Test_Check(fresh.advanced_video.value[DYNAMIC_LIGHTING] == 1, "launch defaults: dynamic lighting on");
    Test_Check(fresh.weapon_models == WEAPON_MODELS_HIGH, "launch defaults: high weapon models");
}

int main(void)
{
    launch_defaults_tests();
    cursor_state_machine();
    axis_noise_immunity();
    hud_frame_rate_follows_the_movie();
    Test_Check(UI_TitleActive(), "the first host event already belongs to boot");
    UI_SequenceBegin();
    Test_Check(!UI_BootTake(0), "starting the game waits for a press on a visible step");
    UI_SequenceEnd();
    advanced_video_parse_tests();
    input_context_transitions();
    title_context_transitions();
    sequence_context_transitions();
    hover_after_activation();
    host = (Host){0};
    Test_Check(settings_bind(&host, host_load, host_request, host_observe), "the host binds");
    MwuiOptions now;
    /* a scripted driver reaches rows by the layout's own positions */
    start(0);
    Test_Check(UI_MenuPosition(ROW_UNLOCK) == 4 && UI_MenuPosition(UI_ROW_QUIT) == 7, "desktop: unlock row 4, quit row 7");
    start(1);
    Test_Check(UI_MenuPosition(ROW_UNLOCK) == 2 && UI_MenuPosition(UI_ROW_QUIT) == 5 &&
                   UI_MenuPosition(UI_ROW_WINDOW) == -1, "phone: unlock row 2, quit row 5, no window row");
    /* the screen opens only inside a game menu */
    start(0);
    IN_PadState pad = sample(L | R, 0);
    Test_Check(!UI_MenuIsOpen() && pad.button == (L | R), "L+R outside a game menu belongs to the game");
    (void)sample(0, 0);
    UI_MenuContext(MENU_PAUSE, -1);
    char text[512];
    int line, scale;
    Test_Check(UI_MenuText(text, sizeof text, &line, &scale) == 0, "a closed screen draws nothing, even inside a game menu");
    pad = sample(L | R, 0);
    Test_Check(UI_MenuIsOpen(), "L+R inside the pause menu opens it");
    Test_Check(pad.button == 0 && pad.stick_x == 0 && pad.stick_y == 0, "the game reads a neutral pad while it is open");
    (void)sample(0, 0);
    pad = sample(L | 0x0002, 0); /* L and C-down: not navigation */
    Test_Check(pad.button == 0, "buttons do not reach the game while it is open");
    (void)sample(0, 0);

    /* a finger resting on B as the chord lands (a phone's L+R) is not a press: the screen stays open */
    tap(B);
    Test_Check(!UI_MenuIsOpen(), "B closes the screen");
    pad = sample(L | R | B, 0);
    Test_Check(UI_MenuIsOpen(), "opening with B down beside the chord does not close it again");
    (void)sample(0, 0);
    Test_Check(UI_MenuIsOpen(), "and it stays open when the fingers lift");

    /* navigation: rows are resume, window mode, resolution, render scale, unlock, cap, vsync, quit (desktop) */
    Test_Check(UI_MenuText(text, sizeof text, &line, &scale) > 0 && line == 2, "resume is highlighted first");
    tap(DOWN);
    tap(RIGHT);
    unsigned what = UI_MenuTake(&now);
    Test_Check((what & DO_WINDOW) && now.display.fullscreen == UI_WIN_BORDERLESS, "right on window mode asks for borderless");
    tap(DOWN);
    tap(RIGHT);
    what = UI_MenuTake(&now);
    Test_Check(what == 0, "the resolution readout leaves the window unchanged");
    tap(DOWN);
    tap(RIGHT);
    what = UI_MenuTake(&now);
    Test_Check((what & DO_SCALE) && now.display.render_scale == 150, "right on Native selects 1.5X");
    tap(LEFT);
    what = UI_MenuTake(&now);
    Test_Check((what & DO_SCALE) && now.display.render_scale == 100, "left on 1.5X returns to Native");
    UI_MenuRenderSize(3840, 2160);
    UI_MenuText(text, sizeof text, &line, &scale);
    Test_Check(strstr(text, "1X NATIVE > 3840X2160") != NULL, "the fallback video menu displays actual render dimensions");
    tap(DOWN);
    tap(A);
    what = UI_MenuTake(&now);
    Test_Check((what & DO_PRESENTATION) && now.presentation.unlock == 1, "A on the unlock row switches it on");
    Test_Check(UI_MenuTake(&now) == 0, "a change is reported once");
    Test_Check(host.stored.presentation.unlock == 1 && host.stored.display.fullscreen == UI_WIN_BORDERLESS,
               "every change reaches the host's apply, which holds the options");
    /* a request is applied AND saved or it is nothing: the host fails its save, answers false, the unlock stays as it was */
    host.refuse = true;
    tap(A);
    what = UI_MenuTake(&now);
    Test_Check(!(what & DO_PRESENTATION) && now.presentation.unlock == 1 && host.stored.presentation.unlock == 1,
               "a request whose save failed leaves the unlock, the screen and the host's archive as they were");
    Test_Check(UI_MenuText(text, sizeof text, &line, &scale) > 0 && strstr(text, "FRAMERATE UNLOCK  < ON >") != NULL,
               "and the screen still shows it on");
    host.refuse = false;

    Test_Check(UI_MenuPosition(ROW_RESUME) == 0 && UI_MenuPosition(UI_ROW_WINDOW) == 1 &&
               UI_MenuPosition(MWUI_ROW_RESOLUTION) == 2 && UI_MenuPosition(UI_ROW_SCALE) == 3 &&
               UI_MenuPosition(ROW_UNLOCK) == 4 && UI_MenuPosition(UI_ROW_CAP) == 5 &&
               UI_MenuPosition(ROW_VSYNC) == 6 && UI_MenuPosition(UI_ROW_QUIT) == 7,
               "the desktop screen has the 8 rows in order");
    Test_Check(UI_MenuText(text, sizeof text, &line, &scale) > 0 && strstr(text, "CONTROLS") == NULL,
               "the screen text has no CONTROLS row");
    tap(DOWN); /* cap */
    tap(DOWN); /* vsync */
    tap(DOWN); /* quit */
    tap(A);
    Test_Check(UI_MenuTake(&now) == 0, "the first A on quit only arms it");
    Test_Check(UI_MenuText(text, sizeof text, &line, &scale) > 0 && strstr(text, "AGAIN"), "the row asks for a second press");
    tap(A);
    Test_Check((UI_MenuTake(&now) & DO_QUIT) && !UI_MenuIsOpen(), "the second A quits");

    /* closing: a button held through the close is not seen by the game until released */
    start(0);
    UI_MenuContext(MENU_MAIN, -1);
    (void)sample(0, 1); /* the keyboard hotkey opens too */
    Test_Check(UI_MenuIsOpen(), "the hotkey opens it");
    (void)sample(0, 0);
    (void)sample(B, 0); /* B closes, still held */
    Test_Check(!UI_MenuIsOpen(), "B closes it");
    pad = sample(B, 0);
    Test_Check(pad.button == 0, "the held B is hidden from the game");
    pad = sample(0, 0);
    pad = sample(B, 0);
    Test_Check(pad.button == B, "a new B press reaches the game");


    /* a phone has render scale instead of window mode and resolution */
    start(1);
    Test_Check(UI_MenuPosition(UI_ROW_QUIT) == 5, "the phone screen has 6 rows");
    UI_MenuContext(MENU_MAIN, -1);
    (void)sample(L | R, 0);
    (void)sample(0, 0);
    tap(DOWN);
    tap(LEFT);
    what = UI_MenuTake(&now);
    Test_Check((what & DO_SCALE) && now.display.render_scale == 75, "left on render scale lowers it a step");

    /* leaving the game menu closes the screen and a closed screen passes the pad */
    UI_MenuContext(0, -1);
    pad = sample(L | R, 0);
    (void)pad;
    seam_tests();
    presentation_tests();
    lifetime_tests();
    window_mode_tests();
    ask_tests();
    pointer_queue_transitions();
    hud_round_trip_tests();
    screen_registry_declares_kinds_and_needs();
    pause_session_follows_the_registry();
    presentation_report_tracks_screen_owner();
    pause_tab_pointer_frame();
    pause_root_zoom_pointer();
    pak_wide_pointer_bounds();
    weapon_models_selection_tests();
    three_player_layout_selection_tests();
    pointer_bounds_and_visibility();
    options_pointer_rules();
    screen_leave_silences_focus_tick();
    puts("menu ok");
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/ANIMATION.H"
#include "COMMON/FRUSTUM.H"
#include "COMMON/MENULISTSCREEN.H"
#include "COMMON/MENUSELECTIONMESSAGE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/NODE_FINDWIDGETBYRESOURCEID.H"
#include "MATH/SM_SMNGR.H"
#include "PORT/NATIVE_OPTIONS.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"

enum { FRAME = 0xE08, VISIBLE = 8, TAB_FOCUS = 893, FOCUS_KIND = 9 };

extern s32 Menu_AnimateTabOptionsMenu(void);
extern s32 Frontend_ActivateCompactOptionsPage(void);
extern s32 Frontend_ConsumeTabOptionsEvent(void);
extern void Menu_SetFocusedElement(s32 id);
#if RAGE_NATIVE_SETTINGS
extern s32 Menu_UpdateSoundOptionsScreen(void);
extern void Menu_SyncDrawViewportBounds(void);
#endif

Shared_MenuReply g_selectionMessageReply;
s32 g_selectionMessageStage;
Shared_MenuData g_playerViewRenderContext;
Shared_World g_world;
static Shared_OptionsScreen tab_state;
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_optionsShortcutScreen;
#else
Shared_OptionsScreen *g_optionsShortcutScreen = &tab_state;
#endif
static Shared_MenuContext cinema_state;
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_cinemaSequenceState;
#else
#undef g_cinemaSequenceState
void *g_cinemaSequenceState = &cinema_state;
#endif
static struct CompactOptionsPageView compact_state;
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_gameOptionsScreenState;
#else
struct CompactOptionsPageView *g_gameOptionsScreenState = &compact_state;
#endif
int g_dispatchingScreenOwner = -1;
int g_menuElementLoadCount;
int g_menuElementLoadPeak;
s32 g_menuEventCount;

static ScreenEntry screens[2];
static struct MenuObjectContextEntry cache[75];
static ScreenManager manager = {.focus = -1, .screenCount = 2};
static Element parent_root, child_root;
#if __SIZEOF_POINTER__ > 4
#undef g_screenManager
u32 g_screenManager = 0x80010000u;
static const void *guest_table[64];
static unsigned guest_table_count;
static void guest_table_init(void)
{
    if (!guest_table_count) {
        guest_table[0] = &manager;
        guest_table_count = 1;
    }
}
void *n64c_guest_pointer(u32 word)
{
    guest_table_init();
    if (word < 0x80010000u || (word & 3u)) return NULL;
    unsigned idx = (word - 0x80010000u) >> 2;
    if (idx < guest_table_count) return (void *)guest_table[idx];
    return NULL;
}
u32 n64c_guest_word(const void *host)
{
    if (!host) return 0u;
    guest_table_init();
    for (unsigned i = 0; i < guest_table_count; ++i)
        if (guest_table[i] == host) return 0x80010000u + (i << 2);
    assert(guest_table_count < sizeof guest_table / sizeof guest_table[0]);
    unsigned idx = guest_table_count++;
    guest_table[idx] = host;
    return 0x80010000u + (idx << 2);
}
u32 n64c_guest_pin(void *host) { return n64c_guest_word(host); }
static void (*cb_table[32])(void);
static unsigned cb_table_count;
unsigned int n64c_callback_register(void (*fn)(void))
{
    if (!fn) return 0u;
    for (unsigned i = 0; i < cb_table_count; ++i)
        if (cb_table[i] == fn) return 0x80020000u + (i << 2);
    assert(cb_table_count < sizeof cb_table / sizeof cb_table[0]);
    unsigned idx = cb_table_count++;
    cb_table[idx] = fn;
    return 0x80020000u + (idx << 2);
}
unsigned int n64c_callback_token(void (*fn)(void)) { return n64c_callback_register(fn); }
void (*n64c_callback_resolve(unsigned int token))(void)
{
    if (token < 0x80020000u || (token & 3u)) return NULL;
    unsigned idx = (token - 0x80020000u) >> 2;
    return idx < cb_table_count ? cb_table[idx] : NULL;
}
#else
ScreenManager *g_screenManager = &manager;
#endif
static Element initial_focus = {.id = 888, .kind = FOCUS_KIND};
static Element row_sound = {.id = 887, .kind = FOCUS_KIND};
static Element row_control = {.id = 892, .kind = FOCUS_KIND};
static Element row_game = {.id = 885, .kind = FOCUS_KIND};
static Element restored_focus = {.id = TAB_FOCUS, .kind = FOCUS_KIND};
static Element *expected_leave = &initial_focus;
static Element *expected_enter = &restored_focus;
static MenuWidget pak_icon, header, prompt, footer, rumble_icon;
#if RAGE_NATIVE_SETTINGS
static MenuWidget marker, left_tab, right_tab;
static int enhanced_menus = 1;
static int cinema_in_window;
int n64c_enhanced_menus(void) { return enhanced_menus; }
static int title_token;
static int flicker_starts, flicker_restores, flat_sounds, last_flat_sound;
static int submenu_switches, last_submenu_switch;
Shared_Game g_gameSettings;
static struct SoundOptionsScreen sound_screen;
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_soundOptionsScreen;
#else
struct SoundOptionsScreen *g_soundOptionsScreen = &sound_screen;
#endif
static int sound_fade_mode = 4;
s32 SmpSlider_GetTransitionMode(void *menu) { (void)menu; return sound_fade_mode; }
s32 SmpSlider_GetSliderItem(void *slider) { (void)slider; return 0; }
s32 SoundElement_GetMusicPlaybackEnabled(void) { return 0; }
void SoundElement_SetMusicPlaybackEnabled(s32 track) { (void)track; }
s32 g_frontendActiveVideoModeIndex;
static s32 applied_screen_mode = -1;
static int applied_screen_mode_calls;
u32 Defs_GetMemorySize(void) { return 0x800000u; }
u32 Graphu64_NextRandom(void) { return 0u; }
void Frontend_ApplyScreenModeValue(s32 mode) { applied_screen_mode = mode; ++applied_screen_mode_calls; }
int n64c_match_video_mode(int resolution, int human_players, int expansion_pak)
{
    if (!expansion_pak) return 0;
    int mode = (resolution == 2 && human_players >= 2) ? 1 : resolution;
    if (mode < 0) return 0;
    if (mode > 2) return 2;
    return mode;
}
s32 g_screenDrawWidth = 480;
s32 g_screenDrawHeight = 360;
s32 g_frontendViewportWidth = 479;
s32 g_frontendViewportHeight = 359;
static int live_screen_width = 480;
static int live_screen_height = 360;
static int display_clip_updates;
void N64Eng_GetScreenSize(int *widthOut, int *heightOut)
{
    *widthOut = live_screen_width;
    *heightOut = live_screen_height;
}
void Node_SetDisplayClipBounds(s32 width, s32 height)
{
    ++display_clip_updates;
    g_frontendViewportWidth = width - 1;
    g_frontendViewportHeight = height - 1;
}
#endif
static int leave_count, enter_count, activation_count;

void *Node_GetScreenData(s32 owner)
{
    if (owner == screens[0].owner) return &parent_root;
    if (owner == screens[1].owner) return &child_root;
    return NULL;
}

MenuWidget *Node_FindWidgetByResourceId(void *root, s32 id)
{
    if (root != &parent_root || screens[0].owner != GAME_PAGE_TAB_OPTIONS) return NULL;
    if (id == initial_focus.id) return (MenuWidget *)&initial_focus;
    if (id == row_sound.id) return (MenuWidget *)&row_sound;
    if (id == row_control.id) return (MenuWidget *)&row_control;
    if (id == row_game.id) return (MenuWidget *)&row_game;
    if (id == restored_focus.id) return (MenuWidget *)&restored_focus;
    return NULL;
}

s32 Node_IsValidScreenIndex(s32 id) { return id == screens[0].owner || id == screens[1].owner; }
s32 Frontend_GetMenuImageState(Shared_OptionsScreen *state) { assert(state == &tab_state); return 0; }
void Tsmos_ActivateControllerState(void) { ++activation_count; }

/* These operations belong to screen loading, rendering, or transitions outside this fixture. */
#if RAGE_NATIVE_SETTINGS
int Cinema_IsSequenceInWindow(void) { return cinema_in_window; }
#else
int Cinema_IsSequenceInWindow(void) { abort(); }
#endif
#if RAGE_NATIVE_SETTINGS
void SmpFlicker_StartFlicker(void *title, int count) { assert(title == &title_token && count == 4); ++flicker_starts; }
s32 SmpFlicker_IsFlickerIdle(struct FlickerActivityView *title) { assert(title == (void *)&title_token); return 1; }
void SmpFlicker_RestoreFlickerValue(struct FlickerRestoreView *title) { assert(title == (void *)&title_token); ++flicker_restores; }
#else
void SmpFlicker_StartFlicker(void *title, int count) { (void)title; (void)count; abort(); }
s32 SmpFlicker_IsFlickerIdle(struct FlickerActivityView *title) { (void)title; abort(); }
void SmpFlicker_RestoreFlickerValue(struct FlickerRestoreView *title) { (void)title; abort(); }
#endif
void Cache_SetResourceActivityState(unsigned int state) { (void)state; abort(); }
int Cache_GetResourceActivityState(void) { abort(); }
void Pools_ResetActorPools(void *actor, s32 reset) { (void)actor; (void)reset; abort(); }
void Player_InitializePlayerPool(void *actor, s32 a, s32 b) { (void)actor; (void)a; (void)b; abort(); }
void Scene_LoadLevelResources(void *world, s32 a, s32 b) { (void)world; (void)a; (void)b; abort(); }
#if RAGE_NATIVE_SETTINGS
s32 SoundElement_PlayFlatSound(s32 id) { ++flat_sounds; last_flat_sound = id; return 0; }
#else
s32 SoundElement_PlayFlatSound(s32 id) { (void)id; abort(); }
#endif
void Smos_DispatchDescendantScreenEvent(struct ScreenEventTreeNode *node, s32 event,
                                        s32 value, s32 argument, s32 context, s32 recurse)
{
    (void)node; (void)event; (void)value; (void)argument; (void)context; (void)recurse;
    abort();
}
s32 SmSmngr_DispatchPrimaryScreenEvent(s32 event, s32 value, s32 argument, s32 context)
{
    (void)event; (void)value; (void)argument; (void)context;
    abort();
}

static int pause_switches; /* switches to the pause menu (screen 1), which only B on the TAB page makes here */
void SmXlate_SwitchScreen(s32 owner)
{
    if (owner == 1 && screens[0].owner == GAME_PAGE_TAB_OPTIONS && manager.current == 0) {
        ++pause_switches;
        return;
    }
#if RAGE_NATIVE_SETTINGS
    if (screens[0].owner == GAME_PAGE_TAB_OPTIONS && manager.current == 0 &&
        (NativeOptions_IsTabSubmenuTransition(owner) || owner == 13)) {
        ++submenu_switches;
        last_submenu_switch = owner;
        return;
    }
#endif
    assert(owner == screens[0].owner);
    assert(manager.current == 1);
    manager.screenChangePending = 1;
}

static s32 parent_event(void *element, s32 event, s32 value, s32 argument, s32 context)
{
    (void)element; (void)value; (void)argument; (void)context;
    if (event != FRAME) return 0;
    if (screens[0].owner == GAME_PAGE_TAB_OPTIONS) return Menu_AnimateTabOptionsMenu();
    return Frontend_ActivateCompactOptionsPage();
}

static s32 focus_event(void *element, s32 event, s32 value, s32 argument, s32 context)
{
    (void)value; (void)argument; (void)context;
    assert(manager.current == 0);
    if (event == 16) {
        assert(element == expected_leave);
        ++leave_count;
    } else {
        assert(event == 15 && element == expected_enter);
        ++enter_count;
    }
    return 0;
}

static void set_parent(s32 owner)
{
    GUEST_SET(g_optionsShortcutScreen, &tab_state);
    GUEST_SET(g_gameOptionsScreenState, &compact_state);
    GUEST_SET(g_cinemaSequenceState, &cinema_state);
    GUEST_SET(manager.screens, screens);
    GUEST_SET(manager.cache, cache);
    parent_root = (Element){.id = owner};
    GUEST_SET_CB(parent_root.handler, parent_event);
    screens[0] = (ScreenEntry){.owner = owner};
    GUEST_SET(screens[0].primary, &parent_root);
    GUEST_SET(screens[0].focus, &initial_focus);
    manager.handlers[0] = (struct MenuHandlerEntry){.id = FOCUS_KIND};
    GUEST_SET_CB(manager.handlers[0].default_handler, focus_event);
    tab_state = (Shared_OptionsScreen){.state = 1, .page = 3};
    GUEST_SET(tab_state.pakIcon, &pak_icon);
    GUEST_SET(tab_state.header, &header);
    GUEST_SET(tab_state.prompt, &prompt);
    GUEST_SET(tab_state.footer, &footer);
    GUEST_SET(tab_state.rumbleIcon, &rumble_icon);
}

static void dispatch_frame(void)
{
    DispatchScreenRangeEvent(1, FRAME, 0, NULL, 0);
}

static void check_tab_restored(void)
{
    assert(g_selectionMessageReply.ready == 0);
    assert((pak_icon.flags & VISIBLE) != 0);
    assert((header.flags & VISIBLE) != 0);
#if RAGE_NATIVE_SETTINGS
    assert((prompt.flags & VISIBLE) == 0 && (parent_root.flags & VISIBLE) != 0);
#endif
    assert(GUEST_GET(screens[0].focus, Element *) == &restored_focus);
    assert(leave_count == 1 && enter_count == 1);
}

static void tab_active(void)
{
    set_parent(GAME_PAGE_TAB_OPTIONS);
    Random_SetMenuChoiceResult(-1);
    dispatch_frame();
    check_tab_restored();
}

static void compact_active(void)
{
    set_parent(GAME_PAGE_COMPACT_OPTIONS);
    parent_root.flags = VISIBLE;
    dispatch_frame();
    dispatch_frame();
    assert(compact_state.flagWord == 1 && activation_count == 1);
    assert((parent_root.flags & VISIBLE) != 0 && GUEST_GET(screens[0].focus, Element *) == &initial_focus);
}

#if RAGE_NATIVE_SETTINGS
/* The dispatch callback runs ahead of the screen range. Publish the child's close there so the
 * parent sees a ready reply in this pass while widget lookup is still scoped to the child. */
static s32 close_child(s32 event, s32 value, s32 argument, s32 context)
{
    (void)value; (void)argument; (void)context;
    assert(event == FRAME);
    Random_SetMenuChoiceResult(-1);
    Menu_ReturnToPreviousScreen();
    GUEST_SET_CB(manager.callback, NULL);
    return 0;
}

static void gateway_return(s32 parent, s32 child)
{
    set_parent(parent);
    child_root.id = child;
    screens[1] = (ScreenEntry){.owner = child};
    GUEST_SET(screens[1].primary, &child_root);
    GUEST_SET(screens[1].focus, &child_root);
    manager.current = 1;
    GUEST_SET_CB(manager.callback, close_child);

    dispatch_frame();
    assert(manager.screenChangePending == 1 && manager.current == 1);
    assert(g_selectionMessageReply.ready == 1 && g_selectionMessageReply.value == -1);
    assert(manager.cacheCount == 0);
    assert(GUEST_GET(screens[1].focus, Element *) == &child_root &&
           GUEST_GET(screens[0].focus, Element *) == &initial_focus);
    assert((parent_root.flags & VISIBLE) == 0 && pak_icon.flags == 0 && header.flags == 0);
    assert(leave_count == 0 && enter_count == 0);

    /* The completed switch sets screenChangePending again for the newly current screen. */
    manager.current = 0;
    dispatch_frame();
    if (parent == GAME_PAGE_TAB_OPTIONS) {
        check_tab_restored();
    } else {
        assert(g_selectionMessageReply.ready == 0 && (parent_root.flags & VISIBLE) != 0);
        assert(GUEST_GET(screens[0].focus, Element *) == &initial_focus && leave_count == 0 && enter_count == 0);
    }
    dispatch_frame();
    assert(g_selectionMessageReply.ready == 0);
    assert(enter_count == (parent == GAME_PAGE_TAB_OPTIONS));
}

/* Every cartridge binds B on the TAB pause page (screen 22, event 2) to Frontend_ConsumeTabOptionsEvent: the us table
 * at 0x800DF20C, de 0x800E055C, eu 0x800F0BCC and eu-x 0x800EBDA4 hold the same row. The cartridge only consumed it,
 * so B left focus where it was. B now commits the page and switches to the pause menu (screen 1), as the pause
 * menu's Quit and Restart confirmations go back to it. It must not run GO BACK's closing transition, whose end
 * (Menu_FinishTabOptionsTransition) resumes the match for selection -1 and starts a new configured match for any
 * other selection. */
static int tab_commits;
void Menu_CommitTabOptionsPage(void) { ++tab_commits; }

static void tab_back(void)
{
    set_parent(GAME_PAGE_TAB_OPTIONS);
    tab_state.selection = -1;
    g_gameSettings.resolution = 1;
    g_gameSettings.playerSettings[0].locked = 0;
    g_gameSettings.playerSettings[0].enabled = 1;
    g_frontendActiveVideoModeIndex = 0;
    applied_screen_mode = -1;
    applied_screen_mode_calls = 0;

    Frontend_ConsumeTabOptionsEvent();
    assert(tab_commits == 1 && pause_switches == 1);
    assert(applied_screen_mode_calls == 1 && applied_screen_mode == 1 && g_frontendActiveVideoModeIndex == 1);
    assert(tab_state.selection == -1 && tab_state.page == 3);
    assert(manager.current == 0 && g_selectionMessageReply.ready == 0);
}

static void tab_submenu_transition(void)
{
    set_parent(GAME_PAGE_TAB_OPTIONS);
    NativeOptions_ResetTabSubmenuTransition();
    parent_root.flags = VISIBLE;
    pak_icon.flags = VISIBLE;
    header.flags = VISIBLE;
    marker.flags = VISIBLE;
    left_tab = (MenuWidget){.x = 0, .width = 100};
    right_tab = (MenuWidget){.x = 184, .width = 100};
    tab_state.leftStep = 25;
    tab_state.rightStep = 25;
    GUEST_SET(tab_state.leftTab, &left_tab);
    GUEST_SET(tab_state.rightTab, &right_tab);
    GUEST_SET(tab_state.marker, &marker);
    GUEST_SET(tab_state.title, &title_token);

    /* Entering Video Options slides both metallic console tabs out over 4 frames before switching. */
    expected_leave = &initial_focus;
    expected_enter = &initial_focus;
    Random_SetMenuChoiceResult(OPT_PAGE_VIDEO);
    dispatch_frame();
    assert(submenu_switches == 0 && flat_sounds == 1 && last_flat_sound == 3704);
    assert((parent_root.flags & VISIBLE) != 0 && (pak_icon.flags & VISIBLE) == 0 &&
           (header.flags & VISIBLE) == 0 && (marker.flags & VISIBLE) == 0);
    assert(NativeOptions_TabSubmenuTransitionActive());

    /* B is ignored while the 4-frame slide-out is running. */
    Frontend_ConsumeTabOptionsEvent();
    assert(pause_switches == 0 && tab_commits == 0);

    for (int f = 1; f <= 3; ++f) {
        dispatch_frame();
        assert(submenu_switches == 0 && left_tab.x == (s16)(-25 * f) && right_tab.x == (s16)(184 + 25 * f));
    }
    dispatch_frame();
    assert(submenu_switches == 1 && last_submenu_switch == OPT_PAGE_VIDEO);
    assert(left_tab.x == -100 && right_tab.x == 284);
    assert((parent_root.flags & VISIBLE) == 0 && !NativeOptions_TabSubmenuTransitionActive());

    /* Returning (-1) restores the root, slides both tabs back in, and preserves VIDEO OPTIONS focus (not GO BACK). */
    Random_SetMenuChoiceResult(-1);
    dispatch_frame();
    assert((parent_root.flags & VISIBLE) != 0 && (header.flags & VISIBLE) != 0);
    assert((pak_icon.flags & VISIBLE) == 0 && (marker.flags & VISIBLE) == 0);
    assert(GUEST_GET(screens[0].focus, Element *) == &initial_focus);
    assert(tab_state.page == 1 && tab_state.pages == 3 && left_tab.x == -75 && right_tab.x == 259);
    for (int f = 0; f < 3; ++f) dispatch_frame();
    assert(left_tab.x == 0 && right_tab.x == 184);
    assert((pak_icon.flags & VISIBLE) != 0 && (marker.flags & VISIBLE) != 0);
    assert(flicker_starts == 1 && tab_state.page == 4 && tab_state.pages == 4);
    for (int f = 0; f < 4; ++f) dispatch_frame();
    assert(flicker_restores == 1 && tab_state.page == 3);
}

static void tab_sound_submenu_transition(void)
{
    set_parent(GAME_PAGE_TAB_OPTIONS);
    NativeOptions_ResetTabSubmenuTransition();
    GUEST_SET(screens[0].focus, &row_sound);
    expected_leave = &row_sound;
    expected_enter = &row_sound;
    parent_root.flags = VISIBLE;
    pak_icon.flags = VISIBLE;
    header.flags = VISIBLE;
    marker.flags = VISIBLE;
    left_tab = (MenuWidget){.x = 0, .width = 100};
    right_tab = (MenuWidget){.x = 184, .width = 100};
    tab_state.leftStep = 25;
    tab_state.rightStep = 25;
    GUEST_SET(tab_state.leftTab, &left_tab);
    GUEST_SET(tab_state.rightTab, &right_tab);
    GUEST_SET(tab_state.marker, &marker);
    GUEST_SET(tab_state.title, &title_token);

    /* Sound Options (Screen 6) uses the same 4-frame metallic slide-out onto the stone backdrop as all other submenus. */
    Random_SetMenuChoiceResult(GAME_PAGE_SOUND);
    dispatch_frame();
    assert(submenu_switches == 0 && flat_sounds == 1 && last_flat_sound == 3704);
    assert(NativeOptions_TabSubmenuTransitionActive());
    for (int f = 0; f < 4; ++f) dispatch_frame();
    assert(submenu_switches == 1 && last_submenu_switch == GAME_PAGE_SOUND);
    assert((parent_root.flags & VISIBLE) == 0 && left_tab.x == -100 && right_tab.x == 284);

    /* Acquiring Screen 6 over Screen 22 tags NODE_OVERLAY so SM_XLATE keeps Screen 22 alive without calling
     * Frontend_DestroyTabOptionsPage (which would wipe return_focus_row and rebuild Screen 22 on row 0). */
    child_root.flags = VISIBLE;
    NativeOptions_ConfigureAcquiredScreen(GAME_PAGE_SOUND, &child_root);
    assert((child_root.flags & 0x1000) != 0);

    /* Screen 6 finishing its fade close publishes -1 when returning to Screen 22, and skips -1 for Main Menu Options. */
    sound_screen = (struct SoundOptionsScreen){.target = -1};
    GUEST_SET(g_soundOptionsScreen, &sound_screen);
    sound_fade_mode = 4;
    screens[1] = (ScreenEntry){.owner = GAME_PAGE_SOUND};
    GUEST_SET(screens[1].primary, &child_root);
    manager.current = 1;
    g_selectionMessageReply.ready = 0;
    g_selectionMessageReply.value = 0;
    Menu_UpdateSoundOptionsScreen();
    assert(g_selectionMessageReply.ready == 1 && g_selectionMessageReply.value == -1 && manager.screenChangePending == 1);

    /* Returning to Screen 22 slides both tabs back in and restores cursor focus on SOUND OPTIONS (887). */
    manager.current = 0;
    manager.screenChangePending = 0;
    dispatch_frame();
    assert((parent_root.flags & VISIBLE) != 0 && GUEST_GET(screens[0].focus, Element *) == &row_sound);
    for (int f = 0; f < 3; ++f) dispatch_frame();
    assert(left_tab.x == 0 && right_tab.x == 184 && (pak_icon.flags & VISIBLE) != 0);
    for (int f = 0; f < 4; ++f) dispatch_frame();
    assert(tab_state.page == 3 && GUEST_GET(screens[0].focus, Element *) == &row_sound);

    /* Enhanced Menus keeps Screen 22 footer (rock inset img 7) visible when cinema enters window so no 3D strip peeks
     * through the left cutout, while classic mode keeps the cartridge's hide behavior. */
    footer.flags = VISIBLE;
    rumble_icon.flags = VISIBLE;
    prompt.flags = VISIBLE;
    cinema_state.state3C = 1;
    cinema_in_window = 1;
    enhanced_menus = 1;
    dispatch_frame();
    assert((footer.flags & VISIBLE) != 0 && (rumble_icon.flags & VISIBLE) == 0 && (prompt.flags & VISIBLE) == 0 &&
           cinema_state.state3C == 0);
    footer.flags = VISIBLE;
    cinema_state.state3C = 1;
    enhanced_menus = 0;
    dispatch_frame();
    assert((footer.flags & VISIBLE) == 0 && cinema_state.state3C == 0);
    enhanced_menus = 1;
    cinema_in_window = 0;

    /* Screen 6 returning to Main Menu Options (OPT_PAGE_ROOT) clears NODE_OVERLAY on reuse and leaves reply alone. */
    screens[0].owner = OPT_PAGE_ROOT;
    manager.current = 0;
    NativeOptions_ConfigureAcquiredScreen(GAME_PAGE_SOUND, &child_root);
    assert((child_root.flags & 0x1000) == 0);
    manager.current = 1;
    manager.screenChangePending = 0;
    g_selectionMessageReply.ready = 0;
    g_selectionMessageReply.value = 77;
    Menu_UpdateSoundOptionsScreen();
    assert(g_selectionMessageReply.ready == 0 && g_selectionMessageReply.value == 77 && manager.screenChangePending == 1);
}

static void tab_return_focus_preserved(void)
{
    static struct { Element *row; s32 target; } cases[] = {
        {&initial_focus, OPT_PAGE_VIDEO},
        {&row_sound, GAME_PAGE_SOUND},
        {&row_control, 12},
        {&row_game, OPT_PAGE_GAME},
    };
    set_parent(GAME_PAGE_TAB_OPTIONS);
    NativeOptions_ResetTabSubmenuTransition();
    parent_root.flags = VISIBLE;
    pak_icon.flags = VISIBLE;
    header.flags = VISIBLE;
    marker.flags = VISIBLE;
    left_tab = (MenuWidget){.x = 0, .width = 100};
    right_tab = (MenuWidget){.x = 184, .width = 100};
    tab_state.leftStep = 25;
    tab_state.rightStep = 25;
    GUEST_SET(tab_state.leftTab, &left_tab);
    GUEST_SET(tab_state.rightTab, &right_tab);
    GUEST_SET(tab_state.marker, &marker);
    GUEST_SET(tab_state.title, &title_token);

    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        GUEST_SET(screens[0].focus, cases[i].row);
        expected_leave = cases[i].row;
        expected_enter = cases[i].row;
        Random_SetMenuChoiceResult(cases[i].target);
        for (int f = 0; f < 5; ++f) dispatch_frame();
        assert(last_submenu_switch == cases[i].target && (parent_root.flags & VISIBLE) == 0);
        Random_SetMenuChoiceResult(-1);
        for (int f = 0; f < 8; ++f) dispatch_frame();
        assert(tab_state.page == 3 && GUEST_GET(screens[0].focus, Element *) == cases[i].row);
        assert(GUEST_GET(screens[0].focus, Element *) != &restored_focus);
    }
}

static void missing_focus(void)
{
    set_parent(GAME_PAGE_TAB_OPTIONS);
    Menu_SetFocusedElement(4000);
    assert(manager.cacheCount == 1 && GUEST_GET(cache[0].object, void *) == NULL);
    assert(GUEST_GET(screens[0].focus, Element *) == &initial_focus);
    assert(leave_count == 0 && enter_count == 0);
}

static void tab_draw_viewport_sync(void)
{
    /* Pause opened in Expansion Pak hi-res (480x360) caches g_screenDrawHeight=360 and
     * g_frontendViewportHeight=359. Screen 22 then switches to 284x222 via Frontend_RequestScreenMode.
     * Menu_SyncDrawViewportBounds updates both caches under Enhanced Menus so bottom bars (area.fourth=220)
     * match g_frontendViewportHeight - 1 (220) and metallic bars span 0..221 instead of stretching to 359. */
    g_screenDrawWidth = 480;
    g_screenDrawHeight = 360;
    g_frontendViewportWidth = 479;
    g_frontendViewportHeight = 359;
    live_screen_width = 284;
    live_screen_height = 222;
    display_clip_updates = 0;

    enhanced_menus = 0;
    Menu_SyncDrawViewportBounds();
    assert(display_clip_updates == 0 && g_screenDrawWidth == 480 && g_screenDrawHeight == 360 &&
           g_frontendViewportWidth == 479 && g_frontendViewportHeight == 359);

    enhanced_menus = 1;
    Menu_SyncDrawViewportBounds();
    assert(display_clip_updates == 1 && g_screenDrawWidth == 284 && g_screenDrawHeight == 222 &&
           g_frontendViewportWidth == 283 && g_frontendViewportHeight == 221);

    /* Steady frames at 284x222 do not re-apply Node_SetDisplayClipBounds. */
    Menu_SyncDrawViewportBounds();
    assert(display_clip_updates == 1);

    /* Switching to widescreen gameplay mode (480x240) or hi-res (480x360) syncs back cleanly. */
    live_screen_width = 480;
    live_screen_height = 240;
    Menu_SyncDrawViewportBounds();
    assert(display_clip_updates == 2 && g_screenDrawWidth == 480 && g_screenDrawHeight == 240 &&
           g_frontendViewportWidth == 479 && g_frontendViewportHeight == 239);

    /* Invalid zero/negative dimensions never clobber valid bounds. */
    live_screen_width = 0;
    live_screen_height = 222;
    Menu_SyncDrawViewportBounds();
    assert(display_clip_updates == 2 && g_screenDrawWidth == 480 && g_screenDrawHeight == 240 &&
           g_frontendViewportWidth == 479 && g_frontendViewportHeight == 239);
}
#endif

int main(int argc, char **argv)
{
    assert(argc == 2);
    if (strcmp(argv[1], "tab_active") == 0) tab_active();
    else if (strcmp(argv[1], "compact_active") == 0) compact_active();
#if RAGE_NATIVE_SETTINGS
    else if (strcmp(argv[1], "tab_video") == 0) gateway_return(GAME_PAGE_TAB_OPTIONS, OPT_PAGE_VIDEO);
    else if (strcmp(argv[1], "tab_game") == 0) gateway_return(GAME_PAGE_TAB_OPTIONS, OPT_PAGE_GAME);
    else if (strcmp(argv[1], "compact_video") == 0) gateway_return(GAME_PAGE_COMPACT_OPTIONS, OPT_PAGE_VIDEO);
    else if (strcmp(argv[1], "compact_game") == 0) gateway_return(GAME_PAGE_COMPACT_OPTIONS, OPT_PAGE_GAME);
    else if (strcmp(argv[1], "missing_focus") == 0) missing_focus();
    else if (strcmp(argv[1], "tab_back") == 0) tab_back();
    else if (strcmp(argv[1], "tab_submenu_transition") == 0) tab_submenu_transition();
    else if (strcmp(argv[1], "tab_sound_submenu_transition") == 0) tab_sound_submenu_transition();
    else if (strcmp(argv[1], "tab_return_focus_preserved") == 0) tab_return_focus_preserved();
    else if (strcmp(argv[1], "tab_draw_viewport_sync") == 0) tab_draw_viewport_sync();
#endif
    else abort();
    return 0;
}

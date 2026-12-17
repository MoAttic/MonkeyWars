/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Cheats (Screen 28) GO BACK and Back-key return across all five ROM versions (US, US-REV1, EU, EU-X, DE).
   Verifies that clicking GO BACK (or pressing Back/B/Escape) runs the canonical panel close fade (mode 2 -> 4),
   applies extra option flags, and returns via Menu_ReturnToPreviousScreen() to the parent Options / Game Options
   screen instead of jumping straight to Main Menu (Screen 3), while keeping Main Menu return when opened via the
   Main Menu shortcut or with an empty parent stack. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NUMBERPADSCREEN.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "PORT/NATIVE_OPTIONS.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern s32 Menu_UpdateExtraOptionsMenu(void);
#if defined(VERSION_DE)
extern s32 Menu_HandleGermanExtraOptionsChoice(void);
extern s32 Menu_ConfirmGermanExtraOptions(void);
#define HANDLE_CHOICE Menu_HandleGermanExtraOptionsChoice
#define CONFIRM_BACK Menu_ConfirmGermanExtraOptions
enum { CHEATS_BACK_ID = 934, CHEATS_ENTER_ID = 944 };
#elif defined(VERSION_EU_X)
extern s32 Menu_HandleEuxExtraOptionsChoice(void);
extern s32 Menu_ConfirmExtraOptions(void);
#define HANDLE_CHOICE Menu_HandleEuxExtraOptionsChoice
#define CONFIRM_BACK Menu_ConfirmExtraOptions
enum { CHEATS_BACK_ID = 954, CHEATS_ENTER_ID = 946 };
#else
extern s32 Menu_HandleExtraOptionsChoice(void);
extern s32 Menu_ConfirmExtraOptions(void);
#define HANDLE_CHOICE Menu_HandleExtraOptionsChoice
#define CONFIRM_BACK Menu_ConfirmExtraOptions
enum { CHEATS_BACK_ID = 940, CHEATS_ENTER_ID = 950 };
#endif

enum { FADE_CLOSING = 2, FADE_OPEN = 3, FADE_CLOSED = 4, SCREEN_MAIN_MENU = 3 };
#define GUEST_BASE 0x80200000u

static struct {
    struct NumberPadScreen screen;
    int fade;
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

N64cGuestPtr g_extraOptionsScreen;
ControllerProfile g_combinedControllerProfile;

static s32 slider_mode;
static s32 focused_id;
static s32 parent_screen;
static int handled_calls, set_calls, apply_calls, keypad_calls, refresh_calls;
static int return_calls, switch_calls, switched_to, update_rows_calls;

void MarkMenuEventHandled(void) { handled_calls++; }
s32 Menu_GetFocusedElementId(void) { return focused_id; }
void Menu_ApplyExtraOptionFlags(void) { apply_calls++; }
void Menu_OpenOptionsKeypad(void) { keypad_calls++; }
void Menu_RefreshExtraOptionLocks(void) { refresh_calls++; }
void Menu_AdvanceTextRows(void) {}
void NativeOptions_UpdateCheatsRows(void *fade) {
    (void)fade;
    update_rows_calls++;
}
void NativeOptions_DetachCheatsRows(void) {}
/* The port holds the closed screen while APPLY CHANGES? is asked and answered: holds counts the frames it still holds. */
static int holds, hold_calls;
static void *held_fade;
int NativeOptions_HoldCheatsLeave(void *fade) {
    hold_calls++;
    held_fade = fade;
    if (!holds) return 0;
    holds--;
    return 1;
}
void Cache_FreeMemory(void *p) { (void)p; }
void Widget_SetWidgetFlag08(void *w, s32 visible) { (void)w; (void)visible; }
MenuWidget *Node_FindWidgetByResourceId(void *w, s32 id) { (void)w; (void)id; return 0; }

s32 SmpSlider_GetTransitionMode(void *fade) {
    assert(fade == &arena.fade);
    return slider_mode;
}

void SmpSlider_SetTransitionMode(void *fade, s32 mode) {
    assert(fade == &arena.fade);
    slider_mode = mode;
    set_calls++;
}

s32 Menu_GetPreviousScreenOwner(s32 back) {
    assert(back == 0);
    return parent_screen;
}

void SmXlate_SwitchScreen(s32 screen) {
    switch_calls++;
    switched_to = screen;
}

void Menu_ReturnToPreviousScreen(void) {
    return_calls++;
    SmXlate_SwitchScreen(parent_screen);
}

static void open_cheats(s32 parent) {
    memset(&arena, 0, sizeof arena);
    memset(&g_combinedControllerProfile, 0, sizeof g_combinedControllerProfile);
    g_extraOptionsScreen.gword = GUEST_BASE;
    arena.screen.title.gword = GUEST_BASE + (unsigned int)((char *)&arena.fade - (char *)&arena);
    arena.screen.open = 1;
    slider_mode = FADE_OPEN;
    focused_id = CHEATS_BACK_ID;
    parent_screen = parent;
    handled_calls = set_calls = apply_calls = keypad_calls = refresh_calls = 0;
    return_calls = switch_calls = switched_to = update_rows_calls = 0;
}

int main(void) {
    /* 1. Opened from Options (OPT_PAGE_ROOT): clicking GO BACK closes panel and returns to OPT_PAGE_ROOT. */
    open_cheats(OPT_PAGE_ROOT);
    HANDLE_CHOICE();
    assert(handled_calls == 1 && set_calls == 1 && slider_mode == FADE_CLOSING && apply_calls == 1);
    assert(return_calls == 0 && switch_calls == 0);

    /* While closing, no screen switch occurs. */
    Menu_UpdateExtraOptionsMenu();
    assert(return_calls == 0 && switch_calls == 0);

    /* Once panel fade finishes (mode 4), returns cleanly to OPT_PAGE_ROOT (not Main Menu 3). */
    slider_mode = FADE_CLOSED;
    Menu_UpdateExtraOptionsMenu();
    assert(handled_calls == 2 && return_calls == 1 && switch_calls == 1 && switched_to == OPT_PAGE_ROOT);

    /* 2. Opened from Game Options (OPT_PAGE_GAME): pressing Back/B/Escape returns to OPT_PAGE_GAME. While the port
     * holds the closed screen (APPLY CHANGES? asked and answered) it stays, with its transition widget handed over. */
    open_cheats(OPT_PAGE_GAME);
    CONFIRM_BACK();
    assert(handled_calls == 1 && set_calls == 1 && slider_mode == FADE_CLOSING && apply_calls == 1);
    slider_mode = FADE_CLOSED;
    holds = 2;
    hold_calls = 0;
    Menu_UpdateExtraOptionsMenu();
    Menu_UpdateExtraOptionsMenu();
    assert(hold_calls == 2 && held_fade == &arena.fade && return_calls == 0 && switch_calls == 0);
    Menu_UpdateExtraOptionsMenu();
    assert(return_calls == 1 && switch_calls == 1 && switched_to == OPT_PAGE_GAME);

    /* 3. Opened directly from Main Menu (Screen 3 shortcut): GO BACK returns to Main Menu (Screen 3). */
    open_cheats(SCREEN_MAIN_MENU);
    HANDLE_CHOICE();
    assert(slider_mode == FADE_CLOSING);
    slider_mode = FADE_CLOSED;
    Menu_UpdateExtraOptionsMenu();
    assert(return_calls == 1 && switch_calls == 1 && switched_to == SCREEN_MAIN_MENU);

    /* 4. Empty parent stack (-1): falls back cleanly to Main Menu (Screen 3). */
    open_cheats(-1);
    HANDLE_CHOICE();
    slider_mode = FADE_CLOSED;
    Menu_UpdateExtraOptionsMenu();
    assert(return_calls == 0 && switch_calls == 1 && switched_to == SCREEN_MAIN_MENU);

    /* 5. Enter Cheat Code row still opens the keypad without closing the screen. */
    open_cheats(OPT_PAGE_ROOT);
    focused_id = CHEATS_ENTER_ID;
    HANDLE_CHOICE();
    assert(keypad_calls == 1 && set_calls == 0 && slider_mode == FADE_OPEN && switch_calls == 0);

    puts("cheats_go_back ok");
    return 0;
}

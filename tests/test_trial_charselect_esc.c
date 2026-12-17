/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ESC maps to B (event 2) on the Trials character select screen, which dispatches to
 * Selection_CancelCharacterConfirmation. Under RAGE_NATIVE_SETTINGS, pressing B/ESC while browsing characters in
 * 1 Player Trials (controllerMode 1) must begin the exit transition (phase 5, timer 4, result 3) instead of staying
 * stuck on owner 7. */
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "MENU/SELECTION_DISPATCHCHARACTERSELECTIONEVENT.H"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern s32 Selection_CancelCharacterConfirmation(s32 unused0, s32 unused1, s32 entryId);

Shared_Game g_gameSettings;
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_characterSelectionMenu;
#else
SelectionScreenState *g_characterSelectionMenu;
#endif
ResidentEventHandlerEntry g_characterSelectionEventTable[1];

static struct {
    SelectionScreenState menu;
    char overlay_stub[64];
} arena;

#if __SIZEOF_POINTER__ > 4
enum { ARENA_WORD = 0x80400000u };

u32 n64c_guest_word(const void *host)
{
    uintptr_t a = (uintptr_t)host, b = (uintptr_t)&arena;
    if (!host) return 0;
    if (a >= b && a < b + sizeof arena) return ARENA_WORD + (u32)(a - b);
    return 0;
}

void *n64c_guest_pointer(u32 word)
{
    if (word >= ARENA_WORD && word < ARENA_WORD + sizeof arena)
        return (char *)&arena + (word - ARENA_WORD);
    return 0;
}

void *n64c_guest_callback(u32 word)
{
    (void)word;
    return 0;
}
#endif

static int handled_calls;
static int set_slot_calls;
static int preview_update_calls;
static int refresh_variant_calls;

void MarkMenuEventHandled(void) { handled_calls++; }
void SmpOverlay_SetSlotValue(s32 overlay, s32 entry, s32 value) { (void)overlay; (void)entry; (void)value; set_slot_calls++; }
void Preview_SetPreviewTransformUpdate(void *target, s32 flag) { (void)target; (void)flag; preview_update_calls++; }
void Menu_RefreshPlayerCharacterVariants(s32 entry) { (void)entry; refresh_variant_calls++; }
void Menu_CyclePlayerCharacterVariant(int entry) { (void)entry; }
void SoundElement_PlayFlatSound(s32 sound) { (void)sound; }
s32 Widget_ListHasFlag100(s32 widget) { (void)widget; return 0; }
s32 SmpOverlay_GetSlotValue(s32 overlay, s32 entry) { (void)overlay; (void)entry; return 0; }
s32 SmpOverlay_GetSlotNodeId(s32 overlay, s32 entry) { (void)overlay; (void)entry; return 0; }
void Menu_ApplySlotValueGfx(s32 entry, s32 choice) { (void)entry; (void)choice; }
__attribute__((no_instrument_function)) void __cyg_profile_func_enter(void *fn, void *site) { (void)fn; (void)site; }
__attribute__((no_instrument_function)) void __cyg_profile_func_exit(void *fn, void *site) { (void)fn; (void)site; }

static int failed;
static void check(const char *name, int ok)
{
    printf("%s: %s\n", name, ok ? "passed" : "FAILED");
    failed |= !ok;
}

static void reset_state(s8 controller_mode, s32 selection_state)
{
    memset(&arena, 0, sizeof arena);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_gameSettings.controllerMode = controller_mode;
    arena.menu.phase = 3;
    arena.menu.timer = 0;
    arena.menu.result = -1;
    arena.menu.players[0].selectionState = selection_state;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(arena.menu.slotOverlay, arena.overlay_stub);
    GUEST_SET(g_characterSelectionMenu, &arena.menu);
#else
    arena.menu.slotOverlay = (struct SmpOverlaySlotsView *)arena.overlay_stub;
    g_characterSelectionMenu = &arena.menu;
#endif
    handled_calls = 0;
    set_slot_calls = 0;
    preview_update_calls = 0;
    refresh_variant_calls = 0;
}

int main(void)
{
    /* 1 Player Trials (controllerMode 1): B/ESC while browsing leaves character select. */
    reset_state(1, 1);
    Selection_CancelCharacterConfirmation(0, 2, 0);
    check("trials_1p_esc_marks_handled", handled_calls == 1);
    check("trials_1p_esc_starts_exit", arena.menu.phase == 5 && arena.menu.timer == 4 && arena.menu.result == 3);

    /* 2 Player Trials (controllerMode 2): B/ESC while browsing still leaves character select. */
    reset_state(2, 1);
    Selection_CancelCharacterConfirmation(0, 2, 0);
    check("trials_2p_esc_starts_exit", arena.menu.phase == 5 && arena.menu.timer == 4 && arena.menu.result == 3);

    /* Confirmed player (state 3): B/ESC cancels confirmation back to browsing without leaving the screen. */
    reset_state(1, 3);
    Selection_CancelCharacterConfirmation(0, 2, 0);
    check("trials_1p_esc_cancels_confirmed_slot",
          arena.menu.players[0].selectionState == 1 && arena.menu.phase == 3 && arena.menu.result == -1 &&
          set_slot_calls == 1 && preview_update_calls == 1 && refresh_variant_calls == 1);

    return failed;
}

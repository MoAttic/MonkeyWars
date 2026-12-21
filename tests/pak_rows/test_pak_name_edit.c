/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The name entry edits and the screen exit of the pak interface on the 64 bit build: the character wrap at both ends of
   the printable range, the cursor move and its sound, and the exit focus chosen by the controller mode. */
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/AIPROFILE.H"
#include "COMMON/ENTRYRECAT6C.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NAME.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "FRONTEND/PAKMENU.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern void test_guest_arena(void *base, size_t size);
extern unsigned int test_guest_word(const void *host);

extern void PAKInterface_IncrementNameCharacter(s32 player);
extern void PAKInterface_DecrementNameCharacter(s32 player);
extern s32 PAKInterface_MoveNameCursorForward(s32 unusedA, s32 unusedB, s32 index, s32 mode);
extern void PAKInterface_BeginScreenExit(s32 focusEntry);

enum { PLAYERS = 4, CURSOR_LAST = 6 };

static struct {
    struct PakMenuController menu;
    struct WidgetFlagsView widget;
    char root_token, list_token;
} arena;

__typeof__(g_pakProfileScreenState) g_pakProfileScreenState;
__typeof__(g_gameSettings) g_gameSettings;

static int lookups;
static void *lookup_root[8];
static s32 lookup_player[8];
static int sounds;
static s32 last_sound;
static int deactivations;

void *SmpOverlay_GetSlotValue(void *root, s32 player) {
    assert(lookups < 8);
    lookup_root[lookups] = root;
    lookup_player[lookups++] = player;
    return &arena.widget;
}

void SoundElement_PlayFlatSound(s32 id) {
    ++sounds;
    last_sound = id;
}

void Tsmos_DeactivateControllerState(void) { ++deactivations; }

static struct PakMenuController *menu(void) { return &arena.menu; }

static void set_up(void) {
    memset(&arena, 0, sizeof arena);
    test_guest_arena(&arena, sizeof arena);
    g_pakProfileScreenState.gword = test_guest_word(&arena.menu);
    arena.menu.root = (s32)test_guest_word(&arena.root_token);
    lookups = 0;
    sounds = 0;
    last_sound = 0;
    deactivations = 0;
}

static unsigned int character_of(int player, int cursor) { return menu()->players[player].name[cursor].available; }

static void set_character(int player, int cursor, unsigned int value) {
    menu()->players[player].nameCursor = cursor;
    menu()->players[player].name[cursor].available = (unsigned char)value;
}

static void test_increment_wraps_and_defaults(void) {
    set_up();
    menu()->selected[2] = 5;
    set_character(2, 3, 65);
    PAKInterface_IncrementNameCharacter(2);
    assert(character_of(2, 3) == 66 && menu()->selected[2] == 0);
    assert(lookups == 1 && lookup_root[0] == &arena.root_token && lookup_player[0] == 2);
    set_character(2, 3, 89);
    PAKInterface_IncrementNameCharacter(2);
    assert(character_of(2, 3) == 90);
    PAKInterface_IncrementNameCharacter(2); /* Z wraps to a space */
    assert(character_of(2, 3) == 32);
    set_character(2, 3, 0); /* an empty character starts from A, so the step lands on B */
    PAKInterface_IncrementNameCharacter(2);
    assert(character_of(2, 3) == 66);
    assert(character_of(1, 3) == 0 && character_of(2, 2) == 0); /* other panels and characters stay as they were */
}

static void test_decrement_wraps_and_defaults(void) {
    set_up();
    menu()->selected[1] = 5;
    set_character(1, 0, 66);
    PAKInterface_DecrementNameCharacter(1);
    assert(character_of(1, 0) == 65 && menu()->selected[1] == 0);
    assert(lookups == 1 && lookup_player[0] == 1);
    set_character(1, 0, 33);
    PAKInterface_DecrementNameCharacter(1);
    assert(character_of(1, 0) == 32);
    PAKInterface_DecrementNameCharacter(1); /* below the space wraps to Z */
    assert(character_of(1, 0) == 90);
    set_character(1, 0, 0); /* an empty character starts from A, so the step lands on the character before it */
    PAKInterface_DecrementNameCharacter(1);
    assert(character_of(1, 0) == 64);
}

static void test_cursor_move_only_in_name_entry_state(void) {
    set_up();
    menu()->players[1].state = 11;
    menu()->players[1].nameCursor = 2;
    menu()->players[1].nameTimer = 9;
    assert(PAKInterface_MoveNameCursorForward(0, 0, 1, 1) == 0);
    assert(lookups == 0 && sounds == 0 && menu()->players[1].nameCursor == 2 && menu()->players[1].nameTimer == 9);
}

static void test_cursor_move_modes(void) {
    set_up();
    menu()->players[1].state = 12;
    menu()->players[1].nameCursor = 2;
    menu()->players[1].nameTimer = 9;
    menu()->list.gword = test_guest_word(&arena.list_token);
    /* Mode 0 only restarts the timer and marks the phase. */
    assert(PAKInterface_MoveNameCursorForward(0, 0, 1, 0) == 0);
    assert(menu()->players[1].nameTimer == 0 && menu()->players[1].namePhase == 2);
    assert(menu()->players[1].nameCursor == 2 && sounds == 0 && arena.widget.alpha == 0);
    assert(lookups == 1 && lookup_root[0] == &arena.list_token && lookup_player[0] == 1);
    /* Mode 1 moves on, defaults an empty character, lights the widget and plays the sound. Only the low 16 bits of the
       index pick the panel. */
    assert(PAKInterface_MoveNameCursorForward(0, 0, 0x10001, 1) == 0);
    assert(menu()->players[1].nameCursor == 3 && character_of(1, 3) == 65);
    assert(arena.widget.alpha == 0xFF && sounds == 1 && last_sound == 3700);
    /* A character already set stays as it is, and the cursor stops at the last character. */
    set_character(1, CURSOR_LAST, 70);
    assert(PAKInterface_MoveNameCursorForward(0, 0, 1, 1) == 0);
    assert(menu()->players[1].nameCursor == CURSOR_LAST && character_of(1, CURSOR_LAST) == 70 && sounds == 2);
}

static void test_screen_exit_focus(void) {
    static const int expected[5] = {7, 9, 7, 7, 10};
    int mode;
    for (mode = 0; mode < 5; ++mode) {
        set_up();
        g_gameSettings.controllerMode = (unsigned char)mode;
        PAKInterface_BeginScreenExit(-2);
        assert(menu()->focus == expected[mode] && menu()->ready == 5 && menu()->timer == 4 && deactivations == 1);
    }
    set_up();
    g_gameSettings.controllerMode = 9; /* a mode with no destination leaves the default */
    PAKInterface_BeginScreenExit(-2);
    assert(menu()->focus == -2);
    set_up();
    g_gameSettings.controllerMode = 1;
    PAKInterface_BeginScreenExit(3); /* a chosen destination is kept whatever the mode */
    assert(menu()->focus == 3 && menu()->ready == 5 && menu()->timer == 4);
}

int main(void) {
    test_increment_wraps_and_defaults();
    test_decrement_wraps_and_defaults();
    test_cursor_move_only_in_name_entry_state();
    test_cursor_move_modes();
    test_screen_exit_focus();
    puts("pak_name_edit: ok");
    return 0;
}

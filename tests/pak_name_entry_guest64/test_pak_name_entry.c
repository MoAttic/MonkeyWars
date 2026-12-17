/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Physical keyboard typing beside the gamepad letter picker on the Controller Pak profile name entry, player state 12.
   The picker side runs the game's own state 12 functions: PAKInterface_HandlePakMenuConfirm and
   PAKInterface_HandleNextPanelSelection step the letter, PAKInterface_MoveNameCursorForward and
   PAKInterface_MoveNameCursorBackward move the cursor, PAKInterface_HandlePlayerPanelBack blanks a letter and
   PAKInterface_ActivatePlayerPanelAction takes the name. The keyboard side is the shim's name entry queue fed the way
   the input layer feeds it and drained by the screen frame's PAKInterface_TypeNameKeys. Both act on one name record in
   the same frames, with no mode switch. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NAME.H"
#include "FRONTEND/PAKMENU.H"
#include "ui/n64c_name_entry.h"
#include "TYPES.H"

extern s32 PAKInterface_HandlePakMenuConfirm(s32 unused0, s32 unused1, s32 packedPlayerEvent, s32 pressState, s32 fifth);
extern s32 PAKInterface_HandleNextPanelSelection(s32 unusedWidget, s32 unusedEventId, s32 playerEntryId,
                                                 s32 selectionPressed, s32 fifth);
extern s32 PAKInterface_MoveNameCursorForward(s32 unusedA, s32 unusedB, s32 index, s32 mode);
extern s32 PAKInterface_MoveNameCursorBackward(s32 unused0, s32 unused1, s32 playerEntryId, s32 selectionPressed);
extern s32 PAKInterface_HandlePlayerPanelBack(void *unused0, void *unused1, u16 player);
extern s32 PAKInterface_ActivatePlayerPanelAction(s32 unused0, s32 unused1, s32 playerEntryId);
extern void PAKInterface_TypeNameKeys(void);
extern void PAKInterface_ClearNameEntry(void);

extern int pak_stub_empty_slot;
extern int pak_stub_refreshes;
extern void pak_stub_reset(void);

#define BASE 0x80100000u
#define SLOTS 7
#define LABELS 0x4000
#define LABEL_SIZE 0x40
#define ITEMS 0x5000

N64cGuestPtr g_pakProfileScreenState;
_Alignas(16) static unsigned char arena[0x6000];
_Static_assert(sizeof(struct PakMenuController) <= LABELS, "the screen fits below the labels");
_Static_assert(sizeof(struct WidgetLabelTextView) <= LABEL_SIZE, "a label fits its stride");

void *n64c_guest_pointer(unsigned int word)
{
    if (word == 0) return 0;
    assert(word >= BASE && word - BASE < sizeof arena);
    return arena + (word - BASE);
}

unsigned int n64c_guest_word(const void *host)
{
    const unsigned char *p = host;
    if (!p) return 0;
    assert(p >= arena && p < arena + sizeof arena);
    return BASE + (unsigned int)(p - arena);
}

static struct PakMenuController *screen(void) { return (struct PakMenuController *)arena; }
static PakProfilePanelState *panel(void) { return &screen()->players[0]; }
static Shared_Item *item(int j) { return (Shared_Item *)(arena + ITEMS + j * sizeof(Shared_Item)); }

/* The name widgets PAKInterface_RefreshPlayerPanel lays out for state 12: one label per slot whose text is the slot. */
MenuWidget *Node_FindWidgetByResourceId(void *root, s32 id)
{
    (void)root;
    assert(id == 755);
    return (MenuWidget *)item(0);
}

static void lay_out_name_widgets(void)
{
    for (int j = 0; j < SLOTS; ++j) {
        struct WidgetLabelTextView *label = (struct WidgetLabelTextView *)(arena + LABELS + j * LABEL_SIZE);
        label->text.gword = n64c_guest_word(&panel()->name[j].available);
        item(j)->flags = 0x10;
        item(j)->label.gword = n64c_guest_word(label);
        item(j)->next.gword = j + 1 < SLOTS ? n64c_guest_word(item(j + 1)) : 0;
    }
}

/* The panel as PAKInterface_RefreshPlayerPanel opens state 12: 'A' in the first slot, the rest empty. */
static void open_name_entry(int phase)
{
    memset(arena, 0, sizeof arena);
    g_pakProfileScreenState.gword = BASE;
    pak_stub_reset();
    n64c_name_entry_reset();
    screen()->phase = phase;
    panel()->state = 12;
    panel()->name[0].available = 'A';
    panel()->namePhase = 2;
    lay_out_name_widgets();
}

/* One game frame then one input sample, with the keyboard playing for player 1 (port 0). */
static void frame(void)
{
    PAKInterface_TypeNameKeys();
    n64c_name_entry_tick(0);
}

static void key(int ch) { assert(n64c_name_entry_offer(N64C_NAME_KEY_CHAR, ch)); }
static void type(const char *text)
{
    while (*text) key(*text++);
}
static void backspace(void) { assert(n64c_name_entry_offer(N64C_NAME_KEY_BACKSPACE, 0)); }
static void enter(void) { assert(n64c_name_entry_offer(N64C_NAME_KEY_CONFIRM, 0)); }
static void escape(void) { assert(n64c_name_entry_offer(N64C_NAME_KEY_CANCEL, 0)); }

static void pad_up(void) { PAKInterface_HandlePakMenuConfirm(0, 0, 0, 1, 0); }
static void pad_down(void) { PAKInterface_HandleNextPanelSelection(0, 0, 0, 1, 0); }
static void pad_right(void) { PAKInterface_MoveNameCursorForward(0, 0, 0, 1); }
static void pad_left(void) { PAKInterface_MoveNameCursorBackward(0, 0, 0, 1); }
static void pad_b(void) { PAKInterface_HandlePlayerPanelBack(0, 0, 0); }
static void pad_a(void) { PAKInterface_ActivatePlayerPanelAction(0, 0, 0); }

/* The name slots as text, an empty slot as '_'. */
static void slots_are(const char *want, int cursor)
{
    char got[SLOTS + 1];
    for (int j = 0; j < SLOTS; ++j) got[j] = panel()->name[j].available ? (char)panel()->name[j].available : '_';
    got[SLOTS] = 0;
    if (strcmp(got, want) != 0 || panel()->nameCursor != cursor) {
        fprintf(stderr, "slots '%s' cursor %d, want '%s' cursor %d\n", got, panel()->nameCursor, want, cursor);
        assert(0);
    }
}

/* The confirm moved the panel to state 16 with the name in the empty record slot. */
static void saved_name_is(const char *want)
{
    const char *got = (const char *)panel()->records[pak_stub_empty_slot].name;
    if (panel()->state != 16 || panel()->record != pak_stub_empty_slot || strncmp(got, want, 8) != 0) {
        fprintf(stderr, "state %d record %d name '%.8s', want state 16 record %d name '%s'\n", panel()->state,
                panel()->record, got, pak_stub_empty_slot, want);
        assert(0);
    }
}

static void test_typing_creates_the_profile(void)
{
    open_name_entry(0);
    frame();
    type("rage");
    frame();
    slots_are("RAGE __", 4);
    enter();
    frame();
    saved_name_is("RAGE");
    assert(pak_stub_refreshes == 1);
}

static void test_digits_and_space(void)
{
    open_name_entry(0);
    frame();
    type("mo 64");
    enter();
    frame();
    saved_name_is("MO 64");
}

static void test_backspace(void)
{
    open_name_entry(0);
    frame();
    type("bobx");
    backspace();
    frame();
    slots_are("BOB ___", 3);
    backspace();
    backspace();
    backspace();
    frame();
    slots_are(" ______", 0);
    backspace();
    frame();
    slots_are(" ______", 0);
    type("ace");
    enter();
    frame();
    saved_name_is("ACE");
}

/* Seven characters fill the name. The seventh sits under the cursor, so backspace drops it. */
static void test_full_name(void)
{
    open_name_entry(0);
    frame();
    type("abcdefgh");
    frame();
    slots_are("ABCDEFH", 6);
    backspace();
    frame();
    slots_are("ABCDEF ", 6);
    backspace();
    frame();
    slots_are("ABCDE _", 5);
    enter();
    frame();
    saved_name_is("ABCDE");
}

/* Backspace inside the name pulls the rest back one slot. */
static void test_backspace_inside_the_name(void)
{
    open_name_entry(0);
    frame();
    type("abcd");
    frame();
    pad_left();
    pad_left();
    slots_are("ABCD __", 2);
    backspace();
    frame();
    slots_are("ACD ___", 1);
    pad_a();
    saved_name_is("ACD");
}

/* The pad picker alone works as it always did while the keyboard entry is up. */
static void test_picker_alone(void)
{
    open_name_entry(0);
    frame();
    assert(n64c_name_entry_screen_up());
    pad_up();
    slots_are("B______", 0);
    pad_right();
    slots_are("BA_____", 1);
    pad_up();
    pad_up();
    pad_down();
    slots_are("BB_____", 1);
    pad_b();
    slots_are("B _____", 1);
}

/* Pad steps and typed keys in the same frames edit one name with no mode switch. */
static void test_picker_and_keys_together(void)
{
    open_name_entry(0);
    frame();
    pad_up();
    pad_right();
    key('k');
    frame();
    slots_are("BK ____", 2);
    pad_left();
    pad_up();
    pad_right();
    key('z');
    frame();
    slots_are("BLZ ___", 3);
    type("x");
    frame();
    slots_are("BLZX __", 4);
    pad_a();
    saved_name_is("BLZX");
}

static void test_escape_cancels(void)
{
    open_name_entry(0);
    frame();
    type("zz");
    escape();
    type("q");
    frame();
    assert(panel()->state == 14);
    assert(pak_stub_refreshes == 1);
    slots_are("ZZ ____", 2);
    assert(!n64c_name_entry_screen_up());
    panel()->state = 12;
    frame();
    frame();
    slots_are("ZZ ____", 2);

    open_name_entry(7);
    frame();
    escape();
    frame();
    assert(panel()->state == 26);
    assert(panel()->next == 23);
}

/* The canonical B button still blanks the letter under the cursor, it does not cancel. */
static void test_pad_b_keeps_its_meaning(void)
{
    open_name_entry(0);
    frame();
    type("ab");
    frame();
    pad_left();
    pad_b();
    assert(panel()->state == 12);
    slots_are("A  ____", 1);
}

/* Keys reach only the panel of the player the keyboard plays for, and only while it is entering a name. */
static void test_keys_follow_the_keyboard_player(void)
{
    open_name_entry(0);
    assert(!n64c_name_entry_offer(N64C_NAME_KEY_CHAR, 'a'));
    PAKInterface_TypeNameKeys();
    n64c_name_entry_tick(1);
    assert(!n64c_name_entry_screen_up());
    assert(!n64c_name_entry_offer(N64C_NAME_KEY_CHAR, 'a'));
    PAKInterface_TypeNameKeys();
    n64c_name_entry_tick(-1);
    assert(!n64c_name_entry_screen_up());
    frame();
    assert(n64c_name_entry_screen_up());
    assert(!n64c_name_entry_offer(N64C_NAME_KEY_CHAR, '!'));
}

/* Keys queued for a panel that left the entry die with it. */
static void test_keys_die_with_the_entry(void)
{
    open_name_entry(0);
    frame();
    key('q');
    pad_a();
    frame();
    panel()->state = 12;
    frame();
    frame();
    slots_are("A______", 0);
}

/* A full pak sends the confirm to the pak error state, as the pad's A does. */
static void test_enter_on_a_full_pak(void)
{
    open_name_entry(0);
    pak_stub_empty_slot = -1;
    frame();
    type("x");
    enter();
    frame();
    assert(panel()->state == 3);
}

/* The window thread ticks faster than the 30Hz game loop (60Hz/120Hz displays or paused polls). Repeated input ticks
   between game frames must keep the entry active and keep every queued key intact. */
static void test_many_input_ticks_between_game_frames(void)
{
    open_name_entry(0);
    frame();
    for (int i = 0; i < 6; ++i) {
        n64c_name_entry_tick(0);
        assert(n64c_name_entry_screen_up());
    }
    type("monkey");
    for (int i = 0; i < 6; ++i) {
        n64c_name_entry_tick(0);
        assert(n64c_name_entry_screen_up());
    }
    frame();
    slots_are("MONKEY ", 6);
    enter();
    n64c_name_entry_tick(0);
    n64c_name_entry_tick(0);
    frame();
    saved_name_is("MONKEY");
    assert(!n64c_name_entry_screen_up());
}

/* Closing the Pak screen clears active name entry and drops any queued keys. */
static void test_clear_name_entry_drops_keys(void)
{
    open_name_entry(0);
    frame();
    type("hi");
    PAKInterface_ClearNameEntry();
    assert(!n64c_name_entry_screen_up());
    assert(!n64c_name_entry_offer(N64C_NAME_KEY_CHAR, 'z'));
    frame();
    slots_are("A______", 0);
}

/* When player 2 holds the keyboard and both panels are in state 12, player 1's take must not drop player 2's keys. */
static void test_player_two_keys_survive_player_zero_poll(void)
{
    open_name_entry(0);
    screen()->players[1].state = 12;
    screen()->players[1].name[0].available = 'A';
    screen()->players[1].namePhase = 2;
    PAKInterface_TypeNameKeys();
    n64c_name_entry_tick(1);
    assert(n64c_name_entry_screen_up());
    type("p2");
    PAKInterface_TypeNameKeys();
    slots_are("A______", 0);
    assert(screen()->players[1].name[0].available == 'P');
    assert(screen()->players[1].name[1].available == '2');
    assert(screen()->players[1].nameCursor == 2);
}

int main(void)
{
    test_typing_creates_the_profile();
    test_digits_and_space();
    test_backspace();
    test_full_name();
    test_backspace_inside_the_name();
    test_picker_alone();
    test_picker_and_keys_together();
    test_escape_cancels();
    test_pad_b_keeps_its_meaning();
    test_keys_follow_the_keyboard_player();
    test_keys_die_with_the_entry();
    test_enter_on_a_full_pak();
    test_many_input_ticks_between_game_frames();
    test_clear_name_entry_drops_keys();
    test_player_two_keys_survive_player_zero_poll();
    puts("pak name entry: keyboard and picker pass");
    return 0;
}

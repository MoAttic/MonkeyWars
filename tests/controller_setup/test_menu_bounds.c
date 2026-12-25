/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The menu code refuses slots, notes and keyframe inputs out of range, a menu cursor with nowhere to go stays put, and a
 * box measures without overflow at unusual target sizes. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/CACHE_ALLOCATERESOURCE.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/TEXTLAYERMETRICS.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "MENU/OPTION_AND_TEXT_LAYER_VIEWS.H"
#include "MENU/PAK_DIRECTORY_VIEWS.H"
#include "test_check.h"

#include <math.h>
#include <string.h>

extern float g_menuTextDefaultScale;
extern s32 g_hudReferenceViewportWidth;
extern s32 g_hudReferenceViewportHeight;
extern void Menu_MoveMenuCursor(MenuBuildState *menu, u8 dir);
extern void Menu_MeasureMenuText(MenuBuildEntry *text, CItemInfo *metrics);
extern s32 Note_ReadNoteInfo(s32 ch, s32 index, s32 *exists, u8 *name, u8 *ext, s32 *size, u8 *company, u8 *code);
extern s32 Note_FindFreeNoteExtension(s32 ch, u8 *ext);
extern s32 Note_FindNoteByName(void *name, s32 channel, s32 *noteIndex);
extern s32 Note_GetNoteGameName(s32 index, s32 entry, char **out);
extern s32 Note_GetNotePageCount(s32 index, s32 entry, s32 *out);
extern s32 Note_CountFreeNotes(s32 ch, s32 *count);
extern s32 Note_GetStatus(s32 index);
extern s32 Note_IsChannelReady(s32 index);
extern u32 Note_BytesToPakPages(u32 bytes);
extern void Note_EncodeNoteText(u8 *text, s8 *encodedText, s32 characterCount);
extern void Note_DecodeNoteText(u8 *encodedText, u8 *noteText, s32 characterCount);
extern CVector3 Track_EvaluateCameraSpline(SplineNode *nodes, s32 count, f32 w);
extern u32 Menu_TestBit(u8 *bits, s32 index);
extern void Menu_AssignBit(u8 *bits, s32 n, s32 set);

static int confirm_nothing(struct MenuBuildEntry *entry, struct MenuBuildState *menu, struct MessageList *list) {
    (void)entry, (void)menu, (void)list;
    return 0;
}

/** A cursor moves to the next entry it may rest on, and stays where it is when the menu has none. */
static void check_cursor(void) {
    static MenuBuildItem item;
    static MenuBuildEntry entries[3];
    static MenuBuildState menu;

    item.confirm = confirm_nothing;
    menu.entries = entries;
    menu.count = 3;
    for (int i = 0; i < 3; i++) {
        entries[i] = (MenuBuildEntry){.definition = &item, .alpha = 1};
    }
    menu.selected = 0;
    Menu_MoveMenuCursor(&menu, 19);
    Test_Check(menu.selected == 0, "a menu with nothing to rest on keeps its cursor");

    entries[2].flags = 0x1800000u;
    Menu_MoveMenuCursor(&menu, 19);
    Test_Check(menu.selected == 2, "the cursor passes the entry it may not rest on");

    entries[2].alpha = 0; /* a step of zero on an entry that is no longer one to rest on */
    entries[2].flags = 0;
    Menu_MoveMenuCursor(&menu, 19);
    Test_Check(menu.selected == 2, "a step that goes nowhere ends");

    menu.count = 0;
    menu.selected = 0;
    Menu_MoveMenuCursor(&menu, 19);
    Test_Check(menu.selected == 0, "an empty menu has no cursor to move");
}

/** Writes a note of a card into the cached directory. */
static void put_note(NoteState *note, const char *name, const char *ext) {
    u8 text[17] = {0};

    note->file_size = 512;
    memcpy(text, name, strlen(name) + 1);
    Note_EncodeNoteText(text, (s8 *)note->game_name, (s32)strlen(name));
    memset(text, 0, sizeof text);
    memcpy(text, ext, strlen(ext) + 1);
    Note_EncodeNoteText(text, (s8 *)note->ext_name, (s32)strlen(ext));
}

static void check_notes(void) {
    static PakDirectory cards[4];
    struct {
        u8 name[17];
        u8 guard;
    } out = {.guard = 0x5A};
    u8 ext[5] = {0};
    u8 company[3];
    u8 code[5];
    s32 exists = 0;
    s32 size = 0;
    s32 index = -1;
    s32 count = -1;
    char *text = NULL;

    g_controllerPakNoteLists = cards;
    g_controllerPakChannelStates[0] = 3;
    g_controllerPakChannelStatuses[0] = 0;

    put_note(&cards[0].notes[0], "ABCDEFGHIJKLMNOP", "A");
    Test_Check(Note_ReadNoteInfo(0, 0, &exists, out.name, ext, &size, company, code) == 0 && exists == 1 && size == 2,
               "a note reads");
    Test_Check(strcmp((char *)out.name, "ABCDEFGHIJKLMNOP") == 0 && out.guard == 0x5A,
               "a name of sixteen letters fits its seventeen bytes");
    Test_Check(Note_FindNoteByName("ABCDEFGHIJKLMNOP", 0, &index) == 1 && index == 0,
               "a name of sixteen letters is found");

    /* Extensions of another program: none, and a code outside the font. */
    cards[0].notes[1].file_size = 256;
    cards[0].notes[2].file_size = 256;
    memset(cards[0].notes[2].ext_name, 0x7F, sizeof cards[0].notes[2].ext_name);
    Test_Check(Note_FindFreeNoteExtension(0, ext) == 0 && ext[0] == 'B', "only the letters take an extension");

    Test_Check(Note_CountFreeNotes(0, &count) == 0 && count == 13, "three notes are taken");
    Test_Check(Note_GetNoteGameName(0, 16, &text) == -2 && Note_GetNoteGameName(0, -1, &text) == -2 &&
                   Note_GetNoteGameName(4, 0, &text) == -2 && Note_GetNoteGameName(-1, 0, &text) == -2 && text == NULL,
               "a note or port out of range has no name");
    Test_Check(Note_GetNotePageCount(0, 16, &size) == -2, "a note out of range has no size");
    Test_Check(Note_GetStatus(4) == -2 && Note_GetStatus(-1) == -2 && !Note_IsChannelReady(4), "a port out of range");

    g_controllerPakNoteLists = NULL;
    Test_Check(Note_ReadNoteInfo(0, 0, &exists, out.name, ext, &size, company, code) == -2 &&
                   Note_CountFreeNotes(0, &count) == -2 && Note_FindNoteByName("A", 0, NULL) == 0,
               "a freed directory is not read");
    g_controllerPakChannelStates[0] = 0;

    Test_Check(Note_BytesToPakPages(0) == 0 && Note_BytesToPakPages(1) == 1 &&
                   Note_BytesToPakPages(0xFFFFFFFFu) == 0x1000000u,
               "the page count never wraps");
    u8 untouched[2] = {7, 7};
    Note_DecodeNoteText(untouched, untouched + 1, 0);
    Test_Check(untouched[0] == 7 && untouched[1] == 7, "no characters write nothing");
}

static void check_tracks(void) {
    SplineNode nodes[2] = {{.p = {1.0f, 2.0f, 3.0f}, .w = 0.0f}, {.p = {4.0f, 5.0f, 6.0f}, .s = 1.0f, .w = 1.0f}};
    CVector3 point = Track_EvaluateCameraSpline(nodes, 2, NAN);
    Test_Check(point.x == 1.0f && point.y == 2.0f && point.z == 3.0f, "a time that is no number takes the first node");
    point = Track_EvaluateCameraSpline(nodes, 2, INFINITY);
    Test_Check(point.x == 4.0f, "a time past the path takes the last node");
    point = Track_EvaluateCameraSpline(nodes, -1, 0.5f);
    Test_Check(point.x == 0.0f && point.y == 0.0f && point.z == 0.0f, "a path of no nodes is the origin");

    u8 bits[2] = {0, 0};
    Menu_AssignBit(bits, 9, 1);
    Menu_AssignBit(bits, -1, 1);
    Test_Check(bits[0] == 0 && bits[1] == 2 && Menu_TestBit(bits, 9) == 2 && Menu_TestBit(bits, -1) == 0,
               "a bit before the map is not touched");
}

/** A box item covers its share of the view at any target size, and a target or view with no size stays defined. */
static void check_measure(void) {
    static GameplayCamera camera;
    static MenuBuildState menu;
    static struct TextBoundsRecord23 box = {.width = 142, .height = 111};
    static const s32 targets[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}};
    MenuBuildEntry entry = {.type = 3, .resource = (intptr_t)&box, .menu = &menu, .x = 142, .y = 111};
    CItemInfo metrics;

    menu.owner = &camera.messageList;
    g_menuTextDefaultScale = 1.0f;
    for (size_t i = 0; i < sizeof targets / sizeof targets[0]; i++) {
        g_hudReferenceViewportWidth = targets[i][0];
        g_hudReferenceViewportHeight = targets[i][1];
        camera.viewWidth = (f32)targets[i][0];
        camera.viewHeight = (f32)targets[i][1];
        memset(&metrics, 0, sizeof metrics);
        Menu_MeasureMenuText(&entry, &metrics);
        Test_Check(metrics.width == 142 && metrics.height == 111, "the box keeps its size on the reference");
        Test_Check(metrics.left == targets[i][0] / 2 && metrics.right == metrics.left + 142, "the box starts at its place");
        Test_Check(metrics.m_Top == targets[i][1] / 2 && metrics.m_Bottom == metrics.m_Top + 111, "and ends below it");
    }

    g_hudReferenceViewportWidth = 0;
    camera.viewWidth = NAN;
    camera.viewHeight = INFINITY;
    memset(&metrics, 0, sizeof metrics);
    Menu_MeasureMenuText(&entry, &metrics);
    Test_Check(metrics.width == 0, "a view that is no number has no width");
}

int main(void) {
    check_cursor();
    check_notes();
    check_tracks();
    check_measure();
    puts("menu_bounds: ok");
    return 0;
}

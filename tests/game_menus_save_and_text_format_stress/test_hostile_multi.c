/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The multiplayer name entry, the debug value text, the game over timer and the track helpers
 * against players without a spinner, counters outside their buffers, odd tick rates, numbers that
 * are no number and odd screen sizes. */
#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_DEBUGFIELD.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "MENU/PAK_DIRECTORY_VIEWS.H"
#include "MENU/TRACK_EVALUATETRACKCOLOR.H"
#include "MENU/TRACK_EVALUATETRACKOPACITY.H"
#include "MULTI/SETUP_SETUPNAMESPINNER.H"
#include "test_check.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

extern s32 g_hudReferenceViewportWidth;
extern float g_frameElapsedTime;
extern char *Menu_GetDynamicItemText(MenuBuildEntry *widget);
extern s32 Setup_UpdateNameCursor(void *unused, MenuBuildState *menu);
extern s32 Setup_AppendNameCharacter(MenuBuildEntry *textEntry, MenuRules *menuRules);
extern s32 Setup_CompareByteSequence(u8 *a, u8 *b, s32 count);
extern void Multi_DecreaseGameOverTimer(struct MenuBuildEntry *entry, struct MenuBuildState *menu,
                                        struct MessageList *list);
extern s32 Multi_CompleteGameOverDelay(struct MenuBuildState *menu, struct MessageList *list);
extern CVector3 Track_EvaluateCameraSpline(SplineNode *nodes, s32 count, f32 w);
extern void Track_DrawLetterboxBorder(s32 inset);
extern int Menu_IsTrackRequestItem(PakDirectoryEntryKindView *rec);

#define COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

enum { SEATS = 8, SPINNERS = 4, NAME = 8, PAD_LEFT = 2, PAD_RIGHT = 1 };

static SharedPlayer s_players[SEATS];

static void seat_players(void) {
    g_gameSession.menu[0].m_Players = s_players;
}

/** A name entry appends only into a spinner whose counters lie inside the eight characters. */
static void check_append(void) {
    static const s32 bad[] = {INT_MIN, -1, NAME, NAME + 4, INT_MAX};
    u8 letter = 'Z';
    void *label = &letter;
    MenuBuildEntry entry = {0};
    MenuRules rules = {0};
    struct NameSpinnerEntry *spinner = &g_multiplayerNameEntryStates[0];
    struct NameSpinnerEntry before;

    entry.resource = (intptr_t)&label;
    Test_Check(Setup_AppendNameCharacter(NULL, &rules) == 0 &&
                   Setup_AppendNameCharacter(&entry, NULL) == 0,
               "nothing to append to");
    rules.player = &s_players[0];
    for (size_t i = 0; i < COUNT_OF(bad); ++i) {
        for (int which = 0; which < 2; ++which) {
            memset(spinner, 0, sizeof *spinner);
            *(which ? &spinner->value : &spinner->count) = bad[i];
            before = *spinner;
            Setup_AppendNameCharacter(&entry, &rules);
            Test_Check(memcmp(spinner->text, before.text, sizeof spinner->text) == 0 &&
                           spinner->value == before.value && spinner->count == before.count,
                       "a counter outside the name appends nothing");
        }
    }
    memset(spinner, 0, sizeof *spinner);
    for (int i = 0; i < 1337; ++i)
        Setup_AppendNameCharacter(&entry, &rules);
    Test_Check(spinner->count == NAME && spinner->value == NAME &&
                   strcmp((char *)spinner->text, "ZZZZZZZZ") == 0,
               "the name stops at eight characters");

    struct NameSpinnerEntry others[SPINNERS];
    memcpy(others, g_multiplayerNameEntryStates, sizeof others);
    for (int seat = SPINNERS; seat < SEATS; ++seat) {
        rules.player = &s_players[seat];
        Setup_AppendNameCharacter(&entry, &rules);
    }
    for (int i = 0; i < SPINNERS; ++i) {
        const struct NameSpinnerEntry *now = &g_multiplayerNameEntryStates[i];

        Test_Check(now->value == others[i].value && now->count == others[i].count &&
                       memcmp(now->text, others[i].text, sizeof now->text) == 0,
                   "a seat without a spinner");
    }
}

/** The spinner takes a stored name of any bytes without a terminator. */
static void check_spinner_setup(void) {
    NameSlotModel *model = calloc(1, sizeof *model);
    MenuBuildState menu = {0};

    Setup_SetupNameSpinner(NULL);
    Setup_SetupNameSpinner(&menu);
    menu.entries = (MenuBuildEntry *)model;
    for (int seat = 0; seat < SEATS; ++seat) {
        menu.selectionPlayer = &s_players[seat];
        Setup_SetupNameSpinner(&menu);
        for (int part = 0; part < SPINNERS; ++part)
            Test_Check((model->part[part].flags == 0x1800000u) ==
                           (part == (seat < SPINNERS ? seat : 0)),
                       "one name slot is lit");
    }
    static const struct {
        const char name[NAME + 1];
        int length;
    } cases[] = {{"        ", 0}, {"ABCDEFGH", 8}, {"AB      ", 2},
                 {"       Z", 8}, {"playing!", 0}, {"\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF", 8}};
    menu.selectionPlayer = &s_players[1];
    for (size_t i = 0; i < COUNT_OF(cases); ++i) {
        struct NameSpinnerEntry *spinner = &g_multiplayerNameEntryStates[1];

        memcpy(g_gameSettings.playerSettings[1].name, cases[i].name, NAME);
        memset(spinner, 0xFF, sizeof *spinner);
        Setup_SetupNameSpinner(&menu);
        Test_Check(spinner->count == cases[i].length && spinner->value == cases[i].length &&
                       spinner->text[cases[i].length] == 0 && spinner->timer == 0.0f,
                   "the spinner holds the trimmed name");
    }
    free(model);
}

/** The cursor stays inside the name and its blink timer runs at odd tick rates. */
static void check_name_cursor(void) {
    static const float rates[] = {1.0f, 37.0f, 984.0f};
    static struct ControllerProfile pad;
    MenuBuildState menu = {0};
    struct NameSpinnerEntry *spinner = &g_multiplayerNameEntryStates[2];
    const float step = g_frameElapsedTime;

    Test_Check(Setup_UpdateNameCursor(NULL, NULL) == 0, "no menu");
    menu.input = &pad;
    menu.selectionPlayer = &s_players[2];
    menu.selected = 1;
    memset(spinner, 0, sizeof *spinner);
    spinner->count = spinner->value = 3;
    pad.buttonState = PAD_RIGHT;
    Setup_UpdateNameCursor(NULL, &menu);
    Test_Check(spinner->value == 3, "the cursor stops after the last character");
    pad.buttonState = PAD_LEFT;
    for (int i = 0; i < 37; ++i)
        Setup_UpdateNameCursor(NULL, &menu);
    Test_Check(spinner->value == 0, "the cursor stops before the first character");
    spinner->value = INT_MIN;
    Setup_UpdateNameCursor(NULL, &menu);
    Test_Check(spinner->value == INT_MIN, "a negative cursor steps no further left");
    spinner->value = INT_MAX;
    pad.buttonState = PAD_RIGHT;
    Setup_UpdateNameCursor(NULL, &menu);
    Test_Check(spinner->value == INT_MAX, "a cursor past the end steps no further right");
    pad.buttonState = 0;
    for (size_t r = 0; r < COUNT_OF(rates); ++r) {
        spinner->timer = 0.0f;
        g_frameElapsedTime = 1.0f / rates[r];
        for (int i = 0; i < 20000; ++i) {
            Setup_UpdateNameCursor(NULL, &menu);
            Test_Check(spinner->timer >= 0.0f && spinner->timer < 15.0f, "the blink timer wraps");
        }
    }
    menu.selectionPlayer = &s_players[SPINNERS];
    Setup_UpdateNameCursor(NULL, &menu);
    g_frameElapsedTime = step;
}

/** The byte comparison answers for the last pair it reads. */
static void check_compare(void) {
    u8 a[2] = {'a', 0}, b[2] = {'a', 0}, c[2] = {'b', 0}, one[1] = {'a'};

    Test_Check(Setup_CompareByteSequence(one, one, 2) == 1, "a count of two reads one byte");
    Test_Check(Setup_CompareByteSequence(a, b, INT_MAX) == 1, "equal first bytes");
    Test_Check(Setup_CompareByteSequence(a, c, 0) == 0, "different first bytes");
    Test_Check(Setup_CompareByteSequence(a + 1, b + 1, INT_MIN + 1) == 1, "two empty strings");
}

static union {
    f32 f;
    s8 s8_value;
    s16 s16_value;
    s32 s32_value;
    u8 u8_value;
    u16 u16_value;
    u32 u32_value;
} s_value;

static void *read_value(void) {
    return &s_value;
}

static void *read_nothing(void) {
    return NULL;
}

/** The debug row formats any type, value and scale into its two fixed buffers. */
static void check_dynamic_text(void) {
    static const float scales[] = {1.0f, 0.0f, -0.0f, FLT_MIN, FLT_MAX, INFINITY, NAN};
    static const float values[] = {0.0f, -FLT_MAX, FLT_MAX, INFINITY, -INFINITY, NAN};
    static const u32 types[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 1337, UINT32_MAX};
    static char name[421];
    Shared_DebugField field = {0};
    MenuBuildEntry entry = {0};

    memset(name, '%', sizeof name - 1);
    Test_Check(Menu_GetDynamicItemText(NULL)[0] == 0, "no row, no text");
    Test_Check(Menu_GetDynamicItemText(&entry)[0] == 0, "no descriptor, no text");
    entry.resource = (intptr_t)&field;
    Test_Check(Menu_GetDynamicItemText(&entry)[0] == 0, "no reader, no text");
    field.get = (void *)read_nothing;
    Test_Check(Menu_GetDynamicItemText(&entry)[0] == 0, "no value, no text");
    field.get = (void *)read_value;
    for (int named = 0; named < 2; ++named) {
        field.name = named ? name : NULL;
        for (size_t t = 0; t < COUNT_OF(types); ++t) {
            for (size_t s = 0; s < COUNT_OF(scales); ++s) {
                for (size_t v = 0; v < COUNT_OF(values); ++v) {
                    field.type = types[t];
                    field.scale = scales[s];
                    s_value.f = values[v];
                    Test_Check(strlen(Menu_GetDynamicItemText(&entry)) < 64,
                               "the label ends inside its buffer");
                }
            }
        }
    }
    Test_Check(strlen(Menu_GetDynamicItemText(&entry)) == 63, "an overlong name is cut");
    field.name = NULL;
    field.scale = 1.0f;
    field.type = 8;
    s_value.u32_value = UINT32_MAX;
    Test_Check(strstr(Menu_GetDynamicItemText(&entry), "4294967296.00") != NULL,
               "the widest unsigned value");
    field.type = 3;
    s_value.s8_value = INT8_MIN;
    Test_Check(strstr(Menu_GetDynamicItemText(&entry), "-128.00") != NULL,
               "a signed byte keeps its sign");
}

/** The game over timer counts down at any tick rate and stops at zero. */
static void check_game_over_timer(void) {
    static const float rates[] = {1.0f, 37.0f, 984.0f};
    const float step = g_frameElapsedTime;

    for (size_t r = 0; r < COUNT_OF(rates); ++r) {
        g_frameElapsedTime = 1.0f / rates[r];
        g_gameSettings.counters.m_GameOverTimer = 1.0f;
        for (int i = 0; i < (int)rates[r] + 2; ++i) {
            Multi_DecreaseGameOverTimer(NULL, NULL, NULL);
            Test_Check(g_gameSettings.counters.m_GameOverTimer >= 0.0f,
                       "the timer never passes zero");
        }
        Test_Check(g_gameSettings.counters.m_GameOverTimer == 0.0f,
                   "one second of ticks ends the delay");
    }
    g_frameElapsedTime = INFINITY;
    g_gameSettings.counters.m_GameOverTimer = FLT_MAX;
    Multi_DecreaseGameOverTimer(NULL, NULL, NULL);
    Test_Check(g_gameSettings.counters.m_GameOverTimer == 0.0f, "an endless tick ends the delay");
    g_gameSettings.counters.m_GameOverTimer = INFINITY;
    g_frameElapsedTime = 1.0f;
    Test_Check(Multi_CompleteGameOverDelay(NULL, NULL) == 0, "a running timer completes nothing");
    g_gameSettings.counters.m_GameOverTimer = 0.0f;
    g_frameElapsedTime = step;
}

/** A spline of no, one or several nodes at any weight. */
static void check_spline(void) {
    static const float weights[] = {-INFINITY, -FLT_MAX, -1.0f,   0.0f,     0.5f, 1.0f,
                                    2.5f,      3.0f,     FLT_MAX, INFINITY, NAN};
    SplineNode *nodes = calloc(4, sizeof *nodes);

    for (int i = 0; i < 4; ++i) {
        nodes[i].p.x = (f32)i;
        nodes[i].s = (f32)i;
        nodes[i].w = (f32)i;
    }
    for (size_t i = 0; i < COUNT_OF(weights); ++i) {
        Test_Check(Track_EvaluateCameraSpline(NULL, 0, weights[i]).x == 0.0f,
                   "no nodes is the origin");
        Test_Check(Track_EvaluateCameraSpline(NULL, INT_MIN, weights[i]).z == 0.0f,
                   "a negative count is empty");
        Test_Check(Track_EvaluateCameraSpline(nodes + 3, 1, weights[i]).x == 3.0f,
                   "one node is its own path");
        for (s32 count = 2; count <= 4; ++count) {
            const CVector3 at = Track_EvaluateCameraSpline(nodes, count, weights[i]);
            Test_Check(at.x >= 0.0f && at.x <= (f32)(count - 1), "the point lies on the path");
        }
    }
    memset(nodes, 0, 4 * sizeof *nodes);
    Test_Check(Track_EvaluateCameraSpline(nodes, 4, 0.0f).x == 0.0f, "nodes on top of each other");
    free(nodes);
}

/** The two keyframe tracks of a resource, with no key, one key and times and weights at their ends.
 */
static void check_tracks(void) {
    static const float times[] = {-INFINITY, -FLT_MAX, -1.0f,   0.0f,     1.0f,
                                  1.5f,      2.0f,     FLT_MAX, INFINITY, NAN};
    static const s32 counts[] = {INT_MIN, -1, 0, 1, 3};
    struct TrackPack {
        u32 sections, offsets[2], bytes;
        s32 empty, track[2];
        f32 keys[3][5];
    } pack;
    Shared_MenuContext *context = g_cinemaSequenceState;
    void *resource = context->resource;

    memset(&pack, 0, sizeof pack);
    pack.sections = 2;
    pack.offsets[0] = (u32)offsetof(struct TrackPack, empty);
    pack.offsets[1] = (u32)offsetof(struct TrackPack, track);
    pack.bytes = sizeof pack;
    context->resource = &pack;
    for (size_t c = 0; c < COUNT_OF(counts); ++c) {
        pack.track[1] = counts[c];
        for (int key = 0; key < 3; ++key) {
            /* A position key is x, y, z, pad, time and an opacity key three words of padding,
             * value, time. */
            pack.keys[key][0] = (f32)key;
            pack.keys[key][3] = (f32)key / 2.0f;
            pack.keys[key][4] = (f32)key;
        }
        for (size_t t = 0; t < COUNT_OF(times); ++t) {
            const CVector3 color = Track_EvaluateTrackColor(times[t]);
            const f32 opacity = Track_EvaluateTrackOpacity(times[t]);

            Test_Check(color.x >= 0.0f && color.x <= 2.0f && color.y == 0.0f,
                       "the position lies between the keys");
            Test_Check(opacity >= 0.0f && opacity <= 1.0f, "the opacity is a fraction");
            if (counts[c] <= 0)
                Test_Check(color.x == 0.0f && opacity == 0.0f, "an empty track is zero");
        }
    }
    context->resource = resource;
}

/** The letterbox draws nothing on a screen it cannot frame, and only three kinds ask for a track.
 */
static void check_borders_and_requests(void) {
    static const s32 sizes[][2] = {{0, 0}, {0, 777},    {-1, 1999},    {1337, 0},
                                   {1, 1}, {419, 1999}, {20000, 10984}};
    const s32 width = g_hudReferenceViewportWidth, height = g_hudReferenceViewportHeight;

    for (size_t i = 0; i < COUNT_OF(sizes); ++i) {
        g_hudReferenceViewportWidth = sizes[i][0];
        g_hudReferenceViewportHeight = sizes[i][1];
        Track_DrawLetterboxBorder(-1);
        Track_DrawLetterboxBorder(sizes[i][1]);
        Track_DrawLetterboxBorder(INT_MAX);
    }
    g_hudReferenceViewportWidth = width;
    g_hudReferenceViewportHeight = height;

    PakDirectoryEntryKindView *record = calloc(1, sizeof *record);
    int requests = 0;
    for (int kind = 0; kind <= UINT8_MAX; ++kind) {
        for (int subtype = 0; subtype <= UINT8_MAX; ++subtype) {
            record->kind = (u8)kind;
            record->subtype = (u8)subtype;
            requests += Menu_IsTrackRequestItem(record);
        }
    }
    Test_Check(requests == 3, "three pairs of kind and subtype");
    free(record);
}

int main(void) {
    seat_players();
    check_append();
    check_spinner_setup();
    check_name_cursor();
    check_compare();
    check_dynamic_text();
    check_game_over_timer();
    check_spline();
    check_tracks();
    check_borders_and_requests();
    g_gameSession.menu[0].m_Players = NULL;
    return 0;
}

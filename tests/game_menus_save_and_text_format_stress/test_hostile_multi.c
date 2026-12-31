/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The debug value text, the game over timer and the track helpers against odd tick rates, numbers
 * that are no number and odd screen sizes. */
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
extern void Multi_DecreaseGameOverTimer(struct MenuBuildEntry *entry, struct MenuBuildState *menu,
                                        struct MessageList *list);
extern s32 Multi_CompleteGameOverDelay(struct MenuBuildState *menu, struct MessageList *list);
extern CVector3 Track_EvaluateCameraSpline(SplineNode *nodes, s32 count, f32 w);
extern void Track_DrawLetterboxBorder(s32 inset);
extern int Menu_IsTrackRequestItem(PakDirectoryEntryKindView *rec);

#define COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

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
    if (!nodes)
        abort();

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
    if (!record)
        abort();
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
    check_dynamic_text();
    check_game_over_timer();
    check_spline();
    check_tracks();
    check_borders_and_requests();
    return 0;
}

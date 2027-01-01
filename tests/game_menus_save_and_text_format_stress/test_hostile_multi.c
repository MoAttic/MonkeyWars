/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The track helpers against numbers that are no number and odd screen sizes. */
#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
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
extern CVector3 Track_EvaluateCameraSpline(SplineNode *nodes, s32 count, f32 w);
extern void Track_DrawLetterboxBorder(s32 inset);
extern int Menu_IsTrackRequestItem(PakDirectoryEntryKindView *rec);

#define COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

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
    check_spline();
    check_tracks();
    check_borders_and_requests();
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The listeners the real cameras set for the real event layer: a sound pans to the side of the
 * picture its place is drawn on, and the seats of one match do not hear the next one. The screen,
 * the mixer and the cache heap are stood in for. */
#include "camera_view.h"

#include <stdlib.h>

#include "CAMERA/CAMERA.H"
#include "COMMON/CACHE_ALLOCATERESOURCE.H"
#include "COMMON/CACHE_RELEASERESOURCE.H"
#include "COMMON/RESOURCELOCKSTATE.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "ONSCRN/HUD_DRAW.H"
#include "audio/s_events.h"
#include "audio/s_plugin.h"
#include "renderer/r_model.h"
#include "qcommon/com_seat.h"

enum { CUE = 1840, CACHE_BLOCKS = 4 };

static int voice_last;
static float voice_gain;
static float voice_pan;

/* The mixer: it keeps the gain and the pan of the last voice. */
int S_PlayCue(const char *, uint32_t, float gain, float pan, bool, const S_VoiceStart *) {
    voice_gain = gain;
    voice_pan = pan;
    return ++voice_last;
}

int S_VoiceStop(int, uint32_t) {
    return MOTECH_OK;
}

bool S_VoiceActive(int voice) {
    return voice == voice_last;
}

int S_VoiceGain(int, float gain) {
    voice_gain = gain;
    return MOTECH_OK;
}

int S_VoicePan(int, float pan) {
    voice_pan = pan;
    return MOTECH_OK;
}

int S_VoicePitch(int, float) {
    return MOTECH_OK;
}

/* The screen: an open target of the size of the view tests, on which nothing is drawn. */
void Hud_TargetSize(uint32_t *width, uint32_t *height) {
    *width = view_target_width;
    *height = view_target_height;
}

float Hud_TargetX(float x) {
    return x;
}

float Hud_TargetY(float y) {
    return y;
}

void Hud_Fill(float, float, float, float, uint8_t, uint8_t, uint8_t, uint8_t) {
}

void Hud_Flush(void) {
}

int R_ViewSet(int, const float[16], const float[16]) {
    return MOTECH_OK;
}

int R_ViewStepSet(int, const float[3], const float[2]) {
    return MOTECH_OK;
}

void ClearDepthRect(void *, s32, s32, s32, s32, s32);
void ClearDepthRect(void *, s32, s32, s32, s32, s32) {
}

/* The cache heap: a block is a handle that points at zeroed memory. */
static void *cache_blocks[CACHE_BLOCKS];

struct CacheResourceBlockView *Cache_AllocateResource(s32, s32 bytes, u32, const void *) {
    for (int i = 0; i < CACHE_BLOCKS; i++) {
        if (cache_blocks[i] == nullptr) {
            cache_blocks[i] = calloc(1, (size_t)bytes);
            assert(cache_blocks[i] != nullptr);
            return (void *)&cache_blocks[i];
        }
    }
    return nullptr;
}

void Cache_ReleaseResource(void *, void *resource) {
    void **block = (void **)resource;
    free(*block);
    *block = nullptr;
}

void Cache_DrainAndCompactResources(s32) {
}

static int read_table(const MoTechHost *, const char *, void **data, size_t *size) {
    static char table[] = "{\"cues\":[{\"id\":1840,\"path\":\"a\",\"gain\":1,\"loop\":false,"
                          "\"loop_start\":0,\"loop_end\":0,\"cents\":0,\"swing_base\":0,"
                          "\"swing_reach\":0,\"falloff\":2,\"release_us\":0,\"priority\":0}],\"tracks\":[]}";
    *data = table;
    *size = sizeof table - 1;
    return MOTECH_OK;
}

static void keep_table(const MoTechHost *, void *) {
}

static void log_nothing(const MoTechHost *, int, const char *) {
}

static const MoTechHost host = {
    .log = log_nothing, .pack_read = read_table, .pack_free = keep_table};

static S_EventSource sound_at(int seat, CVector3 place) {
    return (S_EventSource){.position = {place.x, place.y, place.z},
                           .gain = 1.0f,
                           .pitch = 1.0f,
                           .player = seat,
                           .spatial = true};
}

static int play_at(int seat, CVector3 place) {
    const S_EventSource source = sound_at(seat, place);
    return S_EventPlay(CUE, &source, nullptr);
}

static void stand(int seat, CVector3 place, float yaw, float pitch) {
    GameplayCamera *camera = &view_cams[seat];
    camera->floorSampleX = place.x;
    camera->floorSampleY = place.y;
    camera->floorSampleZ = place.z;
    camera->lensFlareInputOne = yaw;
    camera->lensFlareInputTwo = pitch;
}

/* Solves and opens every view of the match, as one drawn frame does. */
static void draw_views(int count) {
    Camera_UpdateViewportLayoutAndBounds(&g_gameSession.players[0]);
    for (int i = 0; i < count; i++) {
        Camera_UpdateViewProjectionAndEffects(&view_cams[i]);
        Camera_SetupViewportAndFog(&view_cams[i]);
    }
}

/* Where the matrix the renderer gets draws a place, from -1 at the left edge to 1 at the right one.
 * Returns false for a place that is not in the picture or too near its middle to have a side. */
static bool drawn_side(const GameplayCamera *camera, CVector3 place, float *side) {
    const float *m = camera->viewProjection;
    float clip[4];
    for (int i = 0; i < 4; i++)
        clip[i] = m[i] * place.x + m[4 + i] * place.y + m[8 + i] * place.z + m[12 + i];
    if (!(clip[3] > 1.0f) || fabsf(clip[1]) > clip[3])
        return false;
    *side = clip[0] / clip[3];
    return fabsf(*side) <= 1.0f && fabsf(*side) >= 0.02f;
}

typedef struct Sides {
    int left, right, wrong;
} Sides;

/* Plays a sound at every place of a grid around a seat that its picture shows. */
static void hear_grid(int seat, CVector3 eye, Sides *seen) {
    for (int x = -5; x <= 5; x++)
        for (int z = -5; z <= 5; z++) {
            const CVector3 place = {eye.x + (float)x * 190.0f, eye.y + 35.0f,
                                    eye.z + (float)z * 190.0f};
            float side;
            if (!drawn_side(&view_cams[seat], place, &side))
                continue;
            const int played = play_at(seat, place);
            EXPECT(played == MOTECH_OK, "seat %d: the sound was refused with %d", seat, played);
            seen->left += side < 0.0f;
            seen->right += side > 0.0f;
            seen->wrong += !(side * voice_pan > 0.0f);
        }
}

/* Turns every seat of a match to one heading of its own and hears what each picture shows. */
static void hear_heading(int count, float yaw, float pitch, Sides *seen) {
    CVector3 eyes[VIEW_PLAYERS];
    view_world(count, (ViewSurface){640, 480}, 1.0f);
    for (int i = 0; i < count; i++) {
        eyes[i] = (CVector3){(float)i * 700.0f - 900.0f, 60.0f, 400.0f - (float)i * 310.0f};
        stand(i, eyes[i], yaw + (float)i * 77.0f, pitch);
    }
    draw_views(count);
    for (int i = 0; i < count; i++)
        hear_grid(i, eyes[i], seen);
}

static void test_pan_follows_the_picture(void) {
    static const float pitches[] = {0.0f, 25.0f, -40.0f};
    for (int count = 1; count <= VIEW_PLAYERS; count++) {
        Sides seen = {0};
        for (size_t p = 0; p < sizeof pitches / sizeof *pitches; p++)
            for (int turn = 0; turn < 12; turn++)
                hear_heading(count, (float)turn * 30.0f, pitches[p], &seen);
        EXPECT(seen.left > 100 && seen.right > 100, "%d views show %d places left and %d right",
               count, seen.left, seen.right);
        EXPECT(seen.wrong == 0, "%d views: %d of %d sounds pan away from their place in the picture",
               count, seen.wrong, seen.left + seen.right);
    }
}

/* A voice that crosses the picture takes its pan along. */
static void test_moved_voice_follows_the_picture(void) {
    const CVector3 eye = {120.0f, 60.0f, -80.0f};
    const CVector3 ends[2] = {{eye.x - 200.0f, eye.y, eye.z - 500.0f},
                              {eye.x + 200.0f, eye.y, eye.z - 500.0f}};
    float sides[2] = {0};
    uint32_t voice = 0;
    view_world(1, (ViewSurface){640, 480}, 1.0f);
    stand(0, eye, 0.0f, 0.0f);
    draw_views(1);
    for (int i = 0; i < 2; i++)
        EXPECT(drawn_side(&view_cams[0], ends[i], &sides[i]), "end %d is not in the picture", i);
    EXPECT(sides[0] * sides[1] < 0.0f, "both ends are on one side: %g and %g", sides[0], sides[1]);
    const S_EventSource first = sound_at(0, ends[0]);
    const S_EventSource second = sound_at(0, ends[1]);
    EXPECT(S_EventPlay(CUE, &first, &voice) == MOTECH_OK && voice_pan * sides[0] > 0.0f,
           "the voice starts at %g with pan %g", sides[0], voice_pan);
    EXPECT(S_EventSet(voice, &second) == MOTECH_OK && voice_pan * sides[1] > 0.0f,
           "the voice moved to %g with pan %g", sides[1], voice_pan);
}

static void expect_only_seat_0(const char *when, CVector3 place) {
    const int heard = play_at(0, place);
    EXPECT(heard == MOTECH_OK, "%s: seat 0 does not hear: %d", when, heard);
    for (int seat = 1; seat < COM_SEAT_MAX; seat++) {
        const int stale = play_at(seat, place);
        EXPECT(stale == MOTECH_ERR_CONTRACT, "%s: seat %d still listens: %d", when, seat, stale);
    }
}

/* The cameras name the player each seat looks through, so that player's own shot is centered and a shot of no seat is
 * placed. */
static void test_own_shot_of_each_seat(void) {
    view_world(VIEW_PLAYERS, (ViewSurface){640, 480}, 1.0f);
    for (int i = 0; i < VIEW_PLAYERS; i++)
        stand(i, (CVector3){(float)i * 9000.0f, 60.0f, 0.0f}, 0.0f, 0.0f);
    draw_views(VIEW_PLAYERS);
    for (int i = 0; i < VIEW_PLAYERS; i++) {
        const CVector3 beside = {(float)i * 9000.0f + 400.0f, 60.0f, 0.0f};
        S_EventSource shot = sound_at(i, beside);
        EXPECT(S_EventPlay(CUE, &shot, nullptr) == MOTECH_OK && fabsf(voice_pan) > 0.5f,
               "a sound beside seat %d has pan %g", i, voice_pan);
        shot.body = (intptr_t)&view_players[i];
        EXPECT(S_EventPlay(CUE, &shot, nullptr) == MOTECH_OK && voice_pan == 0.0f,
               "the shot of seat %d has pan %g", i, voice_pan);
    }
}

/* Four seats far apart, then a match of one. */
static void test_next_match_forgets_the_seats(void) {
    CVector3 eyes[VIEW_PLAYERS];
    view_world(VIEW_PLAYERS, (ViewSurface){640, 480}, 1.0f);
    for (int i = 0; i < VIEW_PLAYERS; i++) {
        eyes[i] = (CVector3){(float)i * 9000.0f, 60.0f, 0.0f};
        stand(i, eyes[i], 0.0f, 0.0f);
    }
    draw_views(VIEW_PLAYERS);
    for (int i = 0; i < VIEW_PLAYERS; i++) {
        EXPECT(play_at(i, eyes[i]) == MOTECH_OK, "seat %d of four does not hear", i);
        EXPECT(play_at(S_EVENT_NEAREST, eyes[i]) == MOTECH_OK && voice_gain > 0.1f,
               "a sound at seat %d of four has gain %g", i, voice_gain);
    }

    Pools_ResetActorPools(&g_gameSession.players[0], 1);
    expect_only_seat_0("after the pools reset", (CVector3){0.0f, 0.0f, 0.0f});
    Gsky_ReleaseScreenMessageRendering(&g_gameSession.players[0]);
    Gsky_ReleaseMessageBuffer(&g_gameSession.players[0]);

    view_world(1, (ViewSurface){640, 480}, 1.0f);
    stand(0, eyes[0], 0.0f, 0.0f);
    draw_views(1);
    expect_only_seat_0("in the match of one", eyes[0]);
    for (int i = 1; i < VIEW_PLAYERS; i++)
        EXPECT(play_at(S_EVENT_NEAREST, eyes[i]) == MOTECH_OK && voice_gain == 0.0f,
               "the old place of seat %d is heard with gain %g", i, voice_gain);
}

/* The clear call alone: every seat of the table goes, and a seat set after it is the only one. */
static void test_clear_drops_every_seat(void) {
    const CVector3 place = {0.0f, 0.0f, 100.0f};
    const float ear[3] = {0.0f, 0.0f, 0.0f};
    const float ahead[3] = {0.0f, 0.0f, 1.0f};
    for (int seat = 0; seat < COM_SEAT_MAX; seat++)
        S_ListenerSet(seat, ear, ahead);
    S_ListenersClear();
    EXPECT(play_at(S_EVENT_NEAREST, place) == MOTECH_ERR_CONTRACT, "a cleared seat hears");
    S_ListenerSet(0, ear, ahead);
    expect_only_seat_0("after the clear", place);
}

int main(void) {
    view_boot();
    EXPECT(S_EventsAttach(&host, COM_SEAT_MAX) == MOTECH_OK, "the event layer attaches to %d seats", COM_SEAT_MAX);
    test_pan_follows_the_picture();
    test_moved_voice_follows_the_picture();
    test_own_shot_of_each_seat();
    test_next_match_forgets_the_seats();
    test_clear_drops_every_seat();
    S_EventsDetach();
    return view_finish("camera listeners");
}

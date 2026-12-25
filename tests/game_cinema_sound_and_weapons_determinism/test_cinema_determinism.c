/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A cinema sequence built by the real spline builder, then its colour, opacity, scalar, camera,
 * overlay and letterbox helpers sampled at odd tick rates and screen sizes. */
#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/KEYRECAT1C.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "MENU/TRACK_EVALUATETRACKCOLOR.H"
#include "MENU/TRACK_EVALUATETRACKOPACITY.H"
#include "MENU/TRACK_UPDATETRACKCAMERA.H"
#include "digest.h"

extern s32 g_hudReferenceViewportWidth;
extern s32 g_hudReferenceViewportHeight;
extern void *g_cinemaLetterboxEnabled;
extern CVector3 Track_GetTrackEyePosition(f32 t);
extern CVector3 Track_GetTrackTargetPosition(f32 t);
extern CVector3 Track_EvaluateCameraSpline(SplineNode *nodes, s32 count, f32 w);
extern f32 Track_EvaluateTrackScalar(f32 t);
extern void Track_BuildWeightedSpline(s32 count, CVector3 *points, f32 *weights, Spline *spline);
extern void Track_UpdateTrackCamera(GameplayCamera *camera);
extern void Track_DrawTrackOverlay(GameplayCamera *camera);
extern void Track_DrawLetterboxBorder(s32 inset);

enum { KEYS = 7, CLIPS = 2, TRACK_KEYS = 6, WORDS = 1024 };

static unsigned char fill_byte;

/* The scratch memory of the spline builder arrives poisoned. */
void *Cache_AllocateMemory(s32 size) {
    void *memory = malloc((size_t)size);

    Test_Check(memory != NULL, "scratch memory");
    memset(memory, fill_byte, (size_t)size);
    return memory;
}

void Cache_FreeMemory(void *allocation) {
    free(allocation);
}

void Hud_Fill(float x0, float y0, float x1, float y1, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    digest_f32(x0);
    digest_f32(y0);
    digest_f32(x1);
    digest_f32(y1);
    digest_u32((uint32_t)r << 24u | (uint32_t)g << 16u | (uint32_t)b << 8u | (uint32_t)a);
}

void DrawColorRectangle(void *session, u8 *color, s32 left, s32 top, s32 right, s32 bottom) {
    (void)session;
    digest_u32((uint32_t)color[0] << 24u | (uint32_t)color[1] << 16u | (uint32_t)color[2] << 8u |
               (uint32_t)color[3]);
    digest_u32((uint32_t)left);
    digest_u32((uint32_t)top);
    digest_u32((uint32_t)right);
    digest_u32((uint32_t)bottom);
}

static void digest_vector(CVector3 v) {
    digest_f32(v.x);
    digest_f32(v.y);
    digest_f32(v.z);
}

/* Writes a pack table: the section count, each section's byte offset, the total size, then the
 * sections. */
static uint32_t pack(uint32_t *out, const uint32_t *const *sections, const uint32_t *words,
                     uint32_t count) {
    uint32_t at = count + 2u;

    out[0] = count;
    for (uint32_t i = 0; i < count; ++i) {
        out[1 + i] = at * 4u;
        memcpy(out + at, sections[i], (size_t)words[i] * 4u);
        at += words[i];
    }
    out[1 + count] = at * 4u;
    return at;
}

/* One camera path of a clip: a word pair with the key count, then the nodes the real builder wrote.
 */
static uint32_t path_section(uint32_t *out, int seed) {
    union {
        Spline spline;
        unsigned char bytes[sizeof(Spline) + KEYS * sizeof(SplineNode)];
    } built;
    CVector3 points[KEYS];
    f32 weights[KEYS];

    memset(&built, fill_byte, sizeof built);
    for (int i = 0; i < KEYS; ++i) {
        points[i] = (CVector3){(f32)((i * 37 + seed * 11) % 53) - 20.0f,
                               (f32)((i * 17 + seed) % 29) * 0.5f, (f32)(i * i + seed) - 9.0f};
        weights[i] = (f32)i * 0.4f + (f32)(i % 3) * 0.07f;
    }
    Track_BuildWeightedSpline(KEYS, points, weights, &built.spline);
    out[0] = 0;
    out[1] = KEYS;
    memcpy(out + 2, built.spline.nodes, KEYS * sizeof(SplineNode));
    for (int i = 0; i < KEYS; ++i) {
        const SplineNode *node = &built.spline.nodes[i];
        digest_vector(node->p);
        digest_vector(node->d2p);
        digest_f32(node->s);
        digest_f32(node->w);
        digest_f32(node->d2s);
    }
    return 2u + KEYS * (uint32_t)(sizeof(SplineNode) / 4u);
}

static void build_resource(uint32_t *resource) {
    static uint32_t clips[CLIPS][WORDS];
    static uint32_t eye[WORDS];
    static uint32_t target[WORDS];
    static uint32_t list[WORDS * CLIPS];
    static uint32_t colour[2 + TRACK_KEYS * 5];
    static uint32_t scalar[2 + TRACK_KEYS * 2];
    const uint32_t *clip_sections[CLIPS];
    uint32_t clip_words[CLIPS];

    for (int c = 0; c < CLIPS; ++c) {
        /* The second clip holds its eye and target at its start. */
        const uint32_t flags[2] = {(uint32_t)c, (uint32_t)c};
        const uint32_t *sections[3] = {eye, target, flags};
        const uint32_t words[3] = {path_section(eye, c * 2 + 1), path_section(target, c * 2 + 2),
                                   2};

        clip_words[c] = pack(clips[c], sections, words, 3);
        clip_sections[c] = clips[c];
    }
    const uint32_t list_words = pack(list, clip_sections, clip_words, CLIPS);

    colour[0] = scalar[0] = 0;
    colour[1] = scalar[1] = TRACK_KEYS;
    for (int i = 0; i < TRACK_KEYS; ++i) {
        const f32 time = (f32)i * 0.9f;
        const f32 key[5] = {(f32)i / 7.0f, 1.0f - (f32)i / 9.0f, (f32)(i % 3) / 3.0f,
                            (f32)(i % 4) / 3.0f, time};
        const f32 pair[2] = {20.0f + (f32)(i * 13 % 31), time};

        memcpy(&colour[2 + i * 5], key, sizeof key);
        memcpy(&scalar[2 + i * 2], pair, sizeof pair);
    }
    const uint32_t empty[2] = {0, 0};
    const uint32_t *sections[4] = {list, colour, empty, scalar};
    const uint32_t words[4] = {list_words, 2 + TRACK_KEYS * 5, 2, 2 + TRACK_KEYS * 2};
    (void)pack(resource, sections, words, 4);
}

static void sample_tracks(f32 t) {
    digest_vector(Track_EvaluateTrackColor(t));
    digest_f32(Track_EvaluateTrackOpacity(t));
    digest_f32(Track_EvaluateTrackScalar(t));
    digest_vector(Track_GetTrackEyePosition(t));
    digest_vector(Track_GetTrackTargetPosition(t));
}

static void sample_screen(Shared_MenuContext *cinema, f32 t, s32 width, s32 height) {
    static const f32 aspects[] = {4.0f / 3.0f, 16.0f / 9.0f, 2.39f, 0.25f};
    const s32 insets[] = {-1, 0, 1, height / 3, height / 2, height};
    GameplayCamera camera;

    memset(&camera, fill_byte, sizeof camera);
    camera.viewLeft = 0.0f;
    camera.viewTop = 0.0f;
    camera.viewWidth = (f32)width;
    camera.viewHeight = (f32)height;
    g_hudReferenceViewportWidth = width;
    g_hudReferenceViewportHeight = height;
    cinema->time = t;
    for (size_t i = 0; i < sizeof aspects / sizeof aspects[0]; ++i) {
        cinema->spec.aspectRatio = aspects[i];
        cinema->fadeRequested = (u32)(i & 1u);
        cinema->fade = (f32)i * 0.3f;
        Track_DrawTrackOverlay(&camera);
    }
    for (size_t i = 0; i < sizeof insets / sizeof insets[0]; ++i) {
        Track_DrawLetterboxBorder(insets[i]);
    }
}

static void scenario(unsigned char poison) {
    static uint32_t resource[WORDS * 4];
    static const s32 rates[] = {1, 37, 60, 984};
    static const s32 sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
    Shared_MenuContext *cinema = g_cinemaSequenceState;
    const s32 width = g_hudReferenceViewportWidth;
    const s32 height = g_hudReferenceViewportHeight;

    fill_byte = poison;
    memset(resource, poison, sizeof resource);
    build_resource(resource);
    memset(cinema, poison, sizeof *cinema);
    cinema->resource = resource;
    cinema->active = 1;
    cinema->start = 0.25f;
    cinema->end = 5.0f;
    cinema->messageCount = 0;
    cinema->target = NULL;
    g_cinemaLetterboxEnabled = cinema;

    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        /* From before the first key to past the last clip. */
        const s32 ticks = rates[r] * 7;
        const s32 screen_every = ticks / 11 + 1;

        for (s32 tick = -rates[r]; tick <= ticks; ++tick) {
            const f32 t = (f32)tick / (f32)rates[r];
            GameplayCamera camera;

            sample_tracks(t);
            memset(&camera, poison, sizeof camera);
            camera.lensFlareInputOne = camera.lensFlareInputTwo = 0.0f;
            camera.floorSampleX = camera.floorSampleY = camera.floorSampleZ = 0.0f;
            cinema->time = t;
            cinema->spec.flags = (s32)((u32)(tick + rates[r]) % 4u);
            cinema->position = (CVector3){0.0f, 0.0f, 0.0f};
            cinema->yaw = 0.0f;
            Track_UpdateTrackCamera(&camera);
            digest_f32(camera.lensFlareInputOne);
            digest_f32(camera.lensFlareInputTwo);
            digest_f32(camera.floorSampleX);
            digest_f32(camera.floorSampleY);
            digest_f32(camera.floorSampleZ);
            if ((tick + rates[r]) % screen_every == 0) {
                for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
                    sample_screen(cinema, t, sizes[s][0], sizes[s][1]);
                }
            }
        }
    }
    digest_vector(Track_EvaluateCameraSpline(NULL, 0, 1.0f));

    g_hudReferenceViewportWidth = width;
    g_hudReferenceViewportHeight = height;
    g_cinemaLetterboxEnabled = NULL;
    memset(cinema, 0, sizeof *cinema);
}

int main(void) {
    digest_runs("cinema_determinism", scenario);
    return 0;
}

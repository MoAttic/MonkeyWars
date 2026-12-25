/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Dynamic lights, lava, particle light tables, glyphs, font layout, HUD refusals, views, image
 * cache, frame queue. */
#include "renderer/r_font.h"
#include "renderer/r_framequeue.h"
#include "renderer/r_glyph.h"
#include "renderer/r_hud.h"
#include "renderer/r_imagecache.h"
#include "renderer/r_lava_lights.h"
#include "renderer/r_lights.h"
#include "renderer/r_model.h"
#include "renderer/r_particle_lights.h"
#include "test_check.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <string.h>

static const float bad_values[] = {NAN, INFINITY, -INFINITY};
enum { BAD_COUNT = sizeof bad_values / sizeof bad_values[0] };

static R_LightFrame committed(void) {
    R_LightFrame frame;
    R_LightsCommitFrame();
    R_LightsSnapshot(&frame);
    return frame;
}

static void lights_refuse_hostile_values(void) {
    R_LightsReset();
    R_LightsBeginFrame();
    for (size_t b = 0; b < BAD_COUNT; ++b) {
        const float v = bad_values[b];
        R_LightsAdd(v, 0, 0, 100, 1, 1, 1, 1, R_LIGHT_WORLD);
        R_LightsAdd(0, 0, 0, v, 1, 1, 1, 1, R_LIGHT_WORLD);
        R_LightsAdd(0, 0, 0, 100, v, 1, 1, 1, R_LIGHT_WORLD);
        R_LightsAdd(0, 0, 0, 100, 1, 1, 1, v, R_LIGHT_WORLD);
        R_LightsAddEx(0, 0, 0, 100, 1, 1, 1, 1, v, 0, 0, R_LIGHT_WORLD);
        R_LightsAddCaster(v, 0, 0, 10);
        R_LightsAddCaster(0, 0, 0, v);
    }
    R_LightsAdd(0, 0, 0, 0, 1, 1, 1, 1, 0);
    R_LightsAdd(0, 0, 0, -100, 1, 1, 1, 1, 0);
    R_LightsAdd(0, 0, 0, 100, -1, -1, -1, 1, 0);
    R_LightsAdd(0, 0, 0, 100, 1, 1, 1, FLT_TRUE_MIN, 0);
    R_LightsSetCamera(NULL, NULL);
    const R_LightFrame frame = committed();
    Test_Check(frame.count == 0 && frame.caster_count == 0 && !frame.has_camera,
               "nothing hostile is kept");
    R_LightsSnapshot(NULL);
    R_LightsBoost(NULL, NULL);
}

static void lights_clamp_and_cap(void) {
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0, 0, 0}, (const float[3]){FLT_MAX, FLT_MAX, 0});
    for (int i = 0; i < 200; ++i) {
        R_LightsAdd((float)i * 10.0f, 0, 0, FLT_MAX, 9, 9, 9, FLT_MAX, R_LIGHT_WORLD);
        R_LightsAddCaster((float)i * 1000.0f, 0, 0, FLT_MAX);
    }
    const R_LightFrame frame = committed();
    Test_Check(frame.count == R_MAX_DYNAMIC_LIGHTS && frame.caster_count == R_MAX_SHADOW_CASTERS,
               "the caps hold");
    Test_Check(frame.camera_fwd[2] == -1.0f, "a forward too long to normalize falls back");
    for (int i = 0; i < frame.count; ++i)
        Test_Check(frame.lights[i].radius == R_LIGHT_RADIUS_MAX &&
                       frame.lights[i].intensity == R_LIGHT_INTENSITY_MAX &&
                       frame.lights[i].color[0] == 1.0f,
                   "every span clamps");
    for (int i = 0; i < frame.caster_count; ++i)
        Test_Check(frame.casters[i].position[0] <= 3000.0f, "the nearest casters stay");
}

static void lights_settings_and_sources(void) {
    R_LightsReset();
    Test_Check(R_LightsClampMode(INT_MIN) == R_LIGHT_MODE_CLASSIC &&
                   R_LightsClampMode(INT_MAX) == R_LIGHT_MODE_ENHANCED,
               "mode clamps");
    Test_Check(R_LightsClampShadowQuality(INT_MIN) == R_SHADOW_OFF &&
                   R_LightsClampShadowQuality(INT_MAX) == R_SHADOW_HIGH,
               "quality clamps");
    Test_Check(R_LightsTailFrames(INT_MIN) == 0 && R_LightsTailFrames(0) == 0 &&
                   R_LightsTailFrames(INT_MAX) == R_LIGHT_TAIL_MAX_FRAMES,
               "tail frames");
    R_LightsBeginFrame();
    R_LightsAddWorld(5, 0, 0, 0, 100, 1, 1, 1, 1, 2, 0, 0, R_LIGHT_WORLD);
    R_LightsUpgradeSource(5, 0, 0, 0, NAN, 1, 1, 1, 1, 2, 0, 0, R_LIGHT_WORLD);
    R_LightsDropSource(0);
    R_LightsDropSource(99);
    Test_Check(committed().count == 0, "an upgrade to nothing visible drops the source light");
    R_LightsSetEnabled(0);
    R_LightFrame off;
    R_LightsSnapshot(&off);
    Test_Check(!off.enabled && off.count == 0, "disabled shows none");
    R_LightsReset();
}

static void lava_refuses_broken_geometry(void) {
    R_LavaScanBegin(1);
    const float a[3] = {0, 0, 0}, b[3] = {100, 0, 0}, c[3] = {0, 0, 100};
    for (size_t i = 0; i < BAD_COUNT; ++i) {
        const float poisoned[3] = {bad_values[i], 0, 0};
        R_LavaAddTriangle(poisoned, b, c);
    }
    const float far_away[3] = {FLT_MAX, 0, 0};
    R_LavaAddTriangle(a, far_away, c);
    R_LavaAddTriangle(a, a, a);
    R_LavaAddTriangle(NULL, b, c);
    Test_Check(R_LavaScannedTriangles() == 0, "nothing broken is folded");
    for (int i = 0; i < 300; ++i) {
        const float x = (float)i * 1000.0f;
        const float p[3] = {x, 0, 0}, q[3] = {x + 100, 0, 0}, r[3] = {x, 0, 100};
        R_LavaAddTriangle(p, q, r);
    }
    R_LavaScanEnd();
    int count = 0;
    const R_LavaCluster *clusters = R_LavaClusters(&count);
    Test_Check(count == R_LAVA_MAX_CLUSTERS && R_LavaMergedTriangles() == 300 - R_LAVA_MAX_CLUSTERS,
               "cluster cap");
    for (int i = 0; i < count; ++i)
        Test_Check(isfinite(clusters[i].pos[0]) && clusters[i].area > 0.0f, "finite clusters");
    int picked[R_LAVA_MAX_LIGHTS];
    Test_Check(R_LavaSelect(NAN, 0, 0, picked) == 0 && R_LavaSelect(0, 0, 0, NULL) == 0,
               "hostile select");
    Test_Check(R_LavaSelect(FLT_MAX, 0, 0, picked) == 0,
               "no cluster reaches a camera out of range");
    R_LavaLight light;
    for (size_t i = 0; i < BAD_COUNT; ++i) {
        R_LavaClusterLight(&clusters[0], INT_MAX, bad_values[i], &light);
        Test_Check(isfinite(light.intensity) && isfinite(light.radius),
                   "a broken clock still lights");
    }
    R_LavaClusterLight(NULL, 0, 0, &light);
    Test_Check(light.intensity == 0.0f, "no cluster, no light");
    R_LavaClusterLight(&clusters[0], 0, 0, NULL);
    R_LavaReset();
    Test_Check(R_LavaNeedsScan(1) && R_LavaEmit(0, 0, 0, 0) == 0, "a reset level shines nothing");
}

static void particle_tables_out_of_range(void) {
    Test_Check(!R_ParticleLightFor(UINT_MAX) && !R_PickupLight(UINT_MAX) &&
                   !R_ViewmodelFlashLight(UINT_MAX),
               "no type");
    Test_Check(!R_HeldWeaponLightFor(INT_MIN) && !R_HeldWeaponLightProfile(NULL, 0), "no weapon");
    Test_Check(!R_WorldLightProfileFor(R_WORLD_LIGHT_KIND_COUNT) &&
                   !R_WorldLightProfileFor(UINT_MAX),
               "no kind");
    const float hostile[] = {NAN, INFINITY, -INFINITY, -1.0f, 0.0f, FLT_TRUE_MIN, FLT_MAX};
    for (size_t i = 0; i < sizeof hostile / sizeof hostile[0]; ++i)
        for (size_t j = 0; j < sizeof hostile / sizeof hostile[0]; ++j) {
            float intensity = -1.0f, radius = -1.0f;
            R_FlareLifetimeDecay(hostile[i], hostile[j], &intensity, &radius);
            Test_Check(intensity >= 0.0f && intensity <= 1.0f && radius >= 0.25f && radius <= 1.0f,
                       "decay in span");
        }
    R_FlareLifetimeDecay(1, 2, NULL, NULL);
}

static void glyph_edges(void) {
    float rect[4] = {1, 1, 1, 1};
    R_GlyphQuadRect(NULL, rect);
    Test_Check(rect[0] == 0.0f && rect[3] == 0.0f, "no glyph, a zero rectangle");
    R_GlyphQuadRect(NULL, NULL);
    const int32_t odd[][2] = {{1, 1}, {1337, 777}, {419, 1999}};
    for (size_t i = 0; i < 3; ++i) {
        const size_t texels = (size_t)odd[i][0] * (size_t)odd[i][1];
        uint8_t *in = malloc((texels + 1) / 2), *out = malloc(texels * 4);
        Test_Check(in && out, "memory");
        memset(in, 0xff, (texels + 1) / 2);
        Test_Check(R_GlyphExpandI4(in, odd[i][0], odd[i][1], out) == 1 &&
                       out[texels * 4 - 1] == 255,
                   "odd sizes");
        free(in);
        free(out);
    }
    uint8_t one[4] = {0};
    Test_Check(!R_GlyphExpandI4(NULL, 1, 1, one) && !R_GlyphExpandI4(one, 1, 1, NULL), "NULL");
    Test_Check(!R_GlyphExpandI4(one, 0, 1, one) && !R_GlyphExpandI4(one, 1, -1, one) &&
                   !R_GlyphExpandI4(one, INT32_MIN, INT32_MIN, one),
               "empty and negative");
    const uint8_t black[3] = {0}, white[3] = {255, 255, 255};
    Test_Check(R_GlyphShadowStrength(NULL, white, 255) == 0.0f &&
                   R_GlyphShadowStrength(black, black, 255) == 0.0f &&
                   R_GlyphShadowStrength(white, white, 0) == 0.0f,
               "no shadow");
    const float full = R_GlyphShadowStrength(white, white, 255);
    Test_Check(full > 0.0f && full <= 0.65f, "shadow span");
}

static void font_layout_edges(void) {
    R_FontClear();
    const uint8_t texels[32] = {0};
    R_FontRemember(0, 'A', NULL, 8, 8);
    R_FontRemember(0, 'A', texels, 0, 8);
    R_FontRemember(0, 'A', texels, 8, -8);
    Test_Check(R_FontCount() == 0, "bad glyphs are not kept");
    for (unsigned code = 1; code < 1000; ++code)
        R_FontRemember(3, code, texels, 8, 8);
    Test_Check(R_FontCount() == 999 && R_FontLookup(3, 999, NULL) && !R_FontLookup(4, 999, NULL),
               "the cache grows");
    size_t count = 0;
    R_FontPlace places[4];
    const char *broken[] = {"\x80",     "\xc0\xaf", "\xed\xa0\x80", "\xf4\x90\x80\x80",
                            "\xe2\x82", "A\xff"};
    for (size_t i = 0; i < 6; ++i)
        Test_Check(R_FontLayout(3, broken[i], 0, 0, 1, places, 4, &count) == MOTECH_ERR_INVALID,
                   "bad UTF-8");
    const float bad_scales[] = {0.0f, -1.0f, NAN, INFINITY};
    for (size_t i = 0; i < 4; ++i)
        Test_Check(R_FontLayout(3, "A", 0, 0, bad_scales[i], places, 4, &count) ==
                       MOTECH_ERR_INVALID,
                   "bad scale");
    Test_Check(R_FontLayout(3, "A", NAN, 0, 1, places, 4, &count) == MOTECH_ERR_INVALID,
               "NaN origin");
    Test_Check(R_FontLayout(3, NULL, 0, 0, 1, places, 4, &count) == MOTECH_ERR_INVALID,
               "NULL text");
    Test_Check(R_FontLayout(3, "A", 0, 0, 1, places, 4, NULL) == MOTECH_ERR_INVALID, "NULL count");
    Test_Check(R_FontLayout(3, "AAAAA", 0, 0, 1, places, 4, &count) == MOTECH_ERR_INVALID,
               "too small");
    Test_Check(R_FontLayout(3, "AAAAA", 0, 0, 1, NULL, 0, &count) == MOTECH_OK && count == 5,
               "count only");
    Test_Check(R_FontLayout(3, "AA", 0, 0, FLT_MAX, places, 4, &count) == MOTECH_ERR_INVALID,
               "past float range");
    Test_Check(R_FontLayout(3, "", 0, 0, 1, NULL, 0, &count) == MOTECH_OK && count == 0,
               "empty line");
    Test_Check(R_FontLayout(9, " ", 0, 0, 1, NULL, 0, &count) == MOTECH_ERR_NOT_FOUND,
               "a space needs the zero");
    R_FontClear();
    Test_Check(R_FontCount() == 0 && !R_FontLookup(3, 'A', NULL), "cleared");
}

static void hud_refuses_hostile_input(void) {
    const uint8_t white[4] = {255, 255, 255, 255};
    Test_Check(R_HudEnd() == MOTECH_ERR_CONTRACT && R_HudDepthClear() == MOTECH_ERR_CONTRACT,
               "nothing open");
    Test_Check(R_HudFill(0, 0, 1, 1, white) == MOTECH_ERR_CONTRACT, "no fill outside a pass");
    Test_Check(R_HudText("A", 0, 0, 1, white) == MOTECH_ERR_CONTRACT, "no text outside a pass");
    R_Viewport view = {.width = 1.0f, .height = 1.0f};
    Test_Check(R_HudBegin(-1, &view) == MOTECH_ERR_INVALID &&
                   R_HudBegin(0, NULL) == MOTECH_ERR_INVALID,
               "no view");
    const float bad[] = {0.0f, -1.0f, NAN, INFINITY, FLT_MAX};
    for (size_t i = 0; i < 5; ++i) {
        const R_Viewport poisoned = {.width = bad[i], .height = 1.0f};
        Test_Check(R_HudBegin(0, &poisoned) == MOTECH_ERR_INVALID, "a bad viewport width");
    }
    Test_Check(R_HudBegin(0, &view) == MOTECH_OK && R_HudBegin(0, &view) == MOTECH_ERR_CONTRACT,
               "one pass at a time");
    Test_Check(R_HudFill(NAN, 0, 1, 1, white) == MOTECH_ERR_INVALID, "a NaN edge");
    Test_Check(R_HudFill(0, 0, FLT_MAX, 1, white) == MOTECH_ERR_INVALID, "past the viewport range");
    Test_Check(R_HudFill(0, 0, 1, 1, NULL) == MOTECH_ERR_INVALID, "no colour");
    const R_Quad quad = {0, 0, 1, 1, 0, 0, 1, 1};
    Test_Check(R_HudImage(R_TEXTURE_NONE, &quad, white, R_BLEND_ALPHA) == MOTECH_ERR_INVALID,
               "no texture");
    Test_Check(R_HudImage(123456, &quad, white, R_BLEND_ALPHA) == MOTECH_ERR_NOT_FOUND,
               "unknown texture");
    Test_Check(R_HudText(NULL, 0, 0, 1, white) == MOTECH_ERR_INVALID, "no text");
    Test_Check(R_HudText("A", 0, 0, 1, white) == MOTECH_ERR_NOT_FOUND,
               "a glyph the game never drew");
    Test_Check(R_HudEnd() == MOTECH_OK, "an empty pass submits nothing");
    Test_Check(R_HudBegin(0, &view) == MOTECH_OK, "reopen");
    for (int i = 0; i < 2000; ++i)
        Test_Check(R_HudFill(0, 0, 1, 1, white) == MOTECH_OK, "many fills");
    Test_Check(R_HudEnd() == MOTECH_ERR_INVALID,
               "quads need an open frame and their storage is freed");
    R_HudFrameBegin();
}

static void views_refuse_hostile_matrices(void) {
    float m[16];
    R_MatrixIdentity(m);
    Test_Check(R_ViewSet(-1, m, m) == MOTECH_ERR_INVALID, "negative player");
    Test_Check(R_ViewSet(0, NULL, m) == MOTECH_ERR_INVALID &&
                   R_ViewSet(0, m, NULL) == MOTECH_ERR_INVALID,
               "NULL");
    for (size_t b = 0; b < BAD_COUNT; ++b) {
        float poisoned[16];
        memcpy(poisoned, m, sizeof m);
        poisoned[b * 5] = bad_values[b];
        Test_Check(R_ViewSet(0, poisoned, m) == MOTECH_ERR_INVALID, "non finite projection");
        Test_Check(R_ViewSet(0, m, poisoned) == MOTECH_ERR_INVALID, "non finite modelview");
        Test_Check(R_ModelAlphaSet(bad_values[b]) == MOTECH_ERR_INVALID, "non finite alpha");
    }
    Test_Check(R_ViewGet(0, NULL, NULL) == MOTECH_ERR_NOT_FOUND, "nothing stored");
    Test_Check(R_ViewSet(INT_MAX, m, m) == MOTECH_OK && R_ViewGet(INT_MAX, NULL, NULL) == MOTECH_OK,
               "any player");
    Test_Check(R_ModelAlphaSet(-0.5f) == MOTECH_ERR_INVALID &&
                   R_ModelAlphaSet(1.5f) == MOTECH_ERR_INVALID &&
                   R_ModelAlphaSet(1.0f) == MOTECH_OK,
               "alpha span");
    Test_Check(R_ModelRegister(NULL) == R_MODEL_INVALID, "no model");
    R_ModelRelease(R_MODEL_INVALID);
    R_ModelShutdown();
}

static bool decode_one(void *context, const unsigned char *input, size_t size,
                       R_DecodedImage *out) {
    (void)context;
    (void)input;
    if (size % 2 == 0)
        return false;
    *out = (R_DecodedImage){.width = 1, .height = 1, .rgba = calloc(4, 1)};
    return out->rgba != NULL;
}

static void image_cache_edges(void) {
    Test_Check(!R_ImageCacheCreate(NULL, NULL, NULL), "no decoder");
    R_ImageCache *cache = R_ImageCacheCreate(NULL, decode_one, NULL);
    Test_Check(cache != NULL, "a cache");
    R_DecodedImage image;
    Test_Check(R_ImageCacheRequest(NULL, NULL, 0, &image) == R_IMAGE_FAILED, "NULL cache");
    Test_Check(R_ImageCacheRequest(cache, NULL, 1, &image) == R_IMAGE_FAILED, "NULL parts");
    Test_Check(R_ImageCacheRequest(cache, NULL, 0, NULL) == R_IMAGE_FAILED, "NULL out");
    const R_ImagePart hole = {NULL, 1};
    Test_Check(R_ImageCacheRequest(cache, &hole, 1, &image) == R_IMAGE_FAILED,
               "bytes with no pointer");
    const R_ImagePart huge[2] = {{"a", SIZE_MAX}, {"b", 2}};
    Test_Check(R_ImageCacheRequest(cache, huge, 2, &image) == R_IMAGE_FAILED, "a size past size_t");
    Test_Check(R_ImageCacheRequest(cache, NULL, 0, &image) == R_IMAGE_FAILED,
               "an empty request is refused");
    for (uint32_t i = 0; i < 600; ++i) {
        const unsigned char bytes[3] = {(unsigned char)i, (unsigned char)(i >> 8u), 0};
        const R_ImagePart part = {bytes, 2 + i % 2};
        const R_ImageStatus status = R_ImageCacheRequest(cache, &part, 1, &image);
        Test_Check(status == (i % 2 ? R_IMAGE_READY : R_IMAGE_FAILED), "decoded on the asker");
        free(image.rgba);
        Test_Check(R_ImageCacheRequest(cache, &part, 1, &image) == status, "the same answer again");
        free(image.rgba);
    }
    const R_ImageCacheStats stats = R_ImageCacheGetStats(cache);
    Test_Check(stats.handed == 600 && stats.failed == 301,
               "every picture is handed, every refusal kept");
    R_ImageCacheWait(cache);
    R_ImageCacheWait(NULL);
    R_ImageCacheDestroy(cache);
    R_ImageCacheDestroy(NULL);
    Test_Check(R_ImageCacheGetStats(NULL).requests == 0, "no cache, no counts");
}

static void frame_queue_edges(void) {
    Test_Check(!R_FrameQueueCreate(0, R_FRAMEQUEUE_FIFO) &&
                   !R_FrameQueueCreate(1, R_FRAMEQUEUE_FIFO) &&
                   !R_FrameQueueCreate(UINT_MAX, R_FRAMEQUEUE_FIFO),
               "bad depth");
    R_FrameQueueDestroy(NULL);
    R_FramePacket packet = {0};
    Test_Check(!R_FramePacketCapture(NULL, NULL, R_TEXELS_BORROW) &&
                   !R_FramePacketCapture(&packet, NULL, R_TEXELS_BORROW),
               "NULL capture");
    const R_CommandList torn = {.pass_count = 1};
    Test_Check(!R_FramePacketCapture(&packet, &torn, R_TEXELS_COPY), "a count with no passes");
    const R_CommandList endless = {.passes = (R_Pass[1]){0}, .pass_count = 0};
    Test_Check(R_FramePacketCapture(&packet, &endless, R_TEXELS_COPY) &&
                   packet.list.pass_count == 0,
               "no passes");
    R_FramePacketFree(&packet);
    R_FramePacketFree(NULL);
    R_FrameQueue *queue = R_FrameQueueCreate(R_FRAMEQUEUE_DOUBLE, R_FRAMEQUEUE_MAILBOX);
    Test_Check(queue && !R_FrameQueueBeginRead(queue, 0), "an empty queue gives nothing");
    for (int i = 0; i < 984; ++i) {
        R_FramePacket *write = R_FrameQueueBeginWrite(queue);
        Test_Check(write != NULL, "mailbox never waits");
        R_FrameQueuePublish(queue, write);
    }
    const R_FramePacket *read = R_FrameQueueBeginRead(queue, 0);
    Test_Check(read && read->sequence == 984, "the newest frame");
    R_FrameQueueEndRead(queue, read);
    Test_Check(R_FrameQueueGetStats(queue).dropped == 983, "the older frames were dropped");
    R_FrameQueueClose(queue);
    Test_Check(!R_FrameQueueBeginWrite(queue) &&
                   !R_FrameQueueBeginRead(queue, R_FRAMEQUEUE_FOREVER),
               "closed");
    R_FrameQueueDestroy(queue);
}

int main(void) {
    void (*const cases[])(void) = {
        lights_refuse_hostile_values,
        lights_clamp_and_cap,
        lights_settings_and_sources,
        lava_refuses_broken_geometry,
        particle_tables_out_of_range,
        glyph_edges,
        font_layout_edges,
        hud_refuses_hostile_input,
        views_refuse_hostile_matrices,
        image_cache_edges,
        frame_queue_edges,
    };
    const size_t count = sizeof cases / sizeof cases[0];
    for (size_t i = 0; i < count; ++i)
        cases[i]();
    printf("renderer scene edges: %zu cases passed\n", count);
    return 0;
}

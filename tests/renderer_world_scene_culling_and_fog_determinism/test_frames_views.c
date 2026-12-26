/* SPDX-License-Identifier: GPL-3.0-or-later */
/* One to four player views in one frame: the order of sky, world, HUD and overlay passes, depth
 * clears between them, and that a frame carries nothing of the frame before it. */
#include "../test_text.h"
#include "scene.h"

static bool covers(const R_Pass *pass, MoTechViewport rect) {
    return pass->viewport.enabled && pass->viewport.x == (float)rect.x &&
           pass->viewport.y == (float)rect.y && pass->viewport.width == (float)rect.width &&
           pass->viewport.height == (float)rect.height && pass->scissor.enabled &&
           pass->scissor.x == rect.x && pass->scissor.y == rect.y &&
           pass->scissor.width == (uint32_t)rect.width &&
           pass->scissor.height == (uint32_t)rect.height;
}

static void test_split_views(void) {
    const Scene scene = scene_open(R_FOG_LEVEL_LINEAR);
    static const uint32_t sizes[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
    R_FramePacket packet = {0};
    for (size_t size = 0; size < sizeof sizes / sizeof *sizes; ++size) {
        for (uint32_t players = 1; players <= SCENE_PLAYERS; ++players) {
            const FrameInput in = {sizes[size][0], sizes[size][1], 144, players, false};
            scene_record(&scene, &in);
            scene_end(&packet);
            const R_CommandList *list = &packet.list;
            char counted[96];
            Test_Text(counted, sizeof counted, "%zu passes for %u players at %ux%u",
                      list->pass_count, players, in.width, in.height);
            /* The sky stays put when the camera moves, so only the first player's sky shares the view of its world. The
             * actor moves between two pictures, so it is a pass of its own after the world. */
            const size_t worlds = (size_t)players * 3u - 1u;
            Test_Check(list->pass_count == worlds + (size_t)players * 2u, counted);
            for (uint32_t p = 0; p < players; ++p) {
                const MoTechViewport rect = scene_split(&in, p);
                const R_Pass *world = &list->passes[(size_t)p * 3u];
                const R_Pass *actor = world + 1;
                const R_Pass *sky = p ? world - 1 : world;
                const size_t first = p ? 0 : 1; /* the batch of the world after the sky */
                const R_Pass *hud = &list->passes[worlds + p];
                const R_Pass *over = &list->passes[worlds + (size_t)players + p];
                Test_Check(covers(sky, rect) && covers(world, rect) && covers(hud, rect) &&
                               covers(over, rect),
                           "every pass of a player stays in the player's rectangle");
                Test_Check(covers(actor, rect) && actor->moves && !world->moves && !sky->moves && !actor->overlay &&
                               scene_batch_state(actor, 0)->depth_test && actor->fog.enabled,
                           "the actor after its world, under fog");
                Test_Check(!sky->overlay && !scene_batch_state(sky, 0)->depth_test &&
                               !world->overlay && scene_batch_state(world, first)->depth_test &&
                               sky->fog.enabled && world->fog.enabled,
                           "sky then world, under fog");
                Test_Check(!hud->overlay && !scene_batch_state(hud, 0)->depth_test &&
                               !scene_batch_state(hud, 0)->depth_write && !hud->fog.enabled &&
                               hud->mesh.batch_count == 2 && hud->clear_flags == R_CLEAR_NONE,
                           "the HUD has no depth, no fog and keeps what is under it");
                Test_Check(over->overlay &&
                               over->clear_flags == (p == 0 ? R_CLEAR_DEPTH : R_CLEAR_NONE),
                           "only the first overlay clears depth");
            }
        }
    }
    R_FramePacketFree(&packet);
    scene_shutdown();
}

static uint64_t fresh_digest(const FrameInput *in) {
    const Scene scene = scene_open(R_FOG_LEVEL_LINEAR);
    R_FramePacket packet = {0};
    scene_record(&scene, in);
    scene_end(&packet);
    const uint64_t digest = digest_list(&packet.list);
    R_FramePacketFree(&packet);
    return digest;
}

static void test_reset_isolation(void) {
    const FrameInput big = {20000, 10984, 984, 4, true}, small = {640, 480, 37, 1, false};
    const uint64_t want_big = fresh_digest(&big), want_small = fresh_digest(&small);
    Test_Check(want_big != want_small, "the two frames differ");

    const Scene scene = scene_open(R_FOG_LEVEL_LINEAR);
    R_FramePacket packet = {0};
    for (int round = 0; round < 3; ++round) {
        scene_record(&scene, &big);
        scene_end(&packet);
        Test_Check(digest_list(&packet.list) == want_big, "a busy frame matches a fresh one");
        scene_record(&scene, &small);
        scene_end(&packet);
        Test_Check(digest_list(&packet.list) == want_small,
                   "lights, views and passes of the busy frame are gone");
    }

    /* A frame abandoned by a clear keeps no draw. */
    const MoTechRendererApi *api = R_RendererApi();
    scene_record(&scene, &big);
    Test_Check(api->clear(api->self, (MoTechColor){255, 0, 0, 255}) == MOTECH_OK, "a clear");
    scene_end(&packet);
    Test_Check(packet.list.pass_count == 0 && packet.list.clear[0] == 1.0f,
               "a clear drops the draws before it");

    /* A HUD only frame clears on its first pass. */
    Test_Check(R_FrameBegin(small.width, small.height) == MOTECH_OK, "a frame opens");
    scene_hud(&small);
    scene_end(&packet);
    Test_Check(packet.list.pass_count == 1 && packet.list.passes[0].clear_flags == R_CLEAR_ALL,
               "the first pass of a bare frame clears colour and depth");
    R_FramePacketFree(&packet);
    scene_shutdown();
}

/* A replay draws the recorded world again and takes a new HUD. */
static void test_replay(void) {
    const Scene scene = scene_open(R_FOG_LEVEL_LINEAR);
    const FrameInput in = {1337, 777, 60, 3, false};
    const MoTechRendererApi *api = R_RendererApi();
    Test_Check(api->begin_frame(api->self, in.width, in.height) == MOTECH_OK, "a frame opens");
    scene_publish(in.tick_rate);
    for (uint32_t p = 0; p < in.players; ++p)
        scene_player(&scene, &in, p);
    scene_hud(&in);
    Test_Check(api->end_frame(api->self) == MOTECH_OK, "the frame is presented");
    R_FramePacket first = {0}, second = {0};
    Test_Check(R_FrameReplayable() && R_FrameReplay(in.width, in.height) == MOTECH_OK, "a replay");
    scene_hud(&in);
    scene_end(&first);
    scene_record(&scene, &in);
    scene_end(&second);
    Test_Check(digest_list(&first.list) == digest_list(&second.list),
               "a replay is the frame it came from");
    R_FramePacketFree(&first);
    R_FramePacketFree(&second);
    scene_shutdown();
}

/* A depth clear marker clears depth for the next draw that shows, and nothing else. */
static void test_depth_clear_markers(void) {
    R_RegistryClear();
    R_MaterialSpec def = R_MaterialDefault(R_TEXTURE_NONE);
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    const R_DrawQuad quad = {.width = 8, .height = 8, .color = {1, 1, 1, 1}};
    const R_Scissor gone = {-100, 0, 10, 10, true};
    R_Draw *draw = R_DrawFromQuads(&quad, 1, material, 320.0f, 240.0f, nullptr);
    R_Draw *hidden = R_DrawFromQuads(&quad, 1, material, 320.0f, 240.0f, &gone);
    R_Draw *marker = R_DrawDepthClear();
    Test_Check(draw && hidden && marker, "the draws build");
    const R_Draw *draws[] = {draw, marker, hidden, draw, draw, marker};
    const float clear[4] = {0, 0, 0, 1};
    R_CommandList list = {0};
    R_Build build = {0};
    Test_Check(R_BuildPasses(&list, &build, draws, 6, 640, 480, clear, R_TEXFILTER_HARDWARE),
               "the passes build");
    Test_Check(list.pass_count == 2 && list.passes[0].clear_flags == R_CLEAR_ALL &&
                   list.passes[1].clear_flags == R_CLEAR_DEPTH &&
                   list.passes[1].mesh.index_count == 12,
               "the clear waits for a visible draw and a trailing marker clears nothing");
    R_Free(&list);
    R_BuildRelease(&build);
    R_DrawFree(draw);
    R_DrawFree(hidden);
    R_DrawFree(marker);
    R_RegistryClear();
}

int main(void) {
    test_split_views();
    test_reset_isolation();
    test_replay();
    test_depth_clear_markers();
    return 0;
}

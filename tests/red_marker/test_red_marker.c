/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The red marker of a live player, drawn by the model draw of the player's own view. The weapon names its holder, and the
 * floor the weapon last left is another record, so the marker must show whatever that floor is. */
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "qcommon/com_threads.h"
#include "renderer/r_interp.h"
#include "renderer/r_model.h"
#include "renderer/r_plugin.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

extern void Playerai_DrawPlayerModelsForView(CPlayerPool *game, void *view);
extern void Graphu64_ConvertMatrixToFixed(void *, void *);
extern s32 g_lightingBufferIndex;

enum { TARGET = 64, BEAM = 2, DOT = 3 };

static uint32_t size_w, size_h;
static bool fake_size_set(uint32_t w, uint32_t h) { size_w = w, size_h = h; return true; }
static bool fake_size(uint32_t *w, uint32_t *h) { *w = size_w, *h = size_h; return true; }
static bool fake_resources(const R_Mesh *resources, size_t keep) { (void)resources, (void)keep; return true; }
static bool fake_render(const R_CommandList *commands) { return R_Validate(commands); }
static bool fake_present(void) { return true; }
static bool fake_capture(unsigned char **rgb, uint32_t *w, uint32_t *h) { (void)rgb, (void)w, (void)h; return false; }
static void fake_capture_free(unsigned char *rgb) { (void)rgb; }

static SharedPlayer player;
static CPlayerPool pool;
static GameplayCamera own_view, other_view;
static R_FramePacket packet;

/** Packs a matrix that only moves, by x along the first axis. */
static void place(Matrix *out, float x)
{
    float matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, 0, 0, 1};
    Graphu64_ConvertMatrixToFixed(matrix, out);
}

/** Seats a live player with the marker on, a beam and a dot at places of their own for each lighting buffer. */
static void reset_player(void *floor)
{
    memset(&player, 0, sizeof player);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    player.health = 100 * 256;
    player.view = &own_view;
    player.marker = 1;
    player.markerState = 1;
    player.weapon.behavior.animation = &player;
    player.weapon.behavior.previousModel = floor;
    for (int i = 0; i < 2; ++i) {
        place(&player.beams[i], 100.0f + (float)i);
        place(&player.dots[i], 200.0f + (float)i);
    }
    memset(&pool, 0, sizeof pool);
    pool.m_ActiveList.head = &player;
}

/** Draws the players of a view and gives the passes of the frame. */
static const R_Pass *draw(GameplayCamera *view, size_t passes, const char *what)
{
    R_InterpGlobalReset();
    R_InterpGlobalBeginTick();
    R_FramePacketFree(&packet);
    packet = (R_FramePacket){0};
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK, "a frame opens");
    Playerai_DrawPlayerModelsForView(&pool, view);
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK && packet.list.pass_count == passes, what);
    return packet.list.passes;
}

/** Tells whether the player published a marker part at a place this tick. */
static bool published(uint32_t part, float x)
{
    R_InterpSample sample;
    return R_InterpGlobalLookupOwner((uint64_t)(uintptr_t)&player, R_INTERP_MARKER, part, &sample) &&
           fabsf(sample.curr[12] - x) < 0.001f;
}

/** The beam is red and stands where the player's own matrix of the lighting buffer puts it. */
static void check_beam(void *floor)
{
    for (int buffer = 0; buffer < 2; ++buffer) {
        const float x = 100.0f + (float)buffer;
        g_lightingBufferIndex = buffer;
        reset_player(floor);
        const R_Vertex *corner = draw(&own_view, 1, "a marker with no target is the beam alone")->mesh.vertices;
        Test_Check(fabsf(corner[0].position[0] - (x + 1.0f)) < 0.001f && fabsf(corner[1].position[0] - (x - 1.0f)) < 0.001f,
                   "the beam stands at the matrix of its player");
        Test_Check(fabsf(corner[0].color[0] - 200.0f / 255.0f) < 0.001f && corner[0].color[1] == 0.0f &&
                       corner[0].color[2] == 0.0f,
                   "the beam is red");
        Test_Check(published(BEAM, x) && !published(DOT, 200.0f + (float)buffer), "the player owns the beam alone");
    }
    g_lightingBufferIndex = 0;
}

/** A beam that ends on an actor also draws the dot, joined into the beam's pass as a batch of its own. */
static void check_dot(void)
{
    static LevelActor target;
    reset_player(NULL);
    const R_Mesh *lone = &draw(&own_view, 1, "a marker with no target is the beam alone")->mesh;
    const size_t beam_indices = lone->index_count, beam_vertices = lone->vertex_count;
    reset_player(NULL);
    player.aimTarget = &target;
    const R_Mesh *mesh = &draw(&own_view, 1, "a marker on a target is one pass")->mesh;
    Test_Check(mesh->batch_count == 2 && mesh->batches[0].index_count == beam_indices &&
                   mesh->batches[1].index_count > 0 && mesh->index_count == beam_indices + mesh->batches[1].index_count &&
                   mesh->vertex_count > beam_vertices,
               "the pass holds the whole beam and then the dot");
    Test_Check(mesh->materials[mesh->batches[0].material_index].texture_index == R_TEXTURE_NONE &&
                   mesh->materials[mesh->batches[1].material_index].texture_index != R_TEXTURE_NONE,
               "the beam has no texture and the dot has its mask");
    for (size_t i = 0; i < mesh->index_count; ++i) {
        const float x = mesh->vertices[mesh->indices[i]].position[0];
        /* the test leaves the particle quad empty, so every corner of the dot is at the dot's own place */
        Test_Check(i < beam_indices ? fabsf(x - 100.0f) < 15.001f : fabsf(x - 200.0f) < 0.001f,
                   "the beam and the dot stand at their own matrices");
    }
    Test_Check(published(BEAM, 100.0f) && published(DOT, 200.0f), "the player owns the beam and the dot");
}

/** Nothing is drawn before the first beam is built, with the marker off, or in the view of another player. */
static void check_hidden(void)
{
    reset_player(NULL);
    player.markerState = 0;
    draw(&own_view, 0, "a marker with no beam yet draws nothing");
    reset_player(NULL);
    player.marker = 0;
    draw(&own_view, 0, "a marker that is off draws nothing");
    reset_player(NULL);
    draw(&other_view, 0, "another view does not draw the marker");
}

/**
 * Runs the red marker checks.
 *
 * @return 0 when every check holds.
 */
int main(void)
{
    static u16 floor[4] = {1}; /* far smaller than a player, so a player read from it is out of bounds */
    const R_HostSys sys = {.present = fake_present, .capture_to_memory = fake_capture, .free_capture = fake_capture_free,
                           .render_target_size = fake_size, .update_resources = fake_resources, .render = fake_render,
                           .set_render_size = fake_size_set};
    const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    Test_Check(R_PluginBind(&sys, false) == MOTECH_OK, "the fake platform binds");
    Test_Check(Com_ThreadsStart(&(Com_ThreadingSettings){.worker_threads = 0}), "the job pool starts");
    Test_Check(R_ViewSet(0, identity, identity) == MOTECH_OK, "a view is set");

    check_beam(NULL);
    check_beam(floor);
    check_dot();
    check_hidden();

    R_FramePacketFree(&packet);
    R_ModelShutdown();
    R_PluginShutdown();
    Com_ThreadsShutdown();
    return 0;
}

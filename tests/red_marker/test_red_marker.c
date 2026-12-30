/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The markers of a live player, drawn by the model draw of a view. The red one shows in the player's own view. The weapon names
 * its holder, and the floor the weapon last left is another record, so the marker must show whatever that floor is. The green
 * arrow stands over a teammate: in team play as the cartridge has it, and always between the people of a run. */
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MATE_ARROW.H"
#include "PORT/TRIAL_PARTNER.H"
#include "motech/status.h"
#include "qcommon/com_threads.h"
#include "renderer/r_interp.h"
#include "renderer/r_model.h"
#include "renderer/r_plugin.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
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

/** The colour the arrow is to have, as 0xRRGGBB. */
static uint32_t arrow_rgb = MATE_ARROW_GREEN;

/** Tells whether a corner has a colour. */
static bool coloured(const R_Vertex *corner, uint32_t rgb)
{
    for (unsigned i = 0; i < 3; ++i)
        if (fabsf(corner->color[i] - (float)(rgb >> (16u - 8u * i) & 0xFFu) / 255.0f) > 0.001f)
            return false;
    return true;
}

/** Seats two people and an opponent, the arrows of the three at places of their own, and tells whether a view draws the arrow of the other
 * person and nothing else. */
static bool arrows(int mode, bool teams, int viewer, int fallen)
{
    enum { PEOPLE = 2, SEATED = 3, ARROW_CORNERS = 12 };
    static SharedPlayer seated[SEATED];
    static GameplayCamera views[SEATED];
    memset(seated, 0, sizeof seated);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_gameSession.menu[0], 0, sizeof g_gameSession.menu[0]);
    g_gameSettings.controllerMode = (u8)mode;
    g_gameSettings.counters.teams = teams;
    for (int i = 0; i < SEATED; ++i) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[i];
        record->enabled = 1;
        record->locked = i >= PEOPLE;
        record->rank = i >= PEOPLE;
        seated[i].record = record;
        seated[i].health = i == fallen ? 0 : 100 * 256;
        seated[i].view = &views[i];
        place(&seated[i].aimMarkerViews[0], 100.0f * (float)(i + 1));
        seated[i].next = i + 1 < SEATED ? &seated[i + 1] : NULL;
    }
    g_gameSession.menu[0].m_ActiveList.head = seated;
    pool = g_gameSession.menu[0];

    R_InterpGlobalReset();
    R_InterpGlobalBeginTick();
    R_FramePacketFree(&packet);
    packet = (R_FramePacket){0};
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK, "a frame opens");
    Playerai_DrawPlayerModelsForView(&pool, &views[viewer]);
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK && packet.list.pass_count <= 1, "the arrows are one pass");
    if (packet.list.pass_count == 0) {
        return false;
    }
    const R_Mesh *mesh = &packet.list.passes[0].mesh;
    Test_Check(mesh->index_count >= ARROW_CORNERS, "the arrow has its four sides");
    const float mate = 100.0f * (float)(viewer == 0 ? 2 : 1);
    float least[3] = {INFINITY, INFINITY, INFINITY}, most[3] = {-INFINITY, -INFINITY, -INFINITY};
    for (size_t i = 0; i < mesh->index_count; ++i) {
        const R_Vertex *corner = &mesh->vertices[mesh->indices[i]];
        Test_Check(fabsf(corner->position[0] - mate) < 20.001f, "the arrow stands over the other player");
        Test_Check(coloured(corner, arrow_rgb) && fabsf(corner->color[3] - 150.0f / 255.0f) < 0.001f, "in its colour");
        for (int axis = 0; axis < 3; ++axis) {
            least[axis] = fminf(least[axis], corner->position[axis]);
            most[axis] = fmaxf(most[axis], corner->position[axis]);
        }
    }
    /* Whole units of the world, so the camera alone makes it larger or smaller, as it does the fighter. */
    Test_Check(most[0] - least[0] == 40.0f && most[1] - least[1] == 40.0f && most[2] - least[2] == 40.0f && least[1] == 0.0f,
               "as large as on the cartridge, on its tip");
    return true;
}

/** The two people of a run see each other's arrow in a room with or without teams. A Trial shows it in a team match alone. */
static void check_arrow(void)
{
    enum { NOBODY = -1, MATCH = 0, FOE = 2 };
    for (int viewer = 0; viewer < 2; ++viewer) {
        Test_Check(arrows(PARTNER_MODE_RUN, false, viewer, NOBODY), "a run marks the other player in a room without teams");
        Test_Check(arrows(PARTNER_MODE_RUN, true, viewer, NOBODY), "and in a team room");
        Test_Check(!arrows(PARTNER_MODE_RUN, false, viewer, 1 - viewer), "a player who fell has no arrow");
        Test_Check(arrows(PARTNER_MODE_TWO_PLAYER, true, viewer, NOBODY), "a team Trial marks the other player");
        Test_Check(!arrows(PARTNER_MODE_TWO_PLAYER, false, viewer, NOBODY), "an individual Trial marks nobody");
        Test_Check(!arrows(MATCH, false, viewer, NOBODY), "and so does a match without teams");
    }
    Test_Check(!arrows(PARTNER_MODE_RUN, false, FOE, NOBODY), "an opponent of a run sees no arrow");
}

/** The resolver names the green of the cartridge, the team or the player of the view, and green where the last two name nothing. */
static void check_colours(MoTechCvarRegistry *cvars)
{
    enum { NOBODY = -1 };
    for (int team = 0; team < TEAM_LOOK_MOST; ++team) {
        for (int viewer = 0; viewer < COM_SEAT_MAX; ++viewer) {
            Test_Check(MateArrow_Rgb((MateArrowAsk){MATE_ARROW_CARTRIDGE, team, viewer}) == 0x00C800, "the cartridge is green for all");
            Test_Check(MateArrow_Rgb((MateArrowAsk){MATE_ARROW_TEAM, team, viewer}) == Team_Look((uint32_t)team).rgb, "a team has its own");
            Test_Check(MateArrow_Rgb((MateArrowAsk){MATE_ARROW_VIEW, team, viewer}) == Seat_Colours((uint32_t)viewer).light, "and so has a view");
        }
    }
    Test_Check(MateArrow_Rgb((MateArrowAsk){MATE_ARROW_TEAM, -1, 0}) == MATE_ARROW_GREEN &&
                   MateArrow_Rgb((MateArrowAsk){MATE_ARROW_TEAM, 0xFF, 0}) == MATE_ARROW_GREEN &&
                   MateArrow_Rgb((MateArrowAsk){MATE_ARROW_VIEW, 0, -1}) == MATE_ARROW_GREEN,
               "no team and no view fall to green");

    Test_Check(motech_cvar_set(cvars, "g_mateArrow", "1") == MOTECH_OK, "the option sets");
    arrow_rgb = Team_Look(0).rgb;
    Test_Check(arrows(PARTNER_MODE_TWO_PLAYER, true, 0, NOBODY), "a team match shows the colour of the team");
    arrow_rgb = MATE_ARROW_GREEN;
    Test_Check(arrows(PARTNER_MODE_RUN, false, 0, NOBODY), "a room without teams stays green");
    Test_Check(motech_cvar_set(cvars, "g_mateArrow", "2") == MOTECH_OK, "the option sets");
    for (int viewer = 0; viewer < 2; ++viewer) {
        arrow_rgb = Seat_Colours((uint32_t)viewer).light;
        Test_Check(arrows(PARTNER_MODE_RUN, false, viewer, NOBODY), "each view has the colour of its player");
    }
    Test_Check(motech_cvar_set(cvars, "g_mateArrow", "0") == MOTECH_OK, "the option sets");
    arrow_rgb = MATE_ARROW_GREEN;
}

/**
 * Runs the marker checks.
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

    MoTechEngine *engine = motech_engine_create(NULL);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the option table registers");
    Sys_EngineBind(engine);

    check_beam(NULL);
    check_beam(floor);
    check_dot();
    check_hidden();
    check_arrow();
    check_colours(motech_engine_cvars(engine));

    Sys_EngineBind(NULL);
    motech_engine_destroy(engine);
    R_FramePacketFree(&packet);
    R_ModelShutdown();
    R_PluginShutdown();
    Com_ThreadsShutdown();
    return 0;
}

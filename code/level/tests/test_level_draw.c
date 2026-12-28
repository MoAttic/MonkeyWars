/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The draw of the arena: registration once, the cull by view and fog end, game units, lift offsets,
 * opaque parts first and the authentic light. The renderer, the lift store and the open arena are
 * faked seams. */
#include "level/level_draw.h"
#include "level/level_things.h"
#include "level_fixture.h"
#include "renderer/r_interp.h"

static LevelFixture s_fixture;
static uint8_t s_info[24];
static const LevelBytes s_section = {.data = s_info, .size = sizeof s_info};
static float s_lift[3];
static int s_registered, s_released, s_draws;
static uint32_t s_refuse; /* the registration that fails, 0 for none */
static uint32_t s_drawn[4];
static float s_world[4][16];
static float s_step[4][3];
static R_ModelState s_state;
static uint64_t s_caster[4];
static int32_t s_variation[4];
static uint32_t s_clock;
static bool s_elevated, s_marked[4];

/**
 * The platform seam of the renderer: keeps the mark for the draws.
 * @param on The mark.
 */
void R_ModelElevated(bool on) { s_elevated = on; }

/**
 * The arena seam: the fixture files.
 * @param level The arena.
 * @return The files.
 */
const Pack_ArenaFile *Level_FileOf(const Level *level) {
    (void)level;
    return &s_fixture.file;
}

/**
 * The section seam: the light record.
 * @param level The arena.
 * @param section Section number.
 * @return The record.
 */
const LevelBytes *Level_Section(const Level *level, int section) {
    (void)level;
    CHECK(section == LEVEL_INFO);
    return &s_section;
}

/**
 * The lift store seam.
 * @param lift Lift index.
 * @param offset Receives the offset in game units.
 */
void LevelThings_LiftGet(uint32_t lift, float offset[3]) {
    CHECK(lift == 0);
    memcpy(offset, s_lift, sizeof s_lift);
}

/**
 * The renderer seam: hands out the model index plus one.
 * @param model The model.
 * @return The handle, or R_MODEL_INVALID for the refused registration.
 */
R_ModelHandle R_ModelRegister(const Pack_Model *model) {
    CHECK(model == &s_fixture.models[s_registered % 2]);
    if ((uint32_t)++s_registered == s_refuse)
        return R_MODEL_INVALID;
    return (R_ModelHandle)(model - s_fixture.models) + 1;
}

/**
 * Counts the releases.
 * @param model The handle.
 */
void R_ModelRelease(R_ModelHandle model) {
    CHECK(model != R_MODEL_INVALID);
    ++s_released;
}

/**
 * Records a draw.
 * @param model The model.
 * @param part Part index.
 * @param bones Bone matrices.
 * @param bone_count Their number.
 * @param state Draw state.
 * @return MOTECH_OK.
 */
int R_ModelDraw(R_ModelHandle model, uint32_t part, const float (*bones)[16], uint32_t bone_count,
                const R_ModelState *state) {
    CHECK(part == 0 && bone_count == 1 && s_draws < 4);
    if (s_draws >= 4)
        return MOTECH_ERR_INVALID;
    s_drawn[s_draws] = model - 1;
    s_caster[s_draws] = state->caster;
    s_marked[s_draws] = s_elevated;
    s_variation[s_draws] = state->variation;
    memcpy(s_step[s_draws], state->step, sizeof s_step[0]);
    memcpy(s_world[s_draws++], bones, sizeof s_world[0]);
    s_state = *state;
    return MOTECH_OK;
}

/**
 * Draws a view that keeps x, y and z within the view depth.
 * @param depth_scale Depth gained for each unit of z.
 * @param depth_base Depth at z 0.
 * @param far View depth of the fog end.
 * @return The status of the draw.
 */
static int draw(float depth_scale, float depth_base, float far) {
    const float clip[16] = {[0] = 1, [5] = 1, [10] = 1, [11] = depth_scale, [15] = depth_base};
    const R_ModelState view = {.clock = s_clock};
    s_draws = 0;
    return LevelDraw_View((const Level *)&s_fixture, clip, far, &view);
}

/**
 * Runs the tests.
 * @return 0 when every check held.
 */
int main(void) {
    level_fixture_init(&s_fixture);
    s_info[0x0A] = 255;
    s_info[0x0D] = 51;
    s_info[0x12] = 127;
    s_clock = 7;

    s_refuse = 2;
    CHECK(draw(0, 2000, 5000) == MOTECH_ERR_FORMAT && s_draws == 0 && s_released == 1);
    s_refuse = 0;
    s_registered = 0;

    /* Both nodes show, in file order, scaled to units. A second view registers nothing. */
    CHECK(draw(0, 2000, 5000) == MOTECH_OK && s_draws == 2 && s_registered == 2);
    CHECK(s_drawn[0] == 0 && s_drawn[1] == 1 && s_world[0][0] == 50.0f && s_world[0][15] == 1.0f);
    CHECK(s_state.clock == 7 && s_state.zbuffer && s_state.mix == R_MIX_MODULATE &&
          s_state.prim[0] == 255);
    CHECK(s_state.variation == R_VARIATION_CYCLE && s_state.lights.enabled);
    CHECK(s_state.lights.diffuse_color[0] == 1.0f && s_state.lights.ambient[0] == 0.2f);
    CHECK(s_state.lights.diffuse_direction[1] == 1.0f);
    CHECK(draw(0, 2000, 5000) == MOTECH_OK && s_registered == 2);
    /* The lift casts as level geometry that moves. The floor casts nothing. */
    CHECK(s_caster[0] == 0 && s_caster[1] != 0 && !s_marked[0] && s_marked[1] && !s_elevated);
    /* A still node names one image at every game frame, beside a node that runs through them by the clock. */
    s_fixture.nodes[0].variation = 2;
    for (s_clock = 0; s_clock < 60; ++s_clock)
        CHECK(draw(0, 2000, 5000) == MOTECH_OK && s_variation[0] == 2 &&
              s_variation[1] == R_VARIATION_CYCLE && s_state.clock == s_clock);
    /* Above the view it is still drawn, since its shadow falls into it. */
    s_lift[1] = 2300;
    CHECK(draw(0, 2000, 5000) == MOTECH_OK && s_draws == 2);
    s_lift[1] = 0;

    /* A blended floor draws after the lift. */
    s_fixture.materials[0].alpha_mode = PACK_ALPHA_BLEND;
    CHECK(draw(0, 2000, 5000) == MOTECH_OK && s_draws == 2 && s_drawn[0] == 1 && s_drawn[1] == 0);
    s_fixture.materials[0].alpha_mode = PACK_ALPHA_OPAQUE;

    /* The lift stands where the platform moved it. Moved out of the view it is not drawn. */
    s_lift[1] = 100;
    CHECK(draw(0, 2000, 5000) == MOTECH_OK && s_draws == 2 && s_world[1][13] == 100.0f);
    /* It glides there from where it stood in the frame before, in every view of the frame. The floor stands still. */
    R_InterpGlobalBeginTick();
    CHECK(draw(0, 2000, 5000) == MOTECH_OK && s_step[1][1] == 0.0f);
    s_lift[1] = 130;
    R_InterpGlobalBeginTick();
    for (int view = 0; view < 2; ++view)
        CHECK(draw(0, 2000, 5000) == MOTECH_OK && s_step[1][1] == 30.0f && s_step[0][1] == 0.0f);
    R_InterpGlobalReset();
    s_lift[0] = 5000;
    CHECK(draw(0, 2000, 5000) == MOTECH_OK && s_draws == 1 && s_drawn[0] == 0);
    s_lift[0] = s_lift[1] = 0;

    /* Depth grows with z. The lift lies at depth 550 to 650 and the floor starts at depth 500, so a
     * fog that ends at 700 keeps both and one that ends at 520 hides the lift alone, once it and the reach of
     * its shadow lie past it. */
    CHECK(draw(1, 1000, 700) == MOTECH_OK && s_draws == 2);
    s_lift[2] = 400;
    CHECK(draw(1, 1000, 520) == MOTECH_OK && s_draws == 1 && s_drawn[0] == 0);
    s_lift[2] = 0;

    LevelDraw_Release();
    CHECK(s_released == 3);
    LevelDraw_Release();
    CHECK(s_released == 3);
    return failures ? 1 : 0;
}

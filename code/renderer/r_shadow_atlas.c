/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The shadow atlas plan and its one pass (r_shadow_atlas.h). */
#include "r_shadow_atlas.h"

#include <string.h>

void R_ShadowAtlasBuildPlan(int quality, R_ShadowAtlasPlan *plan)
{
    static const struct { int tile, tiles, taps; } k_quality[R_SHADOW_LEVELS] = {
        [R_SHADOW_OFF] = {0, 0, 0},
        [R_SHADOW_LOW] = {256, 2, 1},
        [R_SHADOW_MEDIUM] = {512, 4, 3},
        [R_SHADOW_HIGH] = {1024, 8, 5},
    };
    memset(plan, 0, sizeof *plan);
    plan->quality = R_LightsClampShadowQuality(quality);
    plan->tile_size = k_quality[plan->quality].tile;
    plan->atlas_size = plan->tile_size * R_SHADOW_ATLAS_GRID;
    plan->max_tiles = k_quality[plan->quality].tiles;
    plan->filter_taps = k_quality[plan->quality].taps;
}

int R_ShadowAtlasAssign(const R_ShadowAtlasPlan *plan, const R_LightFrame *frame,
                             R_ShadowTile tiles[R_SHADOW_ATLAS_MAX_TILES])
{
    int count = 0;
    if (!plan || !frame || !tiles || plan->tile_size <= 0) return 0;
    const int limit = plan->max_tiles < R_SHADOW_ATLAS_MAX_TILES ? plan->max_tiles : R_SHADOW_ATLAS_MAX_TILES;
    for (int i = 0; i < frame->count && count < limit; ++i) {
        if (!(frame->lights[i].flags & R_LIGHT_SHADOW)) continue;
        tiles[count].light = i;
        tiles[count].x = (count % R_SHADOW_ATLAS_GRID) * plan->tile_size;
        tiles[count].y = (count / R_SHADOW_ATLAS_GRID) * plan->tile_size;
        tiles[count].size = plan->tile_size;
        ++count;
    }
    return count;
}

int R_ShadowAtlasRun(const R_ShadowAtlasBackend *backend, void *user, R_ShadowAtlasState *state,
                          const R_ShadowAtlasPlan *plan, const R_LightFrame *frame)
{
    R_ShadowTile tiles[R_SHADOW_ATLAS_MAX_TILES];
    if (!backend || !state || !plan || !frame) return 0;
    if (plan->tile_size <= 0) {
        /* Shadow Quality Off gives the atlas back. */
        if (state->created.tile_size > 0 && backend->destroy) backend->destroy(user);
        memset(&state->created, 0, sizeof state->created);
        return 0;
    }
    const int count = R_ShadowAtlasAssign(plan, frame, tiles);
    if (count == 0) return 0;
    if (memcmp(&state->created, plan, sizeof *plan) != 0) {
        if (state->created.tile_size > 0 && backend->destroy) backend->destroy(user);
        memset(&state->created, 0, sizeof state->created);
        if (!backend->create || !backend->create(user, plan)) return 0;
        state->created = *plan;
    }
    if (backend->begin_pass) backend->begin_pass(user);
    for (int i = 0; i < count; ++i)
        if (backend->draw_tile)
            backend->draw_tile(user, &tiles[i], &frame->lights[tiles[i].light], frame->casters, frame->caster_count);
    if (backend->end_pass) backend->end_pass(user);
    return count;
}

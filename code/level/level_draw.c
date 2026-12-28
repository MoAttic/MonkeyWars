/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Culls the scene nodes of the arena by view and fog end, places them in game units and submits
 * their parts. */
#include "level/level_draw.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <motech/status.h>

#include "level/level_things.h"
#include "renderer/r_interp.h"

static const Level *s_level;
static R_ModelHandle *s_models;
static uint32_t s_model_count;

/* How far the shadow of a lift may fall from where it stands, sideways and down, in game units. */
static constexpr float SHADOW_SIDE = 300.0f;
static constexpr float SHADOW_DOWN = 540.0f;

/**
 * Releases the models of the arena drawn last.
 */
void LevelDraw_Release(void) {
    for (uint32_t i = 0; i < s_model_count; ++i)
        if (s_models[i] != R_MODEL_INVALID)
            R_ModelRelease(s_models[i]);
    free(s_models);
    s_models = nullptr;
    s_model_count = 0;
    s_level = nullptr;
}

/**
 * Registers the models of an arena unless they are the ones already registered.
 * @param level The arena.
 * @param scene Its scene.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int register_models(const Level *level, const Pack_Scene *scene) {
    if (s_level == level)
        return MOTECH_OK;
    LevelDraw_Release();
    s_models = calloc(scene->model_count ? scene->model_count : 1, sizeof *s_models);
    if (!s_models)
        return MOTECH_ERR_NOMEM;
    for (s_model_count = 0; s_model_count < scene->model_count; ++s_model_count) {
        s_models[s_model_count] = R_ModelRegister(&scene->models[s_model_count]);
        if (s_models[s_model_count] == R_MODEL_INVALID) {
            LevelDraw_Release();
            return MOTECH_ERR_FORMAT;
        }
    }
    s_level = level;
    return MOTECH_OK;
}

int LevelDraw_Register(const Level *level) {
    return register_models(level, &Level_FileOf(level)->scene);
}

/**
 * Tells whether a box can show in a view: not wholly outside one side of the frustum and not wholly
 * past the fog.
 * @param clip Projection times view, column major.
 * @param far View depth of the fog end.
 * @param low Smallest corner in game units.
 * @param high Largest corner in game units.
 * @return True when the box is to be drawn.
 */
static bool visible(const float clip[16], float far, const float low[3], const float high[3]) {
    unsigned outside =
        0x7Fu; /* one bit for each half space that every corner so far lies outside of */
    for (int corner = 0; corner < 8 && outside; ++corner) {
        float v[4];
        const float x = (unsigned)corner & 1U ? high[0] : low[0];
        const float y = (unsigned)corner & 2U ? high[1] : low[1];
        const float z = (unsigned)corner & 4U ? high[2] : low[2];
        for (int row = 0; row < 4; ++row)
            v[row] = clip[row] * x + clip[4 + row] * y + clip[8 + row] * z + clip[12 + row];
        unsigned here = v[3] > far ? 0x40u : 0u;
        for (int axis = 0; axis < 3; ++axis) {
            if (v[axis] < -v[3])
                here |= 1u << ((unsigned)axis * 2U);
            if (v[axis] > v[3])
                here |= 2u << ((unsigned)axis * 2U);
        }
        outside &= here;
    }
    return outside == 0;
}

/**
 * Sets the light of the authentic mode from section 0, as the game reads that record.
 * @param level The arena.
 * @param lights Receives the light state.
 */
static void authentic_light(const Level *level, R_LightState *lights) {
    const uint8_t *record = Level_Section(level, LEVEL_INFO)->data;
    float direction[3];
    for (int k = 0; k < 3; ++k) {
        lights->diffuse_color[k] = (float)record[0x0A + k] / 255.0f;
        lights->ambient[k] = (float)record[0x0D + k] / 255.0f;
        direction[k] = (float)(int8_t)record[0x11 + k];
    }
    const float length = sqrtf(direction[0] * direction[0] + direction[1] * direction[1] +
                               direction[2] * direction[2]);
    for (int k = 0; k < 3; ++k)
        lights->diffuse_direction[k] = length > 0.0f ? direction[k] / length : 0.0f;
    lights->enabled = true;
}

/**
 * Places a node in game units and tells whether the view sees it or, for a lift, may see its shadow.
 * @param file The arena files.
 * @param index Node index.
 * @param clip Projection times view.
 * @param far View depth of the fog end.
 * @param world Receives the world matrix.
 * @param lift Receives the lift that the node is, or null.
 * @return True when the node is to be drawn.
 */
static bool place(const Pack_ArenaFile *file, uint32_t index, const float clip[16], float far,
                  float world[16], const Pack_Lift **lift) {
    const Pack_SceneNode *node = &file->scene.nodes[index];
    float offset[3] = {0};
    *lift = nullptr;
    for (uint32_t i = 0; i < file->lift_count; ++i)
        if (file->lifts[i].node == index) {
            LevelThings_LiftGet(i, offset);
            *lift = &file->lifts[i];
        }
    float low[3], high[3];
    for (int k = 0; k < 3; ++k) {
        low[k] = node->low[k] * LEVEL_UNITS_PER_METRE + offset[k];
        high[k] = node->high[k] * LEVEL_UNITS_PER_METRE + offset[k];
    }
    if (*lift) {
        for (int k = 0; k < 3; ++k) {
            low[k] -= k == 1 ? SHADOW_DOWN : SHADOW_SIDE;
            high[k] += k == 1 ? 0.0f : SHADOW_SIDE;
        }
    }
    if (!visible(clip, far, low, high))
        return false;
    for (int i = 0; i < 16; ++i)
        world[i] = node->matrix[i] * (i % 4 == 3 ? 1.0f : LEVEL_UNITS_PER_METRE);
    for (int k = 0; k < 3; ++k)
        world[12 + k] += offset[k];
    return true;
}

/**
 * Draws what one view sees of an arena. See level_draw.h.
 * @param level The arena.
 * @param clip Projection times view.
 * @param far View depth of the fog end.
 * @param view Viewport, scissor, fog and clock.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int LevelDraw_View(const Level *level, const float clip[16], float far, const R_ModelState *view) {
    const Pack_ArenaFile *file = Level_FileOf(level);
    const Pack_Scene *scene = &file->scene;
    int status = register_models(level, scene);
    R_ModelState state = *view;
    state.mix = R_MIX_MODULATE;
    state.zbuffer = true;
    authentic_light(level, &state.lights);
    for (int pass = 0; pass < 2 && status == MOTECH_OK; ++pass)
        for (uint32_t n = 0; n < scene->node_count && status == MOTECH_OK; ++n) {
            float world[1][16];
            const Pack_Lift *lift;
            if (!place(file, n, clip, far, world[0], &lift))
                continue;
            /* A lift is level geometry that moves: it casts, and the same one in every view. */
            state.caster = (uint64_t)(uintptr_t)lift;
            /* It glides between two frames, as the eye of a fighter that rides it does. */
            if (lift)
                R_InterpGlobalRecordPlace(state.caster, 0, &world[0][12]);
            (void)R_InterpGlobalStep(state.caster, state.step);
            const uint32_t index = scene->nodes[n].model;
            const Pack_Model *model = &scene->models[index];
            for (uint32_t p = 0; p < model->part_count && status == MOTECH_OK; ++p) {
                const R_MaterialDef *material = &model->materials[model->parts[p].material];
                const bool blended =
                    material->alpha_mode == PACK_ALPHA_BLEND || material->blend_mode != 0;
                if (blended != (pass == 1))
                    continue;
                memcpy(state.prim, material->prim, sizeof state.prim);
                memcpy(state.env, material->env, sizeof state.env);
                state.blend = (R_BlendMode)material->blend_mode;
                state.variation = scene->nodes[n].variation;
                R_ModelElevated(lift != nullptr);
                status = R_ModelDraw(s_models[index], p, (const float (*)[16])world, 1, &state);
                R_ModelElevated(false);
            }
        }
    return status;
}

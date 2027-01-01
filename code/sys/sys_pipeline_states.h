/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_PIPELINE_STATES_H
#define SYS_PIPELINE_STATES_H
#include <stdbool.h>
#include <stdint.h>

/* What the draw path decides about GPU pipelines without a device: the states the prewarm builds and the slot of a
 * sampler.
 *
 * A pipeline differs by fragment body (which the combiner mode and the lights of the pass pick), depth test, depth write, cull
 * mode and blend mode. A software Vulkan holds megabytes for each one, so the prewarm builds only the states the renderer
 * produces: the HUD and the loading bar, the glyphs, and the opaque and alpha blended world draws in the flat body, the
 * combiner program body and, with lights, the lit program body and the lit body of the High shadow tier, which is the default. The
 * previews of the select pages and every match draw with them. A
 * player on another tier builds that body with the first picture of a match.
 * Every other state is built when a draw first asks for it. */

enum {
    SYS_PIPELINE_CULL_MODES = 3,  /* none, front, back */
    SYS_PIPELINE_BLEND_MODES = 7, /* none, alpha, additive, premultiplied, multiply, modulate 2x, screen */
    SYS_PIPELINE_SAMPLERS = 18,   /* 3 wraps across by 3 wraps down by 2 filters */
    SYS_PIPELINE_STATES_FIRST = 14, /* those every start builds whatever time they take, the rest only where they cost little */
    SYS_PIPELINE_STATES = 18      /* the states the prewarm builds */
};

/* The values are the renderer's enums (R_COMBINER_*, R_CULL_*, R_BLEND_*), and a test holds them equal. */
typedef struct {
    uint32_t combiner;
    bool depth_test;
    bool depth_write;
    bool lit;      /* the pass has lights */
    bool filtered; /* its images ask for the filter of the player, which the three point filter draws in the plain body */
    uint32_t cull;
    uint32_t blend;
} SysPipelineState;

/* The prewarm state at `index`, from 0 to SYS_PIPELINE_STATES minus 1, the likeliest first so a prewarm cut short has made
 * the states a game uses most. False past the end, with `out` untouched. */
static inline bool sys_pipeline_state(uint32_t index, SysPipelineState *out) {
    static const SysPipelineState states[SYS_PIPELINE_STATES] = {
        {5, true, true, true, true, 0, 0},     /* opaque world with lights, combiner program */
        {5, true, false, true, true, 0, 1},    /* alpha blended world with lights, combiner program */
        {0, true, true, true, true, 2, 0},     /* opaque level with lights, modulate, seen from the front alone */
        {5, true, true, true, true, 2, 0},     /* the same, combiner program */
        {5, true, true, false, true, 0, 0},    /* opaque world, combiner program */
        {5, true, false, false, true, 0, 1},   /* alpha blended world, combiner program */
        {5, true, false, false, true, 0, 2},   /* additive effects, combiner program */
        {0, true, true, false, true, 0, 0},    /* opaque world, modulate */
        {0, true, false, false, true, 0, 1},   /* alpha blended world, modulate */
        {0, false, false, false, false, 0, 1}, /* fills and the images that are drawn by point */
        {0, false, false, false, true, 0, 1},  /* HUD images */
        {5, false, false, false, true, 0, 1},  /* HUD images, combiner program */
        {4, false, false, false, false, 0, 3}, /* HUD and menu glyphs */
        {0, false, false, false, false, 0, 0}, /* the loading bar */
        /* The rest: what the previews add. A start cut short still has those of every menu and match above. */
        {0, true, true, false, true, 2, 0},    /* opaque level, modulate, seen from the front alone */
        {0, true, true, true, true, 0, 0},     /* fighters and things with lights, modulate */
        {0, true, false, true, true, 2, 1},    /* their blended parts, seen from the front alone */
        {5, true, false, true, true, 2, 1},    /* the blended parts of a lit level, combiner program */
    };
    if (index >= SYS_PIPELINE_STATES)
        return false;
    *out = states[index];
    return true;
}

/* What the prewarm state at `index` draws, for the live text of the loading screen. nullptr past the end. */
static inline const char *sys_pipeline_state_name(uint32_t index) {
    static const char *const names[SYS_PIPELINE_STATES] = {
        "lit world",       "lit blended world", "lit level",           "lit walls",     "world",
        "blended world",   "glowing effects",   "plain world",         "plain blended world", "menu pictures",
        "match pictures",  "mixed pictures",    "menu letters",        "loading bar",   "plain level",
        "lit fighters",    "lit blended parts", "lit glass",
    };
    return index < SYS_PIPELINE_STATES ? names[index] : nullptr;
}

/* The slot of a sampler among the SYS_PIPELINE_SAMPLERS, from the renderer's wrap values (0 to 2) and filter (0 or 1). */
static inline uint32_t sys_sampler_slot(uint32_t wrap_u, uint32_t wrap_v, uint32_t filter) {
    return (wrap_u * 3u + wrap_v) * 2u + filter;
}

#endif

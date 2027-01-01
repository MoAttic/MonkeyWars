/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A fake GPU device, clock, memory report and failure switches under the real code/sys/sys_video.c.
 * The window is a real one on SDL's offscreen driver, so no display server is needed. The seams are
 * linker wraps (CMakeLists.txt). */
#ifndef PIPELINE_HARNESS_H
#define PIPELINE_HARNESS_H

#include "renderer/r_lights.h"
#include "renderer/r_public.h"
#include "sys/sys_boot_bar.h"
#include "sys/sys_gpu.h"
#include "sys/sys_local.h"
#include "sys/sys_pipeline_states.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            (void)fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);             \
            harness_dump_log();                                                                    \
            exit(EXIT_FAILURE);                                                                    \
        }                                                                                          \
    } while (0)

enum { HARNESS_STATE_LOG = 2 * SYS_PIPELINE_STATES };

/* What the fake device and the seams are told to do. All zero is a healthy machine. */
typedef struct {
    bool open, open_silent, target, upload, draw, present, read_pixels, window_create, fullscreen,
        window_size;
    bool closest_mode, displays, dummy_driver, bind, thread_start, fence_init, state_calloc,
        info_software, window_move;
    bool select_new;      /* select refuses every choice but auto */
    int open_after;       /* fail every open from this one on, counted from 1; 0 never */
    unsigned skip_frames; /* prewarm frames the device has no room for */
    uint64_t frame_ns;    /* what one draw takes on the fake clock */
    uint64_t available_kib, rss_growth_pages;
    uint64_t rss_free_pages; /* of the growth of each frame, what goes back to the system when it is asked for */
    unsigned rotate_at; /* the window rotates as the draw of this count from now is made, counted from 1; 0 never */
} HarnessFail;

/* What the fake device saw. */
typedef struct {
    unsigned opens, closes, targets, uploads, draws, presents, binds, unbinds, waits;
    unsigned clears; /* passes that cleared the whole target */
    uint32_t target_width, target_height, target_msaa;
    size_t textures, passes;
    long live; /* device allocations not yet released */
    uint64_t digest;
    unsigned state_count; /* prewarm states drawn, in order */
    SysPipelineState states[HARNESS_STATE_LOG];
    unsigned tiers[R_SHADOW_LEVELS]; /* the lit states drawn under each shadow tier */
    unsigned soft_tiers;             /* those of them with soft edges */
    float fill_right; /* the right edge of the bar's fill in the last frame that drew one, in clip
                         space */
    Sys_PresentMode mode;
} HarnessSeen;

/* What the fake device says it needs. */
#define HARNESS_NEED "the fake device needs a harness"

extern HarnessFail harness_fail;
extern HarnessSeen harness_seen;

/* Starts SDL on the offscreen driver and resets the switches. harness_end stops it. */
void harness_begin(void);
void harness_end(void);
void harness_reset(void);
/* Fails the nth allocation (from 0) made through malloc, calloc or realloc from now on, and every
 * later one until harness_alloc_ok. */
void harness_alloc_fail_at(long nth);
/* Ends the injection and says whether an allocation was refused. */
bool harness_alloc_ok(void);
/* Fills every new heap block with byte, and the stack once, so a read of unset memory changes the
 * digest. */
void harness_poison(unsigned char byte);
/* Turns the window on its side and raises the event that says so. */
void harness_rotate(void);
bool harness_logged(const char *text);
void harness_log_clear(void);
void harness_dump_log(void);
uint64_t harness_hash(uint64_t hash, const void *bytes, size_t size);
/* A boot font over a solid atlas whose glyphs are width pixels wide; zero width sets no text. */
void harness_font(SysBootFont *font, unsigned char width);
/* Draws the loading screen with one line at a fraction of its bar. */
static inline bool harness_loading(float fraction) {
    SysBootLog log = {.fraction = fraction};
    sys_boot_log_add(&log, "PREPARING SHADERS", SYS_BOOT_STEP_RUNNING);
    sys_boot_log_live(&log, "SHADER 1", 0);
    return Sys_VideoDrawLoadingBar(&log);
}

/* A quad with one texture, and passes over it. */
typedef struct {
    R_Vertex vertices[4];
    uint32_t indices[6];
    uint8_t texels[16];
    R_Texture textures[2];
    R_Material material;
    R_Batch batch;
} HarnessQuad;
R_Mesh harness_quad(HarnessQuad *quad, size_t texture_count);
/* Submits a world pass, a weapon pass that clears depth and a flat HUD pass. */
bool harness_scene(R_CommandList *commands, const R_Mesh *mesh);

#endif

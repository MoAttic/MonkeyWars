/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Fake GPU, image source, pack model builder, frame digest and heap control of the renderer
 * model suite.
 */
#ifndef RENDERER_MODELS_HARNESS_H
#define RENDERER_MODELS_HARNESS_H

#include "assets/pack_model.h"
#include "assets/pack_texture.h"
#include "renderer/r_interp.h"
#include "renderer/r_lights.h"
#include "renderer/r_model.h"
#include "renderer/r_plugin.h"
#include "test_check.h"

#include <stdint.h>

enum { RIG_PARTS = 8, RIG_VERTICES = RIG_PARTS * 3, RIG_IMAGES = 4, TARGET = 64 };

/** A pack model of one triangle per part: part i uses bone i, material i and the vertices 3i to 3i
 * + 2. */
typedef struct Rig {
    R_Vertex vertices[RIG_VERTICES];
    uint16_t indices[RIG_VERTICES];
    Pack_ModelPart parts[RIG_PARTS];
    R_MaterialDef materials[RIG_PARTS];
    char paths[RIG_PARTS][RIG_IMAGES][PACK_IMAGE_PATH_BYTES];
    Pack_Model model;
} Rig;

/**
 * Fills a rig of parts parts. Every material is untextured, repeats and culls nothing. Each part lies in a plane of its own,
 * as two parts whose rims meet would get lips (renderer/r_lip.h).
 */
void rig_init(Rig *rig, uint32_t parts);

/** Gives a material the images named, which the fake source paints with the colour of each name. */
void rig_images(Rig *rig, uint32_t material, const char *const *names, uint32_t count,
                uint32_t frame_ticks);

/** The first byte the fake image source paints the image of a name with. */
uint8_t image_byte(const char *name);

/** Binds the fake GPU and the image source on a fresh renderer. */
void stage_open(bool smp);

/** Releases everything the renderer, the lights and the interpolation hold. */
void stage_close(void);

/** A state that draws opaque with depth on a whole target of the size, with no fog, light or owner.
 */
R_ModelState state_of(uint32_t width, uint32_t height);

/** Opens a frame of the size. */
void frame_open(uint32_t width, uint32_t height);

/** Ends the frame into a packet, which the caller frees. */
R_FramePacket frame_close(void);

/** Sets an identity camera moved by a translation as the view of a player. */
void view_at(int player, float x, float y);

/** Writes a column major translation. */
void translation(float m[16], float x, float y, float z);

/** True when two floats differ by less than 1e-4. */
bool close_to(float a, float b);

/** Digest of everything a backend would read from a packet, field by field. */
uint64_t packet_digest(const R_FramePacket *packet);

/** From here on every new heap byte of malloc and realloc holds the value. */
void heap_fill(uint8_t value);

/** Fills the stack below the caller with the value. */
void stack_fill(uint8_t value);

/** Makes the allocation that follows after skip more allocations fail, once. */
void fault_arm(uint32_t skip);

/** Disarms the fault and tells whether it fired. */
bool fault_fired(void);

/** The three groups of checks. */
void test_rigging(void);
void test_batching(void);
void test_determinism(void);

#endif

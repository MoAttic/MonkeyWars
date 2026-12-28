/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_LIGHT_SCENE_H
#define INST_LIGHT_SCENE_H
/**
 * @module The still triangles of a level as the game places them, in metres, with the light that the cartridge gives each
 * corner. It reads the pack of an import: scene_index.bin and level_info.bin of the level, scene_geometry.bin, the models and
 * the pictures on them.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "assets/pack_pk3.h"
#include "packaging/native/inst_light_walls.h"

/** One placed piece. Its corners are those of the index list of its model, in its order. */
typedef struct {
    uint32_t sector, prop, object, variant;
    uint32_t corners;
    bool turned; /* the second and the third corner of each face change places in the scene */
} InstLightPiece;

/** The light of the cartridge at the corners of a face: the stored colour of each, and the mean paint, which is linear. */
typedef struct {
    float corner[3][3];
    float paint[3];
} InstLightOld;

/** The scene of one level. */
typedef struct {
    InstLightFace *faces;
    InstLightOld *old; /* one for each face */
    size_t face_count, face_room;
    InstLightPiece *pieces;
    size_t piece_count, piece_room;
} InstLightScene;

/** Pictures and models that levels share, kept from one level to the next. */
typedef struct InstLightShelf InstLightShelf;

/**
 * Opens a shelf over a pack.
 * @param pack The pack. It must outlive the shelf.
 * @return The shelf, or nullptr when memory is gone.
 */
InstLightShelf *inst_light_shelf_open(const Pack_Pk3 *pack);

/** Closes a shelf, which may be nullptr. */
void inst_light_shelf_close(InstLightShelf *shelf);

/**
 * Reads the scene of a level.
 * @param shelf The shelf.
 * @param level Number of the level.
 * @param out Receives the scene, released with inst_light_scene_free. Empty on failure.
 * @param why Receives the reason of a failure.
 * @param capacity Size of why.
 * @return True on success.
 */
bool inst_light_scene_read(InstLightShelf *shelf, unsigned level, InstLightScene *out, char *why, size_t capacity);

/** Releases a scene. */
void inst_light_scene_free(InstLightScene *scene);
#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The art in the program of builtin_art.h. The build makes the arrays from the files of code/assets/ui. */
#include "assets/builtin_art.h"

#include <string.h>

#include "assets/pack_texture.h"

extern const uint8_t builtin_mark_model_data[];
extern const size_t builtin_mark_model_size;
extern const uint8_t builtin_mark_picture_data[];
extern const size_t builtin_mark_picture_size;
extern const uint8_t builtin_totem_picture_data[];
extern const size_t builtin_totem_picture_size;
extern const uint8_t builtin_flesh_picture_data[];
extern const size_t builtin_flesh_picture_size;
extern const uint8_t builtin_metal_picture_data[];
extern const size_t builtin_metal_picture_size;
extern const uint8_t builtin_ember_picture_data[];
extern const size_t builtin_ember_picture_size;
extern const uint8_t builtin_random_picture_data[];
extern const size_t builtin_random_picture_size;
extern const uint8_t builtin_award_plate_data[];
extern const size_t builtin_award_plate_size;
extern const uint8_t builtin_award_crest_data[];
extern const size_t builtin_award_crest_size;
extern const uint8_t builtin_award_coin_data[];
extern const size_t builtin_award_coin_size;
extern const uint8_t builtin_award_ragewars_data[];
extern const size_t builtin_award_ragewars_size;
extern const uint8_t builtin_award_monkeywars_data[];
extern const size_t builtin_award_monkeywars_size;
extern const uint8_t builtin_award_bronze_data[];
extern const size_t builtin_award_bronze_size;
extern const uint8_t builtin_award_steel_data[];
extern const size_t builtin_award_steel_size;
extern const uint8_t builtin_award_gold_data[];
extern const size_t builtin_award_gold_size;
extern const uint8_t builtin_award_enamel_data[];
extern const size_t builtin_award_enamel_size;
extern const uint8_t builtin_award_blank_data[];
extern const size_t builtin_award_blank_size;
extern const uint8_t builtin_award_platinum_data[];
extern const size_t builtin_award_platinum_size;
extern const uint8_t builtin_award_packed_arena_data[];
extern const size_t builtin_award_packed_arena_size;
extern const uint8_t builtin_award_first_contact_data[];
extern const size_t builtin_award_first_contact_size;
extern const uint8_t builtin_award_four_pads_data[];
extern const size_t builtin_award_four_pads_size;
extern const uint8_t builtin_award_world_tour_data[];
extern const size_t builtin_award_world_tour_size;

/* Every picture the program carries, by its pack path. */
static const struct {
    const char *path;
    const uint8_t *data;
    const size_t *size;
} k_pictures[] = {
    {BUILTIN_MARK_PICTURE, builtin_mark_picture_data, &builtin_mark_picture_size},
    {BUILTIN_TOTEM_PICTURE, builtin_totem_picture_data, &builtin_totem_picture_size},
    {BUILTIN_RANDOM_PICTURE, builtin_random_picture_data, &builtin_random_picture_size},
    {BUILTIN_FLESH_PICTURE, builtin_flesh_picture_data, &builtin_flesh_picture_size},
    {BUILTIN_METAL_PICTURE, builtin_metal_picture_data, &builtin_metal_picture_size},
    {BUILTIN_EMBER_PICTURE, builtin_ember_picture_data, &builtin_ember_picture_size},
    {"textures/awards/bronze.png", builtin_award_bronze_data, &builtin_award_bronze_size},
    {"textures/awards/steel.png", builtin_award_steel_data, &builtin_award_steel_size},
    {"textures/awards/gold.png", builtin_award_gold_data, &builtin_award_gold_size},
    {"textures/awards/enamel.png", builtin_award_enamel_data, &builtin_award_enamel_size},
    {"textures/awards/blank.png", builtin_award_blank_data, &builtin_award_blank_size},
    {"textures/awards/platinum.png", builtin_award_platinum_data, &builtin_award_platinum_size},
    {"textures/awards/packed_arena.png", builtin_award_packed_arena_data, &builtin_award_packed_arena_size},
    {"textures/awards/first_contact.png", builtin_award_first_contact_data, &builtin_award_first_contact_size},
    {"textures/awards/four_pads.png", builtin_award_four_pads_data, &builtin_award_four_pads_size},
    {"textures/awards/world_tour.png", builtin_award_world_tour_data, &builtin_award_world_tour_size},
};

/* Every model the program carries, by its pack path. */
static const struct {
    const char *path;
    const uint8_t *data;
    const size_t *size;
} k_models[] = {
    {BUILTIN_MARK_MODEL, builtin_mark_model_data, &builtin_mark_model_size},
    {"models/award_plate.glb", builtin_award_plate_data, &builtin_award_plate_size},
    {"models/award_crest.glb", builtin_award_crest_data, &builtin_award_crest_size},
    {"models/award_coin.glb", builtin_award_coin_data, &builtin_award_coin_size},
};

int Builtin_ModelLoad(const MoTechVfs *vfs, const char *path, Pack_Model *out)
{
    for (size_t i = 0; vfs && path && i < sizeof k_models / sizeof k_models[0]; ++i) {
        if (strcmp(path, k_models[i].path) == 0 && !motech_vfs_exists(vfs, path))
            return Pack_ModelLoadBytes(k_models[i].data, *k_models[i].size, path, out);
    }
    return Pack_ModelLoadPath(vfs, path, out);
}

bool Builtin_HasImage(const char *path)
{
    for (size_t i = 0; path && i < sizeof k_pictures / sizeof k_pictures[0]; ++i) {
        if (strcmp(path, k_pictures[i].path) == 0)
            return true;
    }
    return false;
}

int Builtin_ImageLoad(MoTechVfs *vfs, const char *path, Pack_Image *out)
{
    for (size_t i = 0; path && out && i < sizeof k_pictures / sizeof k_pictures[0]; ++i) {
        if (strcmp(path, k_pictures[i].path) != 0)
            continue;
        if (!vfs || !motech_vfs_exists(vfs, path))
            return Pack_PngDecode(k_pictures[i].data, *k_pictures[i].size, out);
    }
    return Pack_ImageLoad(vfs, path, out);
}

const void *Builtin_Awards(const char *game, size_t *size)
{
    const bool port = strcmp(game, "monkeywars") == 0;
    *size = port ? builtin_award_monkeywars_size : builtin_award_ragewars_size;
    return port ? builtin_award_monkeywars_data : builtin_award_ragewars_data;
}

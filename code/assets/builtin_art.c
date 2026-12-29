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

/* Every picture the program carries, by its pack path. */
static const struct {
    const char *path;
    const uint8_t *data;
    const size_t *size;
} k_pictures[] = {
    {BUILTIN_MARK_PICTURE, builtin_mark_picture_data, &builtin_mark_picture_size},
    {BUILTIN_TOTEM_PICTURE, builtin_totem_picture_data, &builtin_totem_picture_size},
    {BUILTIN_FLESH_PICTURE, builtin_flesh_picture_data, &builtin_flesh_picture_size},
    {BUILTIN_METAL_PICTURE, builtin_metal_picture_data, &builtin_metal_picture_size},
    {BUILTIN_EMBER_PICTURE, builtin_ember_picture_data, &builtin_ember_picture_size},
};

int Builtin_ModelLoad(const MoTechVfs *vfs, const char *path, Pack_Model *out)
{
    if (vfs && path && strcmp(path, BUILTIN_MARK_MODEL) == 0 && !motech_vfs_exists(vfs, path)) {
        return Pack_ModelLoadBytes(builtin_mark_model_data, builtin_mark_model_size, path, out);
    }
    return Pack_ModelLoadPath(vfs, path, out);
}

int Builtin_ImageLoad(MoTechVfs *vfs, const char *path, Pack_Image *out)
{
    for (size_t i = 0; path && out && i < sizeof k_pictures / sizeof k_pictures[0]; ++i) {
        if (strcmp(path, k_pictures[i].path) == 0 && (!vfs || !motech_vfs_exists(vfs, path)))
            return Pack_PngDecode(k_pictures[i].data, *k_pictures[i].size, out);
    }
    return Pack_ImageLoad(vfs, path, out);
}

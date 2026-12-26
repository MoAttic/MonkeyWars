/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The art in the program of builtin_art.h. The build makes the two arrays from the files of code/assets/ui. */
#include "assets/builtin_art.h"

#include <string.h>

#include "assets/pack_texture.h"

extern const uint8_t builtin_mark_model_data[];
extern const size_t builtin_mark_model_size;
extern const uint8_t builtin_mark_picture_data[];
extern const size_t builtin_mark_picture_size;

int Builtin_ModelLoad(const MoTechVfs *vfs, const char *path, Pack_Model *out)
{
    if (vfs && path && strcmp(path, BUILTIN_MARK_MODEL) == 0 && !motech_vfs_exists(vfs, path)) {
        return Pack_ModelLoadBytes(builtin_mark_model_data, builtin_mark_model_size, path, out);
    }
    return Pack_ModelLoadPath(vfs, path, out);
}

int Builtin_ImageLoad(MoTechVfs *vfs, const char *path, Pack_Image *out)
{
    if (vfs && path && out && strcmp(path, BUILTIN_MARK_PICTURE) == 0 && !motech_vfs_exists(vfs, path)) {
        return Pack_PngDecode(builtin_mark_picture_data, builtin_mark_picture_size, out);
    }
    return Pack_ImageLoad(vfs, path, out);
}

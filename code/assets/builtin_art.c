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
extern const uint8_t builtin_pak_band_data[];
extern const size_t builtin_pak_band_size;
extern const uint8_t builtin_pak_frame_data[];
extern const size_t builtin_pak_frame_size;
extern const uint8_t builtin_pak_scan_data[];
extern const size_t builtin_pak_scan_size;
extern const uint8_t builtin_pak_halo_data[];
extern const size_t builtin_pak_halo_size;
extern const uint8_t builtin_pak_button_a_data[];
extern const size_t builtin_pak_button_a_size;
extern const uint8_t builtin_pak_icon_pak_data[];
extern const size_t builtin_pak_icon_pak_size;
extern const uint8_t builtin_pak_icon_load_data[];
extern const size_t builtin_pak_icon_load_size;
extern const uint8_t builtin_pak_icon_create_data[];
extern const size_t builtin_pak_icon_create_size;
extern const uint8_t builtin_pak_icon_copy_data[];
extern const size_t builtin_pak_icon_copy_size;
extern const uint8_t builtin_pak_icon_delete_data[];
extern const size_t builtin_pak_icon_delete_size;
extern const uint8_t builtin_pak_icon_check_data[];
extern const size_t builtin_pak_icon_check_size;
extern const uint8_t builtin_pak_arrow_up_data[];
extern const size_t builtin_pak_arrow_up_size;
extern const uint8_t builtin_pak_arrow_down_data[];
extern const size_t builtin_pak_arrow_down_size;
extern const uint8_t builtin_pak_arrow_left_data[];
extern const size_t builtin_pak_arrow_left_size;
extern const uint8_t builtin_pak_arrow_right_data[];
extern const size_t builtin_pak_arrow_right_size;

/* Every picture the program carries, by its pack path. */
static const struct {
    const char *path;
    const uint8_t *data;
    const size_t *size;
} k_pictures[] = {
    {BUILTIN_MARK_PICTURE, builtin_mark_picture_data, &builtin_mark_picture_size},
    {BUILTIN_TOTEM_PICTURE, builtin_totem_picture_data, &builtin_totem_picture_size},
    {"textures/ui/pak_band.png", builtin_pak_band_data, &builtin_pak_band_size},
    {"textures/ui/pak_frame.png", builtin_pak_frame_data, &builtin_pak_frame_size},
    {"textures/ui/pak_scan.png", builtin_pak_scan_data, &builtin_pak_scan_size},
    {"textures/ui/pak_halo.png", builtin_pak_halo_data, &builtin_pak_halo_size},
    {"textures/ui/pak_button_a.png", builtin_pak_button_a_data, &builtin_pak_button_a_size},
    {"textures/ui/pak_icon_pak.png", builtin_pak_icon_pak_data, &builtin_pak_icon_pak_size},
    {"textures/ui/pak_icon_load.png", builtin_pak_icon_load_data, &builtin_pak_icon_load_size},
    {"textures/ui/pak_icon_create.png", builtin_pak_icon_create_data, &builtin_pak_icon_create_size},
    {"textures/ui/pak_icon_copy.png", builtin_pak_icon_copy_data, &builtin_pak_icon_copy_size},
    {"textures/ui/pak_icon_delete.png", builtin_pak_icon_delete_data, &builtin_pak_icon_delete_size},
    {"textures/ui/pak_icon_check.png", builtin_pak_icon_check_data, &builtin_pak_icon_check_size},
    {"textures/ui/pak_arrow_up.png", builtin_pak_arrow_up_data, &builtin_pak_arrow_up_size},
    {"textures/ui/pak_arrow_down.png", builtin_pak_arrow_down_data, &builtin_pak_arrow_down_size},
    {"textures/ui/pak_arrow_left.png", builtin_pak_arrow_left_data, &builtin_pak_arrow_left_size},
    {"textures/ui/pak_arrow_right.png", builtin_pak_arrow_right_data, &builtin_pak_arrow_right_size},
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

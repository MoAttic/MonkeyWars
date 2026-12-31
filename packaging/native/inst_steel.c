/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The steel cap pack export of inst_steel.h. */
#include "packaging/native/inst_steel.h"

#include "packaging/native/inst_embedded.h"

extern const uint8_t inst_steel_atlas_json_data[];
extern const size_t inst_steel_atlas_json_size;
extern const uint8_t inst_steel_metrics_json_data[];
extern const size_t inst_steel_metrics_json_size;
extern const uint8_t inst_steel_atlas_png_data[];
extern const size_t inst_steel_atlas_png_size;
extern const uint8_t inst_steel_font_data[];
extern const size_t inst_steel_font_size;
extern const uint8_t inst_steel_cap_left_data[];
extern const size_t inst_steel_cap_left_size;
extern const uint8_t inst_steel_cap_middle_data[];
extern const size_t inst_steel_cap_middle_size;
extern const uint8_t inst_steel_cap_right_data[];
extern const size_t inst_steel_cap_right_size;
extern const uint8_t inst_steel_pill_red_left_data[];
extern const size_t inst_steel_pill_red_left_size;
extern const uint8_t inst_steel_pill_red_middle_data[];
extern const size_t inst_steel_pill_red_middle_size;
extern const uint8_t inst_steel_pill_red_right_data[];
extern const size_t inst_steel_pill_red_right_size;
extern const uint8_t inst_steel_pill_black_left_data[];
extern const size_t inst_steel_pill_black_left_size;
extern const uint8_t inst_steel_pill_black_middle_data[];
extern const size_t inst_steel_pill_black_middle_size;
extern const uint8_t inst_steel_pill_black_right_data[];
extern const size_t inst_steel_pill_black_right_size;

int inst_steel_export(const char *stage, InstWriteFile write)
{
    static const InstEmbeddedFile files[INST_STEEL_FILES] = {
        {INST_STEEL_DATA_DIR "/atlas.json", inst_steel_atlas_json_data, &inst_steel_atlas_json_size},
        {INST_STEEL_DATA_DIR "/cap-metrics.json", inst_steel_metrics_json_data, &inst_steel_metrics_json_size},
        {INST_STEEL_DIR "/atlas.png", inst_steel_atlas_png_data, &inst_steel_atlas_png_size},
        {INST_STEEL_DIR "/font.png", inst_steel_font_data, &inst_steel_font_size},
        {INST_STEEL_DIR "/cap-left.png", inst_steel_cap_left_data, &inst_steel_cap_left_size},
        {INST_STEEL_DIR "/cap-middle.png", inst_steel_cap_middle_data, &inst_steel_cap_middle_size},
        {INST_STEEL_DIR "/cap-right.png", inst_steel_cap_right_data, &inst_steel_cap_right_size},
        {INST_STEEL_DIR "/pill-red-left.png", inst_steel_pill_red_left_data, &inst_steel_pill_red_left_size},
        {INST_STEEL_DIR "/pill-red-middle.png", inst_steel_pill_red_middle_data, &inst_steel_pill_red_middle_size},
        {INST_STEEL_DIR "/pill-red-right.png", inst_steel_pill_red_right_data, &inst_steel_pill_red_right_size},
        {INST_STEEL_DIR "/pill-black-left.png", inst_steel_pill_black_left_data, &inst_steel_pill_black_left_size},
        {INST_STEEL_DIR "/pill-black-middle.png", inst_steel_pill_black_middle_data, &inst_steel_pill_black_middle_size},
        {INST_STEEL_DIR "/pill-black-right.png", inst_steel_pill_black_right_data, &inst_steel_pill_black_right_size},
    };
    return inst_embedded_export(stage, files, INST_STEEL_FILES, write);
}

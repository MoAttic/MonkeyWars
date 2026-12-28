/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The menu cursor export of inst_cursor.h. */
#include "packaging/native/inst_cursor.h"

#include "packaging/native/inst_embedded.h"

extern const uint8_t inst_cursor_normal_data[];
extern const size_t inst_cursor_normal_size;
extern const uint8_t inst_cursor_hover_data[];
extern const size_t inst_cursor_hover_size;
extern const uint8_t inst_cursor_tekbow_normal_data[];
extern const size_t inst_cursor_tekbow_normal_size;
extern const uint8_t inst_cursor_tekbow_hover_data[];
extern const size_t inst_cursor_tekbow_hover_size;

int inst_cursor_export(const char *stage, InstWriteFile write)
{
    static const InstEmbeddedFile files[INST_CURSOR_FILES] = {
        {INST_IMAGES_UI_DIR "/cursor.png", inst_cursor_normal_data, &inst_cursor_normal_size},
        {INST_IMAGES_UI_DIR "/cursor_hover.png", inst_cursor_hover_data, &inst_cursor_hover_size},
        {INST_IMAGES_UI_DIR "/cursor_tekbow.png", inst_cursor_tekbow_normal_data, &inst_cursor_tekbow_normal_size},
        {INST_IMAGES_UI_DIR "/cursor_tekbow_hover.png", inst_cursor_tekbow_hover_data, &inst_cursor_tekbow_hover_size},
    };
    return inst_embedded_export(stage, files, INST_CURSOR_FILES, write);
}

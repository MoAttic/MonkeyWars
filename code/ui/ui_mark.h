/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The mark of a stage on a map of the Trials, in flat steps as large as those of the archive's own pictures, so it reads
 *         on a television. The chosen stage stands between four thick gold brackets with a gold ring, the
 *         one under the pointer has a white ring and a finished one a solid center. A portrait keeps its picture and takes the
 *         ring as its frame, and one with more in its ring takes the brackets alone. The frame of a row that opens a web page is
 *         drawn here too, in the colour of its words.
 */
#ifndef UI_MARK_H
#define UI_MARK_H

#include <stdbool.h>
#include <stdint.h>

#include "motech/render.h"
#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** What a mark shows beside what its node says. */
typedef struct UI_MarkState {
    bool focused; /* the stage is the chosen one */
    bool hovered; /* the pointer is on it */
    float glow;   /* the brightness of the gold of the chosen stage, 0 to 1 */
    uint32_t words; /* the colour of the words of a link row, 0xRRGGBB */
} UI_MarkState;

/** How far the brackets stand out past a stage across and down, in cells. */
#define UI_MARK_REACH_X 3.4f
#define UI_MARK_REACH_Y 2.6f

/**
 * Draws a mark. A stage that is not chosen, not under the pointer and not finished shows none. A link row always shows its own.
 * @param r The renderer.
 * @param box The solved MWUI_MARK node, whose box is the one of its stage.
 * @param state What it shows.
 * @return MOTECH_OK or the refusal of a draw.
 */
int UI_MarkDraw(const MoTechRendererApi *r, const MwuiBox *box, UI_MarkState state);

#ifdef __cplusplus
}
#endif

#endif

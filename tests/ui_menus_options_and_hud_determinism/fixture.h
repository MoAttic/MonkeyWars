/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The renderer and asset stubs of the determinism tests: a renderer table that folds every
 * call into a digest in the order it came, and an asset set of borrowed pictures whose pixels name
 * them.
 */
#ifndef UI_DET_FIXTURE_H
#define UI_DET_FIXTURE_H

#include "det.h"

#include "motech/render.h"
#include "ui/mwui_menu.h"
#include "ui/tests/ui_test_pack.h"
#include "ui/ui_assets.h"

/** What the renderer was asked for since the last reset. */
typedef struct Capture {
    Hash hash;
    int draws;
    int clips;     /* set_viewport calls that cut the target */
    int broken;    /* draws with a rectangle that is not finite */
    int mark_at;   /* the draw count at which mark is taken, 0 for none */
    uint64_t mark; /* the digest as it stood after mark_at draws */
} Capture;

extern Capture g_capture;

/** Starts a new digest. */
void capture_reset(void);

/** The renderer table over g_capture. */
MoTechRendererApi capture_api(void);

/** Loads the steel cap pack and builds the assets, with a picture "portrait". */
UI_Assets *fixture_assets(void);

/** Adds a picture for every image key of a tree that the assets do not hold yet. */
void fixture_add_images(UI_Assets *assets, const MwuiNode *root);

/** Folds every field of a solved tree into a digest. */
void hash_boxes(Hash *h, const MwuiBox *boxes, int count);

/** Folds every field of a node tree, texts by their characters. */
void hash_tree(Hash *h, const MwuiNode *node);

#endif

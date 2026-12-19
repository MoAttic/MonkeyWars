/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_LIST_H
#define N64C_NATIVE_LIST_H

#include "gfx/n64c_dl_tags.h"
#include "native_item_place.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The native walker of a frame's display list: it reads the list n64c_dl_translate returns (pairs of pointer wide words,
 * calls into other lists as G_DL pairs) in the order the RSP would run it, and keeps only what the game wrote for the
 * native renderer, the tagged draws of n64c_dl_tags.h, in that order. It has no Fast3D in it. Guest GBI it passes is
 * counted and not drawn: that count is how much of the picture the native renderer does not draw yet.
 * A list is read as the translator wrote it, ending at its G_ENDDL, so a caller hands it the root it got back.
 * Nothing here has a fixed count: the items and the call stack grow as the list needs. */

typedef enum {
    N64C_LIST_DRAW = 1, /* a native mesh or quad draw held by id (n64c_native_render_submit_draw) */
    N64C_LIST_FILL = 2, /* a colour fill: a colour tag and the rectangle tag after it, in whole pixels of the colour image */
    N64C_LIST_TEXRECT = 3, /* a textured rectangle packet of four tags */
    N64C_LIST_DEPTH_CLEAR = 4 /* the game filled the depth image (G_SETCIMG on the depth image, then G_FILLRECT): the draws
                               * after it test against a cleared depth buffer, and the colour is kept */
} N64cListKind;

typedef struct {
    N64cListKind kind;
    uint64_t draw;        /* N64C_LIST_DRAW: the stored draw's id */
    uint8_t r, g, b, a;   /* N64C_LIST_FILL */
    int32_t left, top, right, bottom; /* N64C_LIST_FILL, whole pixels */
    N64cDlTexRect rect;   /* N64C_LIST_TEXRECT */
    N64cListPlace place;  /* the HUD, border, panel and zoom spans the item was written inside (native_item_place.h) */
} N64cListItem;

typedef struct {
    N64cListItem *items;
    size_t count;
    size_t capacity;
    size_t foreign;   /* guest GBI commands passed over: drawn by the interpreter and not by the native renderer */
    size_t tags;      /* tag commands read, whole packets counted once */
    size_t malformed; /* tags that did not make a whole item: a rectangle with no colour before it, a part out of order */
} N64cList;

/* Appends the items of the list at root to out, which starts zeroed. False when memory ran out (out then holds what was
 * read). Call n64c_native_list_free when done. */
bool n64c_native_list_walk(const uintptr_t *root, N64cList *out);
void n64c_native_list_free(N64cList *list);

#ifdef __cplusplus
}
#endif

#endif

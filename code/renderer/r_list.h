/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_LIST_H
#define R_LIST_H

#include "renderer/r_tags.h"
#include "r_item_place.h"
#include "r_marks.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The native walker of a frame's display list: it reads the list R_Translate returns (pairs of pointer wide words,
 * calls into other lists as G_DL pairs) in the order the RSP would run it, and keeps only what the game wrote for the
 * native renderer, the tagged draws of r_tags.h, in that order. It has no Fast3D in it. Guest GBI it passes is
 * counted and not drawn: that count is how much of the picture the native renderer does not draw yet.
 * A list is read as the translator wrote it, ending at its G_ENDDL, so a caller hands it the root it got back.
 * Nothing here has a fixed count: the items and the call stack grow as the list needs. */

typedef enum {
    R_LIST_DRAW = 1, /* a native mesh or quad draw held by id (R_RenderSubmitDraw) */
    R_LIST_FILL = 2, /* a colour fill: a colour tag and the rectangle tag after it, in whole pixels of the colour image */
    R_LIST_TEXRECT = 3, /* a textured rectangle packet of four tags */
    R_LIST_DEPTH_CLEAR = 4 /* the game filled the depth image (G_SETCIMG on the depth image, then G_FILLRECT): the draws
                               * after it test against a cleared depth buffer, and the colour is kept */
} R_ListKind;

typedef struct {
    R_ListKind kind;
    uint64_t draw;        /* R_LIST_DRAW: the stored draw's id */
    uint8_t r, g, b, a;   /* R_LIST_FILL */
    int32_t left, top, right, bottom; /* R_LIST_FILL, whole pixels */
    R_TagTexRect rect;   /* R_LIST_TEXRECT */
    R_ListPlace place;  /* the HUD, border, panel and zoom spans the item was written inside (r_item_place.h) */
} R_ListItem;

typedef struct {
    R_ListItem *items;
    size_t count;
    size_t capacity;
    size_t foreign;   /* guest GBI commands passed over: drawn by the interpreter and not by the native renderer */
    size_t tags;      /* tag commands read, whole packets counted once */
    size_t malformed; /* tags that did not make a whole item: a rectangle with no colour before it, a part out of order */
} R_List;

static inline void R_ListSpan(R_ListPlace *p, uint64_t payload, uint32_t data) {
    if (payload >= R_MARK_PANEL_BEGIN_BASE && payload < R_MARK_PANEL_BEGIN_BASE + R_MARK_PANEL_SLOTS) {
        p->panel_slot = (int16_t)(payload - R_MARK_PANEL_BEGIN_BASE);
        if (data) { /* the game's own tag names the view's span: left and right in quarter pixels, 12 bits each */
            p->panel_known = true;
            p->panel_left = (float)(data & 0xfffu) / 4.0f;
            p->panel_right = (float)(data >> 12u & 0xfffu) / 4.0f;
        }
        return;
    }
    switch (payload) {
    case R_MARK_HUD_LEFT_BEGIN:
    case R_MARK_HUD_PANEL_LEFT_BEGIN:
        p->hud_anchor = R_PLACE_LEFT;
        p->hud_panel = payload == R_MARK_HUD_PANEL_LEFT_BEGIN;
        break;
    case R_MARK_HUD_RIGHT_BEGIN:
    case R_MARK_HUD_PANEL_RIGHT_BEGIN:
        p->hud_anchor = R_PLACE_RIGHT;
        p->hud_panel = payload == R_MARK_HUD_PANEL_RIGHT_BEGIN;
        break;
    case R_MARK_HUD_TOP_BEGIN:
        p->hud_anchor = R_PLACE_TOP;
        p->hud_panel = false;
        break;
    case R_MARK_HUD_BOTTOM_BEGIN:
        p->hud_anchor = R_PLACE_BOTTOM;
        p->hud_panel = false;
        break;
    case R_MARK_HUD_END:
        p->hud_anchor = R_PLACE_NONE;
        p->hud_panel = false;
        break;
    case R_MARK_BORDER_LEFT_BEGIN: p->border = R_PLACE_LEFT; break;
    case R_MARK_BORDER_RIGHT_BEGIN: p->border = R_PLACE_RIGHT; break;
    case R_MARK_BORDER_TOP_BEGIN: p->border = R_PLACE_TOP; break;
    case R_MARK_BORDER_BOTTOM_BEGIN: p->border = R_PLACE_BOTTOM; break;
    case R_MARK_BORDER_END: p->border = R_PLACE_NONE; break;
    case R_MARK_PANEL_END:
        p->panel_slot = -1;
        p->panel_known = false;
        p->panel_left = p->panel_right = 0.0f;
        break;
    case R_MARK_BACKDROP_BEGIN:
        p->backdrop = true;
        p->backdrop_top = (float)(data & 0xfffu);
        p->backdrop_bottom = (float)(data >> 12u & 0xfffu);
        break;
    case R_MARK_BACKDROP_END:
        p->backdrop = false;
        p->backdrop_top = p->backdrop_bottom = 0.0f;
        break;
    case R_MARK_FULL_WIDE_BEGIN: p->full_wide = true; break;
    case R_MARK_FULL_WIDE_END: p->full_wide = false; break;
    case R_MARK_MENU_ZOOM_BEGIN:
        p->menu_zoom = true;
        p->zoom = (float)data / 65536.0f; /* 16.16 fixed point, 0 when the section names none */
        break;
    case R_MARK_MENU_ZOOM_END:
        p->menu_zoom = false;
        p->zoom = 0.0f;
        break;
    default: break;
    }
}

/* Appends the items of the list at root to out, which starts zeroed. False when memory ran out (out then holds what was
 * read). Call R_ListFree when done. */
bool R_ListWalk(const uintptr_t *root, R_List *out);
void R_ListFree(R_List *list);

#ifdef __cplusplus
}
#endif

#endif

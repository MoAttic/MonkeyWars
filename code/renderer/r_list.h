/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_LIST_H
#define R_LIST_H

#include "renderer/r_texrect.h"
#include "r_item_place.h"
#include "r_marks.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Native items are stored in submission order. */

typedef enum {
    R_LIST_DRAW = 1, /* a native mesh or quad draw held by id (R_RenderSubmitDraw) */
    R_LIST_FILL = 2, /* a colour fill in whole pixels */
    R_LIST_TEXRECT = 3, /* a textured rectangle */
    R_LIST_DEPTH_CLEAR = 4
} R_ListKind;

typedef struct {
    R_ListKind kind;
    uint64_t draw;        /* R_LIST_DRAW: the stored draw's id */
    uint8_t r, g, b, a;   /* R_LIST_FILL */
    int32_t left, top, right, bottom; /* R_LIST_FILL, whole pixels */
    R_TexRect rect;   /* R_LIST_TEXRECT */
    R_ListPlace place;  /* the HUD, border, panel and zoom spans the item was written inside (r_item_place.h) */
} R_ListItem;

typedef struct {
    R_ListItem *items;
    size_t count;
    size_t capacity;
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
    case R_MARK_PREVIEW_BEGIN:
        p->preview = true;
        break;
    case R_MARK_PREVIEW_END:
        p->preview = false;
        break;
    default: break;
    }
}

void R_ListAppend(R_List *list, R_ListItem item);
void R_ListFree(R_List *list);

#ifdef __cplusplus
}
#endif

#endif

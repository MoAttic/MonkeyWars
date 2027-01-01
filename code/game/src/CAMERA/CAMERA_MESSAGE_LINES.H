/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The one way the camera sources put a text on screen: a message node per line, recycled from the owner's list. */
#ifndef CAMERA_MESSAGE_LINES_H
#define CAMERA_MESSAGE_LINES_H

#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/S1.H"
#include "COMMON/SCREEN_SUBSTITUTION.H"
#include "SYSTEM/LIST.H"
#include "TYPES.H"

extern char g_screenMessageSubstitutionSource[];
extern s32 g_hudReferenceViewportWidth;

/* Moves the owner's oldest message node, cleared, to the end of the camera's list. Returns null when none is left. */
static inline CCameraText *camera_recycle_message(struct ScreenMessageOwner *owner, GameplayCamera *pool) {
    CCameraText *oldest = (CCameraText *)(owner->activeMessages.head);
    if (oldest != 0) {
        Gsky_ClearScreenMessage(oldest);
        List_RemoveIntrusive(&owner->activeMessages, oldest);
        List_AppendIntrusive(&pool->objects, oldest);
    }
    return oldest;
}

/* What every message of one post shares. */
typedef struct CameraMessageStyle {
    s32 kind;
    f32 size;
    intptr_t target;
} CameraMessageStyle;

/* Sets a recycled node up as a message that starts hidden, centred 80 pixels above the bottom of the screen. */
static inline void camera_setup_message(CCameraText *message, u8 *line, const CameraMessageStyle *style) {
    const s32 centre = g_hudReferenceViewportWidth / 2;
    const s32 height = g_hudReferenceViewportHeight;
    message->kind = style->kind;
    message->text = line;
    message->m_nAlpha = 0;
    message->alpha = 1.0f;
    message->m_DisplayTime = style->size * 15.0f;
    message->target = style->target;
    message->pad20 = 0;
    message->m_ModeTime = 0;
    message->pad2C = 0;
    message->m_XScale = 1.0f;
    message->m_YScale = 1.0f;
    message->x = (f32)centre;
    message->y = (f32)(height - 80);
}

/* Posts a text, or its substitution, one message per non-empty line. Every newline ends a line, so a blank or leading
 * line never joins the text that follows it. Returns the last message node. */
static inline CCameraText *camera_post_lines(struct ScreenMessageOwner *owner, GameplayCamera *pool, u8 *text,
                                             const CameraMessageStyle *style) {
    CCameraText *message = 0;
    if (pool == 0) {
        return message;
    }
    if (ScreenMessage_UsesSubstitution(text, (const ScreenMessageSubstitutionSource *)(const void *)g_screenMessageSubstitutionSource)) {
        text = (u8 *)(g_screenMessageSubstitutionReplacement);
    }
    u8 *line = text;
    for (u8 *p = text;; p++) {
        if (*p != '\n' && *p != 0) {
            continue;
        }
        if (line != p) {
            message = camera_recycle_message(owner, pool);
            if (message != 0) {
                camera_setup_message(message, line, style);
            }
        }
        if (*p == 0) {
            break;
        }
        line = p + 1;
    }
    return message;
}

#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_QUEUE_H
#define R_QUEUE_H
/* The native submission queue. The game submits what the native renderer draws (a colour fill, a stored draw, a textured
 * rectangle, a placement span, the held weapon's bounds) straight to the host, as the renderer's own calls, and writes
 * nothing for them into its display list. The game opens each frame's list with R_QueueBegin, naming the host
 * address of its root, and each later submission names its place: at is the host address of the next command slot the
 * game would write (its display list cursor). While the game still builds guest lists for the rest of the picture, the
 * task's translation takes the items of its root (R_QueueTake) and puts each in front of the command at its
 * address, so it draws in order with the draws around it. A frame built ahead of the one being drawn keeps its own items.
 *
 * Nothing here has a fixed count. Thread safe. */
#include "r_list.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Ordered UI draws belong to the frame and have no command address. */
void R_QueueUIAnchor(uint8_t edge, bool panel);
void R_QueueUI(uint64_t draw);
bool R_QueueAppendUI(const void *root, R_List *scene);

/* Opens a frame's list at root. Items of an earlier frame of the same root that no translation took are dropped, and the
 * submissions that follow belong to root. */
void R_QueueBegin(const void *root);
/* A colour fill in whole pixels of the RDP's native screen. Edges past R_TAG_FILL_MAX are cut to it. */
void R_QueueFill(const void *at, uint32_t r, uint32_t g, uint32_t b, uint32_t a, uint32_t left, uint32_t top,
                            uint32_t right, uint32_t bottom);
/* A draw the renderer holds by id (R_RenderSubmitDraw and its kin). Id 0 is no draw and is dropped. */
void R_QueueDraw(const void *at, uint64_t id);
/* A textured rectangle, as the four packed parts of R_TagTexrectPack. */
void R_QueueTexrect(const void *at, const uint64_t part[4]);
/* A textured rectangle, as the w0, w1 pairs UI_ImagePacket writes. */
void R_QueueTexrectWords(const void *at, const uint32_t words[8]);
/* A placement span (R_TagSpanW0 and R_TagSpanW1 of the kind and its data). */
void R_QueueSpan(const void *at, uint32_t kind, uint32_t data);
/* The start (begin true) or the end of the held weapon's draws. */
void R_QueueWeapon(const void *at, bool begin);
/* A clear of the depth buffer: the draws after it test against cleared depth and the colour is kept (the first person
 * weapon after the world, a split screen panel after the one before it). It reaches the list walker as a host marker of
 * R_QUEUE_DEPTH_CLEAR_MARK, a payload no placement span uses. */
enum { R_QUEUE_DEPTH_CLEAR_MARK = 31 };
void R_QueueDepthClear(const void *at);
/* The presentation surface and low 16 bits of the simulation tick the game builds the open frame on. The latest one wins. */
void R_QueueFrameTarget(uint32_t surface, uint32_t tick16);

/* Hands every item queued for root to emit, in submission order, with its byte offset from root and the two marker words
 * the translation inserts there, and forgets them. Returns the count emitted. */
size_t R_QueueTake(const void *root, void (*emit)(void *user, size_t offset, uintptr_t w0, uintptr_t w1),
                              void *user);
/* The presentation surface and build tick submitted for root since the last take of it. False when none was. */
bool R_QueueTakeFrameTarget(const void *root, uint32_t *surface, uint32_t *tick16);
/* Items queued for every root and not yet taken. */
size_t R_QueuePending(void);
/* Submissions dropped because no frame was open or they lay before its root. */
size_t R_QueueDropped(void);
/* Drops everything queued and closes the open frame (a run's end, and between unit tests). */
void R_QueueReset(void);

#ifdef __cplusplus
}
#endif
#endif

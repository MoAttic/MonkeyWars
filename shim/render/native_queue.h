/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_QUEUE_H
#define N64C_NATIVE_QUEUE_H
/* The native submission queue. The game submits what the native renderer draws (a colour fill, a stored draw, a textured
 * rectangle, a placement span, the held weapon's bounds) straight to the host, as the renderer's own calls, and writes
 * nothing for them into its display list. The game opens each frame's list with native_queue_begin, naming the host
 * address of its root, and each later submission names its place: at is the host address of the next command slot the
 * game would write (its display list cursor). While the game still builds guest lists for the rest of the picture, the
 * task's translation takes the items of its root (native_queue_take) and puts each in front of the command at its
 * address, so it draws in order with the draws around it. A frame built ahead of the one being drawn keeps its own items.
 *
 * Nothing here has a fixed count. Thread safe. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Opens a frame's list at root. Items of an earlier frame of the same root that no translation took are dropped, and the
 * submissions that follow belong to root. */
void native_queue_begin(const void *root);
/* A colour fill in whole pixels of the RDP's native screen. Edges past N64C_DL_FILL_MAX are cut to it. */
void native_queue_fill(const void *at, uint32_t r, uint32_t g, uint32_t b, uint32_t a, uint32_t left, uint32_t top,
                            uint32_t right, uint32_t bottom);
/* A draw the renderer holds by id (n64c_native_render_submit_draw and its kin). Id 0 is no draw and is dropped. */
void native_queue_draw(const void *at, uint64_t id);
/* A textured rectangle, as the four packed parts of n64c_dl_texrect_pack. */
void native_queue_texrect(const void *at, const uint64_t part[4]);
/* A textured rectangle, as the w0, w1 pairs n64c_native_ui_image_packet writes. */
void native_queue_texrect_words(const void *at, const uint32_t words[8]);
/* A placement span (n64c_dl_span_w0 and n64c_dl_span_w1 of the kind and its data). */
void native_queue_span(const void *at, uint32_t kind, uint32_t data);
/* The start (begin true) or the end of the held weapon's draws. */
void native_queue_weapon(const void *at, bool begin);
/* A clear of the depth buffer: the draws after it test against cleared depth and the colour is kept (the first person
 * weapon after the world, a split screen panel after the one before it). It reaches the list walker as a host marker of
 * NATIVE_QUEUE_DEPTH_CLEAR_MARK, a payload no placement span uses. */
enum { NATIVE_QUEUE_DEPTH_CLEAR_MARK = 31 };
void native_queue_depth_clear(const void *at);
/* The low 16 bits of the simulation tick the game builds the open frame on. The latest one wins. */
void native_queue_build_tick(uint32_t tick16);

/* Hands every item queued for root to emit, in submission order, with its byte offset from root and the two marker words
 * the translation inserts there, and forgets them. Returns the count emitted. */
size_t native_queue_take(const void *root, void (*emit)(void *user, size_t offset, uintptr_t w0, uintptr_t w1),
                              void *user);
/* The build tick submitted for root since the last take of it. False when none was. */
bool native_queue_take_build_tick(const void *root, uint32_t *tick16);
/* Items queued for every root and not yet taken. */
size_t native_queue_pending(void);
/* Submissions dropped because no frame was open or they lay before its root. */
size_t native_queue_dropped(void);
/* Drops everything queued and closes the open frame (a run's end, and between unit tests). */
void native_queue_reset(void);

#ifdef __cplusplus
}
#endif
#endif

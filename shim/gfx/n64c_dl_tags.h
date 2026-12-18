/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Host tags the game writes into its own display list as a tagged no-op (gDPNoOpTag): the RSP skips the command and the
 * display list walker reads it. Only the Enhanced edition writes them, so the 1:1 edition's lists stay as the cartridge's. */
#ifndef N64C_DL_TAGS_H
#define N64C_DL_TAGS_H
#include <stdint.h>

#include <stdint.h>

/* The held weapon's commands lie between a begin tag and the next end tag, whatever address the list sits at. */
enum { N64C_DL_TAG_WEAPON_BEGIN = 0x4E575001, N64C_DL_TAG_WEAPON_END = 0x4E575002 };

/* A colour fill the renderer draws natively at its place in the list. Two no-op commands carry it, so the fill lives in
 * the list and a replay of the list draws it again. The first holds the colour (red, green, blue in word 0 and alpha in
 * the low byte of word 1), the second the rectangle in the RDP's native screen (left and top in word 0, right and
 * bottom in word 1, each 10 bits). The top 12 bits of word 1 name the command. */
enum { N64C_DL_FILL_COLOR_TAG = 0x4E6, N64C_DL_FILL_RECT_TAG = 0x4E7, N64C_DL_FILL_MAX = 1023 };

static inline uint32_t n64c_dl_fill_color_w0(uint32_t r, uint32_t g, uint32_t b) { return r << 16 | g << 8 | b; }
static inline uint32_t n64c_dl_fill_color_w1(uint32_t a) { return (uint32_t)N64C_DL_FILL_COLOR_TAG << 20 | (a & 0xff); }
static inline uint32_t n64c_dl_fill_rect_w0(uint32_t left, uint32_t top) { return left << 12 | top; }
static inline uint32_t n64c_dl_fill_rect_w1(uint32_t right, uint32_t bottom)
{
    return (uint32_t)N64C_DL_FILL_RECT_TAG << 20 | right << 10 | bottom;
}
static inline int n64c_dl_is_fill_color(uint32_t w1) { return (w1 >> 20) == N64C_DL_FILL_COLOR_TAG; }
static inline int n64c_dl_is_fill_rect(uint32_t w1) { return (w1 >> 20) == N64C_DL_FILL_RECT_TAG; }

/* A native mesh or quad draw the renderer holds by id (render/native_render.h). One no-op carries the id: its low 24 bits
 * in word 0 (the top byte of word 0 is the no-op opcode, zero) and the next 20 bits in the low bits of word 1, under the
 * command name in the top 12 bits. That is a 44 bit id, so ids do not run out in a session. The walker turns it into a
 * marker with both top bits set, so the list names the draw and a replay of the list draws it again at the same place. */
enum { N64C_DL_DRAW_TAG = 0x4E8, N64C_DL_DRAW_ID_BITS = 44 };
#define N64C_DL_DRAW_ID_MAX ((UINT64_C(1) << N64C_DL_DRAW_ID_BITS) - 1)
static inline uint32_t n64c_dl_draw_w0(uint64_t id) { return (uint32_t)(id & 0xFFFFFFu); }
static inline uint32_t n64c_dl_draw_w1(uint64_t id)
{
    return (uint32_t)N64C_DL_DRAW_TAG << 20 | (uint32_t)(id >> 24 & 0xFFFFFu);
}
static inline int n64c_dl_is_draw(uint32_t w1) { return (w1 >> 20) == N64C_DL_DRAW_TAG; }
static inline uint64_t n64c_dl_draw_id(uint32_t w0, uint32_t w1)
{
    return (uint64_t)(w1 & 0xFFFFFu) << 24 | (w0 & 0xFFFFFFu);
}

/* The walker turns each of the commands into a host marker (second word below) the renderer decodes. The top two
 * bits name which one: colour, rectangle, or both for a draw. Markers hold a pointer wide word, so this is for 64 bit
 * hosts, where the game writes the tags. */
#define N64C_DL_FILL_COLOR_BIT (UINT64_C(1) << 62)
#define N64C_DL_FILL_RECT_BIT (UINT64_C(1) << 63)
#define N64C_DL_DRAW_BITS (N64C_DL_FILL_COLOR_BIT | N64C_DL_FILL_RECT_BIT)
static inline uint64_t n64c_dl_draw_marker(uint32_t w0, uint32_t w1) { return N64C_DL_DRAW_BITS | n64c_dl_draw_id(w0, w1); }
static inline uint64_t n64c_dl_draw_marker_id(uint64_t marker) { return marker & N64C_DL_DRAW_ID_MAX; }
static inline uint64_t n64c_dl_fill_color_marker(uint32_t w0, uint32_t w1)
{
    return N64C_DL_FILL_COLOR_BIT | (uint64_t)(w0 & 0xffffff) << 8 | (w1 & 0xff);
}
static inline uint64_t n64c_dl_fill_rect_marker(uint32_t w0, uint32_t w1)
{
    return N64C_DL_FILL_RECT_BIT | (uint64_t)(w0 >> 12 & 0x3ff) << 30 | (uint64_t)(w0 & 0x3ff) << 20 |
           (uint64_t)(w1 >> 10 & 0x3ff) << 10 | (w1 & 0x3ff);
}

/* The first command of each list the game builds names the game tick that built it (the interpolation tick of
 * r_interp.h, low 16 bits). The list is translated on a later tick when the graphics work runs behind the game, and the
 * translator asks the tracker for the matrices of the tick that wrote the list, not of the tick it runs on. */
#define N64C_DL_TAG_BUILD_TICK_BASE 0x4E540000u
#define N64C_DL_TAG_BUILD_TICK_MASK 0xFFFF0000u
#define N64C_DL_TAG_BUILD_TICK(tick) (N64C_DL_TAG_BUILD_TICK_BASE | ((uint32_t)(tick) & 0xFFFFu))

#endif

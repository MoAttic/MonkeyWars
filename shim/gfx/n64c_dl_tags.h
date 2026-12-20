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

/* A textured rectangle the renderer draws natively at its place in the list, from a texture registered by content
 * (n64c_native_texture_register). Four no-op commands carry one packet, so the draw lives in the list and a replay of the
 * list draws it again. Each no-op holds 44 bits: the low 24 bits of word 0 and the low 20 bits of word 1. The top 12 bits
 * of word 1 name the part (N64C_DL_TEXRECT_TAG + part). The packet is the fields below in this order, packed low bit
 * first across the four parts. The rectangle is in the RDP's native screen in quarter pixels (10.2), the texture start in
 * texels with 5 fraction bits (s10.5) and the texture step per pixel with 10 fraction bits (s5.10), as a texture
 * rectangle of the RDP holds them. The colour is red, green, blue, alpha in the byte order of that name. */
enum {
    N64C_DL_TEXRECT_TAG = 0x4EC,
    N64C_DL_TEXRECT_PARTS = 4,
    N64C_DL_TEXRECT_FILTER_LINEAR = 1,
    N64C_DL_TEXRECT_ROLE_SHIFT = 1,
    N64C_DL_TEXRECT_ROLE_MASK = 7u << 1
};
static inline uint32_t n64c_dl_texrect_role(uint32_t flags)
{
    return (flags & N64C_DL_TEXRECT_ROLE_MASK) >> N64C_DL_TEXRECT_ROLE_SHIFT;
}
static inline uint32_t n64c_dl_texrect_with_role(uint32_t flags, uint32_t role)
{
    return (flags & ~N64C_DL_TEXRECT_ROLE_MASK) | ((role & 7u) << N64C_DL_TEXRECT_ROLE_SHIFT);
}

typedef struct {
    uint32_t texture; /* id from n64c_native_texture_register, 24 bits */
    uint32_t left, top, right, bottom; /* 12 bits each, quarter pixels */
    int32_t s, t, dsdx, dtdy; /* 16 bits each */
    uint32_t rgba;
    uint32_t flags; /* N64C_DL_TEXRECT_FILTER_LINEAR, 4 bits */
} N64cDlTexRect;

#define N64C_DL_TEXRECT_PART_BITS 44u

static inline void n64c_dl_texrect_put(uint64_t part[N64C_DL_TEXRECT_PARTS], unsigned *at, uint64_t value, unsigned bits)
{
    unsigned done = 0;
    while (done < bits) {
        const unsigned slot = *at / N64C_DL_TEXRECT_PART_BITS, shift = *at % N64C_DL_TEXRECT_PART_BITS;
        unsigned take = N64C_DL_TEXRECT_PART_BITS - shift;
        take = take < bits - done ? take : bits - done;
        part[slot] |=((value >> done) & ((UINT64_C(1) << take) - 1)) << shift;
        *at += take;
        done += take;
    }
}

static inline uint64_t n64c_dl_texrect_get(const uint64_t part[N64C_DL_TEXRECT_PARTS], unsigned *at, unsigned bits)
{
    uint64_t value = 0;
    unsigned done = 0;
    while (done < bits) {
        const unsigned slot = *at / N64C_DL_TEXRECT_PART_BITS, shift = *at % N64C_DL_TEXRECT_PART_BITS;
        unsigned take = N64C_DL_TEXRECT_PART_BITS - shift;
        take = take < bits - done ? take : bits - done;
        value |= ((part[slot] >> shift) & ((UINT64_C(1) << take) - 1)) << done;
        *at += take;
        done += take;
    }
    return value;
}

/* Packs a texture rectangle into the 44 bit payloads of its four parts. */
static inline void n64c_dl_texrect_pack(const N64cDlTexRect *r, uint64_t part[N64C_DL_TEXRECT_PARTS])
{
    unsigned at = 0;
    part[0] = part[1] = part[2] = part[3] = 0;
    n64c_dl_texrect_put(part, &at, r->texture, 24);
    n64c_dl_texrect_put(part, &at, r->left, 12);
    n64c_dl_texrect_put(part, &at, r->top, 12);
    n64c_dl_texrect_put(part, &at, r->right, 12);
    n64c_dl_texrect_put(part, &at, r->bottom, 12);
    n64c_dl_texrect_put(part, &at, (uint32_t)r->s & 0xffffu, 16);
    n64c_dl_texrect_put(part, &at, (uint32_t)r->t & 0xffffu, 16);
    n64c_dl_texrect_put(part, &at, (uint32_t)r->dsdx & 0xffffu, 16);
    n64c_dl_texrect_put(part, &at, (uint32_t)r->dtdy & 0xffffu, 16);
    n64c_dl_texrect_put(part, &at, r->rgba, 32);
    n64c_dl_texrect_put(part, &at, r->flags, 4);
}

static inline N64cDlTexRect n64c_dl_texrect_unpack(const uint64_t part[N64C_DL_TEXRECT_PARTS])
{
    unsigned at = 0;
    N64cDlTexRect r;
    r.texture = (uint32_t)n64c_dl_texrect_get(part, &at, 24);
    r.left = (uint32_t)n64c_dl_texrect_get(part, &at, 12);
    r.top = (uint32_t)n64c_dl_texrect_get(part, &at, 12);
    r.right = (uint32_t)n64c_dl_texrect_get(part, &at, 12);
    r.bottom = (uint32_t)n64c_dl_texrect_get(part, &at, 12);
    r.s = (int16_t)n64c_dl_texrect_get(part, &at, 16);
    r.t = (int16_t)n64c_dl_texrect_get(part, &at, 16);
    r.dsdx = (int16_t)n64c_dl_texrect_get(part, &at, 16);
    r.dtdy = (int16_t)n64c_dl_texrect_get(part, &at, 16);
    r.rgba = (uint32_t)n64c_dl_texrect_get(part, &at, 32);
    r.flags = (uint32_t)n64c_dl_texrect_get(part, &at, 4);
    return r;
}

/* The two words of one part of a packet, and what names them. */
static inline uint32_t n64c_dl_texrect_w0(uint64_t payload) { return (uint32_t)(payload & 0xffffffu); }
static inline uint32_t n64c_dl_texrect_w1(unsigned part, uint64_t payload)
{
    return (uint32_t)(N64C_DL_TEXRECT_TAG + part) << 20 | (uint32_t)(payload >> 24 & 0xfffffu);
}
static inline int n64c_dl_is_texrect(uint32_t w1)
{
    return (w1 >> 20) >= N64C_DL_TEXRECT_TAG && (w1 >> 20) < N64C_DL_TEXRECT_TAG + N64C_DL_TEXRECT_PARTS;
}

/* The marker of a part: the top three bits set. A native draw by id holds only the top two with its 44 bit id, a fill half
 * only one of them. The part number sits above the 44 payload bits. */
#define N64C_DL_TEXRECT_MARKER_BITS (UINT64_C(7) << 61)
static inline uint64_t n64c_dl_texrect_marker(uint32_t w0, uint32_t w1)
{
    const uint64_t part = (w1 >> 20) - N64C_DL_TEXRECT_TAG;
    return N64C_DL_TEXRECT_MARKER_BITS | part << 44 | (uint64_t)(w1 & 0xfffffu) << 24 | (w0 & 0xffffffu);
}
static inline int n64c_dl_marker_is_texrect(uint64_t marker) { return (marker >> 61) == 7; }
static inline unsigned n64c_dl_texrect_marker_part(uint64_t marker) { return (unsigned)(marker >> 44 & 3u); }
static inline uint64_t n64c_dl_texrect_marker_payload(uint64_t marker) { return marker & ((UINT64_C(1) << 44) - 1); }

/* A placement span the game opens or closes in its own list: a HUD element's anchor, a view border, a split screen panel
 * with its span, a menu zoom section with its factor. One no-op carries it: 44 bits, the low 24 in word 0 and the next 20
 * in the low bits of word 1 under the command name N64C_DL_SPAN_TAG. The low 12 bits of the payload name the span (the
 * values of render/native_item_place.h, N64C_MARK_*) and the 32 above them are its data: a panel begin holds the view's
 * left and right edge in quarter pixels (12 bits each), a zoom begin the factor in 16.16 fixed point. The translator
 * leaves it a no-op (the interpreter skips it) and the walker reads it there, keeping the placement it names for the items
 * after it. */
enum { N64C_DL_SPAN_TAG = 0x4E9 };
static inline uint64_t n64c_dl_span_payload(uint32_t kind, uint32_t data) { return (uint64_t)(kind & 0xfffu) | (uint64_t)data << 12; }
static inline uint32_t n64c_dl_span_w0(uint32_t kind, uint32_t data)
{
    return (uint32_t)(n64c_dl_span_payload(kind, data) & 0xFFFFFFu);
}
static inline uint32_t n64c_dl_span_w1(uint32_t kind, uint32_t data)
{
    return (uint32_t)N64C_DL_SPAN_TAG << 20 | (uint32_t)(n64c_dl_span_payload(kind, data) >> 24 & 0xFFFFFu);
}
static inline int n64c_dl_is_span(uint32_t w1) { return (w1 >> 20) == N64C_DL_SPAN_TAG; }
/* The 44 bit payload of a span no-op, from its two words. */
static inline uint64_t n64c_dl_span_decode(uint32_t w0, uint32_t w1)
{
    return (uint64_t)(w1 & 0xfffffu) << 24 | (w0 & 0xffffffu);
}
static inline uint32_t n64c_dl_span_kind(uint64_t payload) { return (uint32_t)(payload & 0xfffu); }
static inline uint32_t n64c_dl_span_data(uint64_t payload) { return (uint32_t)(payload >> 12 & 0xffffffffu); }

/* The first command of each list the game builds names the game tick that built it (the interpolation tick of
 * r_interp.h, low 16 bits). The list is translated on a later tick when the graphics work runs behind the game, and the
 * translator asks the tracker for the matrices of the tick that wrote the list, not of the tick it runs on. */
#define N64C_DL_TAG_BUILD_TICK_BASE 0x4E540000u
#define N64C_DL_TAG_BUILD_TICK_MASK 0xFFFF0000u
#define N64C_DL_TAG_BUILD_TICK(tick) (N64C_DL_TAG_BUILD_TICK_BASE | ((uint32_t)(tick) & 0xFFFFu))

#endif

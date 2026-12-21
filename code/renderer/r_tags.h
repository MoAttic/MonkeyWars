/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Host tags the game writes into its own display list as a tagged no-op (gDPNoOpTag): the RSP skips the command and the
 * display list walker reads it. Only the Enhanced edition writes them, so the 1:1 edition's lists stay as the cartridge's. */
#ifndef R_TAGS_H
#define R_TAGS_H
#include <stdint.h>

#include <stdint.h>

/* The held weapon's commands lie between a begin tag and the next end tag, whatever address the list sits at. */
enum { R_TAG_WEAPON_BEGIN = 0x4E575001, R_TAG_WEAPON_END = 0x4E575002 };

/* A colour fill the renderer draws natively at its place in the list. Two no-op commands carry it, so the fill lives in
 * the list and a replay of the list draws it again. The first holds the colour (red, green, blue in word 0 and alpha in
 * the low byte of word 1), the second the rectangle in the RDP's native screen (left and top in word 0, right and
 * bottom in word 1, each 10 bits). The top 12 bits of word 1 name the command. */
enum { R_TAG_FILL_COLOR_TAG = 0x4E6, R_TAG_FILL_RECT_TAG = 0x4E7, R_TAG_FILL_MAX = 1023 };

static inline uint32_t R_TagFillColorW0(uint32_t r, uint32_t g, uint32_t b) { return r << 16u | g << 8u | b; }
static inline uint32_t R_TagFillColorW1(uint32_t a) { return (uint32_t)R_TAG_FILL_COLOR_TAG << 20u | (a & 0xffu); }
static inline uint32_t R_TagFillRectW0(uint32_t left, uint32_t top) { return left << 12u | top; }
static inline uint32_t R_TagFillRectW1(uint32_t right, uint32_t bottom)
{
    return (uint32_t)R_TAG_FILL_RECT_TAG << 20u | right << 10u | bottom;
}
static inline int R_TagIsFillColor(uint32_t w1) { return (w1 >> 20u) == R_TAG_FILL_COLOR_TAG; }
static inline int R_TagIsFillRect(uint32_t w1) { return (w1 >> 20u) == R_TAG_FILL_RECT_TAG; }

/* A native mesh or quad draw the renderer holds by id (renderer/r_render.h). One no-op carries the id: its low 24 bits
 * in word 0 (the top byte of word 0 is the no-op opcode, zero) and the next 20 bits in the low bits of word 1, under the
 * command name in the top 12 bits. That is a 44 bit id, so ids do not run out in a session. The walker turns it into a
 * marker with both top bits set, so the list names the draw and a replay of the list draws it again at the same place. */
enum { R_TAG_DRAW_TAG = 0x4E8 };
#define R_TAG_DRAW_ID_MAX ((UINT64_C(1) << 44u) - 1u)
static inline uint32_t R_TagDrawW0(uint64_t id) { return (uint32_t)(id & 0xFFFFFFu); }
static inline uint32_t R_TagDrawW1(uint64_t id)
{
    return (uint32_t)R_TAG_DRAW_TAG << 20u | (uint32_t)(id >> 24u & 0xFFFFFu);
}
static inline int R_TagIsDraw(uint32_t w1) { return (w1 >> 20u) == R_TAG_DRAW_TAG; }
static inline uint64_t R_TagDrawId(uint32_t w0, uint32_t w1)
{
    return (uint64_t)(w1 & 0xFFFFFu) << 24u | (w0 & 0xFFFFFFu);
}

/* The walker turns each of the commands into a host marker (second word below) the renderer decodes. The top two
 * bits name which one: colour, rectangle, or both for a draw. Markers hold a pointer wide word, so this is for 64 bit
 * hosts, where the game writes the tags. */
#define R_TAG_FILL_COLOR_BIT (UINT64_C(1) << 62u)
#define R_TAG_FILL_RECT_BIT (UINT64_C(1) << 63u)
#define R_TAG_DRAW_BITS (R_TAG_FILL_COLOR_BIT | R_TAG_FILL_RECT_BIT)
static inline uint64_t R_TagDrawMarker(uint32_t w0, uint32_t w1) { return R_TAG_DRAW_BITS | R_TagDrawId(w0, w1); }
static inline uint64_t R_TagDrawMarkerId(uint64_t marker) { return marker & R_TAG_DRAW_ID_MAX; }
static inline uint64_t R_TagFillColorMarker(uint32_t w0, uint32_t w1)
{
    return R_TAG_FILL_COLOR_BIT | (uint64_t)(w0 & 0xffffffu) << 8u | (w1 & 0xffu);
}
static inline uint64_t R_TagFillRectMarker(uint32_t w0, uint32_t w1)
{
    return R_TAG_FILL_RECT_BIT | (uint64_t)(w0 >> 12u & 0x3ffu) << 30u | (uint64_t)(w0 & 0x3ffu) << 20u |
           (uint64_t)(w1 >> 10u & 0x3ffu) << 10u | (w1 & 0x3ffu);
}

/* A textured rectangle the renderer draws natively at its place in the list, from a texture registered by content
 * (R_TextureStoreRegister). Four no-op commands carry one packet, so the draw lives in the list and a replay of the
 * list draws it again. Each no-op holds 44 bits: the low 24 bits of word 0 and the low 20 bits of word 1. The top 12 bits
 * of word 1 name the part (R_TAG_TEXRECT_TAG + part). The packet is the fields below in this order, packed low bit
 * first across the four parts. The rectangle is in the RDP's native screen in quarter pixels (10.2), the texture start in
 * texels with 5 fraction bits (s10.5) and the texture step per pixel with 10 fraction bits (s5.10), as a texture
 * rectangle of the RDP holds them. The colour is red, green, blue, alpha in the byte order of that name. */
enum {
    R_TAG_TEXRECT_TAG = 0x4EC,
    R_TAG_TEXRECT_PARTS = 4,
    R_TAG_TEXRECT_FILTER_LINEAR = 1
};
#define R_TAG_TEXRECT_ROLE_SHIFT 1u
#define R_TAG_TEXRECT_ROLE_MASK (7u << 1u)
static inline uint32_t R_TagTexrectRole(uint32_t flags)
{
    return (flags & R_TAG_TEXRECT_ROLE_MASK) >> R_TAG_TEXRECT_ROLE_SHIFT;
}
static inline uint32_t R_TagTexrectWithRole(uint32_t flags, uint32_t role)
{
    return (flags & ~R_TAG_TEXRECT_ROLE_MASK) | ((role & 7u) << R_TAG_TEXRECT_ROLE_SHIFT);
}

typedef struct {
    uint32_t texture; /* id from R_TextureStoreRegister, 24 bits */
    uint32_t left, top, right, bottom; /* 12 bits each, quarter pixels */
    int32_t s, t, dsdx, dtdy; /* 16 bits each */
    uint32_t rgba;
    uint32_t flags; /* R_TAG_TEXRECT_FILTER_LINEAR, 4 bits */
} R_TagTexRect;

#define R_TAG_TEXRECT_PART_BITS 44u

static inline void R_TagTexrectPut(uint64_t part[R_TAG_TEXRECT_PARTS], unsigned *at, uint64_t value, unsigned bits)
{
    unsigned done = 0;
    while (done < bits) {
        const unsigned slot = *at / R_TAG_TEXRECT_PART_BITS, shift = *at % R_TAG_TEXRECT_PART_BITS;
        unsigned take = R_TAG_TEXRECT_PART_BITS - shift;
        take = take < bits - done ? take : bits - done;
        part[slot] |=((value >> done) & ((UINT64_C(1) << take) - 1)) << shift;
        *at += take;
        done += take;
    }
}

static inline uint64_t R_TagTexrectGet(const uint64_t part[R_TAG_TEXRECT_PARTS], unsigned *at, unsigned bits)
{
    uint64_t value = 0;
    unsigned done = 0;
    while (done < bits) {
        const unsigned slot = *at / R_TAG_TEXRECT_PART_BITS, shift = *at % R_TAG_TEXRECT_PART_BITS;
        unsigned take = R_TAG_TEXRECT_PART_BITS - shift;
        take = take < bits - done ? take : bits - done;
        value |= ((part[slot] >> shift) & ((UINT64_C(1) << take) - 1)) << done;
        *at += take;
        done += take;
    }
    return value;
}

/* Packs a texture rectangle into the 44 bit payloads of its four parts. */
static inline void R_TagTexrectPack(const R_TagTexRect *r, uint64_t part[R_TAG_TEXRECT_PARTS])
{
    unsigned at = 0;
    part[0] = part[1] = part[2] = part[3] = 0;
    R_TagTexrectPut(part, &at, r->texture, 24);
    R_TagTexrectPut(part, &at, r->left, 12);
    R_TagTexrectPut(part, &at, r->top, 12);
    R_TagTexrectPut(part, &at, r->right, 12);
    R_TagTexrectPut(part, &at, r->bottom, 12);
    R_TagTexrectPut(part, &at, (uint32_t)r->s & 0xffffu, 16);
    R_TagTexrectPut(part, &at, (uint32_t)r->t & 0xffffu, 16);
    R_TagTexrectPut(part, &at, (uint32_t)r->dsdx & 0xffffu, 16);
    R_TagTexrectPut(part, &at, (uint32_t)r->dtdy & 0xffffu, 16);
    R_TagTexrectPut(part, &at, r->rgba, 32);
    R_TagTexrectPut(part, &at, r->flags, 4);
}

static inline R_TagTexRect R_TagTexrectUnpack(const uint64_t part[R_TAG_TEXRECT_PARTS])
{
    unsigned at = 0;
    R_TagTexRect r;
    r.texture = (uint32_t)R_TagTexrectGet(part, &at, 24);
    r.left = (uint32_t)R_TagTexrectGet(part, &at, 12);
    r.top = (uint32_t)R_TagTexrectGet(part, &at, 12);
    r.right = (uint32_t)R_TagTexrectGet(part, &at, 12);
    r.bottom = (uint32_t)R_TagTexrectGet(part, &at, 12);
    r.s = (int16_t)R_TagTexrectGet(part, &at, 16);
    r.t = (int16_t)R_TagTexrectGet(part, &at, 16);
    r.dsdx = (int16_t)R_TagTexrectGet(part, &at, 16);
    r.dtdy = (int16_t)R_TagTexrectGet(part, &at, 16);
    r.rgba = (uint32_t)R_TagTexrectGet(part, &at, 32);
    r.flags = (uint32_t)R_TagTexrectGet(part, &at, 4);
    return r;
}

/* The two words of one part of a packet, and what names them. */
static inline uint32_t R_TagTexrectW0(uint64_t payload) { return (uint32_t)(payload & 0xffffffu); }
static inline uint32_t R_TagTexrectW1(unsigned part, uint64_t payload)
{
    return (uint32_t)(R_TAG_TEXRECT_TAG + part) << 20u | (uint32_t)(payload >> 24u & 0xfffffu);
}
static inline int R_TagIsTexrect(uint32_t w1)
{
    return (w1 >> 20u) >= R_TAG_TEXRECT_TAG && (w1 >> 20u) < R_TAG_TEXRECT_TAG + R_TAG_TEXRECT_PARTS;
}

/* The marker of a part: the top three bits set. A native draw by id holds only the top two with its 44 bit id, a fill half
 * only one of them. The part number sits above the 44 payload bits. */
#define R_TAG_TEXRECT_MARKER_BITS (UINT64_C(7) << 61u)
static inline uint64_t R_TagTexrectMarker(uint32_t w0, uint32_t w1)
{
    const uint64_t part = (w1 >> 20u) - R_TAG_TEXRECT_TAG;
    return R_TAG_TEXRECT_MARKER_BITS | part << 44u | (uint64_t)(w1 & 0xfffffu) << 24u | (w0 & 0xffffffu);
}
static inline int R_TagMarkerIsTexrect(uint64_t marker) { return (marker >> 61u) == 7; }
static inline unsigned R_TagTexrectMarkerPart(uint64_t marker) { return (unsigned)(marker >> 44u & 3u); }
static inline uint64_t R_TagTexrectMarkerPayload(uint64_t marker) { return marker & ((UINT64_C(1) << 44u) - 1); }

/* A placement span the game opens or closes in its own list: a HUD element's anchor, a view border, a split screen panel
 * with its span, a menu zoom section with its factor. One no-op carries it: 44 bits, the low 24 in word 0 and the next 20
 * in the low bits of word 1 under the command name R_TAG_SPAN_TAG. The low 12 bits of the payload name the span (the
 * values of renderer/r_item_place.h, R_MARK_*) and the 32 above them are its data: a panel begin holds the view's
 * left and right edge in quarter pixels (12 bits each), a zoom begin the factor in 16.16 fixed point. The translator
 * leaves it a no-op (the interpreter skips it) and the walker reads it there, keeping the placement it names for the items
 * after it. */
enum { R_TAG_SPAN_TAG = 0x4E9 };
static inline uint64_t R_TagSpanPayload(uint32_t kind, uint32_t data) { return (uint64_t)(kind & 0xfffu) | (uint64_t)data << 12u; }
static inline uint32_t R_TagSpanW0(uint32_t kind, uint32_t data)
{
    return (uint32_t)(R_TagSpanPayload(kind, data) & 0xFFFFFFu);
}
static inline uint32_t R_TagSpanW1(uint32_t kind, uint32_t data)
{
    return (uint32_t)R_TAG_SPAN_TAG << 20u | (uint32_t)(R_TagSpanPayload(kind, data) >> 24u & 0xFFFFFu);
}
static inline int R_TagIsSpan(uint32_t w1) { return (w1 >> 20u) == R_TAG_SPAN_TAG; }
/* The 44 bit payload of a span no-op, from its two words. */
static inline uint64_t R_TagSpanDecode(uint32_t w0, uint32_t w1)
{
    return (uint64_t)(w1 & 0xfffffu) << 24u | (w0 & 0xffffffu);
}
static inline uint32_t R_TagSpanKind(uint64_t payload) { return (uint32_t)(payload & 0xfffu); }
static inline uint32_t R_TagSpanData(uint64_t payload) { return (uint32_t)(payload >> 12u & 0xffffffffu); }

/* The first command of each list the game builds names the game tick that built it (the interpolation tick of
 * r_interp.h, low 16 bits). The list is translated on a later tick when the graphics work runs behind the game, and the
 * translator asks the tracker for the matrices of the tick that wrote the list, not of the tick it runs on. */
#define R_TAG_BUILD_TICK_BASE 0x4E540000u
#define R_TAG_BUILD_TICK_MASK 0xFFFF0000u
#define R_TAG_BUILD_TICK(tick) (R_TAG_BUILD_TICK_BASE | ((uint32_t)(tick) & 0xFFFFu))

#endif

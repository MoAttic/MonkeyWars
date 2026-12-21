/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_TRANSLATE_H
#define R_TRANSLATE_H
/* r_translate: the port's display-list boundary for a host renderer that reads plain host pointers.
 * The game's lists use RSP addressing: segment-relative (segment table set by G_MOVEWORD), physical,
 * or KSEG0/KSEG1 addresses. R_Translate walks a list in RSP execution order, keeps the segment
 * table as the RSP would, and writes a copy of every list it reaches into an arena with each address
 * operand resolved to a host pointer. Game memory is only read.
 *
 * Memory comes in the two forms R_GuestMem describes:
 * - native (replay == 0): addresses are host pointers (the 32-bit port maps RDRAM at KSEG0), or, when
 *   base is set, physical addresses 0..mask map to base. Records keep their host layout; the RSP
 *   reads texels as bytes, which cartridge DMA leaves in ROM order (pack_cart.c RAW).
 * - replay (replay != 0): an RDRAM image in host word order (byte a at a^3, halfword a at a^2). Each
 *   record the RSP reads is copied into the arena in host layout by its type: vertices (three
 *   halfword-pair words and one byte word), viewports (halfwords), lights (bytes), texture images
 *   and palettes (bytes, over the extent the loads reach). Matrices and lists are 32-bit words and
 *   are read in place. Addresses past the image's end mirror back into it (mask).
 * A command whose address operand lies outside memory becomes a no-op and is counted in bad.
 *
 * Commands outside the F3DEX2/L3DEX2 and RDP opcode ranges end their list and are counted in
 * unknown and bad; they must not reach host-only renderer extensions. Other commands pass through
 * except G_LOAD_UCODE, replaced by a no-op: the host renderer keeps its own microcode state.
 *
 * L3DEX2 lines (G_LINE3D) become two triangles, since F3DEX2-only renderers have no line command.
 * r_translate tracks what the RSP would hold when the line runs: the modelview stack and projection
 * (G_MTX/G_POPMTX), the viewport (G_MOVEMEM), the clip-space position of each loaded vertex
 * (G_VTX) and the cull bits (G_GEOMETRYMODE). The two ends are clipped to the near and far planes
 * and widened in screen space to (1.5 + width / 2) pixels (the public gSPLineW3D description), and
 * the line command is replaced by a call to a generated list: modelview push and projection load
 * of exact power-of-two scales so the quad's vertices are normalized device coordinates, a G_VTX
 * into vertex slots 60-63 (past the 32 an F3DEX2/L3DEX2 RSP has, so no game vertex is replaced),
 * two G_TRI1 facing the viewer under the tracked cull mode, G_POPMTX, and the projection commands
 * the game issued since its latest projection load. Colours and texture coordinates are those of
 * each end's vertex; a lit line is shaded against untransformed lights. A line whose state is
 * unknown (no viewport, matrix or vertex loaded in this list) is dropped and counted in lines_dropped.
 *
 * G_MODIFYVTX with G_MWO_POINT_XYSCREEN, G_MWO_POINT_ZSCREEN or G_MWO_POINT_RGBA (the renderer only applies ST) becomes a
 * call to a generated list of the same shape that reloads that one slot at its screen position
 * (w = 1, depth kept from its load) with its colour, lighting lifted while it loads when lighting is
 * known to be on, and the slot's latest ST applied again. G_MWO_POINT_ZSCREEN (16.16 screen depth in
 * the viewport's z units) sets the slot's depth the same way. Modifies whose state is unknown are
 * dropped and counted in modifies_dropped.
 *
 * Zero-DXT G_LOADBLOCK leaves pre-swapped odd rows in TMEM. Before a draw samples
 * such a block, a private linear image exchanges the 32-bit halves of each odd-row
 * 64-bit word using the render tile's line stride. This applies to 4/8/16-bit
 * formats, native and replay memory, rectangles and textured triangles. The
 * generated load restores SETTIMG and the load tile, and invalidates only its
 * private texture cache address when its content changes. Unchanged views keep
 * stable addresses across arena resets, preserving renderer cache hits. A bounded
 * pool retains at most 256 views (2 MiB of source/linear pixels); overflow lives
 * until reset. Cache hits compare source bytes without converting them again.
 * Views referenced in the current task are immutable. Game pixels never change. */
#include "r_tags.h"
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Host marker commands the walker consumes itself (never handed to the renderer). */
#define R_TRANSLATE_MARKER UINT32_C(0xFD000000)
/* A tagged no-op the game writes into its own list (r_tags.h) becomes the same marker for the renderer. */
enum { R_TRANSLATE_WEAPON_BEGIN = 7, R_TRANSLATE_WEAPON_END = 8 };
typedef struct R_GuestMem {
    const uint8_t *base;
    uint32_t mask;
    int replay;
} R_GuestMem;
typedef struct R_TranslateBlock R_TranslateBlock;
typedef struct R_TranslateTexture R_TranslateTexture;
typedef struct R_TranslateArena {
    R_TranslateBlock *blocks; /* blocks never move, so pointers into the arena stay valid */
    R_TranslateBlock *cur;    /* block being filled */
    size_t used;         /* bytes handed out since the last reset */
    R_TranslateTexture *textures; /* bounded immutable pixel views retained across resets */
    uint32_t other_mode_h; /* RDP other-mode high word carried across lists and frames */
    uint32_t scissor_lry; /* lower-right y (10.2) of the latest G_SETSCISSOR, 0 before any */
    uint32_t zimg_phys;
    int zimg_known;
} R_TranslateArena;
typedef struct R_TranslateStats {
    uint32_t commands;   /* commands copied */
    uint32_t lists;      /* lists entered (root, calls, branches) */
    uint32_t ucode_loads;/* G_LOAD_UCODE commands replaced by no-ops */
    uint32_t bad;        /* operands outside memory (command dropped) and cut lists */
    uint32_t lines;      /* G_LINE3D commands drawn as triangles */
    uint32_t lines_dropped; /* G_LINE3D commands with unknown state, off-screen or past the clip planes */
    uint32_t modifies;   /* G_MODIFYVTX position/colour commands turned into reloads */
    uint32_t modifies_dropped;
    uint32_t unknown;    /* commands outside the F3DEX2/L3DEX2 and RDP opcode ranges */
    uint32_t unknown_op; /* opcode of the first of them */
    int draws_before_color_image; /* the RDP uses the preceding task's color image */
    int writes_inherited_color; /* color writes, excluding depth clears before the first color target */
    uint32_t by_op[256]; /* the commands copied, by opcode, as the game wrote them */
    uint32_t generated;  /* commands in the lists the walker made for G_MODIFYVTX and G_LINE3D: the renderer runs them too */
} R_TranslateStats;
/* Renderer extension point: called for each G_SETCIMG that does not target the current depth image,
 * with its physical address, width in pixels and height in rows (0 while no G_SETSCISSOR has been
 * seen). G_SETCIMG carries no height; the RDP draws only inside the scissor, so the height is the
 * rows down to the scissor's lower edge, rounded up to an even count (games pass the last row or the
 * height; colour images have an even number of rows). A nonzero return appends the command written
 * to extra (two pointer-width words) right after the G_SETCIMG. */
typedef struct R_TranslateMarker {
    uint32_t phys;
    uintptr_t w0, w1;
} R_TranslateMarker;
typedef struct R_TranslateHooks {
    int (*color_image)(void *user, uint32_t phys, uint32_t width, uint32_t height, uintptr_t extra[2]);
    void *user;
    /* Host-only commands inserted before their guest physical command slots, in ascending address order. */
    const R_TranslateMarker *markers;
    size_t marker_count;
    /* Called for each G_MTX with the translated command words and the original guest host matrix address. */
    void (*matrix_bound)(void *user, const uintptr_t cmd[2], uintptr_t guest_addr);
} R_TranslateHooks;
/* Limit on commands per translation; a list that exceeds it is cut with G_ENDDL and counted in bad. */
#define R_TRANSLATE_MAX_COMMANDS (1u << 20u)
void R_TranslateArenaReset(R_TranslateArena *arena);
void R_TranslateArenaFree(R_TranslateArena *arena);
/* Translate the list at dl. Returns the host copy of the root list as pairs of pointer-width words
 * (a display-list command in host renderers: 8 bytes on the 32-bit port), or NULL when the arena
 * cannot grow. hooks may be NULL. */
const uintptr_t *R_Translate(const R_GuestMem *mem, uint32_t dl, R_TranslateArena *arena, R_TranslateStats *stats,
                                   const R_TranslateHooks *hooks);
#ifdef __cplusplus
}
#endif
#endif

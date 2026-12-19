/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_DL_H
#define N64C_DL_H
/* n64c_dl: the port's display-list boundary for a host renderer that reads plain host pointers.
 * The game's lists use RSP addressing: segment-relative (segment table set by G_MOVEWORD), physical,
 * or KSEG0/KSEG1 addresses. n64c_dl_translate walks a list in RSP execution order, keeps the segment
 * table as the RSP would, and writes a copy of every list it reaches into an arena with each address
 * operand resolved to a host pointer. Game memory is only read.
 *
 * Memory comes in the two forms N64cGfxMem describes:
 * - native (replay == 0): addresses are host pointers (the 32-bit port maps RDRAM at KSEG0), or, when
 *   base is set, physical addresses 0..mask map to base. Records keep their host layout; the RSP
 *   reads texels as bytes, which cartridge DMA leaves in ROM order (n64c_pi.c RAW).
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
 * n64c_dl tracks what the RSP would hold when the line runs: the modelview stack and projection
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
#include "n64c_dl_tags.h"
#include "ui/n64c_menu_grade.h"
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Host marker commands the walker consumes itself (never handed to the renderer). */
#define N64C_DL_MARKER UINT32_C(0xFD000000)
/* A tagged no-op the game writes into its own list (n64c_dl_tags.h) becomes the same marker for the renderer. */
enum { N64C_DL_MENU_BEGIN = 5, N64C_DL_MENU_END = 6, N64C_DL_WEAPON_BEGIN = 7, N64C_DL_WEAPON_END = 8 };typedef struct N64cGfxMem {
    const uint8_t *base;
    uint32_t mask;
    int replay;
} N64cGfxMem;
typedef struct N64cDlBlock N64cDlBlock;
typedef struct N64cDlTexture N64cDlTexture;
typedef struct N64cDlPalette N64cDlPalette;
typedef struct N64cDlArena {
    N64cDlBlock *blocks; /* blocks never move, so pointers into the arena stay valid */
    N64cDlBlock *cur;    /* block being filled */
    size_t used;         /* bytes handed out since the last reset */
    N64cDlTexture *textures; /* bounded immutable pixel views retained across resets */
    N64cDlPalette *palettes; /* bounded graded palette copies retained across resets (Enhanced Menus) */
    uint32_t other_mode_h; /* RDP other-mode high word carried across lists and frames */
    uint32_t scissor_lry; /* lower-right y (10.2) of the latest G_SETSCISSOR, 0 before any */
    uint32_t zimg_phys;
    int zimg_known;
    /* What the renderer owns for as long as the lists of this arena live (native draws the lists name by id). The arena
     * calls release once, with its user pointer, when it is reset or freed, and clears both fields. */
    void (*release)(void *user);
    void *release_user;
} N64cDlArena;
typedef struct N64cDlStats {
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
} N64cDlStats;
/* Renderer extension point: called for each G_SETCIMG that does not target the current depth image,
 * with its physical address, width in pixels and height in rows (0 while no G_SETSCISSOR has been
 * seen). G_SETCIMG carries no height; the RDP draws only inside the scissor, so the height is the
 * rows down to the scissor's lower edge, rounded up to an even count (games pass the last row or the
 * height; colour images have an even number of rows). A nonzero return appends the command written
 * to extra (two pointer-width words) right after the G_SETCIMG. */
typedef struct N64cDlMarker {
    uint32_t phys;
    uintptr_t w0, w1;
} N64cDlMarker;
typedef struct N64cDlHooks {
    int (*color_image)(void *user, uint32_t phys, uint32_t width, uint32_t height, uintptr_t extra[2]);
    void *user;
    /* Called for each G_MTX in RSP execution order with its translated command words (cmd[0] holds the
     * renderer-convention parameter byte, cmd[1] the host pointer to the matrix). May be NULL. */
    void (*matrix)(void *user, const uintptr_t cmd[2]);
    /* Called for each G_DL (a call or a branch) the walk enters, in RSP execution order, with the physical address of
     * the list. May be NULL. */
    void (*list_call)(void *user, uint32_t phys);
    /* Host-only commands inserted before their guest physical command slots, in ascending address order. */
    const N64cDlMarker *markers;
    size_t marker_count;
    void (*scale_dependency)(void *user, uint32_t phys, int conditional_branch);
    /* Enhanced Menus. NULL grades nothing and leaves every command exactly as without the field. A grade colours
     * the draws between a menu begin marker and the next menu end marker (a marker is a command pair with
     * N64C_DL_MARKER and N64C_DL_MENU_BEGIN or N64C_DL_MENU_END; the walker replaces it by a no-op), or the whole
     * walk when grade_all is set. Only native memory is graded: the prim, env and fill colours, the colours of
     * unlit vertices and the RGBA16 palettes a draw loads. Palettes are graded in private copies and the guest's
     * bytes never change. */
    const N64cMenuGrade *grade;
    int grade_all;
    /* Adjust a matched menu command in the private interpolated translation. */
    void (*menu_command)(void *user, uint32_t phys, uint32_t *w0, uint32_t *w1);
    /* Non-zero: copy referenced geometry/matrix/movemem operands into the arena so the translated list is
     * self-contained across ticks without snapshotting RDRAM. */
    int copy_operands;
    /* Called for each G_MTX with the translated command words and the original guest host matrix address. */
    void (*matrix_bound)(void *user, const uintptr_t cmd[2], uintptr_t guest_addr);
    /* Called after color_image appends OTR_G_SETFB so the caller can rebind the target framebuffer slot
     * between game surfaces and interpolated sub-surfaces without re-translating the display list. */
    void (*color_image_slot)(void *user, uintptr_t *fb_slot, uint32_t phys, uint32_t width, uint32_t height);
    /* Called for the build tick tag (n64c_dl_tags.h) with the low 16 bits of the tick the game built the list on. */
    void (*build_tick)(void *user, uint32_t tick16);
} N64cDlHooks;
/* Limit on commands per translation; a list that exceeds it is cut with G_ENDDL and counted in bad. */
#define N64C_DL_MAX_COMMANDS (1u << 20)
void n64c_dl_arena_reset(N64cDlArena *arena);
void n64c_dl_arena_free(N64cDlArena *arena);
/* Translate the list at dl. Returns the host copy of the root list as pairs of pointer-width words
 * (a display-list command in host renderers: 8 bytes on the 32-bit port), or NULL when the arena
 * cannot grow. hooks may be NULL. */
/* The native renderer's look at a translated root, set once when it starts (native_render.c) and null in tests that do
 * not link it. It returns a replacement root that lives as long as the translated list does, or NULL to keep the root
 * the walker made. It runs on every translation, so it must be quick when it has nothing to do. */
typedef const uintptr_t *(*N64cDlRootObserver)(const uintptr_t *root, const N64cDlStats *stats, N64cDlArena *arena);
/* Memory from the arena, valid until it is reset. NULL when memory ran out. */
void *n64c_dl_arena_alloc(N64cDlArena *arena, size_t bytes);
extern N64cDlRootObserver n64c_dl_root_observer;
const uintptr_t *n64c_dl_translate(const N64cGfxMem *mem, uint32_t dl, N64cDlArena *arena, N64cDlStats *stats,
                                   const N64cDlHooks *hooks);
/* Copy native game memory to a disjoint buffer in the RSP's word layout.
 * Convert referenced graphics records, word data such as lists and matrices
 * already have the required layout. A failed conversion must be discarded. */
int n64c_dl_copy_rsp_ram(const N64cGfxMem *mem, uint32_t dl, unsigned char *rsp_ram, size_t capacity,
                        N64cDlStats *stats);
#ifdef __cplusplus
}
#endif
#endif

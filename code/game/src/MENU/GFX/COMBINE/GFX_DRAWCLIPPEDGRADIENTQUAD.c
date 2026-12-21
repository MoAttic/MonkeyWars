#include "PORT/STORAGE_VIEW.H"
#include "COMMON/TEXTURE.H"
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include <stdlib.h>
#include "COMMON/ARGB_COLOR.H"
#include "abi.h"
#include "COMMON/TRIPLE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MENU/IMAGE_AND_DISPLAY_COMMAND_VIEWS.H"
#include "MENU/GFX/COMBINE_CONFIGUREPRIMITIVERENDERFLAGS.H"
#include "MENU/GFX/RECT.H"
#include "MENU/GFX/IMAGE.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#if __SIZEOF_POINTER__ > 4
#include <stdint.h>
#include "renderer/r_queue.h"
#endif

extern N64cGuestPtr g_displayListCursor;
extern unsigned char g_combineRenderSwitches[];
#define g_combineRenderSwitches STORAGE_VIEW(g_combineRenderSwitches, Triple)
extern void N64Eng_GetClipBounds(s32 *, s32 *, s32 *, s32 *);

/* The quad after the clip rectangle has cut it: its edges (right and bottom are one past the last pixel) and the colour
   of each corner (top left, top right, bottom left, bottom right). */
typedef struct {
    f32 x;
    f32 y;
    f32 right;
    f32 bottom;
    u32 col[4];
} GradientRect;

/* Cuts the quad to the clip rectangle, taking each corner's colour along the cut edge. Returns 0 when nothing of the quad
   is inside it. */
static int gradient_clip(f32 x, f32 y, f32 w, f32 h, u32 col0, u32 col1, u32 col2, u32 col3, GradientRect *out) {
    s32 left;
    s32 top;
    s32 right_edge;
    s32 bottom_edge;
    f32 right;
    f32 bottom;
    f32 t;
    f32 edge;
    ArgbColor *c0 = (ArgbColor *)&col0;
    ArgbColor *c1 = (ArgbColor *)&col1;
    ArgbColor *c2 = (ArgbColor *)&col2;
    ArgbColor *c3 = (ArgbColor *)&col3;

    right = (x + w) - 1.0f;
    bottom = (y + h) - 1.0f;
    N64Eng_GetClipBounds(&left, &top, &right_edge, &bottom_edge);
    if ((f32)right_edge < x || (f32)bottom_edge < y || right < (f32)left || bottom < (edge = (f32)top)) {
        return 0;
    }
    if (y < edge) {
        t = (bottom - edge) / h;
        y = edge;
        c0->r = (u32)(c2->r - (c2->r - c0->r) * t);
        c0->g = (u32)(c2->g - (c2->g - c0->g) * t);
        c0->b = (u32)(c2->b - (c2->b - c0->b) * t);
        c0->a = (u32)(c2->a - (c2->a - c0->a) * t);
        c1->r = (u32)(c3->r - (c3->r - c1->r) * t);
        c1->g = (u32)(c3->g - (c3->g - c1->g) * t);
        c1->b = (u32)(c3->b - (c3->b - c1->b) * t);
        c1->a = (u32)(c3->a - (c3->a - c1->a) * t);
    }
    edge = (f32)bottom_edge;
    if (edge < bottom) {
        t = (edge - y) / h;
        bottom = edge;
        c2->r = (u32)(c0->r + (c2->r - c0->r) * t);
        c2->g = (u32)(c0->g + (c2->g - c0->g) * t);
        c2->b = (u32)(c0->b + (c2->b - c0->b) * t);
        c2->a = (u32)(c0->a + (c2->a - c0->a) * t);
        c3->r = (u32)(c1->r + (c3->r - c1->r) * t);
        c3->g = (u32)(c1->g + (c3->g - c1->g) * t);
        c3->b = (u32)(c1->b + (c3->b - c1->b) * t);
        c3->a = (u32)(c1->a + (c3->a - c1->a) * t);
    }
    edge = (f32)left;
    if (x < edge) {
        t = (right - edge) / w;
        x = edge;
        c0->r = (u32)(c1->r - (c1->r - c0->r) * t);
        c0->g = (u32)(c1->g - (c1->g - c0->g) * t);
        c0->b = (u32)(c1->b - (c1->b - c0->b) * t);
        c0->a = (u32)(c1->a - (c1->a - c0->a) * t);
        c2->r = (u32)(c3->r - (c3->r - c2->r) * t);
        c2->g = (u32)(c3->g - (c3->g - c2->g) * t);
        c2->b = (u32)(c3->b - (c3->b - c2->b) * t);
        c2->a = (u32)(c3->a - (c3->a - c2->a) * t);
    }
    edge = (f32)right_edge;
    if (edge < right) {
        t = (edge - x) / w;
        right = edge;
        c1->r = (u32)(c0->r + (c1->r - c0->r) * t);
        c1->g = (u32)(c0->g + (c1->g - c0->g) * t);
        c1->b = (u32)(c0->b + (c1->b - c0->b) * t);
        c1->a = (u32)(c0->a + (c1->a - c0->a) * t);
        c3->r = (u32)(c2->r + (c3->r - c2->r) * t);
        c3->g = (u32)(c2->g + (c3->g - c2->g) * t);
        c3->b = (u32)(c2->b + (c3->b - c2->b) * t);
        c3->a = (u32)(c2->a + (c3->a - c2->a) * t);
    }
    right += 1.0f;
    bottom += 1.0f;
    out->x = x;
    out->y = y;
    out->right = right;
    out->bottom = bottom;
    out->col[0] = col0;
    out->col[1] = col1;
    out->col[2] = col2;
    out->col[3] = col3;
    return 1;
}

extern uint64_t R_RenderSubmitGradient(float left, float top, float right, float bottom,
                                                   const uint8_t rgba[4][4], float ref_width, float ref_height);

/* Submits one quad with a colour on each corner, given top left, top right, bottom right then bottom left as the game
   holds them (alpha in the top byte), and queues it at the list place. The quad is in the menu's 284 by 222 virtual
   screen, matching combine_native_image_rect. Returns 0 when the renderer refuses it. */
static int gradient_submit(f32 left, f32 top, f32 right, f32 bottom, u32 tl, u32 tr, u32 br, u32 bl) {
    const u32 corners[4] = {tl, tr, br, bl};
    uint8_t rgba[4][4];
    uint64_t id;
    int corner;

    for (corner = 0; corner < 4; corner++) {
        rgba[corner][0] = (uint8_t)(corners[corner] >> 16);
        rgba[corner][1] = (uint8_t)(corners[corner] >> 8);
        rgba[corner][2] = (uint8_t)corners[corner];
        rgba[corner][3] = (uint8_t)(corners[corner] >> 24);
    }
    id = R_RenderSubmitGradient(left, top, right, bottom, rgba, 284.0f, 222.0f);
    if (id == 0) {
        return 0;
    }
    R_QueueDraw(GUEST_GET(g_displayListCursor, const void *), id);
    return 1;
}

/* The clipped quad filled: one draw whose corner colours blend over the two triangles' shared diagonal. A quad with no
   width or no height covers no pixel (the guest's two triangles have no area), so it is done with nothing drawn.
   N64 quirks erased: the RSP's vertex and matrix set up and the pipeline state around it. Look kept: the quad's edges on
   whole pixels and the linear blend of the four corner colours. */
static int gradient_quad(const GradientRect *g) {
    if (!(g->right > g->x) || !(g->bottom > g->y)) {
        return 1;
    }
    return gradient_submit(g->x, g->y, g->right, g->bottom, g->col[0], g->col[1], g->col[3], g->col[2]);
}

/* The clipped quad as its outline: each edge a band one pixel wide inside the quad, its colour running from one corner
   to the next as the guest's line does. A quad with no width or no height still shows its lines, so it keeps one pixel
   of each. Look kept: the four edges and the colour along each. */
static int gradient_outline(const GradientRect *g) {
    const f32 right = g->right > g->x ? g->right : g->x + 1.0f;
    const f32 bottom = g->bottom > g->y ? g->bottom : g->y + 1.0f;
    const f32 last_x = right - 1.0f;
    const f32 last_y = bottom - 1.0f;

    return gradient_submit(g->x, g->y, right, g->y + 1.0f, g->col[0], g->col[1], g->col[1], g->col[0]) &&
           gradient_submit(last_x, g->y, right, bottom, g->col[1], g->col[1], g->col[3], g->col[3]) &&
           gradient_submit(g->x, last_y, right, bottom, g->col[2], g->col[3], g->col[3], g->col[2]) &&
           gradient_submit(g->x, g->y, g->x + 1.0f, bottom, g->col[0], g->col[0], g->col[2], g->col[2]);
}
void Combine_DrawClippedGradientQuad(f32 x, f32 y, f32 w, f32 h, u32 col0, u32 col1, u32 col2, u32 col3) {
    GradientRect g;

    if (!gradient_clip(x, y, w, h, col0, col1, col2, col3, &g)) {
        return;
    }
    if (!(g_combineRenderSwitches.y ? gradient_quad(&g) : gradient_outline(&g)))
        abort();
}

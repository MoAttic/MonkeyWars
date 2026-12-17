#include "PORT/STORAGE_VIEW.H"
#include "COMMON/TEXTURE.H"
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GFX.H"
#include "gbi.h"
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
extern N64cGuestPtr g_displayListCursor;
#else
#line 16
extern Gfx *g_displayListCursor;
#endif
extern unsigned char g_combineRenderSwitches[];
#define g_combineRenderSwitches STORAGE_VIEW(g_combineRenderSwitches, Triple)
extern void N64Eng_GetClipBounds(s32 *, s32 *, s32 *, s32 *);

/* Clips a screen rectangle to the viewport N64Eng_GetClipBounds reports, interpolating the four corner
   colours along each clipped edge, then writes the corners into vertices 0-3 with gSPModifyVertex
   (screen position, colour rotated to RGBA, texture coordinates 0) and draws them as an outline of
   four lines, or as two triangles when g_combineRenderSwitches.y is set. */
/* Sets vertex index's screen position, colour and texture coordinates. */
static inline void put_vertex(s32 index, s32 x, s32 y, u32 color) {
    Gfx *g;

#if __SIZEOF_POINTER__ > 4
    g = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 28
    g = g_displayListCursor++;
#endif
    gSPModifyVertex(g, index, G_MWO_POINT_XYSCREEN, (x << 18) | ((y & 0xFFFF) << 2));
#if __SIZEOF_POINTER__ > 4
    g = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 30
    g = g_displayListCursor++;
#endif
    gSPModifyVertex(g, index, G_MWO_POINT_RGBA, (color << 8) | (color >> 24));
#if __SIZEOF_POINTER__ > 4
    g = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 32
    g = g_displayListCursor++;
#endif
    gSPModifyVertex(g, index, G_MWO_POINT_ST, 0);
}

void Combine_DrawClippedGradientQuad(f32 x, f32 y, f32 w, f32 h, u32 col0, u32 col1, u32 col2, u32 col3) {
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
        return;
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
    put_vertex(0, x, y, col0);
    put_vertex(1, x, bottom, col2);
    put_vertex(2, right, bottom, col3);
    put_vertex(3, right, y, col1);
    if (g_combineRenderSwitches.y == 0) {
#if __SIZEOF_POINTER__ > 4
        gSPLine3D(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 1, 0);
#else
#line 114
        gSPLine3D(g_displayListCursor++, 0, 1, 0);
#endif
#if __SIZEOF_POINTER__ > 4
        gSPLine3D(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 1, 2, 0);
#else
#line 115
        gSPLine3D(g_displayListCursor++, 1, 2, 0);
#endif
#if __SIZEOF_POINTER__ > 4
        gSPLine3D(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 2, 3, 0);
#else
#line 116
        gSPLine3D(g_displayListCursor++, 2, 3, 0);
#endif
#if __SIZEOF_POINTER__ > 4
        gSPLine3D(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 3, 0, 0);
#else
#line 117
        gSPLine3D(g_displayListCursor++, 3, 0, 0);
#endif
    } else {
#if __SIZEOF_POINTER__ > 4
        gSP2Triangles(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 1, 2, 0, 2, 3, 0, 0);
#else
#line 119
        gSP2Triangles(g_displayListCursor++, 0, 1, 2, 0, 2, 3, 0, 0);
#endif
    }
}

/* Switches the graphics combiner and emits a pipeline sync once per frame. */
extern int g_combineCachedCombineMode;
#if __SIZEOF_POINTER__ > 4
static inline void sync(void){g_combinePipelineSyncPending=1;gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));}
#else
#line 125
static inline void sync(void){g_combinePipelineSyncPending=1;gDPPipeSync(g_displayListCursor++);}
#endif

void Combine_SetCombineMode(int mode){
 if(mode!=g_combineCachedCombineMode){
 g_combineCachedCombineMode=mode;
 if(!g_combinePipelineSyncPending)sync();
#if __SIZEOF_POINTER__ > 4
 gDPSetCycleType(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_CYC_1CYCLE);
#else
#line 131
 gDPSetCycleType(g_displayListCursor++, G_CYC_1CYCLE);
#endif
 switch(mode){
#if __SIZEOF_POINTER__ > 4
 case 1: if(g_primitiveRenderFlagSelect3000){gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), TEXEL0, 0, ENVIRONMENT, 0, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, TEXEL0, 0, ENVIRONMENT, 0, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT);}else{gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, 1, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, 1);}break;
#else
#line 133
 case 1: if(g_primitiveRenderFlagSelect3000){gDPSetCombineLERP(g_displayListCursor++, TEXEL0, 0, ENVIRONMENT, 0, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, TEXEL0, 0, ENVIRONMENT, 0, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT);}else{gDPSetCombineLERP(g_displayListCursor++, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, 1, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, 1);}break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 2: if(g_primitiveRenderFlagSelect3000){gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, PRIMITIVE, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, PRIMITIVE);}else{gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, 1, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, 1);}break;
#else
#line 134
 case 2: if(g_primitiveRenderFlagSelect3000){gDPSetCombineLERP(g_displayListCursor++, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, PRIMITIVE, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, PRIMITIVE);}else{gDPSetCombineLERP(g_displayListCursor++, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, 1, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, 1);}break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 3: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, 1, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, 1);break;
#else
#line 135
 case 3: gDPSetCombineLERP(g_displayListCursor++, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, 1, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, 1);break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 4: if(g_primitiveRenderFlagSelect3000){gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), TEXEL0, 0, SHADE, 0, TEXEL0, 0, SHADE, 0, TEXEL0, 0, SHADE, 0, TEXEL0, 0, SHADE, 0);}else{gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), TEXEL0, 0, SHADE, 0, 0, 0, 0, 1, TEXEL0, 0, SHADE, 0, 0, 0, 0, 1);}break;
#else
#line 136
 case 4: if(g_primitiveRenderFlagSelect3000){gDPSetCombineLERP(g_displayListCursor++, TEXEL0, 0, SHADE, 0, TEXEL0, 0, SHADE, 0, TEXEL0, 0, SHADE, 0, TEXEL0, 0, SHADE, 0);}else{gDPSetCombineLERP(g_displayListCursor++, TEXEL0, 0, SHADE, 0, 0, 0, 0, 1, TEXEL0, 0, SHADE, 0, 0, 0, 0, 1);}break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 5: if(g_primitiveRenderFlagSelect3000){gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE);}else{gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, SHADE, 0, 0, 0, 1, 0, 0, 0, SHADE, 0, 0, 0, 1);}break;
#else
#line 137
 case 5: if(g_primitiveRenderFlagSelect3000){gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE);}else{gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, SHADE, 0, 0, 0, 1, 0, 0, 0, SHADE, 0, 0, 0, 1);}break;
#endif
 }
 }
}

/* Selects vertex mode when it differs from g_combineCachedPrimitiveMode: mode 9 loads an identity model matrix
   through XMath_SetIdentityMatrix and Image_EmitMatrix, transforms the point (0, 0, g_gradientQuadProjectionDepth) by the view
   g_uiPointTransform, loads four white vertices at that point and marks each vertex's screen position for
   modification. */

extern s32 g_combineCachedPrimitiveMode;

extern char g_uiPointTransform;

extern void XMath_SetIdentityMatrix(Matrix *m);
extern void *ESmem_AllocateFrameHeapHigh(s32 size);

void Combine_SetPrimitiveVertexMode(s32 mode) {
    CVector3 point;
    CVector3 projected;
    Matrix identity;
    Vtx10 *vertices;
    s32 count;
    s32 i;

    if (mode == g_combineCachedPrimitiveMode) {
        return;
    }
    if (mode == 9) {
        XMath_SetIdentityMatrix(&identity);
        Image_EmitMatrix(&identity);
        point.x = 0.0f;
        point.y = 0.0f;
        point.z = g_gradientQuadProjectionDepth;
        Graphu64_TransformPoint(&g_uiPointTransform, &point, &projected);
        count = 4;
        vertices = ESmem_AllocateFrameHeapHigh(64);
        for (i = 0; i < count; i++) {
            vertices[i].v.ob[0] = projected.x;
            vertices[i].v.ob[1] = projected.y;
            vertices[i].v.ob[2] = projected.z;
            vertices[i].v.tc[0] = 0;
            vertices[i].v.tc[1] = 0;
            vertices[i].v.cn[0] = 0xFF;
            vertices[i].v.cn[1] = 0xFF;
            vertices[i].v.cn[2] = 0xFF;
            vertices[i].v.cn[3] = 0xFF;
        }
        {
#if __SIZEOF_POINTER__ > 4
            Gfx *cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 186
            Gfx *cmd = g_displayListCursor++;
#endif
#if __SIZEOF_POINTER__ > 4
            gSPVertex(cmd, GUEST_WORD(u32, vertices), count, 0);
#else
#line 187
            gSPVertex(cmd, (u32)vertices, count, 0);
#endif
#line 188
        }
        for (i = 0; i < count; i++) {
#if __SIZEOF_POINTER__ > 4
            Gfx *cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 190
            Gfx *cmd = g_displayListCursor++;
#endif
            gSPModifyVertex(cmd, i, G_MWO_POINT_ZSCREEN, 0);
        }
    }
    g_combineCachedPrimitiveMode = mode;
}

/* Selects render mode 11 or 12 (always 11 while g_combineRenderSwitches's enable word is clear) when it differs
   from the cached mode g_combineCachedRenderMode: flushes through Rect_ResetRenderState and applies the mode word built
   from the mode's base bits (0x53 or 0x33, with bit 2 when the first switch is set), then 0x300 or
   0x500, 0x3000 or 0x5000 and 0x30000 or 0x50000 chosen by the three further switches, through
   Combine_ConfigurePrimitiveRenderFlags. */


extern s32 g_combineCachedRenderMode;

void Combine_SetRenderMode(s32 mode) {
    s32 bits;

    if (g_combineRenderSwitches.y == 0) {
        mode = 11;
    }
    if (mode == g_combineCachedRenderMode) {
        return;
    }
    g_combineCachedRenderMode = mode;
    if (mode == 11) {
        Rect_ResetRenderState();
        bits = g_combineRenderSwitches.x ? 0x55 : 0x53;
        bits |= g_combineRenderSwitches.z ? 0x300 : 0x500;
        Combine_ConfigurePrimitiveRenderFlags(bits | (g_primitiveRenderFlagSelect3000 ? 0x3000 : 0x5000) | (g_primitiveRenderFlagSelect30000 ? 0x30000 : 0x50000));
    } else if (mode == 12) {
        Rect_ResetRenderState();
        bits = g_combineRenderSwitches.x ? 0x35 : 0x33;
        bits |= g_combineRenderSwitches.z ? 0x300 : 0x500;
        Combine_ConfigurePrimitiveRenderFlags(bits | (g_primitiveRenderFlagSelect3000 ? 0x3000 : 0x5000) | (g_primitiveRenderFlagSelect30000 ? 0x30000 : 0x50000));
    }
}

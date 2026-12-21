#include "ANIM/ANIMATION_FRAME.H"
#include "COMMON/SCENE_FRAME_AND_EFFECT_UPDATES.H"
#include "COMMON/LONE/GEOMETRY_EFFECT_GEOMETRY_MODE.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "RENDER/RANGENODE.H"
#include "TYPES.H"
#include "COMMON/GFX.H"
#include "gbi.h"

/* Selects a cached RDP color-combiner mode and emits the corresponding display-list command. */
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 12
extern Gfx *g_displayListCursor;
#endif
#if __SIZEOF_POINTER__ > 4
/* The native material capture (shim/render/native_model.h): each RDP state choice below also reports itself, so a native
 * part draw takes the game's own material decision. */
extern void native_material_combine(unsigned int mode);
extern void native_material_render(unsigned int c1, unsigned int c2);
extern void native_material_prim(unsigned int r, unsigned int g, unsigned int b, unsigned int a);
extern void native_material_env(unsigned int r, unsigned int g, unsigned int b, unsigned int a);
extern void native_material_untextured(void);
#define NATIVE_MATERIAL_COMBINE(m_) native_material_combine((unsigned int)(m_))
#define NATIVE_MATERIAL_RENDER(c1_, c2_) native_material_render((unsigned int)(c1_), (unsigned int)(c2_))
#define NATIVE_MATERIAL_PRIM(r_, g_, b_, a_) \
    native_material_prim((unsigned int)(r_), (unsigned int)(g_), (unsigned int)(b_), (unsigned int)(a_))
#define NATIVE_MATERIAL_ENV(r_, g_, b_, a_) \
    native_material_env((unsigned int)(r_), (unsigned int)(g_), (unsigned int)(b_), (unsigned int)(a_))
#define NATIVE_MATERIAL_UNTEXTURED() native_material_untextured()
#else
#define NATIVE_MATERIAL_COMBINE(m_) ((void)0)
#define NATIVE_MATERIAL_RENDER(c1_, c2_) ((void)0)
#define NATIVE_MATERIAL_PRIM(r_, g_, b_, a_) ((void)0)
#define NATIVE_MATERIAL_ENV(r_, g_, b_, a_) ((void)0)
#define NATIVE_MATERIAL_UNTEXTURED() ((void)0)
#endif
void Geometry_SetCombineMode(u32 mode) {
    NATIVE_MATERIAL_COMBINE(mode);
 if (g_geometryPreviousModePreset != mode) {
 g_geometryPreviousModePreset=mode;
 switch(mode) {
#if __SIZEOF_POINTER__ > 4
 case 0: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, SHADE, 0, TEXEL0, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#else
#line 17
 case 0: gDPSetCombineLERP(g_displayListCursor++, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, SHADE, 0, TEXEL0, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 1: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, SHADE, 0, TEXEL0, 0, 0, 0, 0, COMBINED, COMBINED, 0, ENVIRONMENT, 0); break;
#else
#line 18
 case 1: gDPSetCombineLERP(g_displayListCursor++, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, SHADE, 0, TEXEL0, 0, 0, 0, 0, COMBINED, COMBINED, 0, ENVIRONMENT, 0); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 2: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#else
#line 19
 case 2: gDPSetCombineLERP(g_displayListCursor++, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 3: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, SHADE, 0, TEXEL0, 0, COMBINED, 0, SHADE, 0, 0, 0, 0, COMBINED); break;
#else
#line 20
 case 3: gDPSetCombineLERP(g_displayListCursor++, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, SHADE, 0, TEXEL0, 0, COMBINED, 0, SHADE, 0, 0, 0, 0, COMBINED); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 4: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, TEXEL0, 0, PRIMITIVE, 0, COMBINED, 0, SHADE, 0, 0, 0, 0, COMBINED); break;
#else
#line 21
 case 4: gDPSetCombineLERP(g_displayListCursor++, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, TEXEL0, 0, PRIMITIVE, 0, COMBINED, 0, SHADE, 0, 0, 0, 0, COMBINED); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 5: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), TEXEL1, TEXEL0, LOD_FRACTION, TEXEL0, TEXEL1, TEXEL0, LOD_FRACTION, TEXEL0, 0, 0, 0, COMBINED, 0, 0, 0, SHADE); break;
#else
#line 22
 case 5: gDPSetCombineLERP(g_displayListCursor++, TEXEL1, TEXEL0, LOD_FRACTION, TEXEL0, TEXEL1, TEXEL0, LOD_FRACTION, TEXEL0, 0, 0, 0, COMBINED, 0, 0, 0, SHADE); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 6: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#else
#line 23
 case 6: gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 7: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, COMBINED, 0, ENVIRONMENT, 0); break;
#else
#line 24
 case 7: gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, COMBINED, 0, ENVIRONMENT, 0); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 8: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, ENVIRONMENT, COMBINED, ENV_ALPHA, COMBINED, 0, 0, 0, COMBINED); break;
#else
#line 25
 case 8: gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, ENVIRONMENT, COMBINED, ENV_ALPHA, COMBINED, 0, 0, 0, COMBINED); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 9: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, ENVIRONMENT, COMBINED, SHADE, COMBINED, 0, 0, 0, COMBINED); break;
#else
#line 26
 case 9: gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, ENVIRONMENT, COMBINED, SHADE, COMBINED, 0, 0, 0, COMBINED); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 10: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, ENVIRONMENT, COMBINED, 0, ENVIRONMENT, 0); break;
#else
#line 27
 case 10: gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, ENVIRONMENT, COMBINED, 0, ENVIRONMENT, 0); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 11: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, ENVIRONMENT, COMBINED, ENV_ALPHA, COMBINED, COMBINED, 0, PRIMITIVE, 0); break;
#else
#line 28
 case 11: gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, ENVIRONMENT, COMBINED, ENV_ALPHA, COMBINED, COMBINED, 0, PRIMITIVE, 0); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 12: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), TEXEL1, TEXEL0, LOD_FRACTION, TEXEL0, TEXEL1, TEXEL0, LOD_FRACTION, TEXEL0, COMBINED, 0, SHADE, 0, 0, 0, 0, SHADE); break;
#else
#line 29
 case 12: gDPSetCombineLERP(g_displayListCursor++, TEXEL1, TEXEL0, LOD_FRACTION, TEXEL0, TEXEL1, TEXEL0, LOD_FRACTION, TEXEL0, COMBINED, 0, SHADE, 0, 0, 0, 0, SHADE); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 13: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), TEXEL0, 0, SHADE, 0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#else
#line 30
 case 13: gDPSetCombineLERP(g_displayListCursor++, TEXEL0, 0, SHADE, 0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 14: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), TEXEL0, 0, SHADE, 0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, COMBINED, 0, ENVIRONMENT, 0); break;
#else
#line 31
 case 14: gDPSetCombineLERP(g_displayListCursor++, TEXEL0, 0, SHADE, 0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, COMBINED, 0, ENVIRONMENT, 0); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 15: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), TEXEL0, 0, SHADE, 0, TEXEL0, 0, PRIMITIVE, 0, ENVIRONMENT, COMBINED, ENV_ALPHA, COMBINED, 0, 0, 0, COMBINED); break;
#else
#line 32
 case 15: gDPSetCombineLERP(g_displayListCursor++, TEXEL0, 0, SHADE, 0, TEXEL0, 0, PRIMITIVE, 0, ENVIRONMENT, COMBINED, ENV_ALPHA, COMBINED, 0, 0, 0, COMBINED); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 16: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), TEXEL0, 0, SHADE, 0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, ENVIRONMENT, COMBINED, 0, ENVIRONMENT, 0); break;
#else
#line 33
 case 16: gDPSetCombineLERP(g_displayListCursor++, TEXEL0, 0, SHADE, 0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, ENVIRONMENT, COMBINED, 0, ENVIRONMENT, 0); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 17: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), TEXEL0, 0, SHADE, 0, TEXEL0, 0, PRIMITIVE, 0, ENVIRONMENT, COMBINED, ENV_ALPHA, COMBINED, COMBINED, 0, PRIMITIVE, 0); break;
#else
#line 34
 case 17: gDPSetCombineLERP(g_displayListCursor++, TEXEL0, 0, SHADE, 0, TEXEL0, 0, PRIMITIVE, 0, ENVIRONMENT, COMBINED, ENV_ALPHA, COMBINED, COMBINED, 0, PRIMITIVE, 0); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 18: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#else
#line 35
 case 18: gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 19: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), PRIMITIVE, 0, SHADE, 0, 0, 0, 0, PRIMITIVE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#else
#line 36
 case 19: gDPSetCombineLERP(g_displayListCursor++, PRIMITIVE, 0, SHADE, 0, 0, 0, 0, PRIMITIVE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 20: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), PRIMITIVE, 0, SHADE, 0, 0, 0, 0, PRIMITIVE, 0, 0, 0, COMBINED, COMBINED, 0, ENVIRONMENT, 0); break;
#else
#line 37
 case 20: gDPSetCombineLERP(g_displayListCursor++, PRIMITIVE, 0, SHADE, 0, 0, 0, 0, PRIMITIVE, 0, 0, 0, COMBINED, COMBINED, 0, ENVIRONMENT, 0); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 21: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), PRIMITIVE, 0, SHADE, 0, 0, 0, 0, PRIMITIVE, ENVIRONMENT, COMBINED, ENV_ALPHA, COMBINED, 0, 0, 0, COMBINED); break;
#else
#line 38
 case 21: gDPSetCombineLERP(g_displayListCursor++, PRIMITIVE, 0, SHADE, 0, 0, 0, 0, PRIMITIVE, ENVIRONMENT, COMBINED, ENV_ALPHA, COMBINED, 0, 0, 0, COMBINED); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 22: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE, ENVIRONMENT, COMBINED, SHADE, COMBINED, 0, 0, 0, COMBINED); break;
#else
#line 39
 case 22: gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE, ENVIRONMENT, COMBINED, SHADE, COMBINED, 0, 0, 0, COMBINED); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 23: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), PRIMITIVE, 0, SHADE, 0, 0, 0, 0, PRIMITIVE, 0, 0, 0, ENVIRONMENT, COMBINED, 0, ENVIRONMENT, 0); break;
#else
#line 40
 case 23: gDPSetCombineLERP(g_displayListCursor++, PRIMITIVE, 0, SHADE, 0, 0, 0, 0, PRIMITIVE, 0, 0, 0, ENVIRONMENT, COMBINED, 0, ENVIRONMENT, 0); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 24: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0); break;
#else
#line 41
 case 24: gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 25: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE); break;
#else
#line 42
 case 25: gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 26: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ENVIRONMENT, PRIMITIVE, TEXEL1, PRIMITIVE, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#else
#line 43
 case 26: gDPSetCombineLERP(g_displayListCursor++, ENVIRONMENT, PRIMITIVE, TEXEL1, PRIMITIVE, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 27: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), TEXEL0, 0, ENVIRONMENT, 0, TEXEL1, 0, ENVIRONMENT, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#else
#line 44
 case 27: gDPSetCombineLERP(g_displayListCursor++, TEXEL0, 0, ENVIRONMENT, 0, TEXEL1, 0, ENVIRONMENT, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 28: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE); break;
#else
#line 45
 case 28: gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 29: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, TEXEL0, 0, PRIMITIVE, 0, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, TEXEL0, 0, PRIMITIVE, 0); break;
#else
#line 46
 case 29: gDPSetCombineLERP(g_displayListCursor++, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, TEXEL0, 0, PRIMITIVE, 0, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, TEXEL0, 0, PRIMITIVE, 0); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 30: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, PRIMITIVE, 0, 0, 0, 1, 0, 0, 0, PRIMITIVE, 0, 0, 0, 1);
#else
#line 47
 case 30: gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, PRIMITIVE, 0, 0, 0, 1, 0, 0, 0, PRIMITIVE, 0, 0, 0, 1);
#endif
 /* Mode 30 deliberately falls through and emits the mode 31 packet too. */
#if __SIZEOF_POINTER__ > 4
 case 31: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, ENVIRONMENT, 0, 0, 0, 1, 0, 0, 0, ENVIRONMENT, 0, 0, 0, 1); break;
#else
#line 49
 case 31: gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, ENVIRONMENT, 0, 0, 0, 1, 0, 0, 0, ENVIRONMENT, 0, 0, 0, 1); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 32: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ENVIRONMENT, SHADE, TEXEL0, SHADE, SHADE, 0, TEXEL0, 0, ENVIRONMENT, SHADE, TEXEL0, SHADE, SHADE, 0, TEXEL0, 0); break;
#else
#line 50
 case 32: gDPSetCombineLERP(g_displayListCursor++, ENVIRONMENT, SHADE, TEXEL0, SHADE, SHADE, 0, TEXEL0, 0, ENVIRONMENT, SHADE, TEXEL0, SHADE, SHADE, 0, TEXEL0, 0); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 33: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), TEXEL0, 0, SHADE, 0, 0, 0, 0, SHADE, TEXEL0, 0, SHADE, 0, 0, 0, 0, SHADE); break;
#else
#line 51
 case 33: gDPSetCombineLERP(g_displayListCursor++, TEXEL0, 0, SHADE, 0, 0, 0, 0, SHADE, TEXEL0, 0, SHADE, 0, 0, 0, 0, SHADE); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 34: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, 0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#else
#line 52
 case 34: gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, 0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 35: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), TEXEL1, TEXEL0, LOD_FRACTION, TEXEL0, 0, 0, 0, PRIMITIVE, PRIMITIVE, ENVIRONMENT, COMBINED, ENVIRONMENT, 0, 0, 0, COMBINED); break;
#else
#line 53
 case 35: gDPSetCombineLERP(g_displayListCursor++, TEXEL1, TEXEL0, LOD_FRACTION, TEXEL0, 0, 0, 0, PRIMITIVE, PRIMITIVE, ENVIRONMENT, COMBINED, ENVIRONMENT, 0, 0, 0, COMBINED); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 36: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), PRIMITIVE, 0, SHADE, 0, TEXEL1, TEXEL0, LOD_FRACTION, TEXEL0, COMBINED, ENVIRONMENT, COMBINED_ALPHA, ENVIRONMENT, 0, 0, 0, PRIMITIVE); break;
#else
#line 54
 case 36: gDPSetCombineLERP(g_displayListCursor++, PRIMITIVE, 0, SHADE, 0, TEXEL1, TEXEL0, LOD_FRACTION, TEXEL0, COMBINED, ENVIRONMENT, COMBINED_ALPHA, ENVIRONMENT, 0, 0, 0, PRIMITIVE); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 37: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ENVIRONMENT, 0, SHADE, 0, TEXEL1, TEXEL0, LOD_FRACTION, TEXEL0, PRIMITIVE, COMBINED, COMBINED_ALPHA, COMBINED, 0, 0, 0, PRIMITIVE); break;
#else
#line 55
 case 37: gDPSetCombineLERP(g_displayListCursor++, ENVIRONMENT, 0, SHADE, 0, TEXEL1, TEXEL0, LOD_FRACTION, TEXEL0, PRIMITIVE, COMBINED, COMBINED_ALPHA, COMBINED, 0, 0, 0, PRIMITIVE); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 38: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, 1, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#else
#line 56
 case 38: gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, 1, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 39: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, 1, TEXEL0, 0, SHADE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#else
#line 57
 case 39: gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, 1, TEXEL0, 0, SHADE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 40: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), TEXEL0, 0, SHADE, 0, TEXEL0, 0, SHADE, 0, TEXEL0, 0, SHADE, 0, TEXEL0, 0, SHADE, 0); break;
#else
#line 58
 case 40: gDPSetCombineLERP(g_displayListCursor++, TEXEL0, 0, SHADE, 0, TEXEL0, 0, SHADE, 0, TEXEL0, 0, SHADE, 0, TEXEL0, 0, SHADE, 0); break;
#endif
#if __SIZEOF_POINTER__ > 4
 case 41: gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, SHADE, 0, TEXEL0, 0, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, SHADE, 0, TEXEL0, 0); break;
#else
#line 59
 case 41: gDPSetCombineLERP(g_displayListCursor++, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, SHADE, 0, TEXEL0, 0, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, SHADE, 0, TEXEL0, 0); break;
#endif
 }
 }
}






s32 Geometry_SetModePreset(s32 tailEnum) {

    if (g_geometryPreviousCombineMode == tailEnum) {
        return 0;
    }
    g_geometryPreviousCombineMode = tailEnum;

    {
        if ((u32)tailEnum > 30) {
            goto sw_mode_default;
        }
        switch (tailEnum) {
        case 0: goto sw_mode_0;
        case 1: goto sw_mode_1;
        case 2: goto sw_mode_2;
        case 3: goto sw_mode_3;
        case 4: goto sw_mode_4;
        case 5: goto sw_mode_5;
        case 6: goto sw_mode_6;
        case 7: goto sw_mode_7;
        case 8: goto sw_mode_8;
        case 9: goto sw_mode_9;
        case 10: goto sw_mode_10;
        case 11: goto sw_mode_11;
        case 12: goto sw_mode_12;
        case 13: goto sw_mode_13;
        case 14: goto sw_mode_14;
        case 15: goto sw_mode_15;
        case 16: goto sw_mode_16;
        case 17: goto sw_mode_17;
        case 18: goto sw_mode_18;
        case 19: goto sw_mode_19;
        case 20: goto sw_mode_20;
        case 21: goto sw_mode_21;
        case 22: goto sw_mode_22;
        case 23: goto sw_mode_23;
        case 24: goto sw_mode_24;
        case 25: goto sw_mode_25;
        case 26: goto sw_mode_26;
        case 27: goto sw_mode_27;
        case 28: goto sw_mode_28;
        case 29: goto sw_mode_29;
        case 30: goto sw_mode_30;
        }
    }
    switch (tailEnum) {
    case 0: sw_mode_0: {
#if __SIZEOF_POINTER__ > 4
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(0x0C1849D8, 0); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0x0C1849D8, 0); } else { NATIVE_MATERIAL_RENDER(0x0C184A50, 0); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0x0C184A50, 0); }
#else
#line 116
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(0x0C1849D8, 0); gDPSetRenderMode(g_displayListCursor++, 0x0C1849D8, 0); } else { NATIVE_MATERIAL_RENDER(0x0C184A50, 0); gDPSetRenderMode(g_displayListCursor++, 0x0C184A50, 0); }
#endif
        break;
    }
    case 1: sw_mode_1: {
#if __SIZEOF_POINTER__ > 4
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x001049D8); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), g_geometryTranslucentRenderMode, 0x001049D8); } else { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00104A50); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), g_geometryTranslucentRenderMode, 0x00104A50); }
#else
#line 120
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x001049D8); gDPSetRenderMode(g_displayListCursor++, g_geometryTranslucentRenderMode, 0x001049D8); } else { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00104A50); gDPSetRenderMode(g_displayListCursor++, g_geometryTranslucentRenderMode, 0x00104A50); }
#endif
        break;
    }
    case 2: sw_mode_2: {
#if __SIZEOF_POINTER__ > 4
        Gfx *gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 124
        Gfx *gfx = g_displayListCursor++;
#endif
        { NATIVE_MATERIAL_RENDER(0x0C184A50, 0); gDPSetRenderMode(gfx, 0x0C184A50, 0); }
        break;
    }
    case 3: sw_mode_3: {
#if __SIZEOF_POINTER__ > 4
        Gfx *gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 129
        Gfx *gfx = g_displayListCursor++;
#endif
        { NATIVE_MATERIAL_RENDER(0x0C184B50, 0); gDPSetRenderMode(gfx, 0x0C184B50, 0); }
        break;
    }
    case 4: sw_mode_4: {
#if __SIZEOF_POINTER__ > 4
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00104DD8); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), g_geometryTranslucentRenderMode, 0x00104DD8); } else { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00104E50); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), g_geometryTranslucentRenderMode, 0x00104E50); }
#else
#line 134
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00104DD8); gDPSetRenderMode(g_displayListCursor++, g_geometryTranslucentRenderMode, 0x00104DD8); } else { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00104E50); gDPSetRenderMode(g_displayListCursor++, g_geometryTranslucentRenderMode, 0x00104E50); }
#endif
        break;
    }
    case 5: sw_mode_5: {
#if __SIZEOF_POINTER__ > 4
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x001041F8); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), g_geometryTranslucentRenderMode, 0x001041F8); } else { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x001041F0); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), g_geometryTranslucentRenderMode, 0x001041F0); }
#else
#line 138
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x001041F8); gDPSetRenderMode(g_displayListCursor++, g_geometryTranslucentRenderMode, 0x001041F8); } else { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x001041F0); gDPSetRenderMode(g_displayListCursor++, g_geometryTranslucentRenderMode, 0x001041F0); }
#endif
        break;
    }
    case 6: sw_mode_6: {
#if __SIZEOF_POINTER__ > 4
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00113078); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), g_geometryTranslucentRenderMode, 0x00113078); } else { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00113078); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), g_geometryTranslucentRenderMode, 0x00113078); }
#else
#line 142
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00113078); gDPSetRenderMode(g_displayListCursor++, g_geometryTranslucentRenderMode, 0x00113078); } else { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00113078); gDPSetRenderMode(g_displayListCursor++, g_geometryTranslucentRenderMode, 0x00113078); }
#endif
        break;
    }
    case 7: sw_mode_7: {
#if __SIZEOF_POINTER__ > 4
        Gfx *gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 146
        Gfx *gfx = g_displayListCursor++;
#endif
        { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00112E10); gDPSetRenderMode(gfx, g_geometryTranslucentRenderMode, 0x00112E10); }
        break;
    }
    case 8: sw_mode_8: {
#if __SIZEOF_POINTER__ > 4
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00112478); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), g_geometryTranslucentRenderMode, 0x00112478); } else { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00112478); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), g_geometryTranslucentRenderMode, 0x00112478); }
#else
#line 151
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00112478); gDPSetRenderMode(g_displayListCursor++, g_geometryTranslucentRenderMode, 0x00112478); } else { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00112478); gDPSetRenderMode(g_displayListCursor++, g_geometryTranslucentRenderMode, 0x00112478); }
#endif
        break;
    }
    case 9: sw_mode_9: {
#if __SIZEOF_POINTER__ > 4
        Gfx *gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 155
        Gfx *gfx = g_displayListCursor++;
#endif
        { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00112438); gDPSetRenderMode(gfx, g_geometryTranslucentRenderMode, 0x00112438); }
        break;
    }
    case 10: sw_mode_10: {
#if __SIZEOF_POINTER__ > 4
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00112078); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), g_geometryTranslucentRenderMode, 0x00112078); } else { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00112230); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), g_geometryTranslucentRenderMode, 0x00112230); }
#else
#line 160
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00112078); gDPSetRenderMode(g_displayListCursor++, g_geometryTranslucentRenderMode, 0x00112078); } else { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00112230); gDPSetRenderMode(g_displayListCursor++, g_geometryTranslucentRenderMode, 0x00112230); }
#endif
        break;
    }
    case 11: sw_mode_11: {
#if __SIZEOF_POINTER__ > 4
        Gfx *gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 164
        Gfx *gfx = g_displayListCursor++;
#endif
        { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00112038); gDPSetRenderMode(gfx, g_geometryTranslucentRenderMode, 0x00112038); }
        break;
    }
    case 12: sw_mode_12: {
#if __SIZEOF_POINTER__ > 4
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(0x005045D8, 0); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0x005045D8, 0); } else { NATIVE_MATERIAL_RENDER(0x004045D0, 0); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0x004045D0, 0); }
#else
#line 169
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(0x005045D8, 0); gDPSetRenderMode(g_displayListCursor++, 0x005045D8, 0); } else { NATIVE_MATERIAL_RENDER(0x004045D0, 0); gDPSetRenderMode(g_displayListCursor++, 0x004045D0, 0); }
#endif
        break;
    }
    case 13: sw_mode_13: {
#if __SIZEOF_POINTER__ > 4
        Gfx *gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 173
        Gfx *gfx = g_displayListCursor++;
#endif
        { NATIVE_MATERIAL_RENDER(0x00504B50, 0); gDPSetRenderMode(gfx, 0x00504B50, 0); }
        break;
    }
    case 14: sw_mode_14: {
#if __SIZEOF_POINTER__ > 4
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(0x005049D8, 0); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0x005049D8, 0); } else { NATIVE_MATERIAL_RENDER(0x00504A50, 0); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0x00504A50, 0); }
#else
#line 178
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(0x005049D8, 0); gDPSetRenderMode(g_displayListCursor++, 0x005049D8, 0); } else { NATIVE_MATERIAL_RENDER(0x00504A50, 0); gDPSetRenderMode(g_displayListCursor++, 0x00504A50, 0); }
#endif
        break;
    }
    case 15: sw_mode_15: {
#if __SIZEOF_POINTER__ > 4
        Gfx *gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 182
        Gfx *gfx = g_displayListCursor++;
#endif
        { NATIVE_MATERIAL_RENDER(0x00504E50, 0); gDPSetRenderMode(gfx, 0x00504E50, 0); }
        break;
    }
    case 16: sw_mode_16: {
#if __SIZEOF_POINTER__ > 4
        Gfx *gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 187
        Gfx *gfx = g_displayListCursor++;
#endif
        { NATIVE_MATERIAL_RENDER(0x00504B53, 0); gDPSetRenderMode(gfx, 0x00504B53, 0); }
        break;
    }
    case 17: sw_mode_17: {
#if __SIZEOF_POINTER__ > 4
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(0x00553078, 0); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0x00553078, 0); } else { NATIVE_MATERIAL_RENDER(0x00553078, 0); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0x00553078, 0); }
#else
#line 192
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(0x00553078, 0); gDPSetRenderMode(g_displayListCursor++, 0x00553078, 0); } else { NATIVE_MATERIAL_RENDER(0x00553078, 0); gDPSetRenderMode(g_displayListCursor++, 0x00553078, 0); }
#endif
        break;
    }
    case 18: sw_mode_18: {
#if __SIZEOF_POINTER__ > 4
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(0x00553048, 0); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0x00553048, 0); } else { NATIVE_MATERIAL_RENDER(0x0F0A7008, 0); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0x0F0A7008, 0); }
#else
#line 196
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(0x00553048, 0); gDPSetRenderMode(g_displayListCursor++, 0x00553048, 0); } else { NATIVE_MATERIAL_RENDER(0x0F0A7008, 0); gDPSetRenderMode(g_displayListCursor++, 0x0F0A7008, 0); }
#endif
        break;
    }
    case 19: sw_mode_19: {
#if __SIZEOF_POINTER__ > 4
        Gfx *gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 200
        Gfx *gfx = g_displayListCursor++;
#endif
        { NATIVE_MATERIAL_RENDER(0x00504340, 0); gDPSetRenderMode(gfx, 0x00504340, 0); }
        break;
    }
    case 20: sw_mode_20: {
#if __SIZEOF_POINTER__ > 4
        Gfx *gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 205
        Gfx *gfx = g_displayListCursor++;
#endif
        { NATIVE_MATERIAL_RENDER(0, 0); gDPSetRenderMode(gfx, 0, 0); }
        break;
    }
    case 21: sw_mode_21: {
#if __SIZEOF_POINTER__ > 4
        Gfx *gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 210
        Gfx *gfx = g_displayListCursor++;
#endif
        { NATIVE_MATERIAL_RENDER(0x00504240, 0); gDPSetRenderMode(gfx, 0x00504240, 0); }
        break;
    }
    case 22: sw_mode_22: {
#if __SIZEOF_POINTER__ > 4
        Gfx *gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 215
        Gfx *gfx = g_displayListCursor++;
#endif
        { NATIVE_MATERIAL_RENDER(0x0FA54040, 0); gDPSetRenderMode(gfx, 0x0FA54040, 0); }
        break;
    }
    case 23: sw_mode_23: {
#if __SIZEOF_POINTER__ > 4
        Gfx *gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 220
        Gfx *gfx = g_displayListCursor++;
#endif
        { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00104B50); gDPSetRenderMode(gfx, g_geometryTranslucentRenderMode, 0x00104B50); }
        break;
    }
    case 24: sw_mode_24: {
#if __SIZEOF_POINTER__ > 4
        Gfx *gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 225
        Gfx *gfx = g_displayListCursor++;
#endif
        { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00104E50); gDPSetRenderMode(gfx, g_geometryTranslucentRenderMode, 0x00104E50); }
        break;
    }
    case 25: sw_mode_25: {
#if __SIZEOF_POINTER__ > 4
        Gfx *gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 230
        Gfx *gfx = g_displayListCursor++;
#endif
        { NATIVE_MATERIAL_RENDER(0x0C184240, 0); gDPSetRenderMode(gfx, 0x0C184240, 0); }
        break;
    }
    case 26: sw_mode_26: {
#if __SIZEOF_POINTER__ > 4
        Gfx *gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 235
        Gfx *gfx = g_displayListCursor++;
#endif
        { NATIVE_MATERIAL_RENDER(0x0C184340, 0); gDPSetRenderMode(gfx, 0x0C184340, 0); }
        break;
    }
    case 27: sw_mode_27: {
#if __SIZEOF_POINTER__ > 4
        Gfx *gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 240
        Gfx *gfx = g_displayListCursor++;
#endif
        { NATIVE_MATERIAL_RENDER(0x0F0A4000, 0); gDPSetRenderMode(gfx, 0x0F0A4000, 0); }
        break;
    }
    case 28: sw_mode_28: {
#if __SIZEOF_POINTER__ > 4
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(0x00507048, 0); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0x00507048, 0); } else { NATIVE_MATERIAL_RENDER(0x00507040, 0); gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0x00507040, 0); }
#else
#line 245
        if (g_geometryAntialiasingEnabled) { NATIVE_MATERIAL_RENDER(0x00507048, 0); gDPSetRenderMode(g_displayListCursor++, 0x00507048, 0); } else { NATIVE_MATERIAL_RENDER(0x00507040, 0); gDPSetRenderMode(g_displayListCursor++, 0x00507040, 0); }
#endif
        break;
    }
    case 29: sw_mode_29: {
#if __SIZEOF_POINTER__ > 4
        Gfx *gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 249
        Gfx *gfx = g_displayListCursor++;
#endif
        { NATIVE_MATERIAL_RENDER(g_geometryTranslucentRenderMode, 0x00104F50); gDPSetRenderMode(gfx, g_geometryTranslucentRenderMode, 0x00104F50); }
        break;
    }
    case 30: sw_mode_30: {
#if __SIZEOF_POINTER__ > 4
        Gfx *gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 254
        Gfx *gfx = g_displayListCursor++;
#endif
        { NATIVE_MATERIAL_RENDER(g_geometryOpaqueRenderMode, 0x00104F50); gDPSetRenderMode(gfx, g_geometryOpaqueRenderMode, 0x00104F50); }
        break;
    }
    }
sw_mode_default:
    return 1;
}

extern Gfx g_geometryDefaultMaterialDisplayList[], g_geometryAlternateMaterialDisplayList[];
extern void TextLoad_ResetTextureCache(void);
#if __SIZEOF_POINTER__ > 4
extern unsigned char g_particleQuadVertices[4 * 16]; /* the shared particle quad (EFFECTCONTRIBUTION.H), as records */
extern void native_material_intensity(const void *texels, unsigned int width, unsigned int height);
extern void native_material_zbuffer(_Bool on);
extern void native_material_scale(unsigned int scale_s, unsigned int scale_t);
extern void native_view_modelview(const void *record);
extern unsigned long long native_model_submit_vertices(const void *records, unsigned int count,
                                                       const unsigned short *indices, unsigned int index_count);
extern void native_queue_draw(const void *at, unsigned long long id);
#endif
/* Emits a 16 by 16 intensity texture, white tint, matrix and the selected pass list. */
void Geometry_DrawIntensityMask(void *matrix, s32 pass, u32 alpha) {
    Gfx *list;
#if __SIZEOF_POINTER__ > 4
    {
        /* The mask natively (render/native_model.h), as the cartridge's two mask lists draw it: the 16 by 16 I8 mask,
         * clamped, at G_TEXTURE scale 0.5; colour 0 with the alpha of the texel times the primitive (combine mode 34);
         * forced blend in the translucent depth mode (default list) or the decal one (alternate list), with G_ZBUFFER off;
         * on the shared particle quad's four vertices, triangles 0 1 2 and 0 2 3. */
        static const unsigned short quad[6] = {0, 1, 2, 0, 2, 3};
        unsigned long long nativeId;
        native_material_intensity(g_materialIntensityMaskTexture, 16, 16);
        native_material_combine(34);
        native_material_render(pass != 0 ? 0xC8104E50u : 0xC8104B50u, 0);
        native_material_prim(255, 255, 255, alpha);
        native_material_scale(0x8000u, 0x8000u);
        native_material_zbuffer(0);
        native_view_modelview(matrix);
        nativeId = native_model_submit_vertices(g_particleQuadVertices, 4, quad, 6);
        native_material_zbuffer(1);
        if (nativeId != 0) {
            native_queue_draw(GUEST_GET(g_displayListCursor, Gfx *), nativeId);
            g_geometryPreviousCombineMode = -1;
            g_geometryPreviousModePreset = -1;
            TextLoad_ResetTextureCache();
            return;
        }
    }
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_I, G_IM_SIZ_16b, 1, g_materialIntensityMaskTexture);
#else
#line 268
    gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_I, G_IM_SIZ_16b, 1, g_materialIntensityMaskTexture);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_I, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#else
#line 269
    gDPSetTile(g_displayListCursor++, G_IM_FMT_I, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 270
    gDPLoadSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPLoadBlock(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 0, 0, 127, 1024);
#else
#line 271
    gDPLoadBlock(g_displayListCursor++, G_TX_LOADTILE, 0, 0, 127, 1024);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 272
    gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_I, G_IM_SIZ_8b, 2, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#else
#line 273
    gDPSetTile(g_displayListCursor++, G_IM_FMT_I, G_IM_SIZ_8b, 2, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_RENDERTILE, 0, 0, 15 << 2, 15 << 2);
#else
#line 274
    gDPSetTileSize(g_displayListCursor++, G_TX_RENDERTILE, 0, 0, 15 << 2, 15 << 2);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 255, 255, 255, alpha);
#else
#line 275
    gDPSetPrimColor(g_displayListCursor++, 0, 0, 255, 255, 255, alpha);
#endif
#if __SIZEOF_POINTER__ > 4
    gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), matrix, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
#else
#line 276
    gSPMatrix(g_displayListCursor++, matrix, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
#endif
    list = g_geometryDefaultMaterialDisplayList;
#if __SIZEOF_POINTER__ > 4
    gSPDisplayList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ({ if (pass != 0) list = g_geometryAlternateMaterialDisplayList; list; }));
#else
#line 278
    gSPDisplayList(g_displayListCursor++, ({ if (pass != 0) list = g_geometryAlternateMaterialDisplayList; list; }));
#endif
    g_geometryPreviousCombineMode = -1;
    g_geometryPreviousModePreset = -1;
    TextLoad_ResetTextureCache();
}




struct Shared_GfxMaterial {
    u32 flags;
    u8 pad4[3];
    u8 cachedTextureIndex;
    s32 textureResource;
    u8 padC[4];
    u8 primitiveRed;
    u8 primitiveGreen;
    u8 primitiveBlue;
    u8 primitiveAlpha;
    u8 environmentRed;
    u8 environmentGreen;
    u8 environmentBlue;
    u8 environmentAlpha;
    u16 textureMaskS;
    u16 textureMaskT;
};

extern u32 g_gameLoopFrameCount;

void *Textload_RequestTextureVariation(s32 *, s32);
void Textload_ReadTextureAnimationInfo(void *, struct Shared_AnimInfo *);
#if defined(VERSION_US_REV1)
void Textload_LoadTextureFrameTiles(s32 *, void *, s32, s32, s32, s32, s32, s32, s32);
#else
void Textload_LoadTextureFrame(s32 *, void *, s32, s32, s32, s32, s32, s32, s32);
#endif
void Geometry_SetCombineMode(u32);
s32 Geometry_SetModePreset(s32);
void Cache_UnlockResource(void *, void *);
s32 Graphu64_NextRandom(void);

s32 Geometry_SetupMaterial(struct Shared_GfxMaterial *mat, s32 pass) {
    struct Shared_AnimInfo info;
    void *node;
    u32 flags;
    s32 tailEnum;
    s32 a;
    s32 b;
    s32 idx;
    u32 maskS;
    u32 maskT;
    u32 extra;
    u32 extra2;
    u32 mode;

    flags = mat->flags;
    if (g_geometryViewEffect != 0 && (flags & 0x8040) != 0x8000) {
        flags |= 2;
    }
    if ((flags & 0x100) && mat->primitiveAlpha == 0) {
        return 0;
    }
    tailEnum = -1;
    if (mat->textureResource != 0 && !(g_gameSettings.flags & 0x400) && !(g_geometryViewEffect != 0 && (flags & 0x8000))) {
        node = Textload_RequestTextureVariation(&mat->textureResource, pass);
        if (node == 0) {
            return 0;
        }
        Textload_ReadTextureAnimationInfo(node, &info);
        switch (pass) {
            case -2:
                if (info.count < 2) {
                    a = 0;
                    b = 0;
                    break;
                }
#if __SIZEOF_POINTER__ > 4
                idx = (u8)(g_gameLoopFrameCount / GUEST_GET(info.frame, struct Shared_AnimFrame *)->frameDuration);
#else
#line 354
                idx = (u8)(g_gameLoopFrameCount / info.frame->frameDuration);
#endif
#line 355
                if (mat->cachedTextureIndex != idx) {
a = Graphu64_NextRandom() % info.count;
 if (info.variationCount != 0) { b = a; if (b >= info.variationCount) { b = 0; } } else { b = 0; }
                    mat->cachedTextureIndex = idx;
                } else {
                    a = idx % info.count;
                    b = info.variationCount ? idx % info.variationCount : 0;
                }
                break;
            case -1:
#if __SIZEOF_POINTER__ > 4
                idx = g_gameLoopFrameCount / GUEST_GET(info.frame, struct Shared_AnimFrame *)->frameDuration;
#else
#line 365
                idx = g_gameLoopFrameCount / info.frame->frameDuration;
#endif
#line 366
                a = idx % info.count;
                b = (info.variationCount == 0) ? 0 : idx % info.variationCount;
                break;
            default:
                a = pass % info.count;
                if (info.variationCount != 0) {
                    b = pass % info.variationCount;
                } else {
                    b = 0;
                }
                break;
        }
        if (flags & 0x10) {
#if __SIZEOF_POINTER__ > 4
            maskS = 1 << (GUEST_GET(info.frame, struct Shared_AnimFrame *)->shiftS + 6);
#else
#line 379
            maskS = 1 << (info.frame->shiftS + 6);
#endif
#line 380
#if __SIZEOF_POINTER__ > 4
            maskT = 1 << (GUEST_GET(info.frame, struct Shared_AnimFrame *)->shiftT + 6);
#else
#line 380
            maskT = 1 << (info.frame->shiftT + 6);
#endif
#line 381
        } else {
            maskS = mat->textureMaskS;
            maskT = mat->textureMaskT;
        }
        if (flags & 0x20) {
            extra = G_TX_CLAMP;
            extra2 = G_TX_CLAMP;
        } else {
            extra = G_TX_WRAP;
            extra2 = G_TX_WRAP;
        }
        if (flags & 0x800) {
            extra |= G_TX_MIRROR;
            extra2 |= G_TX_MIRROR;
        }
#if defined(VERSION_US_REV1)
        Textload_LoadTextureFrameTiles(&mat->textureResource, node, a, b, maskS, maskT, extra, extra2, 0);
    #else
        Textload_LoadTextureFrame(&mat->textureResource, node, a, b, maskS, maskT, extra, extra2, 0);
    #endif
        if (flags & 0x2000) {
#if __SIZEOF_POINTER__ > 4
            gDPSetTextureLOD(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TL_LOD);
#else
#line 402
            gDPSetTextureLOD(g_displayListCursor++, G_TL_LOD);
#endif
        }
        if (g_geometryViewEffect != 0) {
            u32 avg = (u32)(mat->primitiveRed + mat->primitiveGreen + mat->primitiveBlue) / 3;
#if __SIZEOF_POINTER__ > 4
            { NATIVE_MATERIAL_PRIM(0, 0, avg, mat->primitiveAlpha); gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), GUEST_GET(info.frame, struct Shared_AnimFrame *)->primitiveMinimumLod, 0, 0, 0, avg, mat->primitiveAlpha); }
#else
#line 406
            { NATIVE_MATERIAL_PRIM(0, 0, avg, mat->primitiveAlpha); gDPSetPrimColor(g_displayListCursor++, info.frame->primitiveMinimumLod, 0, 0, 0, avg, mat->primitiveAlpha); }
#endif
#line 407
        } else {
#if __SIZEOF_POINTER__ > 4
            { NATIVE_MATERIAL_PRIM(mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, mat->primitiveAlpha); gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), GUEST_GET(info.frame, struct Shared_AnimFrame *)->primitiveMinimumLod, 0, mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, mat->primitiveAlpha); }
#else
#line 408
            { NATIVE_MATERIAL_PRIM(mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, mat->primitiveAlpha); gDPSetPrimColor(g_displayListCursor++, info.frame->primitiveMinimumLod, 0, mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, mat->primitiveAlpha); }
#endif
#line 409
        }
        if (flags & 0x400) {
            if (g_geometryViewEffect != 0) {
                u32 avg = (u32)(mat->environmentRed + mat->environmentGreen + mat->environmentBlue) / 3;
#if __SIZEOF_POINTER__ > 4
                { NATIVE_MATERIAL_ENV(0, 0, avg, g_menuModelFillEnabled == 0 ? mat->primitiveAlpha : g_menuModelFillColor[3]); gDPSetEnvColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, avg, g_menuModelFillEnabled == 0 ? mat->primitiveAlpha : g_menuModelFillColor[3]); }
#else
#line 413
                { NATIVE_MATERIAL_ENV(0, 0, avg, g_menuModelFillEnabled == 0 ? mat->primitiveAlpha : g_menuModelFillColor[3]); gDPSetEnvColor(g_displayListCursor++, 0, 0, avg, g_menuModelFillEnabled == 0 ? mat->primitiveAlpha : g_menuModelFillColor[3]); }
#endif
            } else {
#if __SIZEOF_POINTER__ > 4
                { NATIVE_MATERIAL_ENV(mat->environmentRed, mat->environmentGreen, mat->environmentBlue, g_menuModelFillEnabled == 0 ? mat->primitiveAlpha : g_menuModelFillColor[3]); gDPSetEnvColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), mat->environmentRed, mat->environmentGreen, mat->environmentBlue, g_menuModelFillEnabled == 0 ? mat->primitiveAlpha : g_menuModelFillColor[3]); }
#else
#line 415
                { NATIVE_MATERIAL_ENV(mat->environmentRed, mat->environmentGreen, mat->environmentBlue, g_menuModelFillEnabled == 0 ? mat->primitiveAlpha : g_menuModelFillColor[3]); gDPSetEnvColor(g_displayListCursor++, mat->environmentRed, mat->environmentGreen, mat->environmentBlue, g_menuModelFillEnabled == 0 ? mat->primitiveAlpha : g_menuModelFillColor[3]); }
#endif
            }
            if (flags & 2) {
                if (!(flags & 0x1000)) {
                    Geometry_SetCombineMode(2);
                } else if (g_menuModelFillEnabled == 0) {
                    Geometry_SetCombineMode(0);
                } else {
                    Geometry_SetCombineMode(1);
                }
            } else if (!(flags & 0x1000)) {
                Geometry_SetCombineMode(4);
            } else {
                Geometry_SetCombineMode(3);
            }
            Cache_UnlockResource(0, node);
        } else if (flags & 2) {
            if (flags & 0x2000) {
#if __SIZEOF_POINTER__ > 4
                switch (GUEST_GET(info.frame, struct Shared_AnimFrame *)->materialCombineKind) {
#else
#line 433
                switch (info.frame->materialCombineKind) {
#endif
#line 434
                    case 4:
                    case 5:
#if __SIZEOF_POINTER__ > 4
                        { NATIVE_MATERIAL_ENV(mat->environmentRed, mat->environmentGreen, mat->environmentBlue, mat->environmentAlpha); gDPSetEnvColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), mat->environmentRed, mat->environmentGreen, mat->environmentBlue, mat->environmentAlpha); }
#else
#line 436
                        { NATIVE_MATERIAL_ENV(mat->environmentRed, mat->environmentGreen, mat->environmentBlue, mat->environmentAlpha); gDPSetEnvColor(g_displayListCursor++, mat->environmentRed, mat->environmentGreen, mat->environmentBlue, mat->environmentAlpha); }
#endif
                        Geometry_SetCombineMode(35);
                        break;
                    default:
                        Geometry_SetCombineMode(5);
                        break;
                }
            } else if (g_menuModelFillEnabled == 0) {
                Geometry_SetCombineMode(6);
            } else {
#if __SIZEOF_POINTER__ > 4
                { NATIVE_MATERIAL_ENV(g_menuModelFillColor[0], g_menuModelFillColor[1], g_menuModelFillColor[2], g_menuModelFillColor[3]); gDPSetEnvColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), g_menuModelFillColor[0], g_menuModelFillColor[1], g_menuModelFillColor[2], g_menuModelFillColor[3]); }
#else
#line 446
                { NATIVE_MATERIAL_ENV(g_menuModelFillColor[0], g_menuModelFillColor[1], g_menuModelFillColor[2], g_menuModelFillColor[3]); gDPSetEnvColor(g_displayListCursor++, g_menuModelFillColor[0], g_menuModelFillColor[1], g_menuModelFillColor[2], g_menuModelFillColor[3]); }
#endif
                switch (g_menuModelFillEnabled) {
                    case 1:
                    case 2:
                        Geometry_SetCombineMode(7);
                        break;
                    case 3:
                        Geometry_SetCombineMode(8);
                        break;
                    case 7:
                        Geometry_SetCombineMode(9);
                        break;
                    case 4:
                    case 5:
                        Geometry_SetCombineMode(10);
                        break;
                    case 6:
#if __SIZEOF_POINTER__ > 4
                        { NATIVE_MATERIAL_PRIM(mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, g_menuModelFillColor[4]); gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, g_menuModelFillColor[4]); }
#else
#line 463
                        { NATIVE_MATERIAL_PRIM(mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, g_menuModelFillColor[4]); gDPSetPrimColor(g_displayListCursor++, 0, 0, mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, g_menuModelFillColor[4]); }
#endif
                        Geometry_SetCombineMode(11);
                        break;
                    default:
                        break;
                }
            }
            Cache_UnlockResource(0, node);
        } else {
            if (flags & 0x2000) {
#if __SIZEOF_POINTER__ > 4
                switch (GUEST_GET(info.frame, struct Shared_AnimFrame *)->materialCombineKind) {
#else
#line 473
                switch (info.frame->materialCombineKind) {
#endif
#line 474
                    case 4:
#if __SIZEOF_POINTER__ > 4
                        { NATIVE_MATERIAL_ENV(mat->environmentRed, mat->environmentGreen, mat->environmentBlue, mat->environmentAlpha); gDPSetEnvColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), mat->environmentRed, mat->environmentGreen, mat->environmentBlue, mat->environmentAlpha); }
#else
#line 475
                        { NATIVE_MATERIAL_ENV(mat->environmentRed, mat->environmentGreen, mat->environmentBlue, mat->environmentAlpha); gDPSetEnvColor(g_displayListCursor++, mat->environmentRed, mat->environmentGreen, mat->environmentBlue, mat->environmentAlpha); }
#endif
                        Geometry_SetCombineMode(37);
                        break;
                    case 5:
#if __SIZEOF_POINTER__ > 4
                        { NATIVE_MATERIAL_ENV(mat->environmentRed, mat->environmentGreen, mat->environmentBlue, mat->environmentAlpha); gDPSetEnvColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), mat->environmentRed, mat->environmentGreen, mat->environmentBlue, mat->environmentAlpha); }
#else
#line 479
                        { NATIVE_MATERIAL_ENV(mat->environmentRed, mat->environmentGreen, mat->environmentBlue, mat->environmentAlpha); gDPSetEnvColor(g_displayListCursor++, mat->environmentRed, mat->environmentGreen, mat->environmentBlue, mat->environmentAlpha); }
#endif
                        Geometry_SetCombineMode(36);
                        break;
                    default:
                        Geometry_SetCombineMode(12);
                        break;
                }
            } else if (g_menuModelFillEnabled == 0) {
                Geometry_SetCombineMode(13);
            } else {
#if __SIZEOF_POINTER__ > 4
                { NATIVE_MATERIAL_ENV(g_menuModelFillColor[0], g_menuModelFillColor[1], g_menuModelFillColor[2], g_menuModelFillColor[3]); gDPSetEnvColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), g_menuModelFillColor[0], g_menuModelFillColor[1], g_menuModelFillColor[2], g_menuModelFillColor[3]); }
#else
#line 489
                { NATIVE_MATERIAL_ENV(g_menuModelFillColor[0], g_menuModelFillColor[1], g_menuModelFillColor[2], g_menuModelFillColor[3]); gDPSetEnvColor(g_displayListCursor++, g_menuModelFillColor[0], g_menuModelFillColor[1], g_menuModelFillColor[2], g_menuModelFillColor[3]); }
#endif
                switch (g_menuModelFillEnabled) {
                    case 1:
                    case 2:
                        Geometry_SetCombineMode(14);
                        break;
                    case 3:
                        Geometry_SetCombineMode(15);
                        break;
                    case 7:
                        Geometry_SetCombineMode(9);
                        break;
                    case 4:
                    case 5:
                        Geometry_SetCombineMode(16);
                        break;
                    case 6:
#if __SIZEOF_POINTER__ > 4
                        { NATIVE_MATERIAL_PRIM(mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, g_menuModelFillColor[4]); gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, g_menuModelFillColor[4]); }
#else
#line 506
                        { NATIVE_MATERIAL_PRIM(mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, g_menuModelFillColor[4]); gDPSetPrimColor(g_displayListCursor++, 0, 0, mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, g_menuModelFillColor[4]); }
#endif
                        Geometry_SetCombineMode(17);
                        break;
                    default:
                        break;
                }
            }
            Cache_UnlockResource(0, node);
        }
    } else {
#if __SIZEOF_POINTER__ > 4
        gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 516
        gDPPipeSync(g_displayListCursor++);
#endif
        if (g_primitiveColorOverrideEnabled != 0) {
            if (g_primitiveAlphaOverrideEnabled != 0) {
#if __SIZEOF_POINTER__ > 4
                { NATIVE_MATERIAL_PRIM(g_primitiveColorOverrideRed, g_primitiveColorOverrideGreen, g_primitiveColorOverrideBlue, g_primitiveAlphaOverride); gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, g_primitiveColorOverrideRed, g_primitiveColorOverrideGreen, g_primitiveColorOverrideBlue, g_primitiveAlphaOverride); }
#else
#line 519
                { NATIVE_MATERIAL_PRIM(g_primitiveColorOverrideRed, g_primitiveColorOverrideGreen, g_primitiveColorOverrideBlue, g_primitiveAlphaOverride); gDPSetPrimColor(g_displayListCursor++, 0, 0, g_primitiveColorOverrideRed, g_primitiveColorOverrideGreen, g_primitiveColorOverrideBlue, g_primitiveAlphaOverride); }
#endif
            } else {
#if __SIZEOF_POINTER__ > 4
                { NATIVE_MATERIAL_PRIM(g_primitiveColorOverrideRed, g_primitiveColorOverrideGreen, g_primitiveColorOverrideBlue, mat->primitiveAlpha); gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, g_primitiveColorOverrideRed, g_primitiveColorOverrideGreen, g_primitiveColorOverrideBlue, mat->primitiveAlpha); }
#else
#line 521
                { NATIVE_MATERIAL_PRIM(g_primitiveColorOverrideRed, g_primitiveColorOverrideGreen, g_primitiveColorOverrideBlue, mat->primitiveAlpha); gDPSetPrimColor(g_displayListCursor++, 0, 0, g_primitiveColorOverrideRed, g_primitiveColorOverrideGreen, g_primitiveColorOverrideBlue, mat->primitiveAlpha); }
#endif
            }
        } else if (g_primitiveAlphaOverrideEnabled != 0) {
#if __SIZEOF_POINTER__ > 4
            { NATIVE_MATERIAL_PRIM(mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, g_primitiveAlphaOverride); gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, g_primitiveAlphaOverride); }
#else
#line 524
            { NATIVE_MATERIAL_PRIM(mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, g_primitiveAlphaOverride); gDPSetPrimColor(g_displayListCursor++, 0, 0, mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, g_primitiveAlphaOverride); }
#endif
        } else if (flags & 0x8000) {
            if (flags & 0x40) {
#if __SIZEOF_POINTER__ > 4
                { NATIVE_MATERIAL_PRIM(255, 0, 0, mat->primitiveAlpha); gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 255, 0, 0, mat->primitiveAlpha); }
#else
#line 527
                { NATIVE_MATERIAL_PRIM(255, 0, 0, mat->primitiveAlpha); gDPSetPrimColor(g_displayListCursor++, 0, 0, 255, 0, 0, mat->primitiveAlpha); }
#endif
            } else {
#if __SIZEOF_POINTER__ > 4
                { NATIVE_MATERIAL_PRIM(255, 255, 0, mat->primitiveAlpha); gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 255, 255, 0, mat->primitiveAlpha); }
#else
#line 529
                { NATIVE_MATERIAL_PRIM(255, 255, 0, mat->primitiveAlpha); gDPSetPrimColor(g_displayListCursor++, 0, 0, 255, 255, 0, mat->primitiveAlpha); }
#endif
            }
        } else {
#if __SIZEOF_POINTER__ > 4
            { NATIVE_MATERIAL_PRIM(mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, mat->primitiveAlpha); gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, mat->primitiveAlpha); }
#else
#line 532
            { NATIVE_MATERIAL_PRIM(mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, mat->primitiveAlpha); gDPSetPrimColor(g_displayListCursor++, 0, 0, mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, mat->primitiveAlpha); }
#endif
        }
#if __SIZEOF_POINTER__ > 4
        { NATIVE_MATERIAL_UNTEXTURED(); gSPTexture(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, 0, 0); }
#else
#line 534
        { NATIVE_MATERIAL_UNTEXTURED(); gSPTexture(g_displayListCursor++, 0, 0, 0, 0, 0); }
#endif
        if (flags & 2) {
            Geometry_SetCombineMode(18);
        } else if (g_menuModelFillEnabled == 0) {
            Geometry_SetCombineMode(19);
        } else {
#if __SIZEOF_POINTER__ > 4
            { NATIVE_MATERIAL_ENV(g_menuModelFillColor[0], g_menuModelFillColor[1], g_menuModelFillColor[2], g_menuModelFillColor[3]); gDPSetEnvColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), g_menuModelFillColor[0], g_menuModelFillColor[1], g_menuModelFillColor[2], g_menuModelFillColor[3]); }
#else
#line 540
            { NATIVE_MATERIAL_ENV(g_menuModelFillColor[0], g_menuModelFillColor[1], g_menuModelFillColor[2], g_menuModelFillColor[3]); gDPSetEnvColor(g_displayListCursor++, g_menuModelFillColor[0], g_menuModelFillColor[1], g_menuModelFillColor[2], g_menuModelFillColor[3]); }
#endif
            switch (g_menuModelFillEnabled) {
                case 1:
                case 2:
                    Geometry_SetCombineMode(20);
                    break;
                case 3:
                    Geometry_SetCombineMode(21);
                    break;
                case 7:
                    Geometry_SetCombineMode(22);
                    break;
                case 4:
                case 5:
                    Geometry_SetCombineMode(23);
                    break;
                case 6:
#if __SIZEOF_POINTER__ > 4
                    { NATIVE_MATERIAL_PRIM(mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, g_menuModelFillColor[4]); gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, g_menuModelFillColor[4]); }
#else
#line 557
                    { NATIVE_MATERIAL_PRIM(mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, g_menuModelFillColor[4]); gDPSetPrimColor(g_displayListCursor++, 0, 0, mat->primitiveRed, mat->primitiveGreen, mat->primitiveBlue, g_menuModelFillColor[4]); }
#endif
                    Geometry_SetCombineMode(17);
                    break;
                default:
                    break;
            }
        }
    }
    if ((flags & 0x100) || g_menuModelFillEnabled == 1 || g_menuModelFillEnabled == 4 || g_menuModelFillEnabled == 6) {
        if (g_menuModelFillEnabled == 0) {
            tailEnum = 3;
            if (!(flags & 0x1000)) {
                tailEnum = 1;
                if (flags & 0x200) {
                    tailEnum = 4;
                }
            }
        } else {
            tailEnum = 5;
            if (flags & 0x1000) {
                tailEnum = 3;
            }
        }
    } else if (flags & 0x80) {
        Geometry_SetModePreset(6);
    } else {
        tailEnum = 7;
        if (!(flags & 0x200)) {
            if (g_geometryTextureFilterOverride != 0) {
                tailEnum = 9;
                if (g_geometryTexturePerspectiveOverride != 0) {
                    tailEnum = 8;
                }
            } else {
                tailEnum = 11;
                if (g_geometryTexturePerspectiveOverride != 0) {
                    tailEnum = 10;
                }
            }
        }
    }
    if (tailEnum != -1) {
        Geometry_SetModePreset(tailEnum);
    }
    mode = 0x260404;
    if (flags & 0x1000) {
        mode |= g_geometryEffectGeometryMode;
    }
#if __SIZEOF_POINTER__ > 4
    gSPGeometryMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), mode, 0);
#else
#line 605
    gSPGeometryMode(g_displayListCursor++, mode, 0);
#endif
    mode = 0;
    if (!(flags & 0x1000)) {
        mode = g_geometryEffectGeometryMode;
    }
    if (g_menuModelFillEnabled == 7) {
        mode |= 0x20000;
    }
    if (!(flags & 0x42)) {
        mode |= 0x20000;
    }
    mode |= 0x200004;
    if (!(flags & 4)) {
        mode |= 0x400;
    }
    if (flags & 0x10) {
        mode |= 0x60000;
    }
#if __SIZEOF_POINTER__ > 4
    gSPGeometryMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, mode);
#else
#line 623
    gSPGeometryMode(g_displayListCursor++, 0, mode);
#endif
    return 1;
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_GEOMETRY_GEOMETRY_SETUPMATERIAL_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_GEOMETRY_GEOMETRY_SETUPMATERIAL_C.H"
#endif
#endif
/* end of guest layout checks */

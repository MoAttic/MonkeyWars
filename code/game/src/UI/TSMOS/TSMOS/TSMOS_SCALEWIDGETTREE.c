#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "COMMON/STATEPAIR.H"
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/INTEGERSTATE530.H"
#include "COMMON/RECORD.H"
#include "COMMON/SLOTRECATCV1.H"
#include "COMMON/TEXTURE.H"
#include "FRONTEND/NODE_GETIMAGETEXTURE.H"
#include "MENU/GFX/GFX_SHUTDOWNFRONTENDSERVICES.H"
#include "RESMGR/TSMOS_SHUTDOWNFRONTEND.H"
#include "RESMGR/FRAME_HEAP_LIFETIME.H"

void Tsmos_ShutdownFrontend(void) {
    extern int g_frontendShutdownState;
#define g_frontendShutdownState STORAGE_VIEW(g_frontendShutdownState, struct Triple)
    s32 *selected;
    Menu_DestroyScreenManager();
    Node_CloseResourceArchive();
    ESmem_FreeFrameHeaps();
    Gfx_ShutdownFrontendServices();
    selected = &g_frontendShutdownState.z;
    *selected = 0;
    Tsmos_DeactivateControllerState();
    g_frontendShutdownState.x = 0;
}

extern f32 g_frontendWidgetHorizontalScale, g_frontendWidgetVerticalScale;

void Tsmos_ScaleWidgetTree(Widget *widget, Widget *parent) {
    if (widget != 0) {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(widget->next)!= 0) Tsmos_ScaleWidgetTree(GUEST_GET(widget->next, struct Widget *), parent);
#else
#line 32
        if (widget->next != 0) Tsmos_ScaleWidgetTree(widget->next, parent);
#endif
#line 33
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(widget->child)!= 0) Tsmos_ScaleWidgetTree(GUEST_GET(widget->child, struct Widget *), widget);
#else
#line 33
        if (widget->child != 0) Tsmos_ScaleWidgetTree(widget->child, widget);
#endif
#line 34
        if (widget->kind == 8) {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(widget->links[0])!= 0) Tsmos_ScaleWidgetTree(GUEST_GET(widget->links[0], struct Widget *), widget);
#else
#line 35
            if (widget->links[0] != 0) Tsmos_ScaleWidgetTree(widget->links[0], widget);
#endif
#line 36
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(widget->links[2])!= 0) Tsmos_ScaleWidgetTree(GUEST_GET(widget->links[2], struct Widget *), widget);
#else
#line 36
            if (widget->links[2] != 0) Tsmos_ScaleWidgetTree(widget->links[2], widget);
#endif
#line 37
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(widget->links[1])!= 0) Tsmos_ScaleWidgetTree(GUEST_GET(widget->links[1], struct Widget *), widget);
#else
#line 37
            if (widget->links[1] != 0) Tsmos_ScaleWidgetTree(widget->links[1], widget);
#endif
#line 38
        }
        if (widget->scaled == 0) {
            f32 factorX = g_frontendWidgetHorizontalScale;
            f32 factorY = g_frontendWidgetVerticalScale;
            if (widget->kind == 4) {
                widget->scaleX = factorX;
                widget->scaleY = factorY;
            } else {
                f32 value;
                s32 x, y, width, height;
                value = (f32)widget->x * factorX;
                x = (s32)value;
                value = (f32)widget->y * factorY;
                y = (s32)value;
                value = (f32)widget->width * factorX;
                width = (s32)value;
                value = (f32)widget->height * factorY;
                height = (s32)value;
                widget->x = x;
                widget->y = y;
                widget->width = width;
                widget->height = height;
            }
            widget->scaled = 1;
        }
    }
}

#if defined(VERSION_US)
unsigned int k_TsmosScalewidgettreeEncodedWords[1] = {
    0x41445F52,
};
#endif

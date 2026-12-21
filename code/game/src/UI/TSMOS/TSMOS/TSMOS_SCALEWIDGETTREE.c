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
extern int g_frontendActiveState;
    Menu_DestroyScreenManager();
    Node_CloseResourceArchive();
    ESmem_FreeFrameHeaps();
    Gfx_ShutdownFrontendServices();
    g_frontendActiveState = 0;
    Tsmos_DeactivateControllerState();
    g_frontendShutdownState = 0;
}

extern f32 g_frontendWidgetHorizontalScale, g_frontendWidgetVerticalScale;

void Tsmos_ScaleWidgetTree(Widget *widget, Widget *parent) {
    if (widget != 0) {
        if (((uintptr_t)(widget->next))!= 0) Tsmos_ScaleWidgetTree(((struct Widget *)(widget->next)), parent);
#line 33
        if (((uintptr_t)(widget->child))!= 0) Tsmos_ScaleWidgetTree(((struct Widget *)(widget->child)), widget);
#line 34
        if (widget->kind == 8) {
            if (((uintptr_t)(widget->links[0]))!= 0) Tsmos_ScaleWidgetTree(((struct Widget *)(widget->links[0])), widget);
#line 36
            if (((uintptr_t)(widget->links[2]))!= 0) Tsmos_ScaleWidgetTree(((struct Widget *)(widget->links[2])), widget);
#line 37
            if (((uintptr_t)(widget->links[1]))!= 0) Tsmos_ScaleWidgetTree(((struct Widget *)(widget->links[1])), widget);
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

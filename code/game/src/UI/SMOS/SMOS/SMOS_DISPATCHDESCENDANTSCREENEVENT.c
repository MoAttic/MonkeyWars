#include "COMMON/INTEGERSTATE530.H"
#include "COMMON/OBJRECAT3CV2.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/CALLBACK.H"
#include "MATH/MENU.H"
#include "include_asm.h"

void Smos_DispatchDescendantScreenEvent(ScreenEventTreeNode *node, s32 event, s32 source, s32 control, s32 extra,
                   s32 depth) {
    ScreenManager *context;
    s32 saved;
    s32 valid;
    s32 *value;

    if (node != 0) {
        context = g_screenManager;
        saved = context->handled;
        context->handled = 0;
        value = &context->handled;
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(node->left)!= 0) {
#else
#line 21
        if (node->left != 0) {
#endif
#line 22
#if __SIZEOF_POINTER__ > 4
            Smos_DispatchDescendantScreenEvent(GUEST_GET(node->left, ScreenEventTreeNode *), event, source, control, extra, depth + 1);
#else
#line 22
            Smos_DispatchDescendantScreenEvent(node->left, event, source, control, extra, depth + 1);
#endif
#line 23
        }
        if (context->handled == 0) {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(node->right)!= 0) {
#else
#line 25
            if (node->right != 0) {
#endif
#line 26
#if __SIZEOF_POINTER__ > 4
                Smos_DispatchDescendantScreenEvent(GUEST_GET(node->right, ScreenEventTreeNode *), event, source, control, extra, depth + 1);
#else
#line 26
                Smos_DispatchDescendantScreenEvent(node->right, event, source, control, extra, depth + 1);
#endif
#line 27
            }
            if ((context->handled == 0) && (depth > 0) && (node->value != -1) &&
                (node->type >= 9U)) {
                valid = 1;
                if (((event == 3592) && ((node->flags | 2) == 0)) ||
                    ((event == 3593) && ((node->flags | 4) == 0))) {
                    valid = 0;
                }
                if (valid != 0) {
                    GetMenuScreenOwner();
                    Menu_RouteElementEvent(node->value, event, source, control, extra);
                }
            }
        }
        *value = saved;
    }
}

void *Smos_GetScreenManager(void) {
    return g_screenManager;
}

#if defined(VERSION_DE)
unsigned char g_SmosDispatchdescendantscreeneventTrailingBytes[12] = { 0xC6, 0x00, 0x00, 0x08, 0x02, 0x00, 0x20, 0x21, 0x0C, 0x09, 0x34, 0x99 };
#endif


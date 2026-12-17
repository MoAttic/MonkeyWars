#ifndef MATH_SHARED_WIDGETIDE_H
#define MATH_SHARED_WIDGETIDE_H
/* Phase1 source candidate; contract holds and immutable inputs in per-function JSON. */
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/INTEGERSTATE530.H"
struct Shared_WidgetIdE { u8 pad0[0xE]; u16 id; };











static inline WidgetCallback Menu_FindKindDrawHandler(s32 id) {
    struct MenuHandlerEntry *h = g_screenManager->handlers;
    s32 i;

    for (i = 0; i < 64; i++, h++) {
        if (h->id == id) {
#if __SIZEOF_POINTER__ > 4
            return GUEST_GET_CB(h->draw_handler, WidgetCallback);
#else
#line 25
            return (WidgetCallback)h->draw_handler;
#endif
#line 26
        }
    }
    return 0;
}

/* Finds the widget's handler by identifier and, if present, calls it with the widget and the by-value event arguments. */
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MATH_SHARED_WIDGETIDE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MATH_SHARED_WIDGETIDE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

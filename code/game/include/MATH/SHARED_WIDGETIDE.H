#ifndef MATH_SHARED_WIDGETIDE_H
#define MATH_SHARED_WIDGETIDE_H
/* Phase1 source candidate; contract holds and immutable inputs in per-function JSON. */
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/INTEGERSTATE530.H"












static inline WidgetCallback Menu_FindKindDrawHandler(s32 id) {
    struct MenuHandlerEntry *h = g_screenManager->handlers;
    s32 i;

    for (i = 0; i < 64; i++, h++) {
        if (h->id == id) {
            return ((WidgetCallback)(h->draw_handler));
#line 26
        }
    }
    return 0;
}

/* Finds the widget's handler by identifier and, if present, calls it with the widget and the by-value event arguments. */
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

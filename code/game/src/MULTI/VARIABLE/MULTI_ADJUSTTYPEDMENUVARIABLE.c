#include "COMMON/PLAYERRECAT64E.H"
#include "MULTI/INITIAL.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SHARED_DEBUGFIELD.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "COMMON/SHARED_MENUSELECTION.H"
#include <stdio.h>
#include "MULTI/VARIABLE/MULTI_ADJUSTTYPEDMENUVARIABLE.H"

/** Sizes of the debug value and label buffers. */
static constexpr size_t DEBUG_VALUE_BYTES = 42;
static constexpr size_t DEBUG_LABEL_BYTES = 64;


/* Read the descriptor's runtime value type and format the scaled value. */
char *Menu_GetDynamicItemText(MenuBuildEntry *widget) {
    Shared_DebugField *field = widget == nullptr ? nullptr : (Shared_DebugField *)(widget->resource);
    void *value = field == nullptr || field->get == nullptr ? nullptr : ((void * (*)(void))(field->get))();
    f32 number;

    if (value == nullptr) {
        g_debugVariableLabelBuffer[0] = '\0';
        return g_debugVariableLabelBuffer;
    }
    switch (field->type) {
    default: number = 0.0f; break;
    case 0: { f32 *p = value; number = *p; break; }
    case 3: { s8 *p = value; number = *p; break; }
    case 4: { s16 *p = value; number = *p; break; }
    case 1:
    case 2:
    case 5: { s32 *p = value; number = (f32)*p; break; }
    case 6: { u8 *p = value; number = *p; break; }
    case 7: { u16 *p = value; number = *p; break; }
    case 8: { u32 *p = value; number = (f32)*p; break; }
    }
    number /= field->scale;
    (void)snprintf(g_debugVariableValueBuffer, DEBUG_VALUE_BYTES, "%3.2f", (f64)number);
    if (((uintptr_t)(field->name))!= 0) {
#line 29
        (void)snprintf(g_debugVariableLabelBuffer, DEBUG_LABEL_BYTES, "%s %s", (char *)field->name, g_debugVariableValueBuffer);
    } else {
        (void)snprintf(g_debugVariableLabelBuffer, DEBUG_LABEL_BYTES, "%s", g_debugVariableValueBuffer);
    }
    return g_debugVariableLabelBuffer;
}


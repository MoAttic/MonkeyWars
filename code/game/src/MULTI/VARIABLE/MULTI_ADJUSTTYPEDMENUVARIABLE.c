#include "COMMON/PLAYERRECAT64E.H"
#include "MULTI/INITIAL.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SHARED_DEBUGFIELD.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "COMMON/SHARED_MENUSELECTION.H"
#include <stdio.h>

/** Sizes of the debug value and label buffers. */
static constexpr size_t DEBUG_VALUE_BYTES = 42;
static constexpr size_t DEBUG_LABEL_BYTES = 64;


/* Read the descriptor's runtime value type and format the scaled value. */
char *Menu_GetDynamicItemText(MenuBuildEntry *widget) {
    Shared_DebugField *field = ((Shared_DebugField *)(widget->resource));
#line 12
    void *value = ((void * (*)(void))(field->get))();
#line 13
    f32 number;
    switch (field->type) {
    default: number = 0.0f; break;
    case 0: { f32 *p = value; number = *p; break; }
    case 3: { s8 *p = value; number = *p; break; }
    case 4: { s16 *p = value; number = *p; break; }
    case 1:
    case 2:
    case 5: { s32 *p = value; number = *p; break; }
    case 6: { u8 *p = value; number = *p; break; }
    case 7: { u16 *p = value; number = *p; break; }
    case 8: { u32 *p = value; number = (f64)*p; break; }
    }
    number /= field->scale;
    (void)snprintf(g_debugVariableValueBuffer, DEBUG_VALUE_BYTES, g_debugVariableValueFormat, (f64)number);
    if (((uintptr_t)(field->name))!= 0) {
#line 29
        (void)snprintf(g_debugVariableLabelBuffer, DEBUG_LABEL_BYTES, g_debugVariableNamedFormat, field->name, g_debugVariableValueBuffer);
    } else {
        (void)snprintf(g_debugVariableLabelBuffer, DEBUG_LABEL_BYTES, g_debugVariableUnnamedFormat, g_debugVariableValueBuffer);
    }
    return g_debugVariableLabelBuffer;
}

s32 Multi_AdjustTypedMenuVariable(TypedMenuVariableView *widget, Shared_MenuInput *menuInput) {
    void *writeValue;
    void *readValue;
    f32 unusedFloatValue;
    f32 unusedFloatResult;
    f32 adjustedValue;
    f64 unusedDoubleValue;
    s32 unusedComparison;
    u32 readValueType;
    u32 writeValueType;
    struct Variable *readDescriptor;
    struct Variable *writeDescriptor;

    readDescriptor = ((struct Variable *)(widget->variable));
#line 50
    readValue = ((void * (*)())(readDescriptor->accessor))();
#line 51
    readValueType = readDescriptor->valueType;
    switch (readValueType) {
    default:
        adjustedValue = 0.0f;
        break;
    case 0:
        adjustedValue = *(float *)readValue;
        break;
    case 3:
        adjustedValue = (f32) *(signed char *)readValue;
        break;
    case 4:
        adjustedValue = (f32) *(short *)readValue;
        break;
    case 1:
    case 2:
    case 5:
        adjustedValue = (f32) *(int *)readValue;
        break;
    case 6:
        adjustedValue = (f32) *(unsigned char *)readValue;
        break;
    case 7:
        adjustedValue = (f32) *(unsigned short *)readValue;
        break;
    case 8:
        adjustedValue = (float)*(unsigned int *)readValue;
        break;
    }
    if (Control_IsLeftPressed(((struct ControllerProfile *)(menuInput->buttons))) != 0) {
        adjustedValue -= readDescriptor->step;
        if (adjustedValue < readDescriptor->minimum) adjustedValue = readDescriptor->minimum;
    } else if (Control_IsRightPressed(((struct ControllerProfile *)(menuInput->buttons))) != 0) {
        adjustedValue += readDescriptor->step;
        if (adjustedValue > readDescriptor->maximum) adjustedValue = readDescriptor->maximum;
    }
    writeDescriptor = ((struct Variable *)(widget->variable));
#line 88
    writeValue = ((void * (*)(void))(writeDescriptor->accessor))();
#line 89
    writeValueType = writeDescriptor->valueType;
    switch (writeValueType) {
    case 0: *(float *)writeValue = adjustedValue; break;
    case 3: *(signed char *)writeValue = (int)adjustedValue; break;
    case 4: *(short *)writeValue = (int)adjustedValue; break;
    case 1: case 2: case 5: *(int *)writeValue = adjustedValue; break;
    case 6: *(unsigned char *)writeValue = (unsigned int)adjustedValue; break;
    case 7: *(unsigned short *)writeValue = (unsigned int)adjustedValue; break;
    case 8: *(unsigned int *)writeValue = adjustedValue; break;
    }
    return 0;
}

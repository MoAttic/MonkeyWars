#include "COMMON/PLAYERRECAT64E.H"
#include "MULTI/INITIAL.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SHARED_DEBUGFIELD.H"
#include "COMMON/SHARED_MENUSELECTION.H"
#include "COMMON/HOST_LIBC.H"


/* Read the descriptor's runtime value type and format the scaled value. */
char *Multi_FormatTypedMenuVariable(Shared_DebugWidget *widget) {
#if __SIZEOF_POINTER__ > 4
    Shared_DebugField *field = GUEST_GET(widget->field, Shared_DebugField *);
#else
#line 11
    Shared_DebugField *field = widget->field;
#endif
#line 12
#if __SIZEOF_POINTER__ > 4
    void *value = GUEST_GET_CB(field->get, void * (*)(void))();
#else
#line 12
    void *value = field->get();
#endif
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
    Libc_FormatString(g_debugVariableValueBuffer, g_debugVariableValueFormat, (f64)number);
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(field->name)!= 0) {
#else
#line 28
    if (field->name != 0) {
#endif
#line 29
        Libc_FormatString(g_debugVariableLabelBuffer, g_debugVariableNamedFormat, field->name, g_debugVariableValueBuffer);
    } else {
        Libc_FormatString(g_debugVariableLabelBuffer, g_debugVariableUnnamedFormat, g_debugVariableValueBuffer);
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

#if __SIZEOF_POINTER__ > 4
    readDescriptor = GUEST_GET(widget->variable, struct Variable *);
#else
#line 49
    readDescriptor = widget->variable;
#endif
#line 50
#if __SIZEOF_POINTER__ > 4
    readValue = GUEST_GET_CB(readDescriptor->accessor, void * (*)())();
#else
#line 50
    readValue = readDescriptor->accessor();
#endif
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
    if (Control_IsLeftPressed(GUEST_PTR(menuInput->buttons, struct ControllerProfile *)) != 0) {
        adjustedValue -= readDescriptor->step;
        if (adjustedValue < readDescriptor->minimum) adjustedValue = readDescriptor->minimum;
    } else if (Control_IsRightPressed(GUEST_PTR(menuInput->buttons, struct ControllerProfile *)) != 0) {
        adjustedValue += readDescriptor->step;
        if (adjustedValue > readDescriptor->maximum) adjustedValue = readDescriptor->maximum;
    }
#if __SIZEOF_POINTER__ > 4
    writeDescriptor = GUEST_GET(widget->variable, struct Variable *);
#else
#line 87
    writeDescriptor = widget->variable;
#endif
#line 88
#if __SIZEOF_POINTER__ > 4
    writeValue = GUEST_GET_CB(writeDescriptor->accessor, void * (*)())(widget);
#else
#line 88
    writeValue = writeDescriptor->accessor(widget);
#endif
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

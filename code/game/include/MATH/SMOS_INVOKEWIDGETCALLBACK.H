#ifndef MATH_SMOS_INVOKEWIDGETCALLBACK_H
#define MATH_SMOS_INVOKEWIDGETCALLBACK_H
#include "TYPES.H"

struct Widget;
struct t_dldc;

extern s32 Smos_InvokeWidgetCallback(struct Widget *widget, struct t_dldc event);
#endif

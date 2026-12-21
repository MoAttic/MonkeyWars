#ifndef RESMGR_ENG_DRAWNUMERICWIDGETCHILDREN_H
#define RESMGR_ENG_DRAWNUMERICWIDGETCHILDREN_H
#include "COMMON/RECORD.H"
#include "COMMON/STATEPAIR.H"

extern s32 ENG_DispatchNumericWidgetEvent(struct Tree *widget, s32 event, s32 eventData, s32 eventValue, s32 eventContext);

extern void ENG_DecrementNumericWidget(void *widget);
#endif

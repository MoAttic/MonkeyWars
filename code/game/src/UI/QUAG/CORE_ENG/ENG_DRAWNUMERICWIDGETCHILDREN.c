#include "COMMON/SHAREDPLAYER.H"
#include "PORT/VALUE_BITS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/RECORD.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WIDGETRECAT1A.H"
#include "RESMGR/ENG_DRAWNUMERICWIDGETCHILDREN.H"
#include "MATH/CORE_ENG.H"
#include "COMMON/STATEPAIR.H"
#include "COMMON/OBJRECAT3CV2.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#include "include_asm.h"
#include "SCENE/CACHE_FREEMEMORY.H"

extern s32 Widget_ComputeWidgetBounds(struct CacheResourceBlockView *, struct CacheResourceBlockView *, void *, Args *);

extern void ENG_GetClipBounds(u32 *, u32 *, u32 *, u32 *);

extern s32 Node_ClampRectToClip(struct CacheResourceBlockView *rect, struct CacheResourceBlockView *clip);

#include "COMMON/WIDGETRECAT1A.H"
extern void Widget_DrawVisibleSiblings(void *, DrawArgsFrontendDrawVisibleWidgetClipped);
extern void MarkMenuEventHandled(void);
extern void ENG_ClickNumericWidget(void *widgetStorage);

s32 ENG_DispatchNumericWidgetEvent(struct Tree *eventTarget, s32 eventId, s32 eventCode, s32 eventValue, s32 repeatCount) {
    s32 actor_kind;
    const ResidentEventHandlerEntry *row = g_numericWidgetEventTable;

    if (eventId == 1) {
        MarkMenuEventHandled();
        if ((((Widget *)eventTarget)->flags & 0x100) == 0) {
            ENG_ClickNumericWidget(eventTarget);
            SoundElement_PlayFlatSound(3713);
        }
        return 0;
    }

    if (((uintptr_t)(row->handler))!= 0) {
#line 31
        do {
            if (row->event == eventId) {
                actor_kind = eventTarget->id;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
                    return ((ResidentEventHandler)(row->handler))(eventTarget, eventId, eventCode, eventValue, repeatCount);
#line 36
                }
            }
            row++;
        } while (((uintptr_t)(row->handler))!= 0);
#line 40
    }
    return 0;
}

void ENG_DrawNumericWidgetChildren(void *widget, Args args) {
    struct CacheResourceBlockView first;
    struct CacheResourceBlockView basis;
    struct CacheResourceBlockView value;
    struct CacheResourceBlockView transformed;
    s32 changed;

    changed = 0;
    if (Widget_ComputeWidgetBounds(&first, &basis, widget, &args) != 0) {
        if ((((Widget *)widget)->flags & 0x200) != 0) {
            ENG_GetClipBounds(&value.first, &value.third, &value.second, &value.fourth);
            transformed = value;
            Node_ClampRectToClip(&transformed, &basis);
            ENG_SetClipBounds(transformed.first, transformed.third,
                          transformed.second, transformed.fourth);
            changed = 1;
        }
        Widget_DrawVisibleSiblings(((void *)(((struct Tree *)widget)->child)), VALUE_BITS(DrawArgsFrontendDrawVisibleWidgetClipped, args));
#line 62
        if (changed != 0) {
            ENG_SetClipBounds(value.first, value.third, value.second, value.fourth);
        }
    }
}

extern void ENG_SetNumericWidgetValue(void *widget, s32 value);

void ENG_DecrementNumericWidget(void *widgetStorage)
{
    RecordENGCreateNumericWidget *object = widgetStorage;
  s32 currentValue;
  s32 wrappingValue;
  s32 nextValue;
  if ((object->wrapEnabled) == 0)
  {
    currentValue = object->value;
    if ((object->minimumValue) < currentValue)
    {
      nextValue = currentValue - 1;
      goto block_7;
    }
  }
  else
  {
    wrappingValue = object->value;
    if (wrappingValue == (object->minimumValue))
    {
      object->value = object->maximumValue;
    }
    else
    {
      object->value = wrappingValue - 1;
    }
    nextValue = object->value;
    block_7:
    ENG_SetNumericWidgetValue(object, nextValue);

  }
}

extern unsigned int Smos_GetControlRepeatLimit(void);

void ENG_IncrementNumericWidget(void *widgetStorage);

void ENG_IncrementNumericWidget(void *widgetStorage)
{
    RecordENGCreateNumericWidget *object = widgetStorage;
#line 134
  s32 currentValue;
  s32 wrappingValue;
  s32 nextValue;
  if ((object->wrapEnabled) == 0)
  {
    currentValue = object->value;
    if (currentValue < (object->maximumValue))
    {
      nextValue = currentValue + 1;
      goto block_7;
    }
  }
  else
  {
    wrappingValue = object->value;
    if (wrappingValue == (object->maximumValue))
    {
      object->value = object->minimumValue;
    }
    else
    {
      object->value = wrappingValue + 1;
    }
    nextValue = object->value;
    block_7:
    ENG_SetNumericWidgetValue(object, nextValue);
  }
}

/* A click steps a numeric the way it steps a list: past the last value it comes round to the first, so a pointer with
 * one button reaches every value. The cartridge's own step (ENG_IncrementNumericWidget: a held right arrow, which
 * clamps unless the widget declares it wraps) is not changed. */
void ENG_ClickNumericWidget(void *widgetStorage)
{
    RecordENGCreateNumericWidget *object = widgetStorage;
    if (object->value >= object->maximumValue) {
        object->value = object->minimumValue;
        ENG_SetNumericWidgetValue(object, object->value);
    } else {
        ENG_IncrementNumericWidget(object);
    }
}

/** Reset the object state and mark non-type-eight linked records. */
int Widget_SetLinkedCommand100(struct CommandListController *object) {
    struct LinkedCommandEntry *record = ((struct LinkedCommandEntry *)(object->entries));
#line 142
    object->state = 2;
    object->progress = 0;
    while (record != 0) {
        if (record->kind != 8) {
            record->command = 100;
        }
        record = ((struct LinkedCommandEntry *)(record->next));
#line 149
    }
    return 0;
}

int Widget_SetLinkedCommand200(struct CommandListController *object) {
    struct LinkedCommandEntry *record = ((struct LinkedCommandEntry *)(object->entries));
#line 155
    object->state = 2;
    object->progress = 0;
    while (record != 0) {
        if (record->kind != 8) {
            record->command = 200;
        }
        record = ((struct LinkedCommandEntry *)(record->next));
#line 162
    }
    return 0;
}

s32 Widget_SetLinkedCommand100WithSound(struct CommandListController *commandListController) {
    struct LinkedCommandEntry *p;

    commandListController->state = 2;
    commandListController->progress = 0;
    SoundElement_PlayFlatSound(3700);
    p = ((struct LinkedCommandEntry *)(commandListController->entries));
#line 173
    if (p != 0) {
        do {
            if (p->kind != 8) {
                p->command = 100;
            }
            p = ((struct LinkedCommandEntry *)(p->next));
#line 179
        } while (p != 0);
    }
    return 0;
}

s32 Widget_HandleNumericIncrement(void *widgetStorage, s32 unused1, s32 unused2, s32 eventValue, s32 fifth) {
    RecordENGCreateNumericWidget *object = widgetStorage;
    s32 repeatMagnitude;

    repeatMagnitude = XMath_AbsoluteInteger(fifth);
    if (repeatMagnitude < (s32)Smos_GetControlRepeatLimit()) {
        object->stepState = 2;
        object->repeatCount = 0;
    }
    if (eventValue != 1) {
        return 0;
    }
    object->stepState = eventValue;
    ENG_IncrementNumericWidget(object);
    SoundElement_PlayFlatSound(3713);
    return 0;
}

s32 Widget_HandleNumericDecrement(void *widgetStorage, s32 unused1, s32 unused2, s32 eventValue, s32 fifth) {
    RecordENGCreateNumericWidget *object = widgetStorage;
    s32 repeatMagnitude;

    repeatMagnitude = XMath_AbsoluteInteger(fifth);
    if (repeatMagnitude < (s32)Smos_GetControlRepeatLimit()) {
        object->stepState = 2;
        object->repeatCount = 0;
    }
    if (eventValue != 1) {
        return 0;
    }
    object->stepState = 0;
    ENG_DecrementNumericWidget(object);
    SoundElement_PlayFlatSound(3713);
    return 0;
}

/** Apply state two for event class three when the subcode is six or seven. */
int Widget_CancelSelectionRepeat(void *object, int unused, unsigned int event, int subcode) {
    struct CommandListController *controller = object;
    if ((event >> 16) == 3 && subcode < 8 && subcode >= 6) {
        controller->state = 2;
        controller->progress = 0;
    }
    return 0;
}

/* Counts ticks while the controller state is 0 or 1; after ten, steps the list selection backward (state 0) or forward (state 1). Returns 0. */
s32 TickSelectionRepeat(void *widget) {
    struct CommandListController *cmd = widget;

    switch (cmd->state) {
    case 0:
        if (++cmd->progress > 10) {
            ENG_DecrementNumericWidget(cmd);
        }
        break;
    case 1:
        if (++cmd->progress > 10) {
            ENG_IncrementNumericWidget(cmd);
        }
        break;
    case 2:
        break;
    }
    return 0;
}

s32 Widget_FreeNumericWidget(void *allocation) {
    Cache_FreeMemory(allocation);
    return 0;
}

#if defined(VERSION_EU_X) || defined(VERSION_US)
unsigned int func_802A206C_de_padding_A2BCC[1] = {
    0x00000000,
};
#endif

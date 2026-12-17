#include "PORT/VALUE_BITS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/RECORD.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WIDGETRECAT1A.H"
#include "RESMGR/N64ENG_DRAWNUMERICWIDGETCHILDREN.H"
#include "MATH/N64_ENG.H"
#include "COMMON/STATEPAIR.H"
#include "COMMON/OBJRECAT3CV2.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#include "include_asm.h"
#include "SCENE/CACHE_FREEMEMORY.H"

extern s32 Widget_ComputeWidgetBounds(QuadN64EngDrawNumericWidgetChildren *, QuadN64EngDrawNumericWidgetChildren *, void *, Args *);

extern void N64Eng_GetClipBounds(u32 *, u32 *, u32 *, u32 *);

extern s32 Node_ClampRectToClip(struct CacheResourceBlockView *rect, struct CacheResourceBlockView *clip);

#include "COMMON/WIDGETRECAT1A.H"
extern void Widget_DrawVisibleSiblings(void *, DrawArgsFrontendDrawVisibleWidgetClipped);
#if RAGE_NATIVE_SETTINGS
extern void MarkMenuEventHandled(void);
extern void N64Eng_ClickNumericWidget(void *widgetStorage);
#endif

s32 N64Eng_DispatchNumericWidgetEvent(struct Tree *eventTarget, s32 eventId, s32 eventCode, s32 eventValue, s32 repeatCount) {
    s32 actor_kind;
    const ResidentEventHandlerEntry *row = g_numericWidgetEventTable;

#if RAGE_NATIVE_SETTINGS
    if (eventId == 1) {
        MarkMenuEventHandled();
        if ((((Widget *)eventTarget)->flags & 0x100) == 0) {
            N64Eng_ClickNumericWidget(eventTarget);
            SoundElement_PlayFlatSound(3713);
        }
        return 0;
    }
#endif

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 30
    if (row->handler != 0) {
#endif
#line 31
        do {
            if (row->event == eventId) {
                actor_kind = eventTarget->id;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, ResidentEventHandler)(eventTarget, eventId, eventCode, eventValue, repeatCount);
#else
#line 35
                    return row->handler(eventTarget, eventId, eventCode, eventValue, repeatCount);
#endif
#line 36
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 39
        } while (row->handler != 0);
#endif
#line 40
    }
    return 0;
}

void N64Eng_DrawNumericWidgetChildren(void *widget, Args args) {
    QuadN64EngDrawNumericWidgetChildren first;
    QuadN64EngDrawNumericWidgetChildren basis;
    QuadN64EngDrawNumericWidgetChildren value;
    QuadN64EngDrawNumericWidgetChildren transformed;
    s32 changed;

    changed = 0;
    if (Widget_ComputeWidgetBounds(&first, &basis, widget, &args) != 0) {
        if ((((Widget *)widget)->flags & 0x200) != 0) {
            N64Eng_GetClipBounds(&value.x, &value.z, &value.y, &value.w);
            transformed = value;
            Node_ClampRectToClip(&transformed, &basis);
            N64Eng_SetClipBounds(transformed.x, transformed.z,
                          transformed.y, transformed.w);
            changed = 1;
        }
#if __SIZEOF_POINTER__ > 4
        Widget_DrawVisibleSiblings(GUEST_GET(((struct Tree *)widget)->child, void *), VALUE_BITS(DrawArgsFrontendDrawVisibleWidgetClipped, args));
#else
#line 61
        Widget_DrawVisibleSiblings(((struct Tree *)widget)->child, VALUE_BITS(DrawArgsFrontendDrawVisibleWidgetClipped, args));
#endif
#line 62
        if (changed != 0) {
            N64Eng_SetClipBounds(value.x, value.z, value.y, value.w);
        }
    }
}

extern void N64Eng_SetNumericWidgetValue(void *widget, s32 value);

void N64Eng_DecrementNumericWidget(void *widgetStorage)
{
    RecordN64EngCreateNumericWidget *object = widgetStorage;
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
    N64Eng_SetNumericWidgetValue(object, nextValue);

  }
}

extern unsigned int Smos_GetControlRepeatLimit(void);

void N64Eng_IncrementNumericWidget(void *widgetStorage);

void N64Eng_IncrementNumericWidget(void *widgetStorage)
{
    RecordN64EngCreateNumericWidget *object = widgetStorage;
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
    N64Eng_SetNumericWidgetValue(object, nextValue);
  }
}

#if RAGE_NATIVE_SETTINGS
/* A click steps a numeric the way it steps a list: past the last value it comes round to the first, so a pointer with
 * one button reaches every value. The cartridge's own step (N64Eng_IncrementNumericWidget: a held right arrow, which
 * clamps unless the widget declares it wraps) is not changed. */
void N64Eng_ClickNumericWidget(void *widgetStorage)
{
    RecordN64EngCreateNumericWidget *object = widgetStorage;
    if (object->value >= object->maximumValue) {
        object->value = object->minimumValue;
        N64Eng_SetNumericWidgetValue(object, object->value);
    } else {
        N64Eng_IncrementNumericWidget(object);
    }
}
#endif

/** Reset the object state and mark non-type-eight linked records. */
int N64Eng_SetLinkedCommand100(struct CommandListController *object) {
#if __SIZEOF_POINTER__ > 4
    struct LinkedCommandEntry *record = GUEST_GET(object->entries, struct LinkedCommandEntry *);
#else
#line 141
    struct LinkedCommandEntry *record = object->entries;
#endif
#line 142
    object->state = 2;
    object->progress = 0;
    while (record != 0) {
        if (record->kind != 8) {
            record->command = 100;
        }
#if __SIZEOF_POINTER__ > 4
        record = GUEST_GET(record->next, struct LinkedCommandEntry *);
#else
#line 148
        record = record->next;
#endif
#line 149
    }
    return 0;
}

int N64Eng_SetLinkedCommand200(struct CommandListController *object) {
#if __SIZEOF_POINTER__ > 4
    struct LinkedCommandEntry *record = GUEST_GET(object->entries, struct LinkedCommandEntry *);
#else
#line 154
    struct LinkedCommandEntry *record = object->entries;
#endif
#line 155
    object->state = 2;
    object->progress = 0;
    while (record != 0) {
        if (record->kind != 8) {
            record->command = 200;
        }
#if __SIZEOF_POINTER__ > 4
        record = GUEST_GET(record->next, struct LinkedCommandEntry *);
#else
#line 161
        record = record->next;
#endif
#line 162
    }
    return 0;
}

s32 N64Eng_SetLinkedCommand100WithSound(struct CommandListController *commandListController) {
    struct LinkedCommandEntry *p;

    commandListController->state = 2;
    commandListController->progress = 0;
    SoundElement_PlayFlatSound(3700);
#if __SIZEOF_POINTER__ > 4
    p = GUEST_GET(commandListController->entries, struct LinkedCommandEntry *);
#else
#line 172
    p = commandListController->entries;
#endif
#line 173
    if (p != 0) {
        do {
            if (p->kind != 8) {
                p->command = 100;
            }
#if __SIZEOF_POINTER__ > 4
            p = GUEST_GET(p->next, struct LinkedCommandEntry *);
#else
#line 178
            p = p->next;
#endif
#line 179
        } while (p != 0);
    }
    return 0;
}

s32 N64Eng_HandleNumericIncrement(void *widgetStorage, s32 unused1, s32 unused2, s32 eventValue, s32 fifth) {
    RecordN64EngCreateNumericWidget *object = widgetStorage;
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
    N64Eng_IncrementNumericWidget(object);
    SoundElement_PlayFlatSound(3713);
    return 0;
}

s32 N64Eng_HandleNumericDecrement(void *widgetStorage, s32 unused1, s32 unused2, s32 eventValue, s32 fifth) {
    RecordN64EngCreateNumericWidget *object = widgetStorage;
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
    N64Eng_DecrementNumericWidget(object);
    SoundElement_PlayFlatSound(3713);
    return 0;
}

/** Apply state two for event class three when the subcode is six or seven. */
int N64Eng_CancelSelectionRepeat(void *object, int unused, unsigned int event, int subcode) {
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
            N64Eng_DecrementNumericWidget(cmd);
        }
        break;
    case 1:
        if (++cmd->progress > 10) {
            N64Eng_IncrementNumericWidget(cmd);
        }
        break;
    case 2:
        break;
    }
    return 0;
}

s32 N64Eng_FreeNumericWidget(void *allocation) {
    Cache_FreeMemory(allocation);
    return 0;
}

#if defined(VERSION_EU_X) || defined(VERSION_US)
unsigned int func_802A206C_de_padding_A2BCC[1] = {
    0x00000000,
};
#endif

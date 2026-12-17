#include "MATH/N64_ENG.H"
#include "MATH/SHARED_WIDGETIDE.H"
#include "COMMON/INTEGERSTATE530.H"
#include "TYPES.H"
#include "COMMON/AUDIO_CALLBACKS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "COMMON/TRIPLE.H"
#include "MATH/SM_SMNGR.H"
#include "FRONTEND/WIDGET_FINDWIDGETATPOINT.H"

static inline s32 menuCategory(s32 event) {
    s32 category;
    if ((u32)event < 3584) category=0;
    else if ((u32)(event-4096)<4096) category=1;
    else if ((u32)(event-3584)<512) category=2;
    else if ((u32)(event-16384)<16384) category=3;
    else category=0;
    return category;
}
s32 SmSmngr_DispatchPrimaryScreenEvent(s32 event,s32 value,s32 amount,s32 context) {
    s32 *handled;
    Element *element;
    Element *focus;
    s32 result;
    s32 category;
    s32 saved;
    s32 focusId;
    s32 ticks;
    MenuElementHandler handler;
    handled=&g_screenManager->handled;
#if __SIZEOF_POINTER__ > 4
    element=GUEST_GET(GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].primary, Element *);
#else
#line 32
    element=g_screenManager->screens[g_screenManager->current].primary;
#endif
#line 33
    result=0;
    GetMenuScreenOwner();
    category=menuCategory(event);
    switch(category) {
    case 0:
#if __SIZEOF_POINTER__ > 4
        focus=GUEST_GET(GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].focus, Element *);
#else
#line 38
        focus=g_screenManager->screens[g_screenManager->current].focus;
#endif
#line 39
        focusId=focus ? focus->id : -1;
        result=DispatchElementEvent(focusId,event,value,amount,context);
        break;
    case 2:
        if(event==3592) {
            ticks=(s32)(N64Eng_GetTimeSeconds()*g_primaryScreenEventTickScale);
            value=ticks-g_screenManager->frames;
            amount=ticks;
            g_screenManager->frames=amount;
        }
        saved=*handled;
        *handled=0;
        /* This dispatch passes a scalar event word as its fourth ABI argument. */
        DispatchScreenRangeEvent(1,event,value,GUEST_PTR(amount, void *),context);
        *handled=saved;
        break;
    case 1:
    case 3:
        saved=*handled;
        *handled=0;
#if __SIZEOF_POINTER__ > 4
        handler=GUEST_GET_CB(GUEST_GET(GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].primary, struct Element *)->handler, MenuElementHandler);
#else
#line 59
        handler=g_screenManager->screens[g_screenManager->current].primary->handler;
#endif
#line 60
        if(handler != 0)
            result=handler(element,event,value,amount,context);
        if(*handled==0) {
            value=0;
            category=menuCategory(event);
            switch(category) {
            case 0:
                switch(event) {
                case 5: case 6: case 7: case 8:
                    if(amount==1) MoveMenuFocus(event);
                    result=value;
                    break;
                case 1:
                    result=value;
                    if(element->flags & 0x10) {
                        if(element->linked_id) {
                            MarkMenuEventHandled();
                            SmXlate_SwitchScreen(element->linked_id);
                        }
                    }
                    break;
                case 2:
                    result=value;
                    if(g_screenManager->current>0) Menu_ReturnToPreviousScreen();
                    break;
                case 15:
                    value=0;
                    Widget_SetWidgetFlag40(element,1);
                    result=value;
                    break;
                case 16:
                    value=0;
                    Widget_SetWidgetFlag40(element,value);
                    result=value;
                    break;
                case 3: case 4: case 9: case 10: case 11: case 12: case 13: case 14:
                    value=0;
                    break;
                default:
                    value=0;
                    result=value;
                    break;
                }
                break;
            case 1: value=0; break;
            case 2: value=0; break;
            case 3: value=0; break;
            default: break;
            }
            result=value;
        }
        *handled=saved;
        break;
    }
    return result;
}

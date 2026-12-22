#include "COMMON/GAMEPLAY_CAMERA.H"
#include <stddef.h>
#include "include_asm.h"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "MENU/OBJECT1C8.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "TYPES.H"
#include "COMMON/CACHE_RELEASERESOURCE.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "MENU/ITEMS/MENU_DRAWANIMATEDMENUSPRITE.H"
#include "SYSTEM/LIST.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"

/* Removes every item from a list until its head is null, running each item's optional callback, clearing three words of its state, unlinking it through List_RemoveIntrusive and releasing its resource through Cache_ReleaseResource. Adapted from Items_DestroyMenu_MenuDrawanimatedmenusprite with its body wrapped as an inline helper called in a loop over the list head changed. */










static inline void remove_item(MessageList *list, MenuBuildState *item) {
    struct MenuItemInputStateView *state;
    MenuBuildDefinition *def = (MenuBuildDefinition *)item->definition;

    if (def != NULL && def->callback1 != NULL) {
        ((void (*)(MenuBuildState *, MessageList *))(def->callback1))(item, list);
    }
    state = (struct MenuItemInputStateView *)(item->input);
    state->a = 0;
    state->b = 0;
    state->c = 0;
    List_RemoveIntrusive(&list->list, item);
    Cache_ReleaseResource(0, item->allocation);
}

#if defined(VERSION_EU) || defined(VERSION_EU_X)
#endif

/* Hands Menu_MeasureLine a target and the scale twice: the target is what Menu_GetDynamicItemText returns for
   an object of kind 5, otherwise the word the pointer at offset 0x14 addresses. */


#if defined(VERSION_DE) || defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US) || defined(VERSION_US_REV1)
extern void * Menu_GetDynamicItemText(void *);
#else
#endif

extern f32 Menu_MeasureLine(void *, f32, f32);
#line 55

/* Selects the descriptor for a single masked category bit; on eu and eu-x the slot is
   additionally offset by nine descriptors per local player, read from the settings language byte g_languageIndex. */

extern char g_menuFontStyles[];


/* Steps a pointer back 0x554 bytes: callers pass the pointer held at offset 0x44 of an object and
   get back the start of the structure whose member at offset 0x554 it addresses. */
void *Menu_GetListContext(s8 *member) {
    return member - ((ptrdiff_t)offsetof(GameplayCamera, messageList));
}

void Menu_ClearMenuItemList(MessageList *list) {
    MenuBuildState *item;

loop:
    item = (MenuBuildState *)(list->list.head);
    if (item != 0) {
        remove_item(list, item);
        goto loop;
    }
}

void Menu_MeasureMenuItemText(MenuBuildEntry *object, f32 scale) {
    void *target;

    if (object->type == 5) {
        target = Menu_GetDynamicItemText(object);
    } else {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        target = ((void **)(uintptr_t)(object->resource))[g_languageIndex];
#else
        target = *((void **)(uintptr_t)(object->resource));
#endif
    }
    Menu_MeasureLine(target, scale, scale);
}

void Menu_StopMenuPulse(MenuBuildState *object) {
    object->pulseStep = 0;
    object->pulseCounter = 0;
}

void Menu_StartMenuPulse(MenuBuildState *object) {
    if (object->pulseStep == 0) {
        object->pulseStep = 1;
        object->pulseCounter = 0;
    }
}

void Menu_StepSpriteFrame(MenuBuildState *object) {
    object->pulseCounter += object->pulseStep;
    if (object->pulseCounter >= 48) {
        object->pulseCounter = 0;
        object->pulseStep = 0;
    }
}

s32 Menu_GetMirroredMenuFrame(MenuBuildState *object) {
    s32 count = object->pulseCounter;

    if (count < 24) {
        return count;
    }
    return 47 - count;
}

/* Returns 0x480 when the halfword a record starts with is 3, otherwise zero. */
s32 Menu_GetMenuItemExtraSize(s16 *record) {
    if (*record == 3) {
        return 1152;
    }
    return 0;
}

/* Sets the word at offset 0x478 of the second argument when the halfword the first starts with
   is 3. */


void Menu_EnableMenuItemExtra(s16 *record, struct MenuItemVisibilityFlagView *object) {
    if (*record == 3) {
        object->flag = 1;
    }
}

/* Initializes a widget from its descriptor and reserves extra state for type three widgets. */





void Menu_InitMenuItemFromDescriptor(MenuBuildEntry *w, MenuBuildItem *d, char **arena, int id, void *arg) {
 int size; char *extra;
 w->index=id; w->type=d->type; w->flags=d->flags|0x1800000;
 w->x=d->x; w->y=d->y; w->red=d->red; w->green=d->green; w->blue=d->blue; w->alpha=d->alpha;
 w->resource=d->resource; w->definition=d; w->selection=-1; w->menu=arg;
 size=0; if(d->type==3) size=1152;
 if(size) {
 w->extra=*arena;
 extra=*arena; if(d->type==3) ((struct MenuItemVisibilityFlagView *)(extra))->flag=1;
 { int step=0; if(d->type==3) step=1152;
 *arena+=step; }
 }
}

void *Menu_GetWidgetStyle(MenuBuildEntry *widget) {
 s32 index=0;
 switch(widget->flags & 0x3fe0) {
 case 32: break;
 case 64: index=1; break;
 case 128: index=2; break;
 case 0x100: index=3; break;
 case 0x200: index=4; break;
 case 0x400: index=5; break;
 case 0x800: index=6; break;
 case 0x1000: index=7; break;
 case 0x2000: index=8; break;
 default: index=0; break;
 }
#if defined(VERSION_EU) || defined(VERSION_EU_X)
 index += g_languageIndex * 9;
#endif
 return g_menuFontStyles+index*28;
}

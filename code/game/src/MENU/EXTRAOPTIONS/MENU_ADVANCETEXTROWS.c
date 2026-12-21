#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/NUMBERPADSCREEN.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SCREEN.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"


#if defined(VERSION_EU) || defined(VERSION_EU_X)
#define CREDITS_LINES g_creditsLocalizedLines[g_languageIndex]
#else
#define CREDITS_LINES g_creditsLocalizedLines[0]
#endif
#if defined(VERSION_DE)
#define ID_ROW0 946
#define ID_CLOSE 933
#elif defined(VERSION_EU_X)
#define ID_ROW0 956
#define ID_CLOSE 943
#else
#define ID_ROW0 952
#define ID_CLOSE 939
#endif
void Menu_AdvanceTextRows(void) {
    MenuWidget *item;
    char *text;
    s32 line;
    s32 index;

    line = ((struct NumberPadScreen *)(g_extraOptionsScreen))->length;
    index = ((struct NumberPadScreen *)(g_extraOptionsScreen))->value;
    do {
        text = ((char *)(((void **)(CREDITS_LINES))[index]));

        if (text != 0) {
            index++;
        }
        item = Node_FindWidgetByResourceId(((void *)(((struct NumberPadScreen *)(g_extraOptionsScreen))->window)), ID_ROW0);
#line 40
        switch (line) {
        case 0:
            item = Node_FindWidgetByResourceId(((void *)(((struct NumberPadScreen *)(g_extraOptionsScreen))->window)), ID_ROW0);
#line 43
            break;
        case 1:
            item = Node_FindWidgetByResourceId(((void *)(((struct NumberPadScreen *)(g_extraOptionsScreen))->window)), ID_ROW0 + 1);
#line 46
            break;
        case 2:
            item = Node_FindWidgetByResourceId(((void *)(((struct NumberPadScreen *)(g_extraOptionsScreen))->window)), ID_ROW0 + 2);
#line 49
            break;
        case 3:
            item = Node_FindWidgetByResourceId(((void *)(((struct NumberPadScreen *)(g_extraOptionsScreen))->window)), ID_ROW0 + 3);
#line 52
            break;
        case 4:
            item = Node_FindWidgetByResourceId(((void *)(((struct NumberPadScreen *)(g_extraOptionsScreen))->window)), ID_ROW0 + 4);
#line 55
            break;
        case 5:
            item = Node_FindWidgetByResourceId(((void *)(((struct NumberPadScreen *)(g_extraOptionsScreen))->window)), ID_ROW0 + 5);
#line 58
            break;
        case 6:
            item = Node_FindWidgetByResourceId(((void *)(((struct NumberPadScreen *)(g_extraOptionsScreen))->window)), ID_ROW0 + 6);
#line 61
            break;
        case 7:
            item = Node_FindWidgetByResourceId(((void *)(((struct NumberPadScreen *)(g_extraOptionsScreen))->window)), ID_ROW0 + 7);
#line 64
            break;
        case 8:
            item = Node_FindWidgetByResourceId(((void *)(((struct NumberPadScreen *)(g_extraOptionsScreen))->window)), ID_ROW0 + 8);
#line 67
            break;
        case 9:
            item = Node_FindWidgetByResourceId(((void *)(((struct NumberPadScreen *)(g_extraOptionsScreen))->window)), ID_ROW0 + 9);
#line 70
            break;
        }
        ((item->text) = (text));
#line 73
        line++;
    } while (line < 10);
        if (((uintptr_t)(((void **)(CREDITS_LINES))[((struct NumberPadScreen *)(g_extraOptionsScreen))->value])) != 0)

    {
        if (((struct NumberPadScreen *)(g_extraOptionsScreen))->length == 0) {
            ((struct NumberPadScreen *)(g_extraOptionsScreen))->value++;
        }
    } else {
        Widget_SetWidgetFlag08(((SlotSelectionWidget *)(((struct NumberPadScreen *)(g_extraOptionsScreen))->pad)), 0);
#line 83
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(((void *)(((struct NumberPadScreen *)(g_extraOptionsScreen))->window)), ID_CLOSE), 1);
#line 84
        ((struct NumberPadScreen *)(g_extraOptionsScreen))->cursor = 1;
    }
    if (((struct NumberPadScreen *)(g_extraOptionsScreen))->length > 0) {
        ((struct NumberPadScreen *)(g_extraOptionsScreen))->length--;
    }
}

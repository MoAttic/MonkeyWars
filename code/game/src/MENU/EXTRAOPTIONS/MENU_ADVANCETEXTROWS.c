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

#if __SIZEOF_POINTER__ > 4
    line = GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->length;
#else
#line 31
    line = g_extraOptionsScreen->length;
#endif
#if __SIZEOF_POINTER__ > 4
    index = GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->value;
#else
#line 32
    index = g_extraOptionsScreen->value;
#endif
    do {
#if __SIZEOF_POINTER__ > 4
        text = GUEST_GET(GUEST_GET(CREDITS_LINES, N64cGuestPtr *)[index], char *);
#else
#line 35
        text = CREDITS_LINES[index];
#endif

        if (text != 0) {
            index++;
        }
#if __SIZEOF_POINTER__ > 4
        item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->window, void *), ID_ROW0);
#else
#line 39
        item = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, ID_ROW0);
#endif
#line 40
        switch (line) {
        case 0:
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->window, void *), ID_ROW0);
#else
#line 42
            item = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, ID_ROW0);
#endif
#line 43
            break;
        case 1:
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->window, void *), ID_ROW0 + 1);
#else
#line 45
            item = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, ID_ROW0 + 1);
#endif
#line 46
            break;
        case 2:
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->window, void *), ID_ROW0 + 2);
#else
#line 48
            item = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, ID_ROW0 + 2);
#endif
#line 49
            break;
        case 3:
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->window, void *), ID_ROW0 + 3);
#else
#line 51
            item = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, ID_ROW0 + 3);
#endif
#line 52
            break;
        case 4:
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->window, void *), ID_ROW0 + 4);
#else
#line 54
            item = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, ID_ROW0 + 4);
#endif
#line 55
            break;
        case 5:
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->window, void *), ID_ROW0 + 5);
#else
#line 57
            item = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, ID_ROW0 + 5);
#endif
#line 58
            break;
        case 6:
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->window, void *), ID_ROW0 + 6);
#else
#line 60
            item = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, ID_ROW0 + 6);
#endif
#line 61
            break;
        case 7:
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->window, void *), ID_ROW0 + 7);
#else
#line 63
            item = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, ID_ROW0 + 7);
#endif
#line 64
            break;
        case 8:
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->window, void *), ID_ROW0 + 8);
#else
#line 66
            item = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, ID_ROW0 + 8);
#endif
#line 67
            break;
        case 9:
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->window, void *), ID_ROW0 + 9);
#else
#line 69
            item = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, ID_ROW0 + 9);
#endif
#line 70
            break;
        }
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->text, text);
#else
#line 72
        item->text = text;
#endif
#line 73
        line++;
    } while (line < 10);
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(GUEST_GET(CREDITS_LINES, N64cGuestPtr *)[GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->value]) != 0)
#else
#line 75
        if (CREDITS_LINES[g_extraOptionsScreen->value] != 0)
#endif

    {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->length == 0) {
#else
#line 78
        if (g_extraOptionsScreen->length == 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->value++;
#else
#line 79
            g_extraOptionsScreen->value++;
#endif
        }
    } else {
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->pad, SlotSelectionWidget *), 0);
#else
#line 82
        Widget_SetWidgetFlag08(g_extraOptionsScreen->pad, 0);
#endif
#line 83
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->window, void *), ID_CLOSE), 1);
#else
#line 83
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_extraOptionsScreen->window, ID_CLOSE), 1);
#endif
#line 84
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->cursor = 1;
#else
#line 84
        g_extraOptionsScreen->cursor = 1;
#endif
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->length > 0) {
#else
#line 86
    if (g_extraOptionsScreen->length > 0) {
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->length--;
#else
#line 87
        g_extraOptionsScreen->length--;
#endif
    }
}

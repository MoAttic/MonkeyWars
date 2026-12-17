#include "COMMON/ITEMRECAT20V1.H"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/NAME.H"
#include "TYPES.H"
#include "FRONTEND/NODE_FINDWIDGETBYRESOURCEID.H"

/* Updates the four player control rows, their visibility, and the selected player label. */
extern s32 Control_IsControllerConnected(s32);
extern void Widget_SetWidgetFlag100(MenuWidget *record, int enable);
extern struct Shared_Item *SmpOverlay_GetSlotValue(void *, s32);
void PAKInterface_UpdatePlayerControlRows(s32 player) {
    struct Shared_Item *item;
    struct WidgetLabelTextView *label;
    u16 id;
    s32 i;
    i = 0;
    do {
        if (i == 1) goto row_one;
        if (i < 2) {
            if (i == 0) goto row_zero;
#if defined(VERSION_DE)
            id = 662 + 6;
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
            id = 665 + 6;
#elif defined(VERSION_EU_X)
            id = 671 + 6;
#endif
            goto row_done;
        }
        if (i == 2) goto row_two;
#if defined(VERSION_DE)
        id = 662 + 6;
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
        id = 665 + 6;
#elif defined(VERSION_EU_X)
        id = 671 + 6;
#endif
        goto row_done;
    row_zero:
#if defined(VERSION_DE)
        id = 662;
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
        id = 665;
#elif defined(VERSION_EU_X)
        id = 671;
#endif
        goto row_done;
    row_one:
#if defined(VERSION_DE)
        id = 662 + 2;
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
        id = 665 + 2;
#elif defined(VERSION_EU_X)
        id = 671 + 2;
#endif
        goto row_done;
    row_two:
#if defined(VERSION_DE)
        id = 662 + 4;
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
        id = 665 + 4;
#elif defined(VERSION_EU_X)
        id = 671 + 4;
#endif
    row_done:
#if __SIZEOF_POINTER__ > 4
        item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->window, void *), id);
#else
#line 66
        item = Node_FindWidgetByResourceId(g_pakProfileScreenState->window, id);
#endif
        if (Control_IsControllerConnected(i) == 1) {
            Widget_SetWidgetFlag100(item, 0);
        } else {
            Widget_SetWidgetFlag100(item, 1);
        }
#if __SIZEOF_POINTER__ > 4
        label = GUEST_GET(item->label, struct WidgetLabelTextView *);
#else
#line 72
        label = item->label;
#endif
#line 73
#if __SIZEOF_POINTER__ > 4
        if (player != -1 && item == SmpOverlay_GetSlotValue(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->list, void *), player)) {
#else
#line 73
        if (player != -1 && item == SmpOverlay_GetSlotValue(g_pakProfileScreenState->list, player)) {
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(label->text, GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].slots[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].chosen]);
#else
#line 74
            label->text = g_pakProfileScreenState->players[player].slots[g_pakProfileScreenState->players[player].chosen];
#endif
#line 75
        } else {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(label->text, 0);
#else
#line 76
            label->text = 0;
#endif
#line 77
        }
        i += 1;
    } while (i < 4);
}

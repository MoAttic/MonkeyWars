#include "PORT/STORAGE_VIEW.H"
#include "TYPES.H"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NAME.H"

/* Relabels the four slot rows of the block g_pakProfileScreenState points to: for each row item (0x28B, 0x28D,
   0x28F, then 0x291) of the block's window it calls Widget_SetWidgetFlag100_MenuRefreshextraoptionlocks(0) and points the text at 0x38
   of the item's label at 0x8 at player p's chosen slot (the index at 0xAEC of p's 2920-byte record
   at 0x58, slots of 400 bytes from 0x18) when p is not -1 and SmpOverlay_GetSlotValue_PakinterfaceRelabelslotrows reports
   this row as p's focus in the list at 0x4, otherwise at the row's 400-byte record in g_localPlayerProfiles
   when its owner byte 0xD is not negative, or at nothing. */
/* The first row item's id: eu-x numbers its items 9 higher and de 1 higher, as each cartridge's
   own bytes show; us, us-rev1 and eu share 0x28B. */
extern unsigned char g_localPlayerProfiles[];
#define g_localPlayerProfiles STORAGE_VIEW(g_localPlayerProfiles, char[])
extern s8 g_profileSlotIndices[];
extern struct ItemFrontendRelabelSlotRows *Node_FindWidgetByResourceId(void *, s32);
extern void Widget_SetWidgetFlag100(MenuWidget *record, int enable);
extern struct ItemFrontendRelabelSlotRows *SmpOverlay_GetSlotValue(void *, s32);
void PAKInterface_RelabelSlotRows(s32 player) {
    struct ItemFrontendRelabelSlotRows *item;
    struct WidgetLabelTextView *label;
    s32 id;
    s32 i;
    for (i = 0; i < 4; i++) {
        switch (i) {
        case 0:
#if defined(VERSION_DE)
            id = 652;
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
            id = 651;
#elif defined(VERSION_EU_X)
            id = 660;
#endif
            break;
        case 1:
#if defined(VERSION_DE)
            id = 652 + 2;
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
            id = 651 + 2;
#elif defined(VERSION_EU_X)
            id = 660 + 2;
#endif
            break;
        case 2:
#if defined(VERSION_DE)
            id = 652 + 4;
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
            id = 651 + 4;
#elif defined(VERSION_EU_X)
            id = 660 + 4;
#endif
            break;
        default:
#if defined(VERSION_DE)
            id = 652 + 6;
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
            id = 651 + 6;
#elif defined(VERSION_EU_X)
            id = 660 + 6;
#endif
            break;
        }
#if __SIZEOF_POINTER__ > 4
        item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->window, void *), id);
#else
#line 63
        item = Node_FindWidgetByResourceId(g_pakProfileScreenState->window, id);
#endif
        Widget_SetWidgetFlag100(item, 0);
#if __SIZEOF_POINTER__ > 4
        label = GUEST_GET(item->label, struct WidgetLabelTextView *);
#else
#line 65
        label = item->label;
#endif
#line 66
#if __SIZEOF_POINTER__ > 4
        if (player != -1 && item == SmpOverlay_GetSlotValue(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->list, void *), player)) {
#else
#line 66
        if (player != -1 && item == SmpOverlay_GetSlotValue(g_pakProfileScreenState->list, player)) {
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(label->text, GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].slots[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].chosen]);
#else
#line 67
            label->text = g_pakProfileScreenState->players[player].slots[g_pakProfileScreenState->players[player].chosen];
#endif
#line 68
        } else if (g_profileSlotIndices[i * 400] >= 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(label->text, &g_localPlayerProfiles[i * 400]);
#else
#line 69
            label->text = &g_localPlayerProfiles[i * 400];
#endif
#line 70
        } else {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(label->text, 0);
#else
#line 71
            label->text = 0;
#endif
#line 72
        }
    }
}

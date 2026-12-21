#include "COMMON/ITEMRECAT20V1.H"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/NAME.H"
#include "TYPES.H"
#include "FRONTEND/NODE_FINDWIDGETBYRESOURCEID.H"

/* Updates the four player control rows (ids 665, 667, 669 and 671): a row shows when its controller is not connected,
   and the row that is player p's focus carries p's chosen slot as its label text, every other row has none. */

enum { CONTROL_ROWS = 4, FIRST_CONTROL_ROW_ID = 665, CONTROL_ROW_ID_STEP = 2 };

extern s32 Control_IsControllerConnected(s32);
extern void Widget_SetWidgetFlag100(MenuWidget *record, int enable);
extern struct Shared_Item *SmpOverlay_GetSlotValue(void *, s32);

void PAKInterface_UpdatePlayerControlRows(s32 player) {
    struct PakMenuController *menu = ((struct PakMenuController *)(g_pakProfileScreenState));
    s32 row;
    for (row = 0; row < CONTROL_ROWS; row++) {
        struct Shared_Item *item = Node_FindWidgetByResourceId(
            ((void *)(menu->window)), (u16)(FIRST_CONTROL_ROW_ID + CONTROL_ROW_ID_STEP * row));
        struct WidgetLabelTextView *label;
        Widget_SetWidgetFlag100(item, Control_IsControllerConnected(row) == 1 ? 0 : 1);
        label = ((struct WidgetLabelTextView *)(item->label));
        if (player != -1 && item == SmpOverlay_GetSlotValue(((void *)(menu->list)), player)) {
            ((label->text) = (menu->players[player].slots[menu->players[player].chosen]));
        } else {
            ((label->text) = (void *)(0));
        }
    }
}

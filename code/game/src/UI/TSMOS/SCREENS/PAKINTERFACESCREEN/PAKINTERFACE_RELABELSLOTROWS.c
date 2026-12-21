#include "PORT/STORAGE_VIEW.H"
#include "TYPES.H"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NAME.H"

/* Relabels the four slot rows of the block g_pakProfileScreenState points to. Each row item of the block's window
   (ids 651, 653, 655 and 657) loses flag 0x100, and the text of the item's label points at player p's chosen slot (the
   chosen index of p's 2920 byte record at 0x58, slots of 400 bytes from 0x18) when p is not -1 and
   SmpOverlay_GetSlotValue reports this row as p's focus in the list at 0x4. Otherwise it points at the row's 400 byte
   record in g_localPlayerProfiles when its owner byte 0xD is not negative, or at nothing. */

enum { SLOT_ROWS = 4, FIRST_SLOT_ROW_ID = 651, SLOT_ROW_ID_STEP = 2 };
#define PROFILE_RECORD_BYTES 400L

extern unsigned char g_localPlayerProfiles[];
#define g_localPlayerProfiles STORAGE_VIEW(g_localPlayerProfiles, char[])
#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotIndices ProfilePlayerBytes()
extern struct Shared_Item *Node_FindWidgetByResourceId(void *, s32);
extern void Widget_SetWidgetFlag100(MenuWidget *record, int enable);
extern struct Shared_Item *SmpOverlay_GetSlotValue(void *, s32);

void PAKInterface_RelabelSlotRows(s32 player) {
    struct PakMenuController *menu = ((struct PakMenuController *)(g_pakProfileScreenState));
    s32 row;
    for (row = 0; row < SLOT_ROWS; row++) {
        struct Shared_Item *item =
            Node_FindWidgetByResourceId(((void *)(menu->window)), FIRST_SLOT_ROW_ID + SLOT_ROW_ID_STEP * row);
        struct WidgetLabelTextView *label;
        Widget_SetWidgetFlag100(item, 0);
        label = ((struct WidgetLabelTextView *)(item->label));
        if (player != -1 && item == SmpOverlay_GetSlotValue(((void *)(menu->list)), player)) {
            ((label->text) = (menu->players[player].slots[menu->players[player].chosen]));
        } else if (g_profileSlotIndices[row * PROFILE_RECORD_BYTES] >= 0) {
            ((label->text) = (&g_localPlayerProfiles[row * PROFILE_RECORD_BYTES]));
        } else {
            ((label->text) = (void *)(0));
        }
    }
}

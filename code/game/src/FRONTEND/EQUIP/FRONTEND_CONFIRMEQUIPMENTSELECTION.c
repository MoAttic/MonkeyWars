#include "PORT/STORAGE_VIEW.H"
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OWNERRECAT8V1.H"
#include "COMMON/LABEL.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SCREEN.H"
#include "COMMON/REQUESTRECAT10.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "FRONTEND/MENU_IMAGE.H"

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_equipmentAndResultsScreen;
#else
#line 14
extern GUEST_PTR_FIELD(void *) g_equipmentAndResultsScreen;
#define g_equipmentAndResultsScreen STORAGE_VIEW(g_equipmentAndResultsScreen, struct Screen42 *)
#endif
extern void SmpOverlay_SetSlotValue(struct MenuSlotValueArrayView *, s32, s32);
extern void Preview_SetPreviewTransformUpdate(struct Object49C *, s32);
s32 Frontend_ConfirmEquipmentSelection(void *unused0, void *unused1, s32 event) {
    s32 player;
    s32 i;
    s32 delay;
    u8 *settings;
    struct Screen42 *screen;
    player = event & 0xFFFF;
    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_equipmentAndResultsScreen, struct Screen42 *)->entries[player].state != 1) return 0;
#else
#line 25
    if (g_equipmentAndResultsScreen->entries[player].state != 1) return 0;
#endif
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_equipmentAndResultsScreen, struct Screen42 *)->entries[player].selection != 5) return 0;
#else
#line 26
    if (g_equipmentAndResultsScreen->entries[player].selection != 5) return 0;
#endif
    {
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_equipmentAndResultsScreen, struct Screen42 *)->entries[player].state = 2;
#else
#line 28
        g_equipmentAndResultsScreen->entries[player].state = 2;
#endif
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_SetSlotValue(GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct Screen42 *)->entries[0].slots, struct MenuSlotValueArrayView *), player, 1);
#else
#line 29
        SmpOverlay_SetSlotValue(g_equipmentAndResultsScreen->entries[0].slots, player, 1);
#endif
#line 30
        for (i = 0; i < 6; i++) {
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct Screen42 *)->entries[0].window, void *), g_equipmentOptionWidgetIds[player][i].value), 1);
#else
#line 31
            Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_equipmentAndResultsScreen->entries[0].window, g_equipmentOptionWidgetIds[player][i].value), 1);
#endif
#line 32
        }
        Key_FindKeyIndex(g_gameSettings.playerSettings[player].character);
#if __SIZEOF_POINTER__ > 4
        settings = (u8 *)GUEST_GET(g_equipmentAndResultsScreen, struct Screen42 *) + (player * sizeof(struct Entry42) + 8);
#else
#line 34
        settings = (u8 *)g_equipmentAndResultsScreen + (player * sizeof(struct Entry42) + 8);
#endif
        { void *panel = settings; settings = (u8 *)g_playerSettings; Preview_SetPreviewTransformUpdate(panel, 0); }
        if (Frontend_CountActiveEquipmentPanels() != 0) return 0;
        {
            Equip_ApplySelectedPlayerLoadouts();
#if __SIZEOF_POINTER__ > 4
            screen = GUEST_GET(g_equipmentAndResultsScreen, struct Screen42 *);
#else
#line 39
            screen = g_equipmentAndResultsScreen;
#endif
            screen->state = 5;
            screen->next = 4;
            switch (settings[-195]) {
            case 0: delay = 20; break;
            case 3: delay = 10; break;
            case 2: delay = 15; break;
            default: return 0;
            }
            screen->delay = delay;
        }
    }
    return 0;
}

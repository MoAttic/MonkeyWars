#include "PORT/PTR_OPS.H"
#line 1
#ifndef FRONTEND_ENTRYRECAT4D4_H
#define FRONTEND_ENTRYRECAT4D4_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/OWNERRECAT8V1.H"
#include "COMMON/LABEL.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
/* One player panel of the equipment screen: the model preview, then the panel state and its selection. */
typedef struct EquipmentPanel {
    ModelPreview preview;
    s32 state;
    s32 selection;
    s32 values[6];
    void *item;
    s32 mode;
} EquipmentPanel;
/* The one record behind g_equipmentAndResultsScreen. */
typedef struct EquipmentScreen {
    void *window;
    void *menu;
    EquipmentPanel panels[4];
    void *leftArrow;
    s32 leftStep;
    void *rightArrow;
    s32 rightStep;
    s32 state;
    int timer;
    void *resource;
    void *message;
    int next;
    char badges[4][0xC0];
} EquipmentScreen;
extern EquipmentScreen *g_equipmentAndResultsScreen;





struct LoadEquipmentSelectionEntry;
struct LoadEquipmentSelectionEntry {
    char pad0[0x4B0];
    s32 values[6];
    char pad4C8[0x4CC - 0x4C8];
    s32 mode;
};

struct LoadEquipmentSelectionEntry;
struct ScreenFrontendLoadEquipmentSelections;
struct ScreenFrontendLoadEquipmentSelections {
    void *window;
#line 25
    s32 pad4;
    struct LoadEquipmentSelectionEntry entries[4];
};






struct ResourceSmpFlickerCreateFlickerWidget;






extern void Equip_ApplySelectedPlayerLoadouts(void);

#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

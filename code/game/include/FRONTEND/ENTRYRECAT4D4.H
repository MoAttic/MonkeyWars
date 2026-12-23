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


struct ResultsPlayerPanel;
struct ResultsPlayerPanel {
    char pad0[0x4A8];
    s32 state;
    s32 selection;
    s32 values[6];
    void *item;
#line 37
    s32 mode;
};

struct FourPlayerResultsScreen;
struct ResultsPlayerPanel;
struct FourPlayerResultsScreen {
    void *window;
#line 44
    void *menu;
#line 45
    struct ResultsPlayerPanel panels[4];
    void *leftArrow;
#line 47
    s32 leftStep;
    void *rightArrow;
#line 49
    s32 rightStep;
    s32 state;
    int timer;
    void *resource;
#line 53
    void *message;
#line 54
    int next;
    char pad136C[0x4];
    char badges[4][0xC0];
};
typedef struct FourPlayerResultsScreen FourPlayerResultsScreen;




struct ResourceSmpFlickerCreateFlickerWidget;

struct ResultsPlayerPanel;
struct FourPlayerResultsScreen;


struct FourPlayerResultsScreen;





extern void Equip_ApplySelectedPlayerLoadouts(void);

struct Entry42 {
    void *window;
#line 79
    void *slots;
#line 80
    struct Object49C panel;
    char pad4A8[8];
    s32 state;
    s32 selection;
    char pad4B8[0x18];
};
struct Screen42 {
    struct Entry42 entries[4];
    char pad1340[0x18];
    s32 state;
    s32 next;
    char pad1360[8];
    s32 delay;
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef FRONTEND_ENTRYRECAT4D4_H
#define FRONTEND_ENTRYRECAT4D4_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/OWNERRECAT8V1.H"
#include "COMMON/LABEL.H"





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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr window;
#else
#line 24
    void *window;
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr item;
#else
#line 36
    struct MenuWidget *item;
#endif
#line 37
    s32 mode;
};

struct FourPlayerResultsScreen;
struct ResultsPlayerPanel;
struct FourPlayerResultsScreen {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr window;
#else
#line 43
    void *window;
#endif
#line 44
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr menu;
#else
#line 44
    void *menu;
#endif
#line 45
    struct ResultsPlayerPanel panels[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr leftArrow;
#else
#line 46
    MenuWidget *leftArrow;
#endif
#line 47
    s32 leftStep;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr rightArrow;
#else
#line 48
    MenuWidget *rightArrow;
#endif
#line 49
    s32 rightStep;
    s32 state;
    int timer;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr resource;
#else
#line 52
    void *resource;
#endif
#line 53
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr message;
#else
#line 53
    MenuWidget *message;
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr window;
#else
#line 78
    MenuWidget *window;
#endif
#line 79
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr slots;
#else
#line 79
    struct MenuSlotValueArrayView *slots;
#endif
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
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_FRONTEND_ENTRYRECAT4D4_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_FRONTEND_ENTRYRECAT4D4_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

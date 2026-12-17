#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_RESULTSOPTIONSSCREEN_H
#define COMMON_RESULTSOPTIONSSCREEN_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"

struct ResourceSmpFlickerCreateFlickerWidget;

struct ResultsOptionsScreen;
struct WidgetLabelTextView;
struct ResultsOptionsScreen {
    char pad0[0x20];
    char panels[2][0x4A8];
#if __SIZEOF_POINTER__ > 4
    union { N64cGuestPtr root; N64cGuestPtr parent; };
#else
#line 14
    union { MenuWidget *root; void *parent; };
#endif
#line 15
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr nodes;
#else
#line 15
    void *nodes;
#endif
#line 16
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr leftPanel;
#else
#line 16
    MenuWidget *leftPanel;
#endif
#line 17
    s32 leftStep;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr rightPanel;
#else
#line 18
    MenuWidget *rightPanel;
#endif
#line 19
    s32 rightStep;
    s32 state;
    s32 slideFrames;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr resource;
#else
#line 22
    void *resource;
#endif
#line 23
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr focusItem;
#else
#line 23
    MenuWidget *focusItem;
#endif
#line 24
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr owner;
#else
#line 24
    struct WidgetLabelTextView *owner;
#endif
#line 25
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr item155;
#else
#line 25
    MenuWidget *item155;
#endif
#line 26
    char pad9A0[0xA04 - 0x9A0];
    char text[64];
    s32 selection;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr window;
#else
#line 29
    MenuWidget *window;
#endif
#line 30
    s32 modeFlag;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr item;
#else
#line 31
    MenuWidget *item;
#endif
#line 32
    char padA54[0xA58 - 0xA54];
    s32 wordA58;
    s32 player;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr bannerShadow;
#else
#line 35
    MenuWidget *bannerShadow;
#endif
#line 36
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr banner;
#else
#line 36
    MenuWidget *banner;
#endif
#line 37
    s32 blinking;
    s32 frames;
    s32 blinkDelay;
    u8 owned[5];
    u8 pending[5];
};

struct ProfileWeaponOwnedView;
struct ProfileWeaponOwnedView {
    char pad0[0x11C];
    u8 owned;
};


struct PlayerSettingsOptionRow;
struct PlayerSettingsOptionRow {
    s32 portrait; /* character portrait image id shown in result and selection rows */
    f32 scale[4];
    f32 distance[4];
    CVector3 position[4];
    s32 light[4];
    char pad64[0x70 - 0x64];
};








struct ScreenFrontendMarkLinkedTrialsAvailable;
struct ScreenFrontendMarkLinkedTrialsAvailable {
    char pad0[0xA5C];
    s32 player;
    char padA60[0xA74 - 0xA60];
    u8 owned[0xA79 - 0xA74];
    u8 unlocked[1];
};

struct ResultsPreviewProfile;
struct ResultsPreviewProfile {
    char pad0[0x7E];
    u8 single[5];
    u8 versus[5];
    u8 three[5];
    u8 four[5];
    char pad92[0x190 - 0x92];
};

struct ResultsOptionsScreen;


struct ResourceSmpFlickerCreateFlickerWidget;






struct Pair;
struct Pair {
    s32 a;
    s32 b;
    struct {
        s32 id;
    } c;
};



struct EntryFrontendRefreshTrialCharacterPreview;
struct EntryFrontendRefreshTrialCharacterPreview {
    char pad[0x80];
    s8 kind;
    char tail[21];
};

struct EntryFrontendRefreshTrialCharacterPreview;
struct GameSettingsModeStatusView;
struct GameSettingsModeStatusView {
    char pad0[0xD];
    u8 mode;
    char padE[0xD0 - 0xE];
    struct EntryFrontendRefreshTrialCharacterPreview status[8];
};


struct ResourceSmpFlickerCreateFlickerWidget;


struct MenuMarker;
struct ScreenFrontendAnimateResultsOptionsScreen;
struct ScreenFrontendAnimateResultsOptionsScreen {
    char pad0[0x978];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr left;
#else
#line 132
    struct MenuMarker *left;
#endif
#line 133
    s32 leftSpeed; /* slide step, stored as a word and read back as its low half */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr right;
#else
#line 134
    struct MenuMarker *right;
#endif
#line 135
    s32 rightSpeed; /* slide step, stored as a word and read back as its low half */
    s32 state;
    s32 timer;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr prompt;
#else
#line 138
    void *prompt;
#endif
#line 139
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr button;
#else
#line 139
    void *button;
#endif
#line 140
    char pad998[0xA48 - 0x998];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr pulse;
#else
#line 141
    struct MenuMarker *pulse;
#endif
#line 142
    char padA4C[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr banner;
#else
#line 143
    struct MenuMarker *banner;
#endif
#line 144
    s32 clock;
    s32 requested;
};

struct WidgetLabelTextView;


struct ResultsOptionEntry;
struct ResultsOptionEntry {
    s32 id;
    s32 first;
    s32 second;
    char pad[28 - 12];
};


struct WidgetFlagsView;

struct TableFrontendMarkLinkedTrialsAvailable;
struct TableFrontendMarkLinkedTrialsAvailable {
    u8 pad0;
    u8 first;
    u8 items[3];
};


struct ResultsOptionsScreen;
typedef struct ResultsOptionsScreen ResultsOptionsScreen;


struct RecordFrontendFillTrialPresetWeaponRows;
struct RecordFrontendFillTrialPresetWeaponRows {
    char pad0[6];
    u16 items[8];
};

struct ProfileWeaponOwnedView;
typedef struct ProfileWeaponOwnedView ProfileWeaponOwnedView;

struct RecordFrontendFillTrialPresetWeaponRows;
typedef struct RecordFrontendFillTrialPresetWeaponRows RecordFrontendFillTrialPresetWeaponRows;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_RESULTSOPTIONSSCREEN_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_RESULTSOPTIONSSCREEN_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

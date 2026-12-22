#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_RESULTSOPTIONSSCREEN_H
#define COMMON_RESULTSOPTIONSSCREEN_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"

struct ResourceSmpFlickerCreateFlickerWidget;

struct ResultsOptionsScreen;
struct ResultsOptionsScreen {
    char pad0[0x20];
    char panels[2][0x4A8];
    union { void *root; void *parent; };
#line 15
    void *nodes;
#line 16
    void *leftPanel;
#line 17
    s32 leftStep;
    void *rightPanel;
#line 19
    s32 rightStep;
    s32 state;
    s32 slideFrames;
    void *resource;
#line 23
    void *focusItem;
#line 24
    void *owner;
#line 25
    void *item155;
#line 26
    char pad9A0[0xA04 - 0x9A0];
    char text[64];
    s32 selection;
    void *window;
#line 30
    s32 modeFlag;
    void *item;
#line 32
    char padA54[0xA58 - 0xA54];
    s32 wordA58;
    s32 player;
    void *bannerShadow;
#line 36
    void *banner;
#line 37
    s32 blinking;
    s32 frames;
    s32 blinkDelay;
    u8 owned[5];
    u8 pending[5];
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





struct ResultsOptionEntry;
struct ResultsOptionEntry {
    s32 id;
    s32 first;
    s32 second;
    s32 neighbors[4];
};



struct TableFrontendMarkLinkedTrialsAvailable;
struct TableFrontendMarkLinkedTrialsAvailable {
    u8 pad0;
    u8 first;
    u8 items[3];
};


struct ResultsOptionsScreen;
typedef struct ResultsOptionsScreen ResultsOptionsScreen;




#if defined(__has_include)
#endif
#endif

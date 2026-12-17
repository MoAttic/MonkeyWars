#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_TEXTLAYERMETRICS_H
#define COMMON_TEXTLAYERMETRICS_H
#include "TYPES.H"
#include "COMMON/SESSION_STATE.H"
#include "COMMON/LEVEL_ACTOR.H"
#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern char g_playerMenuValueFormat[];
#endif
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
struct CMenu_t;
typedef struct CMenu_t CMenu;

struct EntryPakCreateMenuFromParameters;

struct StyledMenuTextPanel;
typedef struct StyledMenuTextPanel StyledMenuTextPanel;

struct TextLayerMetrics;

struct TextLayerMetrics;
typedef struct TextLayerMetrics TextLayerMetrics;

struct MenuCharacterPreviewState;
typedef struct MenuCharacterPreviewState MenuCharacterPreviewState;

struct LayeredText;
typedef struct LayeredText LayeredText;

struct LayeredText;
struct LayeredText {
    int value;
    short mode;
    short reserved;
    int flags;
    int reservedWord1;
    int reservedWord2;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr text;
#else
#line 38
    int *text;
#endif
#line 39
    int reservedWord3;
    int spacing;
    int reservedWord4;
    int reservedWord5;
};

struct StyledMenuTextPanel;
struct StyledMenuTextPanel {
    s16 selectedIndex;
    s16 x; /* 0x02 */
    s16 y; /* 0x04 */
    char pad6[6];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr entries;
#else
#line 51
    struct TextBoundsText *entries; /* 0x0C */
#endif
#line 52
    s32 count; /* 0x10 */
    char pad14[0x1C];
    f32 alpha; /* 0x30 */
    f32 fade; /* 0x34 */
    s32 shadowEnabled;
    s32 shadowClearRequest;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr data;
#else
#line 58
    struct TextBoundsData *data; /* 0x40 */
#endif
#line 59
};

struct PakMenuInputStateView;
struct PakMenuInputStateView {
    char pad00[0xB0];
    s32 buttons;
    s32 pressedButtons;
    char padB8[0xBC - 0xB8];
    s32 history1;
};


struct CMenu_t;
struct PakMenuInputStateView;
struct TablePakUpdateDialogList;
struct CMenu_t {
    char pad00[0x8];
    s32 handle;
    char pad0C[0x14 - 0xC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr table;
#else
#line 78
    struct TablePakUpdateDialogList *table;
#endif
#line 79
    char pad18[0x20 - 0x18];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr state;
#else
#line 80
    struct PakMenuInputStateView *state;
#endif
#line 81
    char pad24[0x28 - 0x24];
    s16 kind;
    char pad2A[0x1D4 - 0x2A];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 84
    struct CMenu_t *next;
#endif
#line 85
};



struct TablePakUpdateDialogList {
    char pad00[0xC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr handler;
#else
#line 91
    void (*handler)(CMenu *, MessageList *);
#endif
#line 92
};

struct ParamsPakAllocateMenu;

struct PakMenuInputStateView;
typedef struct PakMenuInputStateView PakMenuInputStateView;

struct MenuTemplateParameters;

struct CMenuFontInfo_t;

struct MenuRules;
struct Outer;

struct Outer;

struct PakMenuChoiceEntry;
struct MenuRules;
struct PakMenuChoiceEntry {
    char pad0[8];
    s32 flags;
    char pad0C[4];
    s8 back[4];
    char pad14[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr target;
#else
#line 116
    struct MenuRules *target;
#endif
#line 117
    char pad1C[0xC];
};

struct PakMenuChoiceEntry;
struct MenuCursorNavigationView;

struct PreviewWidget;
typedef struct PreviewWidget PreviewWidget;

struct PreviewWidget;
struct PreviewWidget {
    float x;
    float y;
    float depth;
    char padc[8];
    float dx;
    float dy;
    float dz;
    char pad20[0xD4];
    float size;
    char padf8[0x90];
};

struct MenuCharacterPreviewState;
struct MenuCharacterPreviewState {
    int selection;
    PreviewWidget model;
    s32 reserved18C;
    LevelActor actor; /* 0x190 */
    int active;
    float size;
};

struct MenuCharacterPreviewState;
struct MenuPreviewSelectionView;

struct PakMenuVirtualNode;
struct PakMenuVirtualNode {
    char pad0[0x14];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr vtable;
#else
#line 156
    void **vtable;
#endif
#line 157
    char pad18[0x1B8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 158
    struct PakMenuVirtualNode *next;
#endif
#line 159
};

struct MenuPreviewSelectionView;
typedef struct MenuPreviewSelectionView MenuPreviewSelectionView;


struct PakMenuVirtualNode;
struct MenuCallbackListOwner;

struct StyledMenuTextEntryView;
typedef struct StyledMenuTextEntryView StyledMenuTextEntryView;

struct ObjectPakDrawMenuCharacter;


typedef struct CMenu_t Node_Pak_CountLiveNodes;

struct CMenuFontInfo_t;
typedef struct CMenuFontInfo_t CMenuFontInfo;


struct MenuCreationParameters;

struct StyledMenuTextEntryView;

struct GamePlayerListView;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_TEXTLAYERMETRICS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_TEXTLAYERMETRICS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_TEXTLAYERMETRICS_H
#define COMMON_TEXTLAYERMETRICS_H
#include "TYPES.H"
#include "COMMON/SESSION_STATE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
struct CMenu_t;
typedef struct CMenu_t CMenu;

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
    void *text;
#line 39
    int reservedWord3;
    int spacing;
    int reservedWord4;
    int reservedWord5;
};

struct CMenu_t;
struct CMenu_t {
    char pad00[0x8];
    s32 handle;
    char pad0C[0x14 - 0xC];
    void *table;
#line 79
    char pad18[0x20 - 0x18];
    void *state;
#line 81
    char pad24[0x28 - 0x24];
    s16 kind;
    char pad2A[0x1D4 - 0x2A];
    void *next;
#line 85
};






struct CMenuFontInfo_t;

struct MenuRules;

struct MenuRules;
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
/* The preview widget definition of the menu pack (widget pack section): 392 bytes. */
_Static_assert(sizeof(struct PreviewWidget) == 392, "preview widget record");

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







typedef struct CMenu_t Node_Pak_CountLiveNodes;

struct CMenuFontInfo_t;
typedef struct CMenuFontInfo_t CMenuFontInfo;




#if defined(__has_include)
#endif
#endif

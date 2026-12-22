#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_SLOTRECATCV1_H
#define COMMON_SLOTRECATCV1_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"



extern void Node_SkipResourceOperation(void);

struct ArchiveTextureEntry;
typedef struct ArchiveTextureEntry ArchiveTextureEntry;






struct TimerFrontendUpdateImageReleaseTimers;
struct TimerFrontendUpdateImageReleaseTimers {
    s32 owner;
    s16 delay;
};
struct ArchiveImageReleasePool;
struct TimerFrontendUpdateImageReleaseTimers;
struct ArchiveImageReleasePool {
    s16 count;
    void *resources;
#line 75
    s32 timerCount;
    void *timers;
#line 77
};

struct Field_u16_14;


extern int g_frontendResourceFirstScreen;




struct WidgetRecordValueQuadView;
struct WidgetRecordValueQuadView {
    char pad[0x2C];
    s32 values[4];
};

extern s32 Node_GetFirstResourceScreen(void);








extern s16 Node_GetTextureEntryHeight(s32 index);


struct Style;
struct Style {
    f32 scaleX;
    f32 scaleY;
    s32 v[5];
};

struct UiWidget;
struct UiWidget {
    void *parent, *next, *children;
#line 142
    char padC[2];
    u16 type;
    char pad10[2];
    u16 flags;
    char pad14[0x18];
    s32 words[4];
    char pad3C[8];
    s32 extra;
};

extern s16 Node_GetResourceScreenCount(void);

struct FileHeader;
typedef struct FileHeader FileHeader;

struct ArchiveTextureEntry;
struct ArchiveTextureEntry {
    s32 imageHandle;
    s32 flags;
    s16 bitsPerPixel;
    s16 width;
    s16 height;
    s16 paletteCount;
    s32 reservedWord;
    s32 pixelOffset;
    s32 paletteOffset;
};

struct ArchiveTextureEntry;
struct FileHeader;
struct FileHeader {
    char pad0[0x25C];
    void *textureEntries;
#line 175
};

struct UiWidget;
typedef struct UiWidget UiWidget;
enum { UI_WIDGET_HEADER_BYTES = __builtin_offsetof(UiWidget, words) };
extern void Node_BuildArchiveScreen(s32 index, void *data, s32 bytes);
#line 179

struct Pair2C;
struct Pair2C {
    char pad[0x2C];
    u8 first;
    u8 second;
};

struct Pair2C;

extern s16 Node_GetTextureEntryWidth(s32 index);




struct Style;
typedef struct Style Style;



struct ArchiveImageReleasePool;
typedef struct ArchiveImageReleasePool ArchiveImageReleasePool;

struct Pair14;

struct ArchiveTextureDataEntryView;
struct FrontendTextureTimerEntry;



struct WidgetRecordValueQuadView;

extern s32 Node_GetTextureChromaKey(s32 index);

struct ArchiveTextureDataEntryView;
struct FrontendTextureTimerEntry;
#if defined(__has_include)
#endif
#endif

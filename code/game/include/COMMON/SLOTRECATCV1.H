#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_SLOTRECATCV1_H
#define COMMON_SLOTRECATCV1_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"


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


struct Style;
struct Style {
    f32 scaleX;
    f32 scaleY;
    s32 v[5];
};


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
    void *textureEntries;
#line 175
};

#line 179


struct Style;
typedef struct Style Style;


struct ArchiveImageReleasePool;
typedef struct ArchiveImageReleasePool ArchiveImageReleasePool;

struct ArchiveTextureDataEntryView;
struct FrontendTextureTimerEntry;


struct ArchiveTextureDataEntryView;
struct FrontendTextureTimerEntry;
#if defined(__has_include)
#endif
#endif

#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_SLOTRECATCV1_H
#define COMMON_SLOTRECATCV1_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
struct ArchiveChunkImageSlot;
struct ArchiveChunkImageSlot {
    char pad0[8];
    u16 flags;
    char padA[2];
    char data[32];
};

struct ArchiveChunkImageEntry;
struct ArchiveChunkImageSlot;
struct ArchiveChunkImageEntry {
    s32 active;
    char pad4[0x300];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr buffers[96];
#else
#line 18
    void *buffers[96];
#endif
#line 19
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr ns;
#else
#line 19
    struct ArchiveChunkImageSlot **ns;
#endif
#line 20
    char pad488[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr def;
#else
#line 21
    FontGlyphCountView *def;
#endif
#line 22
    char pad490[0xC];
};
struct ArchiveChunkImageEntry;
struct PoolFrontendReleaseChunkImages;
struct PoolFrontendReleaseChunkImages {
    s16 count;
    char pad2[6];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr entries;
#else
#line 29
    struct ArchiveChunkImageEntry *entries;
#endif
#line 30
};


extern void Node_SkipResourceOperation(void);

struct ArchiveTextureEntry;
typedef struct ArchiveTextureEntry ArchiveTextureEntry;


struct ArchiveOwnedImageSlot;
struct ArchiveOwnedImageSlot {
    char pad0[4];
    s32 owner;
    u16 flags;
    char padA[2];
    char data[32];
};


struct ArchiveChunkImageListsView;
struct ArchiveChunkImageListsView {
    char pad[0x484];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr primary;
#else
#line 52
    void **primary;
#endif
#line 53
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr optional;
#else
#line 53
    void **optional;
#endif
#line 54
    char rest[16];
};


struct ResourceFrontendUpdateImageReleaseTimers;
struct ResourceFrontendUpdateImageReleaseTimers {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr data;
#else
#line 60
    void *data;
#endif
#line 61
    s32 flags;
    char pad8[0x14];
};
struct TimerFrontendUpdateImageReleaseTimers;
struct TimerFrontendUpdateImageReleaseTimers {
    s32 owner;
    s16 delay;
};
struct ArchiveImageReleasePool;
struct ResourceFrontendUpdateImageReleaseTimers;
struct TimerFrontendUpdateImageReleaseTimers;
struct ArchiveImageReleasePool {
    s16 count;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr resources;
#else
#line 74
    struct ResourceFrontendUpdateImageReleaseTimers *resources;
#endif
#line 75
    s32 timerCount;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr timers;
#else
#line 76
    struct TimerFrontendUpdateImageReleaseTimers *timers;
#endif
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

struct PoolFrontendReleaseChunkImages;
typedef struct PoolFrontendReleaseChunkImages PoolFrontendReleaseChunkImages;

struct ButtonWidget;
typedef struct ButtonWidget ButtonWidget;



struct ArchiveChunkImageSlot;
typedef struct ArchiveChunkImageSlot ArchiveChunkImageSlot;



extern s16 Node_GetTextureEntryHeight(s32 index);

struct ArchiveOwnedImageEntry;
struct ArchiveOwnedImageSlot;
struct ArchiveOwnedImageEntry {
    s32 active;
    char pad4[0x300];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr buffers[96];
#else
#line 115
    void *buffers[96];
#endif
#line 116
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr pages;
#else
#line 116
    struct ArchiveOwnedImageSlot **pages;
#endif
#line 117
    char pad488[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr def;
#else
#line 118
    FontGlyphCountView *def;
#endif
#line 119
    unsigned char refCount;
    char pad491[0xB];
};
struct ArchiveOwnedImageEntry;
struct PoolFrontendReleaseActiveChunkImages;
struct PoolFrontendReleaseActiveChunkImages {
    s16 count;
    char pad2[6];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr entries;
#else
#line 127
    struct ArchiveOwnedImageEntry *entries;
#endif
#line 128
};

struct Style;
struct Style {
    f32 scaleX;
    f32 scaleY;
    s32 v[5];
};

struct UiWidget;
struct UiWidget {
    s32 name;
#if __SIZEOF_POINTER__ > 4
    u32 next;
    u32 children;
#else
#line 140
    struct UiWidget *next;
    struct UiWidget *children;
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr textureEntries;
#else
#line 174
    struct ArchiveTextureEntry *textureEntries;
#endif
#line 175
};

struct UiWidget;
typedef struct UiWidget UiWidget;
#if __SIZEOF_POINTER__ > 4
#include "PORT/GUEST_ADDRESS.H"
enum { UI_WIDGET_HEADER_BYTES = __builtin_offsetof(UiWidget, words) };
extern void Node_BuildArchiveScreen(s32 index, void *data, s32 bytes);
_Static_assert(sizeof(UiWidget) == 0x48, "archive widget size");
_Static_assert(__builtin_offsetof(UiWidget, words) == 0x2c, "archive widget layout");
#endif
#line 179

struct Pair2C;
struct Pair2C {
    char pad[0x2C];
    u8 first;
    u8 second;
};

struct Pair2C;

extern s16 Node_GetTextureEntryWidth(s32 index);



struct ArchiveOwnedImageSlot;
typedef struct ArchiveOwnedImageSlot ArchiveOwnedImageSlot;

struct Style;
typedef struct Style Style;



struct ArchiveImageReleasePool;
typedef struct ArchiveImageReleasePool ArchiveImageReleasePool;

struct Pair14;
struct ButtonWidget;
struct ButtonWidget {
    char pad0[0x2C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr normal;
#else
#line 208
    struct Pair14 *normal;
#endif
#line 209
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr highlighted;
#else
#line 209
    struct Pair14 *highlighted;
#endif
#line 210
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr pressed;
#else
#line 210
    struct Pair14 *pressed;
#endif
#line 211
};

struct FileState;
struct ArchiveTextureDataEntryView;
struct FrontendTextureTimerEntry;
struct ChunkFrontendEvictExpiredImages;
struct FileState {
    s32 streamHandle;
    char pad4[0x244];
    s32 textureDataOffset;
    char pad24C[0x10];
    s16 count;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr entries;
#else
#line 223
    struct ArchiveTextureDataEntryView *entries;
#endif
#line 224
    char pad264[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr resources;
#else
#line 225
    struct FrontendTextureTimerEntry *resources;
#endif
#line 226
    char pad26C[4];
    s16 chunkCount;
    char pad272[6];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr chunks;
#else
#line 229
    struct ChunkFrontendEvictExpiredImages *chunks;
#endif
#line 230
    char pad27C[0x28];
    s32 locked;
};

struct PoolFrontendReleaseActiveChunkImages;
typedef struct PoolFrontendReleaseActiveChunkImages PoolFrontendReleaseActiveChunkImages;

struct FileState;
typedef struct FileState FileState;

struct WidgetRecordValueQuadView;

extern s32 Node_GetTextureChromaKey(s32 index);

struct ChunkFrontendEvictExpiredImages;
struct ArchiveOwnedImageSlot;
struct FontGlyphCountView;
struct ChunkFrontendEvictExpiredImages {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr active;
#else
#line 248
    void *active;
#endif
#line 249
    char pad4[0x480];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr slots;
#else
#line 250
    struct ArchiveOwnedImageSlot **slots;
#endif
#line 251
    char pad488[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr header;
#else
#line 252
    struct FontGlyphCountView *header;
#endif
#line 253
    u8 live;
    char pad491[0xB];
};
struct ChunkFrontendEvictExpiredImages;
struct ArchiveTextureDataEntryView;
struct FrontendTextureTimerEntry;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_SLOTRECATCV1_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_SLOTRECATCV1_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_WIDGETRECAT34_H
#define COMMON_WIDGETRECAT34_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
extern void Node_InitializeResourceState(void);

struct WidgetTextureRetentionView;
typedef struct WidgetTextureRetentionView WidgetTextureRetentionView;

extern s16 Node_GetResourceLanguageCount(void);


extern void Node_ReleaseUnretainedTextureEntries(void);

extern void Node_ClearResourceInitializationFlag(void);


extern short Node_GetFontMetricAtA(int index);

extern int Node_ReturnOne(void);

struct BufferPool;

struct BufferPool;

extern int Node_ReturnConstantOne(void);

extern void Node_AcquireAllResourceTextures(void);



extern short Node_GetFontMetricAtC(int index);

struct ManagerFrontendReleaseAllChunkImages;
typedef struct ManagerFrontendReleaseAllChunkImages ManagerFrontendReleaseAllChunkImages;

extern void Node_LoadLanguageStringsIfAny(s32);

extern short Node_GetFontBitmapCount(int index);

extern int Node_ReturnUnitValue(void);

extern signed char Node_GetFontCharacterPhysicalWidth(int entry, int index);

extern short g_frontendResourceLanguageCount;


extern short Node_GetFontLetterSpacing(int index);

struct ManagerFrontendReleaseAllChunkImages;
struct ManagerFrontendReleaseAllChunkImages {
    short count;
    char pad2[0x32];
    int mode;
};

extern signed char Node_GetFontCharacterHeight(int entry, int index);

struct WidgetTextureRetentionView;
struct WidgetTextureRetentionView {
    char pad0[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 62
    struct WidgetTextureRetentionView *next;
#endif
#line 63
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr child;
#else
#line 63
    struct WidgetTextureRetentionView *child;
#endif
#line 64
    char padC[2];
    u16 type;
    char pad10[0x1C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr normal;
#else
#line 67
    struct WidgetTextureRetentionView *normal;
#endif
#line 68
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr highlighted;
#else
#line 68
    struct WidgetTextureRetentionView *highlighted;
#endif
#line 69
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr pressed;
#else
#line 69
    struct WidgetTextureRetentionView *pressed;
#endif
#line 70
};

/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_WIDGETRECAT34_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_WIDGETRECAT34_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

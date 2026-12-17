#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MENU_OPTIONEDITSTATE_H
#define MENU_OPTIONEDITSTATE_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/TEXTLAYERMETRICS.H"
#include "COMMON/SHAREDPLAYER.H"

struct OptionsPakAdjustPackedButtonOption;
struct OptionsPakAdjustPackedButtonOption {
    s32 flags;
    s32 pad4[3];
    s32 value;
};

struct OptionEditState;
struct OptionEditState {
    char p[20];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr textAddressPointer;
#else
#line 18
    s32 *textAddressPointer;
#endif
#line 19
    char q[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr selectedObject;
#else
#line 20
    struct OptionEditState *selectedObject;
#endif
#line 21
    s32 controller;
    char r[52];
    s32 modelIndex;
    char a[1408];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr modelOwner;
#else
#line 25
    struct OptionEditState *modelOwner;
#endif
#line 26
};

struct OptionEditContext;
struct ActorAnimationEventTable;
struct OptionEditContext {
    char pad0[0x8];
    struct ActorAnimationEventTable modelRecords;
};


struct OptionEditContext;
typedef struct OptionEditContext OptionEditContext;

struct OptionEditState;
typedef struct OptionEditState OptionEditState;



#if defined(VERSION_DE) || defined(VERSION_US_REV1)
s32 Pak_UpdateFirstVolumeLabel(struct LayeredText *field);
#endif


#if defined(VERSION_DE) || defined(VERSION_US_REV1)
s32 Pak_FormatMusicPreview(struct LayeredText *field);
#endif


#if defined(VERSION_DE) || defined(VERSION_US_REV1)
s32 Pak_UpdateThirdVolumeLabel(struct LayeredText *field);
#endif

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_volumeZeroMinimumLabelFixed;
#else
#line 78
extern u8 *g_volumeZeroMinimumLabelFixed;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_volumeZeroMaximumLabelFixed;
#else
#line 79
extern u8 *g_volumeZeroMaximumLabelFixed;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_volumeZeroNeutralLabelFixed;
#else
#line 80
extern u8 *g_volumeZeroNeutralLabelFixed;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_volumeZeroMinimumLabels[];
#else
#line 81
extern u8 *g_volumeZeroMinimumLabels[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_volumeZeroMaximumLabels[];
#else
#line 82
extern u8 *g_volumeZeroMaximumLabels[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_volumeZeroNeutralLabels[];
#else
#line 83
extern u8 *g_volumeZeroNeutralLabels[];
#endif
extern char g_volumePositiveStepFormat[];
extern char g_volumeNegativeStepFormat[];
extern const char g_pakFormatSpacedInt2[6];
extern char g_pakFormatSpacedInt3[];

#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_volumeOneMinimumLabel[];
#else
#line 90
extern char *g_volumeOneMinimumLabel[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_volumeOneMaximumLabel[];
#else
#line 91
extern char *g_volumeOneMaximumLabel[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_volumeOneNeutralLabel[];
#else
#line 92
extern char *g_volumeOneNeutralLabel[];
#endif
#else
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_volumeOneMinimumLabel;
#else
#line 94
extern char *g_volumeOneMinimumLabel;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_volumeOneMaximumLabel;
#else
#line 95
extern char *g_volumeOneMaximumLabel;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_volumeOneNeutralLabel;
#else
#line 96
extern char *g_volumeOneNeutralLabel;
#endif
#endif

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_musicPreviewFixedValueText;
#else
#line 99
extern u8 *g_musicPreviewFixedValueText;
#endif
extern char g_musicPreviewValueFormat_de[];


#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_packedButtonOptionZeroText;
#else
#line 103
extern u8 *g_packedButtonOptionZeroText;
#endif

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_volumeTwoMinimumLabel;
#else
#line 105
extern u8 *g_volumeTwoMinimumLabel;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_volumeTwoMaximumLabel;
#else
#line 106
extern u8 *g_volumeTwoMaximumLabel;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_volumeTwoNeutralLabel;
#else
#line 107
extern u8 *g_volumeTwoNeutralLabel;
#endif

s32 Control_IsStartPressed(Shared_Effect *);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_OPTIONEDITSTATE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_OPTIONEDITSTATE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

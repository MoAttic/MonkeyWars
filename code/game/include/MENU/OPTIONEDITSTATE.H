#include "PORT/PTR_OPS.H"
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
    void *textAddressPointer;
#line 19
    char q[4];
    void *selectedObject;
#line 21
    s32 controller;
    char r[52];
    s32 modelIndex;
    char a[1408];
    void *modelOwner;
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

extern void *g_volumeZeroMinimumLabelFixed;
extern void *g_volumeZeroMaximumLabelFixed;
extern void *g_volumeZeroNeutralLabelFixed;
extern void *g_volumeZeroMinimumLabels[];
extern void *g_volumeZeroMaximumLabels[];
extern void *g_volumeZeroNeutralLabels[];
extern char g_volumePositiveStepFormat[];
extern char g_volumeNegativeStepFormat[];
extern const char g_pakFormatSpacedInt2[6];
extern char g_pakFormatSpacedInt3[];

#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern void *g_volumeOneMinimumLabel[];
extern void *g_volumeOneMaximumLabel[];
extern void *g_volumeOneNeutralLabel[];
#else
extern void *g_volumeOneMinimumLabel;
extern void *g_volumeOneMaximumLabel;
extern void *g_volumeOneNeutralLabel;
#endif

extern void *g_musicPreviewFixedValueText;
extern char g_musicPreviewValueFormat_de[];


extern void *g_packedButtonOptionZeroText;

extern void *g_volumeTwoMinimumLabel;
extern void *g_volumeTwoMaximumLabel;
extern void *g_volumeTwoNeutralLabel;

s32 Control_IsStartPressed(Shared_Effect *);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

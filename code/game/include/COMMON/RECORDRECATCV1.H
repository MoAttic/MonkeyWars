#ifndef COMMON_RECORDRECATCV1_H
#define COMMON_RECORDRECATCV1_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/TEXTLAYERMETRICS.H"




struct PakPreview;
typedef struct PakPreview PakPreview;


struct PakChannelResultView;
struct PakMenuSlot;

struct PakPreview;


struct MenuBuildState;

struct PakChannelResultView;

s32 Timer_UpdateOwnerChannelLabel(struct LayeredText *field, struct MenuBuildState *holder);

extern s32 Control_PeekPakChange(s32);

extern void Note_ProbeStatus(s32);
void Note_ProbeStatus(s32);
s32 Note_GetStatus(s32);

extern char g_pakFormatInt2_TimerFormatpreviewvalue[];

extern const char g_pakFormatDottedTriple[14];

extern char g_pakFormatInt04[];
#if defined(__has_include)
#endif
#endif

#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_LABEL_H
#define COMMON_LABEL_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/OBJECTRECAT28.H"






struct PreviewPositionView;
struct PreviewPositionView {
    char pad[0x480];
    CVector3 position;
};


extern void Focus_RefreshUnlockedFocusLabel(void);

extern void Focus_RefreshProfileStatistics(void);

struct Object49C;
struct Object49C {
    char pad[0x49C];
    s32 value;
};

struct PreviewFacingView;
struct PreviewFacingView {
    char pad[0x48C];
    CVector3 facing;
};

struct PreviewFacingView;
typedef struct PreviewFacingView PreviewFacingView;




struct PreviewPositionView;
typedef struct PreviewPositionView PreviewPositionView;





struct PreviewAngleView;
struct PreviewAngleView {
    char pad[0x498];
    s32 angle;
};




struct PreviewAngleView;
typedef struct PreviewAngleView PreviewAngleView;


















/* The screen builder stores each panel slide step as a 32 bit word of the slot block. The cartridge reads the low
 * half of that word through the view above. The Enhanced edition reads the low half by meaning, so the step is the
 * same on every host. The Original build keeps the cartridge view. */
#define FRONTEND_PANEL_LEFT_STEP(block) ((u16) ((SlotSelectionMenuBlock *) (block))->round492)
#define FRONTEND_PANEL_RIGHT_STEP(block) ((u16) ((SlotSelectionMenuBlock *) (block))->round491)

extern void Focus_UpdateFocusCaption(void);

extern void SmpOverlay_SetObjectValue(struct Object6C *object, s32 value);
extern void Focus_ShowUnlockedEntries(s32 style);

extern void Model_SetPreviewRenderFlags(struct ObjectB8 *, s32);
#if defined(__has_include)
#endif
#endif

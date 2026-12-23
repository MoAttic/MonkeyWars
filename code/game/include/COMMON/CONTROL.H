#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_CONTROL_H
#define COMMON_CONTROL_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"




extern void ScenarioSetup_ClearFlagBits(void);



struct G;
struct G {
    char pad0[0x3DC];
    s32 reservedWord3DC;
    char pad3E0[0x3EC - 0x3E0];
    s32 reservedWord;
    s32 reservedWord1;
    char pad3F4[0x440 - 0x3F4];
    s32 reservedWord2;
    s32 reservedWord3;
    s32 reservedWord4;
    void *reservedPointer;
#line 41
};

struct ResourceSmpFlickerCreateFlickerWidget;

struct ResourceSmpFlickerCreateFlickerWidget;


struct Cup;
struct Cup {
    s32 index;
    s32 stages;
    u8 played[4];
};

/* The cup being played. */
extern struct Cup g_scenarioCupProgress;



struct G;
typedef struct G G;

struct ResourceSmpFlickerCreateFlickerWidget;




extern void ScenarioSetup_ResetSelectionIndicators(void);

struct MenuRenderFill;
struct MenuRenderFill {
    s32 mode;
    f32 color[4];
};


extern s32 ScenarioSetup_DispatchCatalogueEvent(void *eventObject, s32 eventId, s32 eventPayload, s32 eventValue, s32 eventExtra);
extern s32 g_cupCategoryZeroArenaControls[];
extern s32 g_cupCategoryOneArenaControls[];
extern s32 g_cupCategoryThreeArenaControls[];
extern s32 g_cupCategoryTwoArenaControls[];




#if defined(__has_include)
#endif
#endif

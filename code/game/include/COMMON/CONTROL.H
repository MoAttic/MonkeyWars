#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_CONTROL_H
#define COMMON_CONTROL_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"




extern void ScenarioSetup_ClearFlagBits(void);




struct ResourceSmpFlickerCreateFlickerWidget;

struct ResourceSmpFlickerCreateFlickerWidget;


struct Cup;
struct Cup {
    s32 index;
    s32 stages;
    u8 played[5]; /* one bit for each of the 40 arenas of the catalogue */
};

/* The cup being played. */
extern struct Cup g_scenarioCupProgress;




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

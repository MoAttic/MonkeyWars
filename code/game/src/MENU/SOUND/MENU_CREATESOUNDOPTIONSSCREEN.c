#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/MENULISTSCREEN.H"
#include "MENU/MENU_CREATESOUNDOPTIONSSCREEN.H"

#if defined(VERSION_DE) || defined(VERSION_EU_X)
extern s32 SmpFade_CreateFadeWidget(s32, s32);
extern s32 SmpSlider_CreateSliderWidget(s32, s32, s32);
extern void SmpSlider_SetSliderItem(s32, s32);
extern s32 SmpFlicker_CreateFlickerWidget(s32, s32);

s32 Menu_CreateSoundOptionsScreen(void) {
    s32 cue;
    void *memory;
    memory = Cache_AllocateMemory(28);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_soundOptionsScreen, memory);
#else
#line 16
    g_soundOptionsScreen = memory;
#endif
#if defined(VERSION_DE)
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_soundOptionsScreen, struct HudCue *)->handle = SmpFade_CreateFadeWidget(106, 107);
#else
#line 18
    g_soundOptionsScreen->handle = SmpFade_CreateFadeWidget(106, 107);
#endif
    cue = SmpSlider_CreateSliderWidget(109, 110, 0xFF);
#elif defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_soundOptionsScreen, struct HudCue *)->handle = SmpFade_CreateFadeWidget(112, 113);
#else
#line 21
    g_soundOptionsScreen->handle = SmpFade_CreateFadeWidget(112, 113);
#endif
    cue = SmpSlider_CreateSliderWidget(115, 116, 0xFF);
#else
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_soundOptionsScreen, struct HudCue *)->handle = SmpFade_CreateFadeWidget(108, 109);
#else
#line 24
    g_soundOptionsScreen->handle = SmpFade_CreateFadeWidget(108, 109);
#endif
    cue = SmpSlider_CreateSliderWidget(111, 112, 0xFF);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_soundOptionsScreen, struct HudCue *)->cue0 = cue;
#else
#line 27
    g_soundOptionsScreen->cue0 = cue;
#endif
    SmpSlider_SetSliderItem(cue, g_gameSettings.volume[0]);
#if defined(VERSION_DE)
    cue = SmpSlider_CreateSliderWidget(111, 112, 0xFF);
#elif defined(VERSION_EU_X)
    cue = SmpSlider_CreateSliderWidget(117, 118, 0xFF);
#else
    cue = SmpSlider_CreateSliderWidget(113, 114, 0xFF);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_soundOptionsScreen, struct HudCue *)->cue1 = cue;
#else
#line 36
    g_soundOptionsScreen->cue1 = cue;
#endif
    SmpSlider_SetSliderItem(cue, g_gameSettings.volume[1]);
#if defined(VERSION_DE)
    SmpButton_WrapButtonWidget(113);
    cue = SmpFlicker_CreateFlickerWidget(108, 110);
#elif defined(VERSION_EU_X)
    SmpButton_WrapButtonWidget(119);
    cue = SmpFlicker_CreateFlickerWidget(114, 110);
#else
    SmpButton_WrapButtonWidget(115);
    cue = SmpFlicker_CreateFlickerWidget(110, 110);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_soundOptionsScreen, struct HudCue *)->state = 3;
#else
#line 48
    g_soundOptionsScreen->state = 3;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_soundOptionsScreen, struct HudCue *)->ambient = cue;
#else
#line 49
    g_soundOptionsScreen->ambient = cue;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_soundOptionsScreen, struct HudCue *)->reserved14 = -1;
#else
#line 50
    g_soundOptionsScreen->reserved14 = -1;
#endif
    return 0;
}
#endif

#if !(defined(VERSION_DE) || defined(VERSION_EU_X))
/* Phase1 source candidate; contract holds and immutable inputs in per-function JSON. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "TYPES.H"






extern void *SmpFade_CreateFadeWidget(s32 frameId, s32 itemId);
extern void *SmpSlider_CreateSliderWidget(s32 a0, s32 a1, s32 a2);
extern void SmpSlider_SetSliderItem(void *cue, s32 volume);
extern void *SmpFlicker_CreateFlickerWidget(s32 a0, s32 a1);

/* Allocates the HUD-cue object g_soundOptionsScreen, opens its handle for 0x6C/0x6D, starts its two timed cues at the volumes in g_gameSettingsVolumeBytes and its ambient loop, then arms state 3; returns 0. */
s32 Menu_CreateSoundOptionsScreen(void) {
    s32 cue;

    /* the hub's allocation helper returns its SelectionScreenState view; this unit keeps its own HudCue view */
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_soundOptionsScreen, (struct HudCue *) Cache_AllocateMemory(28));
#else
#line 76
    g_soundOptionsScreen = (struct HudCue *) Cache_AllocateMemory(28);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_soundOptionsScreen, struct HudCue *)->handle = GUEST_WORD(int, SmpFade_CreateFadeWidget(108, 109));
#else
#line 77
    g_soundOptionsScreen->handle = GUEST_WORD(int, SmpFade_CreateFadeWidget(108, 109));
#endif
    cue = GUEST_WORD(int, SmpSlider_CreateSliderWidget(111, 112, 0xFF));
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_soundOptionsScreen, struct HudCue *)->cue0 = cue;
#else
#line 79
    g_soundOptionsScreen->cue0 = cue;
#endif
    SmpSlider_SetSliderItem(GUEST_PTR(cue, void *), g_gameSettings.volume[0]);
    cue = GUEST_WORD(int, SmpSlider_CreateSliderWidget(113, 114, 0xFF));
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_soundOptionsScreen, struct HudCue *)->cue1 = cue;
#else
#line 82
    g_soundOptionsScreen->cue1 = cue;
#endif
    SmpSlider_SetSliderItem(GUEST_PTR(cue, void *), g_gameSettings.volume[1]);
    SmpButton_WrapButtonWidget(115);
    cue = GUEST_WORD(int, SmpFlicker_CreateFlickerWidget(110, 110));
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_soundOptionsScreen, struct HudCue *)->state = 3;
#else
#line 86
    g_soundOptionsScreen->state = 3;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_soundOptionsScreen, struct HudCue *)->ambient = cue;
#else
#line 87
    g_soundOptionsScreen->ambient = cue;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_soundOptionsScreen, struct HudCue *)->reserved14 = -1;
#else
#line 88
    g_soundOptionsScreen->reserved14 = -1;
#endif
    return 0;
}
#endif

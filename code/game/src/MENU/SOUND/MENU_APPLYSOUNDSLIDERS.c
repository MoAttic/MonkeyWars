#include "PORT/STORAGE_VIEW.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/MENUSELECTIONMESSAGE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/OWNERRECAT8V1.H"
#include "TYPES.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_soundOptionsScreen;
#else
#line 8
extern GUEST_PTR_FIELD(void *) g_soundOptionsScreen;
#define g_soundOptionsScreen STORAGE_VIEW(g_soundOptionsScreen, struct SoundOptionsScreen *)
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_soundOptionSliders;
#else
#line 9
extern void **g_soundOptionSliders;
#endif
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MENU/MENU_DISPATCHSOUNDOPTIONSEVENT.H"
#include "SYSTEM/SOUND_CONTEXT_MUSIC_AND_VOICE_CONTROL.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#if RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_OPTIONS.H"
#endif

/* Calls MarkMenuEventHandled, then sets the word at offset 0x14 of the object g_soundOptionsScreen points to to -1 and
   calls SmpSlider_SetTransitionMode on the object's first word with 2, returning zero. */



extern void MarkMenuEventHandled(void);

extern void SmpSlider_SetTransitionMode(void *, s32);

/* Dispatches event event through this file's 12-byte handler table, whose rows hold an event at g_soundOptionsEventIds, an actor kind at g_soundOptionsEventKinds and a handler at g_soundOptionsEventHandlers: the first row whose event equals event and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */

typedef s32 (*SoundOptionsEventHandler)(void *, s32, s32, s32, s32);



extern SoundOptionsEventHandler g_soundOptionsEventHandlers;

/* Builds a two-slider menu: allocates eight bytes into g_soundOptionSliders through Cache_AllocateMemory, creates the
   sliders VALUE_1D5/VALUE_1D5+1 and VALUE_1D5+2/VALUE_1D5+3 through SmpSlider_CreateSliderWidget, stores them in the block and sets them
   to the option bytes g_gameSettingsVolumeBytes[0] and [1] through SmpSlider_SetSliderItem, then calls SmpButton_WrapButtonWidget with
   VV_01D3. Returns zero. */



extern void *Cache_AllocateMemory(s32 size);

extern void *SmpSlider_CreateSliderWidget(s32, s32, s32);

extern void SmpSlider_SetSliderItem(void *, s32);

/* Releases the object g_soundOptionSliders holds through Cache_FreeMemory, clears g_soundOptionSliders and returns zero. */



/* Updates the two menu options and plays their change sounds. */




extern int SmpSlider_GetSliderItem(void *slider);



s32 Menu_CancelSoundOptionsScreen(void) {
    struct SoundOptionsScreen *state;

    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
    state = GUEST_GET(g_soundOptionsScreen, struct SoundOptionsScreen *);
#else
#line 63
    state = g_soundOptionsScreen;
#endif
    state->target = -1;
#if __SIZEOF_POINTER__ > 4
    SmpSlider_SetTransitionMode(GUEST_GET(state->menu, void *), 2);
#else
#line 65
    SmpSlider_SetTransitionMode(state->menu, 2);
#endif
#line 66
    return 0;
}

s32 Menu_DispatchSoundOptionsEvent(void *eventTarget, s32 event, s32 itemId, s32 value, s32 context) {
    s32 actor_kind;
    MenuActorInputView *actor;
    const ResidentEventHandlerEntry *row = g_soundOptionsEventTable;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 74
    if (row->handler != 0) {
#endif
#line 75
        do {
            if (row->event == event) {
                actor = eventTarget;
                actor_kind = actor->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, ResidentEventHandler)(eventTarget, event, itemId, value, context);
#else
#line 80
                    return row->handler(eventTarget, event, itemId, value, context);
#endif
#line 81
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 84
        } while (row->handler != 0);
#endif
#line 85
    }
    return 0;
}

s32 Menu_CreateSoundSliders(void) {
    u8 *options;
    void *slider;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_soundOptionSliders, Cache_AllocateMemory(8));
#else
#line 93
    g_soundOptionSliders = Cache_AllocateMemory(8);
#endif
#if defined(VERSION_DE)
    slider = SmpSlider_CreateSliderWidget(465, 465 + 1, 0xFF);
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
    slider = SmpSlider_CreateSliderWidget(469, 469 + 1, 0xFF);
#elif defined(VERSION_EU_X)
    slider = SmpSlider_CreateSliderWidget(472, 472 + 1, 0xFF);
#endif
    options = g_gameSettings.volume;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_soundOptionSliders, N64cGuestPtr *)[0], slider);
#else
#line 102
    g_soundOptionSliders[0] = slider;
#endif
    SmpSlider_SetSliderItem(slider, options[0]);
#if defined(VERSION_DE)
    slider = SmpSlider_CreateSliderWidget(465 + 2, 465 + 3, 0xFF);
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
    slider = SmpSlider_CreateSliderWidget(469 + 2, 469 + 3, 0xFF);
#elif defined(VERSION_EU_X)
    slider = SmpSlider_CreateSliderWidget(472 + 2, 472 + 3, 0xFF);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_soundOptionSliders, N64cGuestPtr *)[1], slider);
#else
#line 111
    g_soundOptionSliders[1] = slider;
#endif
    SmpSlider_SetSliderItem(slider, options[1]);
#if defined(VERSION_DE)
    SmpButton_WrapButtonWidget(463);
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
    SmpButton_WrapButtonWidget(467);
#elif defined(VERSION_EU_X)
    SmpButton_WrapButtonWidget(476);
#endif
#if RAGE_NATIVE_SETTINGS
    {
        const int vals[2] = {options[0], options[1]};
        NativeOptions_AttachSoundPercentLabels(13);
        NativeOptions_UpdateSoundPercentLabels(vals, 2);
    }
#endif
    return 0;
}

s32 Menu_FreeSoundSliders(void) {
#if RAGE_NATIVE_SETTINGS
    NativeOptions_DetachSoundPercentLabels();
#endif
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_soundOptionSliders, void *));
    GUEST_SET_WORD(g_soundOptionSliders, 0u);
#else
#line 124
    Cache_FreeMemory(g_soundOptionSliders);
    g_soundOptionSliders = 0;
#endif
    return 0;
}

/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 Menu_SoundSliderReturnZero(void) {
    return 0;
}

extern unsigned char g_soundEffectsVolumeOption[]; /* MIXED Menu_ApplySoundSliders */
int Menu_ApplySoundSliders(void) {
 int value;
 unsigned char *options;
 int sound;
#if __SIZEOF_POINTER__ > 4
 value=SmpSlider_GetSliderItem(GUEST_GET(GUEST_GET(g_soundOptionSliders, N64cGuestPtr *)[1], void *));
#else
#line 140
 value=SmpSlider_GetSliderItem(g_soundOptionSliders[1]);
#endif
 options=g_soundEffectsVolumeOption;
 if(value!=options[0]){options[0]=value;SoundElement_PlayFlatSound(1120);}
#if __SIZEOF_POINTER__ > 4
 value=SmpSlider_GetSliderItem(GUEST_GET(GUEST_GET(g_soundOptionSliders, N64cGuestPtr *)[0], void *));
#else
#line 143
 value=SmpSlider_GetSliderItem(g_soundOptionSliders[0]);
#endif
#if RAGE_NATIVE_SETTINGS
 {
  const int vals[2] = {options[-1], options[0]};
  NativeOptions_UpdateSoundPercentLabels(vals, 2);
 }
#endif
 if(value!=options[-1]){
  options[-1]=value;
#if RAGE_NATIVE_SETTINGS
  {
   const int vals[2] = {options[-1], options[0]};
   NativeOptions_UpdateSoundPercentLabels(vals, 2);
  }
#endif
  if((unsigned char)value<5) sound=0;
  else {if(SoundElement_GetMusicPlaybackEnabled()!=0)goto end; sound=MUSIC_TRACK_MENU;}
  SoundElement_SetMusicPlaybackEnabled(sound);
 }
 end: return 0;
}

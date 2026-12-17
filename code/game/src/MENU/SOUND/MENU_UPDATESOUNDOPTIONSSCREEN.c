#include "PORT/STORAGE_VIEW.H"
#include "COMMON/MENUSELECTIONMESSAGE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SCREEN.H"
#include "TYPES.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_soundOptionsScreen;
#else
#line 5
extern GUEST_PTR_FIELD(void *) g_soundOptionsScreen;
#define g_soundOptionsScreen STORAGE_VIEW(g_soundOptionsScreen, struct SoundOptionsScreen *)
#endif
#include "COMMON/INTEGERSTATE530.H"
#include "SYSTEM/SOUND_CONTEXT_MUSIC_AND_VOICE_CONTROL.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#if RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_OPTIONS.H"
extern s32 Menu_GetPreviousScreenOwner(s32);
extern void Random_SetMenuChoiceResult(s32);
#endif

/* Releases the object g_soundOptionsScreen holds through Cache_FreeMemory, clears g_soundOptionsScreen and returns zero. */



/* Runs the sound options screen g_soundOptionsScreen each frame: when its menu reports 4 it calls
   MarkMenuEventHandled and leaves through SmXlate_SwitchScreen with the stored target or Menu_ReturnToPreviousScreen when
   that is -1; otherwise it copies the effects slider into option byte g_soundEffectsVolumeOption, playing sound
   0x460 when it changed, and the music slider into g_gameSettingsVolumeBytes, stopping the music through
   SoundElement_SetMusicPlaybackEnabled(0) below 5 or starting track 0x34 when SoundElement_GetMusicPlaybackEnabled reports none playing.
   Returns zero. */






extern s32 SmpSlider_GetTransitionMode(void *);

extern s32 SmpSlider_GetSliderItem(void *);


extern void SmXlate_SwitchScreen(s32);




/* Calls MarkMenuEventHandled; when Menu_GetFocusedElementId reports 0x73, sets the word at offset 0x14 of the object
   g_soundOptionsScreen points to to -1 and calls SmpSlider_SetTransitionMode on its first word with 2. Returns zero. */


s32 Menu_FreeSoundOptionsScreen(void) {
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_soundOptionsScreen, struct SoundOptionsScreen *));
#else
#line 42
    Cache_FreeMemory(g_soundOptionsScreen);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_soundOptionsScreen, 0);
#else
#line 43
    g_soundOptionsScreen = 0;
#endif
    return 0;
}

/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 Menu_SoundOptionsReturnZero(void) {
    return 0;
}

s32 Menu_UpdateSoundOptionsScreen(void) {
    u8 *options;
    s32 value;
    s32 track;

#if __SIZEOF_POINTER__ > 4
    switch (SmpSlider_GetTransitionMode(GUEST_GET(GUEST_GET(g_soundOptionsScreen, struct SoundOptionsScreen *)->menu, void *))) {
#else
#line 58
    switch (SmpSlider_GetTransitionMode(g_soundOptionsScreen->menu)) {
#endif
#line 59
    case 3:
        break;
    case 4:
        MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_soundOptionsScreen, struct SoundOptionsScreen *)->target != -1) {
#else
#line 63
        if (g_soundOptionsScreen->target != -1) {
#endif
#if __SIZEOF_POINTER__ > 4
            SmXlate_SwitchScreen(GUEST_GET(g_soundOptionsScreen, struct SoundOptionsScreen *)->target);
#else
#line 64
            SmXlate_SwitchScreen(g_soundOptionsScreen->target);
#endif
            return 0;
        }
#if RAGE_NATIVE_SETTINGS
        if (Menu_GetPreviousScreenOwner(0) == GAME_PAGE_TAB_OPTIONS ||
            Menu_GetPreviousScreenOwner(0) == GAME_PAGE_COMPACT_OPTIONS) {
            Random_SetMenuChoiceResult(-1);
        }
#endif
        Menu_ReturnToPreviousScreen();
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    value = SmpSlider_GetSliderItem(GUEST_GET(GUEST_GET(g_soundOptionsScreen, struct SoundOptionsScreen *)->effects, void *));
#else
#line 70
    value = SmpSlider_GetSliderItem(g_soundOptionsScreen->effects);
#endif
#line 71
    options = &g_gameSettings.volume[1];
    if (value != options[0]) {
        options[0] = value;
        SoundElement_PlayFlatSound(1120);
    }
#if __SIZEOF_POINTER__ > 4
    value = SmpSlider_GetSliderItem(GUEST_GET(GUEST_GET(g_soundOptionsScreen, struct SoundOptionsScreen *)->music, void *));
#else
#line 76
    value = SmpSlider_GetSliderItem(g_soundOptionsScreen->music);
#endif
#line 77
    if (value != options[-1]) {
        options[-1] = value;
        track = 0;
        if ((u8)value >= 5) {
            if (SoundElement_GetMusicPlaybackEnabled() != 0) {
                return 0;
            }
            track = 52;
        }
        SoundElement_SetMusicPlaybackEnabled(track);
    }
    return 0;
}

s32 Menu_ConfirmSoundOptionsScreen(void) {
    struct SoundOptionsScreen *state;
    MarkMenuEventHandled();
#if defined(VERSION_DE)
    if (Menu_GetFocusedElementId() == 113) {
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
    if (Menu_GetFocusedElementId() == 115) {
#elif defined(VERSION_EU_X)
    if (Menu_GetFocusedElementId() == 119) {
#endif
#if __SIZEOF_POINTER__ > 4
        state = GUEST_GET(g_soundOptionsScreen, struct SoundOptionsScreen *);
#else
#line 101
        state = g_soundOptionsScreen;
#endif
        state->target = -1;
#if __SIZEOF_POINTER__ > 4
        SmpSlider_SetTransitionMode(GUEST_PTR(((s32)GUEST_GET_WORD(state->menu)), struct SliderTransitionView *), 2);
#else
#line 103
        SmpSlider_SetTransitionMode(GUEST_PTR(state->menu, void *), 2);
#endif
#line 104
    }
    return 0;
}

#if RAGE_NATIVE_SETTINGS
/* The native Sound Options bars: the same bytes and the same live effects as the cartridge's volume screen above. */
int NativeOptions_GetVolume(int which) {
    return g_gameSettings.volume[which ? 1 : 0];
}

void NativeOptions_SetVolume(int which, int value) {
    u8 *option = &g_gameSettings.volume[which ? 1 : 0];
    const u8 level = (u8)(value < 0 ? 0 : value > 255 ? 255 : value);
    if (level == *option) return;
    *option = level;
    if (which) {
        SoundElement_PlayFlatSound(1120);
        return;
    }
    if (level < 5) {
        SoundElement_SetMusicPlaybackEnabled(0);
    } else if (SoundElement_GetMusicPlaybackEnabled() == 0) {
        SoundElement_SetMusicPlaybackEnabled(52);
    }
}

void NativeOptions_RestoreVolume(int which, int value) {
    g_gameSettings.volume[which ? 1 : 0] = (u8)(value < 0 ? 0 : value > 255 ? 255 : value);
}
#endif

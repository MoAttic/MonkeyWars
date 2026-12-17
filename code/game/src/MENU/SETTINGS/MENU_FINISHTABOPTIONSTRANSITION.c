#include "PORT/STORAGE_VIEW.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "RSP/RANDOM_DIRECTION_AND_AFFINE_MATH.H"
#include "COMMON/MENU_UI_PROVIDERS.H"
#include "COMMON/WORLD.H"
#include "COMMON/MENU_INITIALIZEOPTIONSSCENE.H"
#include "TYPES.H"
#include "SYSTEM/SOUND_CONTEXT_MUSIC_AND_VOICE_CONTROL.H"
#include "FRONTEND/MENUIMAGE.H"
#include "FRONTEND/SCREEN.H"

/* Event callback for the match setup screen g_optionsShortcutScreen: on event 1 with the screen in state 1 it
   advances it, and once it reaches state 2 either goes back (choice 0: resets the mode, shows the
   item and queues sound 0x259 past g_selectedLevelId) or starts the match (choice 1: picks the arena,
   clears the pause word, then either sets the mode from the settings and active human players or
   stops the match objects and calls Stage_StartConfiguredMatch). Returns zero. */






#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsShortcutScreen;
#else
#line 22
extern GUEST_PTR_FIELD(void *) g_optionsShortcutScreen;
#define g_optionsShortcutScreen STORAGE_VIEW(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *)
#endif







extern s32 Frontend_GetMenuImageState(struct ScreenMenuFinishTabOptionsTransition *);
extern void Frontend_DrawMenuImage(struct ScreenMenuFinishTabOptionsTransition *);
extern void Widget_SetWidgetFlag08(void *, s32);
extern s32 Track_RequestTrackByKey(s32);
extern void MarkMenuEventHandled(void);

extern void Tsmos_RequestFrontendShutdown(void);
extern void Pools_ResetActorPools(void *, s32);
extern void Player_InitializePlayerPool(void *, s32, s32);
extern void Scene_LoadLevelResources(void *, s32, s32);
extern void Stage_StartConfiguredMatch(void);




s32 Menu_FinishTabOptionsTransition(void *item, s32 unused1, s32 event) {
    s32 state;
    s32 humans;
    s32 i;
    Shared_Game *settings;
    u8 *player;
    s32 *pause;

    if (event == 1) {
#if __SIZEOF_POINTER__ > 4
        state = Frontend_GetMenuImageState(GUEST_GET(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *));
#else
#line 54
        state = Frontend_GetMenuImageState(g_optionsShortcutScreen);
#endif
        if (state != event) {
            return 0;
        }
#if __SIZEOF_POINTER__ > 4
        Frontend_DrawMenuImage(GUEST_GET(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *));
#else
#line 58
        Frontend_DrawMenuImage(g_optionsShortcutScreen);
#endif
#if __SIZEOF_POINTER__ > 4
        Frontend_AdvanceMenuImageTransition(GUEST_GET(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *));
#else
#line 59
        Frontend_AdvanceMenuImageTransition(g_optionsShortcutScreen);
#endif
#if __SIZEOF_POINTER__ > 4
        if (Frontend_GetMenuImageState(GUEST_GET(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *)) != 2) {
#else
#line 60
        if (Frontend_GetMenuImageState(g_optionsShortcutScreen) != 2) {
#endif
            return 0;
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *)->choice != 0 && GUEST_GET(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *)->choice != state) {
#else
#line 63
        if (g_optionsShortcutScreen->choice != 0 && g_optionsShortcutScreen->choice != state) {
#endif
            return 0;
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *)->choice == 0) {
#else
#line 66
        if (g_optionsShortcutScreen->choice == 0) {
#endif
            Frontend_RequestScreenMode(0);
            Widget_SetWidgetFlag08(item, 1);
            Track_RequestTrackByKey(g_selectedLevelId + 601);
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->targetD8 = -1;
#else
#line 70
            g_cinemaSequenceState->targetD8 = -1;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->state3C = state;
#else
#line 71
            g_cinemaSequenceState->state3C = state;
#endif
        } else {
            MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *)->arena == 0 && SoundElement_GetMusicPlaybackEnabled() != 0) {
#else
#line 74
            if (g_optionsShortcutScreen->arena == 0 && SoundElement_GetMusicPlaybackEnabled() != 0) {
#endif
                SoundElement_SetMusicPlaybackEnabled(Graphu64_NextRandom() % MUSIC_TRACK_RESULTS_COUNT + MUSIC_TRACK_RESULTS_FIRST);
            } else {
#if __SIZEOF_POINTER__ > 4
                SoundElement_SetMusicPlaybackEnabled(GUEST_GET(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *)->arena);
#else
#line 77
                SoundElement_SetMusicPlaybackEnabled(g_optionsShortcutScreen->arena);
#endif
            }
            pause = &g_frontendScreenStatus.status[7];
            *pause = 0;
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *)->mode == -1) {
#else
#line 81
            if (g_optionsShortcutScreen->mode == -1) {
#endif
                humans = 0;
                i = 0;
                player = (u8 *)pause - (((char *)&((Shared_MenuData *)0)->pause - (char *)0) - ((char *)&((Shared_MenuData *)0)->game - (char *)0));
                do {
                    if (((Shared_Game *)player)->playerSettings[i].locked == 0 && ((Shared_Game *)player)->playerSettings[i].enabled == 1) {
                        humans++;
                    }
                    i++;
                } while (i < 4);
                settings = &g_gameSettings;
                if (settings->resolution == 2 && humans >= 2) {
                    Frontend_RequestScreenMode(1);
                } else {
                    Frontend_RequestScreenMode(settings->resolution);
                }
                Tsmos_RequestFrontendShutdown();
                return 0;
            }
            Pools_ResetActorPools((u8 *)pause - (((char *)&((Shared_MenuData *)0)->pause - (char *)0) - ((char *)&((Shared_MenuData *)0)->object - (char *)0)), 0);
            Player_InitializePlayerPool((u8 *)pause - ((char *)&((Shared_MenuData *)0)->pause - (char *)0), 0, 0);
            Scene_LoadLevelResources(&g_world, 0, 0);
            Stage_StartConfiguredMatch();
        }
    }
    return 0;
}

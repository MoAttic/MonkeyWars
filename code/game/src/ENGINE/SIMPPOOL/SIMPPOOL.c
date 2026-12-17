#include "PORT/STORAGE_VIEW.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/OBJRECAT26DD8.H"
#include "RENDER/SEQUENCE_PROMPT_STATE_VIEWS.H"
#include "TYPES.H"
#include "RENDER/RESIDENT_TEXTURE_MENU_VIEWS.H"
#include "COMMON/LONE/CONTROLLER_RUMBLE_POOL.H"
#include "COMMON/RESIDENTSTATE.H"

/* Opens the idle-time prompt when allowed and reports whether the pause input remains active. */


s32 Cinema_IsSequenceInWindow(void);                                /* extern */
unsigned int Cinema_GetPlaybackPauseState(void);                                /* extern */
s32 Cinema_GetSequenceRequest(void);                                /* extern */
void Track_RequestCameraRefresh(void);                            /* extern */
s32 Menu_CountLiveNodes(void *);


#undef g_matchEndingTeamWheelClose
extern GUEST_PTR_FIELD(void *) g_matchEndingTeamWheelClose;
#define g_matchEndingTeamWheelClose STORAGE_VIEW(g_matchEndingTeamWheelClose, SequencePromptStateView)

s32 Simppool_CheckSequencePromptRequest(SequencePromptRequestView *request) {
    s32 unusedInteger1;
    Prompt *prompt;

    if ((Menu_CountLiveNodes(&g_matchEndingTeamWheelClose) == 0) && (Cinema_IsSequenceInWindow() != 0)) {
        if (Cinema_GetSequenceRequest() == 120) {
            prompt = &g_matchEndingTeamWheelClose.prompt;
            if (prompt->opened == 0) {
                if (request->suppressPrompt == 0) {
                    prompt->opened = 1;
                    Track_RequestCameraRefresh();
                }
                goto block_6;
            }
            goto block_7;
        }
    }
block_6:
    if (g_gameSettings.counters.first != 0) {
block_7:
        if (Cinema_GetPlaybackPauseState() != 0) return 1;
    }
    return 0;
}

struct Context;
s32 Playerai_ResetPlayerControllers(struct Context *);
s32 Rumble_FreeAllPoolNodes(s32 *);
#undef g_playerViewRenderContext
extern unsigned char g_playerViewRenderContext[];
#define g_playerViewRenderContext STORAGE_VIEW(g_playerViewRenderContext, char)
void Simppool_ResetEffectsAndControllers(void) {
    Rumble_FreeAllPoolNodes(&g_controllerRumblePool);
    Playerai_ResetPlayerControllers(&g_playerViewRenderContext);
}

#if defined(VERSION_DE)
unsigned int g_simppoolTextPadding[3] = {
    0x03E00008, 0x27BD0018, 0x00290821,
};
#endif

#if defined(VERSION_EU_X)
unsigned int g_simppoolTextPadding[2] = {
    0x10400005, 0x24020002,
};
#endif

#if defined(VERSION_EU)
unsigned int g_simppoolTextPadding[2] = {
    0x24846248, 0x3C01800D,
};
#endif
#if defined(VERSION_US)
unsigned int g_simppoolTextPadding[2] = {
    0x0000003C, 0x010000AC,
};
#endif

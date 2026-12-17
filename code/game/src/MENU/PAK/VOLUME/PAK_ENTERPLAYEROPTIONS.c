#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/MENURECAT20V1.H"
#include "MULTI/SETUP_SETUPNAMESPINNER.H"
#include "TYPES.H"
#include "COMMON/ACTORRECAT5E0.H"
#include "MENU/PAK/pak_menu_entries.H"
#include "MULTI/PAK_ENTERPLAYEROPTIONS.H"

/* Sets a player state to 2, then in multiplayer (g_motionVisibilitySettings) clears and otherwise sets bit 0x800000 in both of its actor's visibility masks at 0x80 and 0xA8, and refreshes the audio state through SoundVoicePool_GetGlobalState and SoundVoicePool_Pause with that mask. */





extern s32 *SoundVoicePool_GetGlobalState(void);
extern void SoundVoicePool_Pause(void * value);

void Pak_EnterPlayerOptions(PlayerOptionsEntry *player) {
    s32 mask;

    player->state = 2;
    Control_SaveControllerSetup();
    mask = 0x800000;
    if (g_gameSettings.local != 0) {
        mask = 0xFF7FFFFF;
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(player->actor, struct ActorPakEnterPlayerOptions *)->mask80 &= mask;
#else
#line 27
        player->actor->mask80 &= mask;
#endif
#line 28
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(player->actor, struct ActorPakEnterPlayerOptions *)->maskA8 &= mask;
#else
#line 28
        player->actor->maskA8 &= mask;
#endif
#line 29
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(player->actor, struct ActorPakEnterPlayerOptions *)->mask80 |= mask;
#else
#line 30
        player->actor->mask80 |= mask;
#endif
#line 31
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(player->actor, struct ActorPakEnterPlayerOptions *)->maskA8 |= mask;
#else
#line 31
        player->actor->maskA8 |= mask;
#endif
#line 32
    }
    SoundVoicePool_Pause(SoundVoicePool_GetGlobalState());
}

/* Calls Control_RestoreControllerSetup_FrontendDestroypausemenu and nothing else. */

void Pak_RestoreControllerSetup(void) {
    Control_RestoreControllerSetup();
}

/* Calls Menu_DrawMenuEntries and nothing else. */

void Pak_RenderMenuEntryCallback(struct MenuStyle *menu, s8 *member) {
    Menu_DrawMenuEntries(menu, member);
}

#if defined(VERSION_EU_X)
unsigned int func_80446A4C_eu_x_padding_136A4C[1] = {
    0x0C111ECF,
};
#endif

#if defined(VERSION_EU)
unsigned int func_8044691C_eu_padding_1BC91C[1] = {
    0x46010001,
};
#endif

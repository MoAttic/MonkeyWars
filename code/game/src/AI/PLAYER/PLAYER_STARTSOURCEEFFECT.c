#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "TYPES.H"
#include "COMMON/HOST_LIBC.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#include "COMMON/CHANNEL.H"
#if RAGE_NATIVE_SETTINGS
#include "COMMON/KILL_LINE.H"
#endif

/** Start the actor effect and attach optional source-specific resources; the European cartridges pick
    each resource from a per-language table. */

#if defined(VERSION_EU) || defined(VERSION_EU_X)




#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerSourceEffectStartMessage[];
#else
#line 20
extern void *g_playerSourceEffectStartMessage[];
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerSourceEffectOwnerFormatEuropean[];
#else
#line 22
extern void *g_playerSourceEffectOwnerFormatEuropean[];
#endif
#else
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerSourceEffectOwnerFormat[];
#else
#line 24
extern void *g_playerSourceEffectOwnerFormat[];
#endif
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerSourceEffectFinalMessageEuropean[];
#else
#line 27
extern void *g_playerSourceEffectFinalMessageEuropean[];
#endif
#else
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerSourceEffectFinalMessage[];
#else
#line 29
extern void *g_playerSourceEffectFinalMessage[];
#endif
#endif
#else
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerSourceEffectStartMessage;
#else
#line 32
extern void *g_playerSourceEffectStartMessage;
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerSourceEffectOwnerFormatEuropean;
#else
#line 34
extern void *g_playerSourceEffectOwnerFormatEuropean;
#endif
#else
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerSourceEffectOwnerFormat;
#else
#line 36
extern void *g_playerSourceEffectOwnerFormat;
#endif
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerSourceEffectFinalMessageEuropean;
#else
#line 39
extern void *g_playerSourceEffectFinalMessageEuropean;
#endif
#else
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerSourceEffectFinalMessage;
#else
#line 41
extern void *g_playerSourceEffectFinalMessage;
#endif
#endif
#endif







void Player_StartSourceEffect(void *actor, void *effectSource) {
    Shared_ActorView *state = actor;
    Shared_ActorView *source = effectSource;
    void *owner;
    void *payload;
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    MenuMatchGlobals *game;
    MenuSettings *settings;
#endif

    if (state->pending != 0.0f) {
        return;
    }

    SoundElement_PlayFlatSound(2885);
    state->pending = g_playerSourceEffectDuration;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(state->parent, source);
#else
#line 67
    state->parent = source;
#endif
#line 68
#if __SIZEOF_POINTER__ > 4
    owner = GUEST_GET(state->message, void *);
#else
#line 68
    owner = state->message;
#endif
#line 69
    if (owner == 0) {
        return;
    }

#if defined(VERSION_EU) || defined(VERSION_EU_X)
    game = &g_frontendScreenStatus;
    settings = &game->settings;
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
    Camera_PostScreenMessage(game, owner, GUEST_GET(g_playerSourceEffectStartMessage, void *)[settings->language]);
#else
#line 78
    Camera_PostScreenMessage(game, owner, g_playerSourceEffectStartMessage[settings->language]);
#endif
#else
#if __SIZEOF_POINTER__ > 4
    Camera_PostScreenMessage(&g_frontendScreenStatus, owner, GUEST_GET(g_playerSourceEffectStartMessage, void *));
#else
#line 80
    Camera_PostScreenMessage(&g_frontendScreenStatus, owner, g_playerSourceEffectStartMessage);
#endif
#endif
    if (source == 0) {
        return;
    }
    if (((LevelActor *)source)->kind != 1) {
        return;
    }
    if ((((LevelActor *)source)->flags & 0x300000) == 0) {
        return;
    }

    payload = state->effectPayload;
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
    Libc_FormatString(payload, GUEST_GET(g_playerSourceEffectOwnerFormatEuropean, void *)[settings->language],
#else
#line 95
    Libc_FormatString(payload, g_playerSourceEffectOwnerFormatEuropean[settings->language],
#endif
#else
#if __SIZEOF_POINTER__ > 4
    Libc_FormatString(payload, GUEST_GET(g_playerSourceEffectOwnerFormatEuropean, void *),
#else
#line 97
    Libc_FormatString(payload, g_playerSourceEffectOwnerFormatEuropean,
#endif
#endif
#else
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
    Libc_FormatString(payload, GUEST_GET(g_playerSourceEffectOwnerFormat, void *)[settings->language],
#else
#line 101
    Libc_FormatString(payload, g_playerSourceEffectOwnerFormat[settings->language],
#endif
#else
#if __SIZEOF_POINTER__ > 4
    Libc_FormatString(payload, GUEST_GET(g_playerSourceEffectOwnerFormat, void *),
#else
#line 103
    Libc_FormatString(payload, g_playerSourceEffectOwnerFormat,
#endif
#endif
#endif
#if __SIZEOF_POINTER__ > 4
                  GUEST_GET(source->controls, struct Shared_ControlView *)->pad84);
#else
#line 106
                  source->controls->pad84);
#endif
#if RAGE_NATIVE_SETTINGS
    Player_CollapseKillSpaces((char *)payload);
#endif
#line 107
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    Camera_PostScreenMessage(game, state->message, payload);
#else
#if __SIZEOF_POINTER__ > 4
    Camera_PostScreenMessage(&g_frontendScreenStatus, GUEST_GET(state->message, struct ScreenMessagePool *), payload);
#else
#line 110
    Camera_PostScreenMessage(&g_frontendScreenStatus, state->message, payload);
#endif
#line 111
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
    Camera_PostScreenMessage(game, state->message, GUEST_GET(g_playerSourceEffectFinalMessageEuropean, void *)[settings->language]);
#else
#line 114
    Camera_PostScreenMessage(game, state->message, g_playerSourceEffectFinalMessageEuropean[settings->language]);
#endif
#else
#if __SIZEOF_POINTER__ > 4
    Camera_PostScreenMessage(&g_frontendScreenStatus, state->message, GUEST_GET(g_playerSourceEffectFinalMessageEuropean, void *));
#else
#line 116
    Camera_PostScreenMessage(&g_frontendScreenStatus, state->message, g_playerSourceEffectFinalMessageEuropean);
#endif
#endif
#else
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
    Camera_PostScreenMessage(game, state->message, GUEST_GET(g_playerSourceEffectFinalMessage, void *)[settings->language]);
#else
#line 120
    Camera_PostScreenMessage(game, state->message, g_playerSourceEffectFinalMessage[settings->language]);
#endif
#else
#if __SIZEOF_POINTER__ > 4
    Camera_PostScreenMessage(&g_frontendScreenStatus, GUEST_GET(state->message, struct ScreenMessagePool *), GUEST_GET(g_playerSourceEffectFinalMessage, void *));
#else
#line 122
    Camera_PostScreenMessage(&g_frontendScreenStatus, state->message, g_playerSourceEffectFinalMessage);
#endif
#line 123
#endif
#endif
}

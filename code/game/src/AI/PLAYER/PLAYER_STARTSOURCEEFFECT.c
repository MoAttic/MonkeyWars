#include <stdio.h>
#include "PORT/GAME_AUDIO.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "TYPES.H"
#include "COMMON/HOST_LIBC.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/KILL_LINE.H"

/** Start the actor effect and attach optional source-specific resources; the European cartridges pick
    each resource from a per-language table. */

#if defined(VERSION_EU) || defined(VERSION_EU_X)




extern void *g_playerSourceEffectStartMessage[];
#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern void *g_playerSourceEffectOwnerFormatEuropean[];
#else
extern void *g_playerSourceEffectOwnerFormat[];
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern void *g_playerSourceEffectFinalMessageEuropean[];
#else
extern void *g_playerSourceEffectFinalMessage[];
#endif
#else
extern void *g_playerSourceEffectStartMessage;
#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern void *g_playerSourceEffectOwnerFormatEuropean;
#else
extern void *g_playerSourceEffectOwnerFormat;
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern void *g_playerSourceEffectFinalMessageEuropean;
#else
extern void *g_playerSourceEffectFinalMessage;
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

    G_SoundFlat(2885);
    state->pending = g_playerSourceEffectDuration;
    ((state->parent) = (source));
#line 68
    owner = ((void *)(state->message));
#line 69
    if (owner == 0) {
        return;
    }

#if defined(VERSION_EU) || defined(VERSION_EU_X)
    game = &g_frontendScreenStatus;
    settings = &game->settings;
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    Camera_PostScreenMessage(game, owner, ((void *)(g_playerSourceEffectStartMessage))[settings->language]);
#else
    Camera_PostScreenMessage(&g_frontendScreenStatus, owner, ((void *)(g_playerSourceEffectStartMessage)));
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
    snprintf((char *)payload, sizeof state->effectPayload, ((void *)(g_playerSourceEffectOwnerFormatEuropean))[settings->language],
#else
    snprintf((char *)payload, sizeof state->effectPayload, ((void *)(g_playerSourceEffectOwnerFormatEuropean)),
#endif
#else
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    snprintf((char *)payload, sizeof state->effectPayload, ((void *)(g_playerSourceEffectOwnerFormat))[settings->language],
#else
    snprintf((char *)payload, sizeof state->effectPayload, ((void *)(g_playerSourceEffectOwnerFormat)),
#endif
#endif
                  ((struct Shared_ControlView *)(source->controls))->pad84);
    Player_CollapseKillSpaces((char *)payload);
#line 107
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    Camera_PostScreenMessage(game, state->message, payload);
#else
    Camera_PostScreenMessage(&g_frontendScreenStatus, ((struct ScreenMessagePool *)(state->message)), payload);
#line 111
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    Camera_PostScreenMessage(game, state->message, ((void *)(g_playerSourceEffectFinalMessageEuropean))[settings->language]);
#else
    Camera_PostScreenMessage(&g_frontendScreenStatus, state->message, ((void *)(g_playerSourceEffectFinalMessageEuropean)));
#endif
#else
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    Camera_PostScreenMessage(game, state->message, ((void *)(g_playerSourceEffectFinalMessage))[settings->language]);
#else
    Camera_PostScreenMessage(&g_frontendScreenStatus, ((struct ScreenMessagePool *)(state->message)), ((void *)(g_playerSourceEffectFinalMessage)));
#line 123
#endif
#endif
}

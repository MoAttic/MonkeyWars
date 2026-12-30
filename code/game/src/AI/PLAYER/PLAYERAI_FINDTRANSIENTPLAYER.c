#include "PORT/MENU_SEAM.H"
#include "PORT/MATCH_ROLES.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "PORT/HUMAN_SEAT.H"
#include "PORT/TRIAL_PARTNER.H"
#include "PORT/FIGHTER_FALLEN.H"
#include "WORLD/CONTACT_SHADOW.H"
#include "COMMON/OBJRECV5.H"
#include <stddef.h>
#include "abi.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/AIPROFILE.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "RENDER/NATIVE_EFFECT.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/LOADOUT.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "AI/PLAYER/PLAYER_MODEL_AND_HELD_WEAPON_RENDERING.H"
#include "renderer/r_interp.h"
#include "PORT/SHOWCASE.H"
#include "PORT/PACK_ARMS.H"
#include "AI/PLAYER/PLAYERAI_FINDTRANSIENTPLAYER.H"

/* Draws the marker over a player that is alive at 0x5E4: loads the player's matrix from its table at
   0x1640 (the first entry while G_FrontendActive reports a shared view, otherwise the entry for the current
   view g_lightingBufferIndex), sets the render and geometry modes, fills the five vertices of a green pyramid in
   g_playerAimMarkerVertices and emits them with its four triangles. Adapted from Player_DrawRedMarkerPrism with the pyramid, the
   colour and the matrix selection changed. */
extern s32 g_lightingBufferIndex;




/* Scales damage by ownership and player state and suppresses friendly damage when configured. */



extern f32 g_playerDamageFixedPointScale, g_playerDamageBaseScale, g_playerDamageDifficultyScale, g_playerDamagePrimaryFixedPointScale, g_playerDamagePrimaryModeScale, g_playerDamageSecondaryFixedPointScale, g_playerDamageSecondaryModeScale, g_playerDamageAndDistanceConstants;


extern void Cache_MarkResourceInUse(s32 unused0, void *resource);

extern void Gobjinst_RotatePoseMatrixBuffers(void *actorRenderState);



extern s32 InstHdr_CanActorReceiveInteraction(void *actor);




#if defined(VERSION_US_REV1)
#endif

extern void Gsky_LoadProjectionMatrix(void *cameraAddress);

extern void Player_DrawHeadsUpDisplay(void *player, void *view);


/* Returns the leading team: for each player in the list from 0x20 it adds the player's kills of the
   other players (deathsNormal of its record) to the total of its team byte at
   0x92, returning 0 at once for a player without a team (0xFF), then returns the first team 0 to 4
   with the highest total. */
s32 Playerai_FindHighestScoringPlayerIndex(struct CPlayerPool_t *game) {
    s32 total0;
    s32 total1;
    s32 total2;
    s32 total3;
    s32 total4;
    char *player;
    char *stats;
    s32 self;
    s32 other;
    s32 best;
    s32 leader;

    total4 = 0;
    total3 = 0;
    total2 = 0;
    total1 = 0;
    total0 = 0;
    for (player = ((char *)(game->m_ActiveList.head)); player != 0; player = ((SharedPlayer *)(void *)player)->next) {
#line 86
        self = (s32)((SharedPlayer *)(void *)player - (SharedPlayer *)game->m_Players);
#line 87
        for (other = 0; other < COM_SEAT_MAX; other++) {
            if (other == self) {
                continue;
            }
            stats = ((char *)(((struct SharedPlayer *)(void *)(player))->record));
#line 92
            switch (((Shared_PlayerSettingsRecord *)(void *)(stats))->rank) {
            case 0xFF:
                return 0;
            case 0:
                total0 += ((Shared_PlayerSettingsRecord *) (void *)stats)->deathsNormal[other];
                break;
            case 1:
                total1 += ((Shared_PlayerSettingsRecord *) (void *)stats)->deathsNormal[other];
                break;
            case 2:
                total2 += ((Shared_PlayerSettingsRecord *) (void *)stats)->deathsNormal[other];
                break;
            case 3:
                total3 += ((Shared_PlayerSettingsRecord *) (void *)stats)->deathsNormal[other];
                break;
            case 4:
                total4 += ((Shared_PlayerSettingsRecord *) (void *)stats)->deathsNormal[other];
                break;
            default:
                break;
            }
        }
    }
    do {
        best = leader = -1;
    } while (0);
    if (best < total0) {
        best = total0;
        leader = 0;
    }
    if (best < total1) {
        best = total1;
        leader = 1;
    }
    if (best < total2) {
        best = total2;
        leader = 2;
    }
    if (best < total3) {
        best = total3;
        leader = 3;
    }
    if (best < total4) {
        leader = 4;
    }
    return leader;
}

/** Return the animation-table offset selected by the actor state. */
s32 Playerai_SelectCharacterSound(struct SharedPlayer *player, s32 baseSoundId) {
    u16 type = player->actor.type;
    char *state;
    s32 offset;

    if (type == g_playerSpecialModelIds[2]) {
        switch (g_gameSettings.counters.m_nFragTagSkin) {
        case 0:
            offset = 1300;
            break;
        case 1:
            offset = 1500;
            break;
        case 2:
            offset = 1400;
            break;
        default:
            g_gameSettings.counters.m_nFragTagSkin = 0;
            offset = 1300;
            break;
        }
    } else if (type == g_playerSpecialModelIds[0]) {
        offset = 400;
    } else if (type == g_playerSpecialModelIds[1]) {
        offset = 1000;
    } else {
        state = ((char *)(player->record));
#line 168
        switch (((Shared_PlayerSettingsRecord *)(void *)(state))->character) {
        default:
            ((Shared_PlayerSettingsRecord *)(void *)(state))->character = 0;
            [[fallthrough]];
        case 0:
            offset = 0;
            break;
        case 1:
            offset = 1100;
            break;
        case 2:
            offset = 200;
            break;
        case 3:
            offset = 300;
            break;
        case 4:
            offset = 1200;
            break;
        case 5:
            offset = 100;
            break;
        case 6:
            offset = 600;
            break;
        case 7:
            offset = 900;
            break;
        case 8:
            offset = 800;
            break;
        case 9:
        case 15:
            offset = 700;
            break;
        case 10:
            offset = 500;
            break;
        case 11:
            offset = 1600;
            break;
        case 12:
            offset = 1700;
            break;
        case 13:
        case 16:
            offset = 1800;
            break;
        case 14:
            offset = 1900;
            break;
        }
    }
    return baseSoundId + offset;
}

void Playerai_DrawAimMarker(SharedPlayer *player) {
    s32 green;
    s32 alpha;

    if (player->health != 0) {
        {
            const s32 marker_idx = G_FrontendActive() ? 0 : g_lightingBufferIndex;
            R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)player, R_INTERP_MARKER, 4, 0,
                                            (uintptr_t)&player->aimMarkerViews[marker_idx], &player->aimMarkerViews[marker_idx],
                                            R_INTERP_FLAG_NONE);
            Effect_Begin();
            Effect_SetOwner((uint64_t)(uintptr_t)player);
            Effect_SetModelview(&player->aimMarkerViews[marker_idx]);
        }
        Effect_SetBlend(R_BLEND_ALPHA);
        Effect_SetZbuffer(true);
        Effect_SetVertexColor(true);
        Effect_SetUntextured();
        green = 200;
        alpha = 150;
        g_playerAimMarkerVertices[0].x = 0;
        g_playerAimMarkerVertices[0].y = 0;
        g_playerAimMarkerVertices[0].z = 0;
        g_playerAimMarkerVertices[0].flag = 0;
        g_playerAimMarkerVertices[0].s = 0;
        g_playerAimMarkerVertices[0].t = 0;
        g_playerAimMarkerVertices[0].r = 0;
        g_playerAimMarkerVertices[0].g = (u8)green;
        g_playerAimMarkerVertices[0].b = 0;
        g_playerAimMarkerVertices[0].a = (u8)alpha;
        g_playerAimMarkerVertices[1].x = 20;
        g_playerAimMarkerVertices[1].y = 40;
        g_playerAimMarkerVertices[1].z = 20;
        g_playerAimMarkerVertices[1].flag = 0;
        g_playerAimMarkerVertices[1].s = 0;
        g_playerAimMarkerVertices[1].t = 0;
        g_playerAimMarkerVertices[1].r = 0;
        g_playerAimMarkerVertices[1].g = (u8)green;
        g_playerAimMarkerVertices[1].b = 0;
        g_playerAimMarkerVertices[1].a = (u8)alpha;
        g_playerAimMarkerVertices[2].x = -20;
        g_playerAimMarkerVertices[2].y = 40;
        g_playerAimMarkerVertices[2].z = 20;
        g_playerAimMarkerVertices[2].flag = 0;
        g_playerAimMarkerVertices[2].s = 0;
        g_playerAimMarkerVertices[2].t = 0;
        g_playerAimMarkerVertices[2].r = 0;
        g_playerAimMarkerVertices[2].g = (u8)green;
        g_playerAimMarkerVertices[2].b = 0;
        g_playerAimMarkerVertices[2].a = (u8)alpha;
        g_playerAimMarkerVertices[3].x = -20;
        g_playerAimMarkerVertices[3].y = 40;
        g_playerAimMarkerVertices[3].z = -20;
        g_playerAimMarkerVertices[3].flag = 0;
        g_playerAimMarkerVertices[3].s = 0;
        g_playerAimMarkerVertices[3].t = 0;
        g_playerAimMarkerVertices[3].r = 0;
        g_playerAimMarkerVertices[3].g = (u8)green;
        g_playerAimMarkerVertices[3].b = 0;
        g_playerAimMarkerVertices[3].a = (u8)alpha;
        g_playerAimMarkerVertices[4].x = 20;
        g_playerAimMarkerVertices[4].y = 40;
        g_playerAimMarkerVertices[4].z = -20;
        g_playerAimMarkerVertices[4].flag = 0;
        g_playerAimMarkerVertices[4].s = 0;
        g_playerAimMarkerVertices[4].t = 0;
        g_playerAimMarkerVertices[4].r = 0;
        g_playerAimMarkerVertices[4].g = (u8)green;
        g_playerAimMarkerVertices[4].b = 0;
        g_playerAimMarkerVertices[4].a = (u8)alpha;
        static const uint16_t indices[] = {0, 1, 2, 0, 1, 4, 0, 2, 3, 0, 3, 4};
        Effect_Check(Effect_DrawTriangles(g_playerAimMarkerVertices, 5, indices, 12));
    }
}

void Playerai_CreditDamageSource(SharedPlayer *damagedPlayer, TransientPlayerDamagePacket *damagePacket) {
    f32 scaledDamage;
    u8 sourceKind;
    u8 difficulty;
    SharedPlayer *damageSource;
    SharedPlayer *projectileOwner;
    SharedPlayer *creditedPlayer;

    damageSource = ((SharedPlayer *)(damagePacket->source));
#line 309
    creditedPlayer = 0;
    if (damageSource != 0) {
        sourceKind = damageSource->actor.kind;
        if (sourceKind != 1) {
            if (sourceKind == 2) {
                projectileOwner = ((Shared_Particle *)damageSource)->owner;
#line 315
                if ((projectileOwner != 0) && (projectileOwner->actor.kind == 1)) {
                    if ((u32)projectileOwner->actor.flags & 0x300000u) {
                        creditedPlayer = projectileOwner;
                        if (creditedPlayer == damagedPlayer) {
                            damagePacket->amount = (s32) ((f32) damagePacket->amount * g_playerDamageFixedPointScale * g_playerDamageBaseScale * g_playerDamageDifficultyScale);
                        }
                    } else if (projectileOwner->actor.type == 1036) {
                        creditedPlayer = ((SharedPlayer *)(projectileOwner->actor.behavior.animation));
#line 323
                    }
                }
            }
        } else if ((u32)damageSource->actor.flags & 0x300000u) {
            creditedPlayer = ((SharedPlayer *)(damageSource->actor.behavior.animation));
#line 328
        }
    } else {
        creditedPlayer = damagedPlayer;
    }
    if (creditedPlayer != 0) {
        if (!Player_IsHumanSeat(creditedPlayer)) {
            difficulty = ((Shared_PlayerSettingsRecord *)(creditedPlayer->record))->team;
#line 335
            switch (difficulty) { /* irregular */
            case 2:
                break;
            default:
                ((Shared_PlayerSettingsRecord *)(creditedPlayer->record))->team = 0U;
#line 340
                /* fallthrough */
                [[fallthrough]];
            case 0:
                scaledDamage = (f32) damagePacket->amount * g_playerDamagePrimaryFixedPointScale;
                scaledDamage *= g_playerDamagePrimaryModeScale;
                damagePacket->amount = (s32) (scaledDamage * g_playerDamageAndDistanceConstants);
                break;
            case 1:
                scaledDamage = (f32) damagePacket->amount * g_playerDamageSecondaryFixedPointScale;
                scaledDamage *= g_playerDamageSecondaryModeScale;
                damagePacket->amount = (s32) (scaledDamage * g_playerDamageAndDistanceConstants);
                break;
            }
        }
        { CGameStatus *state=(&g_gameSettings.counters);
        if ((state->teams != 0) && (g_gameSettings.multiplayerRuleBytes[0] == 0) && (Player_IsHumanSeat(creditedPlayer) || Player_IsHumanSeat(damagedPlayer)) && (((Shared_PlayerSettingsRecord *)(damagedPlayer->record))->rank == ((Shared_PlayerSettingsRecord *)(creditedPlayer->record))->rank)) {
#line 355
            damagePacket->amount = 0;
        }
        /* Without teams the human of a Trial and the partner are one side. The partner never hurts the human: the friendly fire
         * rule starts on and has no row to turn it off without teams. With it off the human spares the partner too. */
        if ((state->teams == 0) && (creditedPlayer != damagedPlayer) && Player_AreTrialPair(creditedPlayer, damagedPlayer) && ((g_gameSettings.multiplayerRuleBytes[0] == 0) || !Player_IsHumanSeat(creditedPlayer))) {
            damagePacket->amount = 0;
        }}
    }
}

void Playerai_RotatePlayerPoseBuffers(struct CPlayerPool_t *playerPool) {
    void *node;

    if (((uintptr_t)(*(void **)playerPool)) != 0) {
        Cache_MarkResourceInUse(0, ((void *)(*(void **)playerPool)));
    }

    node = ((void *)(playerPool->m_ActiveList.head));
#line 368
    if (node != 0) {
        u8 *base = (u8 *)&g_gameSettings;

        do {
            Gobjinst_RotatePoseMatrixBuffers(node);
            Gobjinst_RotatePoseMatrixBuffers(&((struct SharedPlayer *)(node))->weapon);
            Playerai_RefreshCachedModelBounds(node);
            if (base[29] != 0) {
                Gobjinst_BuildAnimatedPose(node, 1);
            }
            node = ((SharedPlayer *)node)->next;
#line 379
        } while (node != 0);
    }
}

#include "COMMON/WORLD.H"

void Playerai_UpdatePlayerRenderResources(void *pool, void *world) {
    Shared_World *scene = world;
    CPlayerPool *players = pool;
    for (SharedPlayer *node = players->m_ActiveList.head; node; node = ((SharedPlayer *)node)->next) {
        ((LevelActor *)node)->eyeHeight = 0;
        ((SharedPlayer *)node)->weapon.eyeHeight = 0;
        if (!InstHdr_CanActorReceiveInteraction(node)) continue;
        if (scene->interactiveCount < 512) scene->interactive[scene->interactiveCount++] = node;
        /* A dead player whose body fell is hit where the body lies, not where its actor still stands. */
        if (scene->moverCount < 128 && !Fighter_HasFallen(node)) scene->movers[scene->moverCount++] = node;
    }
}

extern s32 InstHdr_GetActorMotionState(void *levelActor);
extern f32 InstHdr_GetActorShadowRadius(LevelActor *actor);

/** The contact shadow of a player whose live body is drawn. */
static void shade_player(SharedPlayer *player) {
    LevelActor *const actor = (LevelActor *)player;
    if ((actor->flags & 0x42000) != 0x42000 || Fighter_HasFallen(player))
        return;
    Gobjinst_StepBegin(actor);
    ContactShadow_Add(actor->position0, actor->model, InstHdr_GetActorMotionState(actor) != 0,
                      InstHdr_GetActorShadowRadius(actor));
    Geometry_StepSet(NULL);
}

void Playerai_DrawPlayersForView(void *world, void *view) {
    CPlayerPool *object;
    GameplayCamera *argument;
    SharedPlayer *cur;

    /* The looped level flyover runs for as long as it is asked, through wherever the players stand. They are left out,
     * with their weapons and shadows, so the camera never passes through one. */
    if (G_ShowcaseIntroLoop()) {
        return;
    }
    Geometry_BeginModelBatch();
    object = world;
    cur = ((SharedPlayer *)(object->m_ActiveList.head));
#line 426
    if (cur != 0) {
        do {
            argument = view;
            if (((void *)(cur->view))!= view ||
#line 430
                argument->bobSuppressed == 1 ||
                Cinema_IsSequenceFlagTwoSet() != 0) {
                Player_DrawPlayerModel(cur, view);
                shade_player(cur);
            }
            cur = ((SharedPlayer *)(cur->next));
#line 435
        } while (cur != 0);
    }
    Fighter_DrawFallen(view);
    PackArms_DrawWorld(view);
    Geometry_FlushModelBatch();
}

/* Removes entity from list if owned by specific owner, with version-specific check. */
void Playerai_DrawViewPlayer(void *world, void *view) {
    CPlayerPool *object;
    GameplayCamera *argument;
    SharedPlayer *viewPlayer;

#if defined(VERSION_US_REV1)
    if (g_playerViewRenderingEnabled != 0) {
        object = world;
    viewPlayer = ((SharedPlayer *)(object->m_ActiveList.head));
#line 451
        if (viewPlayer != 0) {
            do {
                argument = view;
                if (((void *)(((SharedPlayer *)viewPlayer)->view))== view &&
#line 455
                    argument->bobSuppressed == 0 &&
                    ((SharedPlayer *)viewPlayer)->actor.type != g_fragTagModelId) {
                    Player_DrawHeldWeapon(viewPlayer, view);
                }
                viewPlayer = ((SharedPlayer *)(((SharedPlayer *)viewPlayer)->next));
#line 460
            } while (viewPlayer != 0);
        }
    }
#else
    object = world;
    viewPlayer = object->m_ActiveList.head;
    if (viewPlayer != 0) {
        do {
            argument = view;
            if (viewPlayer->view == view &&
                argument->bobSuppressed == 0 &&
                ((SharedPlayer *)viewPlayer)->actor.type != g_fragTagModelId) {
                Player_DrawHeldWeapon(viewPlayer, view);
            }
            viewPlayer = ((SharedPlayer *)viewPlayer)->next;
        } while (viewPlayer != 0);
    }
#endif
}

/* Notifies the entity list associated with roundContext about entity and calls a handler for each owner. */
void Playerai_UpdateViewPlayerProjection(void *roundContext, void *entity) {
    CPlayerPool *round = roundContext;
    SharedPlayer *viewPlayer;

#if defined(VERSION_US_REV1)
    if (g_playerViewRenderingEnabled != 0) {
#endif
        Gsky_LoadProjectionMatrix(entity);
#line 489
        viewPlayer = ((CPlayerPool *)round)->m_ActiveList.head;
#line 490
        if (viewPlayer != 0) {
            do {
                if (((void *)(viewPlayer->view))== entity) {
#line 493
                    Player_DrawHeadsUpDisplay(viewPlayer, entity);
                }
                viewPlayer = ((SharedPlayer *)(((SharedPlayer *)viewPlayer)->next));
#line 496
            } while (viewPlayer != 0);
        }
#if defined(VERSION_US_REV1)
    }
#endif
}

void Playerai_DrawViewMatchCountdown(void *roundContext, const GameplayCamera *view) { Player_DrawMatchCountdown(roundContext, view); }

void *Playerai_GetFirstPlayer(void *world) {
    CPlayerPool *pool = world;
    return pool->m_ActiveList.head;
#line 508
}

void *Playerai_FindTransientPlayer(CPlayerPool *context) {
    SharedPlayer *record;

    if (G_FragTagRuns() && g_gameSettings.counters.m_FragTagFlipTimer != 0) {
        return 0;
    }
    record = context->m_ActiveList.head;
#line 518
    if (record != 0) {
        do {
            if (G_IsHunted(record->record)) {
#line 521
                return record;
            }
            record = ((SharedPlayer *)(record->next));
#line 524
        } while (record != 0);
    }
    return 0;
}

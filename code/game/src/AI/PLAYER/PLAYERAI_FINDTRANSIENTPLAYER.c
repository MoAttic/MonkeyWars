#include "PORT/MENU_SEAM.H"
#include "PORT/MATCH_ROLES.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "PORT/HUMAN_SEAT.H"
#include "PORT/TRIAL_PARTNER.H"
#include "PORT/MATE_ARROW.H"
#include "PORT/FIGHTER_FALLEN.H"
#include "PORT/GAME_FAIL.H"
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
    enum { TEAMS = 5, NO_TEAM = 0xFF };
    s32 totals[TEAMS] = {0};
    s32 best = -1;
    s32 leader = -1;

    for (const SharedPlayer *player = game->m_ActiveList.head; player != 0; player = player->next) {
#line 86
        const s32 self = (s32)(player - (const SharedPlayer *)game->m_Players);
#line 87
        for (s32 other = 0; other < COM_SEAT_MAX; other++) {
            if (other == self) {
                continue;
            }
            const Shared_PlayerSettingsRecord *stats = (const Shared_PlayerSettingsRecord *)player->record;
#line 92
            if (stats->rank == NO_TEAM) {
                return 0;
            }
            if (stats->rank < TEAMS) {
                totals[stats->rank] += stats->deathsNormal[other];
            }
        }
    }
    for (s32 team = 0; team < TEAMS; team++) {
        if (best < totals[team]) {
            best = totals[team];
            leader = team;
        }
    }
    return leader;
}

/* Where the sounds of each character start. */
static s32 character_sounds(s32 character) {
    static const s16 starts[] = {0,   1100, 200,  300,  1200, 100,  600,  900, 800, 700,
                                 500, 1600, 1700, 1800, 1900, 700, 1800, 400, 1000};
    if (character < 0 || character >= (s32)(sizeof starts / sizeof starts[0])) {
        G_Fatal("character %d has no voice", character);
    }
    return starts[character];
}

/** Return the animation-table offset selected by the actor state. */
s32 Playerai_SelectCharacterSound(struct SharedPlayer *player, s32 baseSoundId) {
    u16 type = player->actor.type;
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
        offset = character_sounds(((const Shared_PlayerSettingsRecord *)player->record)->character);
    }
    return baseSoundId + offset;
}

/**
 * Draws the arrow over a living teammate, a pyramid that stands on its tip over the eyes and turns.
 * @param player The teammate.
 * @param rgb The colour as 0xRRGGBB, see MateArrow_Rgb.
 */
void Playerai_DrawAimMarker(SharedPlayer *player, uint32_t rgb) {
    static const s16 shape[][3] = {{0, 0, 0},
                                   {MATE_ARROW_HALF, MATE_ARROW_HIGH, MATE_ARROW_HALF},
                                   {-MATE_ARROW_HALF, MATE_ARROW_HIGH, MATE_ARROW_HALF},
                                   {-MATE_ARROW_HALF, MATE_ARROW_HIGH, -MATE_ARROW_HALF},
                                   {MATE_ARROW_HALF, MATE_ARROW_HIGH, -MATE_ARROW_HALF}};
    static const uint16_t sides[] = {0, 1, 2, 0, 1, 4, 0, 2, 3, 0, 3, 4};
    enum { CORNERS = sizeof shape / sizeof shape[0], INDICES = sizeof sides / sizeof sides[0], MARKER_PART = 4 };
    UnitVtx corners[CORNERS];

    if (player->health == 0) {
        return;
    }
    for (int i = 0; i < CORNERS; i++) {
        corners[i] = (UnitVtx){.x = shape[i][0], .y = shape[i][1], .z = shape[i][2], .r = (u8)(rgb >> 16U), .g = (u8)(rgb >> 8U),
                               .b = (u8)rgb, .a = MATE_ARROW_ALPHA};
    }
    /* A frontend over the match builds one view alone. */
    Matrix *const place = &player->aimMarkerViews[G_FrontendActive() ? 0 : g_lightingBufferIndex];
    R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)player, R_INTERP_MARKER, MARKER_PART, 0, (uintptr_t)place, place,
                                    R_INTERP_FLAG_NONE);
    Effect_Begin();
    Effect_SetOwner((uint64_t)(uintptr_t)player);
    Effect_SetModelview(place);
    Effect_SetBlend(R_BLEND_ALPHA);
    Effect_SetZbuffer(true);
    Effect_SetVertexColor(true);
    Effect_SetUntextured();
    Effect_Check(Effect_DrawTriangles(corners, CORNERS, sides, INDICES));
}

/* Whether a player spares the one it hits. In a team match with friendly fire off, a side with a person in the hit takes no damage of
 * its own. Without teams only the players of a run are one side: the friendly fire rule starts on and has no row to turn it off
 * without teams, so a bot of a run never hurts a person. With it off a person spares the others of the run too. */
static bool spares(const SharedPlayer *by, const SharedPlayer *hurt) {
    const bool rule = g_gameSettings.multiplayerRuleBytes[0] == 0;
    const bool by_person = Player_IsHumanSeat(by) != 0;
    if (g_gameSettings.counters.teams == 0) {
        const bool holds = rule || !by_person;
        return holds && by != hurt && Player_AreRunMates(by, hurt);
    }
    const bool person = by_person || Player_IsHumanSeat(hurt);
    return rule && person &&
           ((const Shared_PlayerSettingsRecord *)hurt->record)->rank == ((const Shared_PlayerSettingsRecord *)by->record)->rank;
}

/* Scales the damage a computer player deals by its setting. */
static void Playerai_ScaleComputerDamage(SharedPlayer *creditedPlayer, TransientPlayerDamagePacket *damagePacket) {
    f32 scaledDamage;
    const u8 difficulty = ((Shared_PlayerSettingsRecord *)(creditedPlayer->record))->team;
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

/* The player that a damage packet credits, or none. A player hurt by an own projectile takes less of it. */
static SharedPlayer *Playerai_DamageCredit(SharedPlayer *damagedPlayer, TransientPlayerDamagePacket *damagePacket) {
    SharedPlayer *damageSource = (SharedPlayer *)(damagePacket->source);
#line 309
    if (damageSource == 0) {
        return damagedPlayer;
    }
    const u8 sourceKind = damageSource->actor.kind;
    if (sourceKind == 1) {
        if ((u32)damageSource->actor.flags & 0x300000u) {
            return (SharedPlayer *)(damageSource->actor.behavior.animation);
        }
        return 0;
    }
    if (sourceKind != 2) {
        return 0;
    }
    SharedPlayer *owner = ((Shared_Particle *)(void *)damageSource)->owner;
#line 315
    if (owner == 0 || owner->actor.kind != 1) {
        return 0;
    }
    if ((u32)owner->actor.flags & 0x300000u) {
        if (owner == damagedPlayer) {
            damagePacket->amount = (s32) ((f32) damagePacket->amount * g_playerDamageFixedPointScale * g_playerDamageBaseScale * g_playerDamageDifficultyScale);
        }
        return owner;
    }
    if (owner->actor.type == 1036) {
        return (SharedPlayer *)(owner->actor.behavior.animation);
    }
    return 0;
}

void Playerai_CreditDamageSource(SharedPlayer *damagedPlayer, TransientPlayerDamagePacket *damagePacket) {
    SharedPlayer *creditedPlayer = Playerai_DamageCredit(damagedPlayer, damagePacket);
    if (creditedPlayer != 0) {
        if (!Player_IsHumanSeat(creditedPlayer)) {
            Playerai_ScaleComputerDamage(creditedPlayer, damagePacket);
        }
        if (spares(creditedPlayer, damagedPlayer)) {
            damagePacket->amount = 0;
        }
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
    if (((u32)actor->flags & 0x42000U) != 0x42000U || Fighter_HasFallen(player))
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

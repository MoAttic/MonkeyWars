#include <math.h>
#include <stddef.h>
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "PORT/HUMAN_SEAT.H"
#include "PORT/TRIAL_PARTNER.H"
#include "PORT/GAME_FAIL.H"
#include "COMMON/LOADOUT.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/WEAPON_RECORD.H"
#include "COMMON/ACTOR_DEFINITION.H"
#include "AI/SHARED_PICKUPGOALNODE.H"
#include "include_asm.h"
#include "COMMON/WORLD.H"
#include "COMMON/GAMEPLAY_MOVEMENT.H"
#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "RENDER/PLAYER_CONTROLLER_RESET_VIEWS.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "TYPES.H"
#include "WEAPONS/WEAPON_RACK.H"
#include "PORT/PACK_ARMS.H"

#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/LIBSN_AND_RESIDENT_CALLBACKS.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "RENDER/SHARED_REACTIONINTERACTION.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/SCENE_FRAME_AND_EFFECT_UPDATES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/TRIPLE.H"
#include "RENDER/PLAYERAI.H"
#include "COMMON/GAMEPLAY_REACTION_RULES.H"
#include "RENDER/RENDER_FLOAT_QUAD_CONSTANTS.H"
#include "COMMON/MODEL_RENDER.H"
#include "COMMON/OBJRECV5.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "RENDER/PLAYER_SPAWN_PLACEMENT.H"
#include "COMMON/SHAREDPLAYER.H"
#include "renderer/r_interp.h"
#include "renderer/r_lights.h"
#include "COMMON/INTEGERSTATE2C.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "FX/CONTPAD_INITCONTROLLERINPUT.H"
#include "ACHIEVE/ACHIEVE.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/LEVEL_TRACK.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "AI/PLAYER_DRAWTINTEDPLAYER.H"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/FIGHTER_FALLEN.H"
#include "PORT/FIGHTER_SEAT.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "renderer/r_model.h"
#include "PORT/PLAYER_EYE.H"

/* 802192C0.CPP */
/* Steps an animation cursor one frame: looks up the clip in g_world_AchieveUpdateresultsscreen, keeps the previous frame,
   and moves forward in states 1 and 2 or backward in states 3 and 4; at either end a looping clip
   (mode 1) wraps and a ping-pong clip (mode 0) reverses direction. */

extern Clip *Scene_GetPlatformRoute(char *, s32);

void Playerai_AdvanceRouteCursor(Cursor *cursor) {
    Clip *clip;
    s32 frames;
    s32 state;

    clip = Scene_GetPlatformRoute(&g_world, cursor->clip);
    frames = clip->frames;
    state = (u8)cursor->state;
    cursor->previous = cursor->frame;
    switch (state) {
    default:
        break;
    case 1:
    case 2:
        {
            cursor->state = 1;
            if (++cursor->frame == frames) {
                switch (clip->mode) {
                case 1:
                    cursor->frame = 0;
                    break;
                case 0:
                    /* A route of one point has no point to step back to. */
                    cursor->frame = (s16)(frames > 1 ? frames - 2 : 0);
                    cursor->state = 3;
                    break;
                default:
                    break;
                }
            }
        }
        break;
    case 3:
    case 4:
        {
            cursor->state = 3;
            if (--cursor->frame < 0) {
                switch (clip->mode) {
                case 0:
                    cursor->frame = (s16)(frames > 1 ? 1 : 0);
                    cursor->state = 1;
                    break;
                case 1:
                    cursor->frame = (s16)(frames - 1);
                    break;
                default:
                    break;
                }
            }
        }
    }
}

extern s32 Scene_FindNearestRouteFrame(void *world, s32 routeIndex, void *queryPosition);

void Playerai_InitializeRouteCursor(RouteCursorState *cursorState, s32 initialState, CVector3 *position) {
    cursorState->state = 1;
    cursorState->clip = (s8)initialState;
    cursorState->frame = (s16)Scene_FindNearestRouteFrame(&g_world, cursorState->clip, position);
    cursorState->previous = 0;
}

extern void *Scene_GetPlatformRoutePoint(char *a, int b, int c);

ApproachLocation *Playerai_GetRouteCursorPoint(Cursor *cursor) {
    return Scene_GetPlatformRoutePoint(&g_world, cursor->clip, cursor->frame);
}

void *Playerai_GetRouteCursorNextPoint(Cursor *cursor) {
    return Scene_GetPlatformRoutePoint(&g_world, cursor->clip, cursor->previous);
}

/** Initialize the compact state record to its default values. */
void Playerai_InitializeCompactAnimationState(ActorDefinitionHeader *record) {
    record->gate = 1;
    record->kind = 0;
    record->character = 0;
    record->first = 0;
    record->send = -1;
}

extern void ClearDepthRect(void *unused, s32 ulx, s32 lrx, s32 uly,
                          s32 lry, s32 interlaced);
extern void TranslateMatrix(void *, f32, f32, f32);
extern void SwapMatrixUpForward(void *object);
extern void CopyMatrix(void *, void *);
extern void Graphu64_ScaleMatrixWorld(void *matrix, f32 sx, f32 scaleY, f32 scaleZ);
#line 137
extern void Graphu64_ConvertMatrixToFixed(void *, void *);
extern void Geometry_QueueDirectModel(s32 model, void *transform, void *lighting, s32 flags, s32 materialOverride);

void Playerai_DrawAnimatedSprite(Shared_Effect *object, void *camera) {
    f32 first[16];
    f32 second[16];
    s32 output[4];
    f32 x;
    f32 y;
    f32 z;
    f32 w;
    char *matrix;

    Geometry_InvalidateMaterialKeys();
    if (object->model == 0 || object->state == 0) {
        return;
    }

    Geometry_SetPrimitiveAlphaOverride(1, 32);

    Geometry_BeginModelBatch();

    x = ((GameplayCamera *)(camera))->viewLeft;
    y = ((GameplayCamera *)(camera))->viewTop;
    z = ((GameplayCamera *)(camera))->viewHeight + y;
    w = ((GameplayCamera *)(camera))->viewWidth + x;
    ClearDepthRect(&g_gameSession, (s32)x, (s32)w, (s32)y, (s32)z, 0);

    Graphu64_BuildScaleMatrix(first, object->scaleX, object->scaleY, object->scaleZ);
    YawMatrix(first, object->yaw);
    PitchMatrix(first, object->pitch);
    TranslateMatrix((char *)first, object->position.x, object->position.y, object->position.z);
    SwapMatrixUpForward(first);

    matrix = (char *)second;
    CopyMatrix(second, first);
    if (g_frontendCurrentVideoModeIndex == 2) {
        {
            f32 scaleX;
            __builtin_memcpy(&scaleX, &g_playerAnimatedSpriteScaleX, sizeof(scaleX));
            Graphu64_ScaleMatrixWorld(matrix, scaleX, g_playerAnimatedSpriteScaleYZ, g_playerAnimatedSpriteScaleYZ);
        }
#line 184
    }
    Graphu64_ConvertMatrixToFixed(matrix, object->matrices[g_lightingBufferIndex]);
    Graphu64_TransformPoint(first, &object->position, output);
    Geometry_QueueDirectModel(object->model, object->matrices[g_lightingBufferIndex],
                   &g_playerModelLighting, 0, -1);
    Geometry_FlushModelBatch();
    Geometry_SetPrimitiveAlphaOverride(0, 32);
}

extern void *g_tagKillerMessage, *g_tagVictimMessage, *g_captureFlagKillerMessage, *g_captureFlagKillerFollowupMessage;
static inline char *reactionText(void *text, Shared_Game *settings) { (void)settings; return ((char *)(*(void **)text)); }
extern void CopyString(char *,const char *);
#include "COMMON/KILL_LINE.H"
extern void Gsky_PostScaledScreenMessage(void *,void *,char *,f32);
static inline void nextMessage(s32 *next) {
    (*next)++;
    *next %= 4;
}

/* The four kill messages of a player share its 100 byte text buffer, 25 bytes each. */
enum { PLAYER_KILL_MESSAGE_SIZE = 25 };
static inline char *killMessage(SharedPlayer *player) {
    return (char *)player->effectPayload + (ptrdiff_t)player->messageNext * PLAYER_KILL_MESSAGE_SIZE;
}

void Player_PostKillMessages(SharedPlayer *a,SharedPlayer *b,Shared_ReactionInteraction *unused) {
    Shared_Game *settings = &g_gameSettings;
    if (!settings->local) return;
    if (a!=b) {
        if (!((Shared_PlayerSettingsRecord *)(a->record))->fragTagEnabled) return;
        if (g_gameSettings.counters.m_bFragTagOn) {
            Player_ComposeKillLine(killMessage(a), PLAYER_KILL_MESSAGE_SIZE, reactionText((void *)&g_tagKillerMessage, settings), Fighter_Label(b->record));
            if (((uintptr_t)(a->view))) Gsky_PostScaledScreenMessage(g_gameSession.players,((void *)(a->view)),killMessage(a),1.5f);
            nextMessage(&a->messageNext);
            Player_ComposeKillLine(killMessage(b), PLAYER_KILL_MESSAGE_SIZE, reactionText((void *)&g_tagVictimMessage, settings), Fighter_Label(a->record));
            if (((uintptr_t)(b->view))) Gsky_PostScaledScreenMessage(g_gameSession.players,((void *)(b->view)),killMessage(b),1.5f);
        } else {
            if (!g_gameSettings.counters.m_bCTFOn) return;
            Player_ComposeKillLine(killMessage(a), PLAYER_KILL_MESSAGE_SIZE, reactionText((void *)&g_captureFlagKillerMessage, settings), Fighter_Label(b->record));
            if (((uintptr_t)(a->view))) Gsky_PostScaledScreenMessage(g_gameSession.players,((void *)(a->view)),killMessage(a),1.5f);
            nextMessage(&a->messageNext);
            CopyString(killMessage(a), reactionText((void *)&g_captureFlagKillerFollowupMessage, settings));
            if (((uintptr_t)(a->view))) Gsky_PostScaledScreenMessage(g_gameSession.players,((void *)(a->view)),killMessage(a),1.5f);
            nextMessage(&a->messageNext);
            Player_ComposeKillLine(killMessage(b), PLAYER_KILL_MESSAGE_SIZE, reactionText((void *)&g_tagVictimMessage, settings), Fighter_Label(a->record));
            if (((uintptr_t)(b->view))) Gsky_PostScaledScreenMessage(g_gameSession.players,((void *)(b->view)),killMessage(b),1.5f);
            nextMessage(&b->messageNext);
            CopyString(killMessage(b), reactionText((void *)&g_captureFlagVictimFollowupMessage, settings));
            if (((uintptr_t)(b->view))) Gsky_PostScaledScreenMessage(g_gameSession.players,((void *)(b->view)),killMessage(b),1.5f);
        }
    }
    nextMessage(&b->messageNext);
}

/* Playerai_ApplyDamagePacket_Playerai.CPP */
/* TurretPlayerRelation, interaction and score views used to select reactions and record statistics. */

/* Selects and records a player's reaction to an interaction. */

/* Reaction thresholds are loaded from the cartridge's shared float table. */
void Playerai_ApplyStun(void *, f32);
void Playerai_CreditDamageSource(void *, void *);
s32 Player_GetPlayerIndex(void *, void *);
s32 Player_GetMaxHealth(void *);
int Playerai_IsPlayerInactive(void *);
void Particle_ReleaseOwnerListOneEffects(void *, void *);


void Playerai_ApplyDamagePacket(struct LevelActor *levelActor,
                                struct Dest *damageState,
                                struct CDamageInfo_t *damageInfo) {
    SharedPlayer *attacker = (SharedPlayer *)levelActor;
    struct Shared_ReactionInteraction *packet = (struct Shared_ReactionInteraction *)damageInfo;
    f32 facingSine;
    f32 sourceForwardProjection;
    f32 accumulatedStun;
    s32 *teamScoreSlot;
    s32 healedHealth;
    s32 victimPlayerIndex;
    s32 killerPlayerIndex;
    s32 wasAlive;
    s32 statisticsValue; /* Integer result reused after each score value is stored. */
    s32 previousHealth;
    s32 kind;
    s32 clampedHealth;
    LevelActor *damageSource;
    SharedPlayer *damagedPlayer;
    SharedPlayer *creditedPlayer;
    u16 *sourceHandle;
    s32 interactionType;
    u16 projectileType;
    s32 hitCounterIndex;
    s32 specialKillerTeam;
    s32 killerTeam;
    s32 score_owner_6;
    s32 score_owner_8;
    s32 *first_score_slot;
    s32 suicideTeam;
    u8 sourceKind;
    LevelActor *interactionObject;
    SharedPlayer *projectileOwner;
    LevelActor *reaction_source;
    LevelActor *attributionSource;
    SharedPlayer *attributed_actor;
    s32 projectile_present;
    Shared_PlayerSettingsRecord *victimKillStatistics;
    Shared_PlayerSettingsRecord *killerTeamStatistics;
    const Shared_Surface *sourceFlags;
    NavigationSearchNode *actorStatisticsNode;

    Shared_PlayerSettingsRecord *suicideStatistics;
    Shared_PlayerSettingsRecord *suicideScoreStatistics;
    Shared_PlayerSettingsRecord *victimDeathStatistics;
    Shared_PlayerSettingsRecord *specialKillStatistics;
    Shared_PlayerSettingsRecord *specialScoreStatistics;
    Shared_PlayerSettingsRecord *killerScoreStatistics;
    Shared_PlayerSettingsRecord *specialHitStatistics;
    Shared_PlayerSettingsRecord *countedDeathStatistics;

    creditedPlayer = 0;
    kind = -1;
    if (packet != 0 && (Cinema_IsSequenceInWindow() == 0) && (Cinema_IsSequenceActive() == 0) &&
        !((u32)g_gameSettings.flags & 1u)) {
        damagedPlayer = ((SharedPlayer *)(attacker->actor.behavior.animation));
#line 321
        sourceHandle = ((u16 *)(damagedPlayer->actor.model));
#line 322
        wasAlive = damagedPlayer->health > 0;
        if (sourceHandle != 0) {
            sourceFlags = Scene_GetModelRecordByIndexPointer(&g_world, sourceHandle);
            if (sourceFlags != 0 && ((u32)sourceFlags->flags52 & 0x40u)) {
                kind = 23;
            }
        }
        if (damagedPlayer->actionState == 32) {
            kind = 32;
        }
        if (packet != 0) {
            interactionObject = packet->sourceObject;
#line 351
            if ((interactionObject != 0) && (interactionObject->kind == 2)) {
                interactionType = interactionObject->modelIndex;
                if (interactionType == 1074) {
                    goto block_45;
                }
                if (interactionType < 1075) {
                    if (interactionType == 1029) {
                        goto block_33;
                    }
                    if (interactionType < 1030) {
                        if ((interactionType == 1026) || (interactionType == 1028)) {
                            goto block_38;
                        }
                        goto block_47;
                    }
                    if (interactionType < 1054) {
                        if (interactionType < 1051) {
                            goto block_47;
                        }
                        goto block_early_return;
                    }
                    goto block_46;
                }
                if (interactionType < 1248) {
                    if (interactionType >= 1245) {
                        goto block_early_return;
                    }
                    if (interactionType == 1084) {
                        goto block_38;
                    }
                    if (interactionType == 1242) {
                        goto block_33;
                    }
                    goto block_47;
                }
                if (interactionType == 1251) {
                    goto block_45;
                }
                goto block_47;
block_early_return:
                if (damagedPlayer->health > 0) {
                    Playerai_ApplyStun(damagedPlayer, 2.5f);
                }
                return;
block_33:
                if (damagedPlayer->health > 0) {
                    accumulatedStun = damagedPlayer->timeScale + g_playerDamageStunIncrement[0];
                    damagedPlayer->timeScale = accumulatedStun < g_playerMinimumAccumulatedStun ? g_playerMinimumAccumulatedStun : accumulatedStun;

                }
                packet->damage = 256;
                goto block_46;
block_38:
                if ((u32)damagedPlayer->fxFlags & 0x1000u) {
                    previousHealth = damagedPlayer->health;
                    if (previousHealth <= 0) {
                        packet->damage = 0;
                    } else {
                        healedHealth = previousHealth + packet->damage;
                        clampedHealth = Player_GetMaxHealth(damagedPlayer);
                        if (healedHealth < clampedHealth) {
                            clampedHealth = healedHealth;
                        }
                        damagedPlayer->health = clampedHealth;
                        goto block_45;
                    }
                }
                goto block_47;
block_45:
                packet->damage = 0;
                goto block_46;
            } else {
block_46:
                goto block_47;
            }
        } else {
block_47:
            Playerai_CreditDamageSource(damagedPlayer, packet);
            Player_ApplyPlayerDamage(damagedPlayer, attacker, packet->damage, packet->damageFlags, kind);

            damageSource = packet->sourceObject;
#line 432
            if (damageSource != 0) {
                sourceKind = damageSource->kind;
                if (sourceKind != 1) {
                    if (sourceKind == 2) {
                        projectileOwner = ((Shared_Particle *)damageSource)->owner;
#line 437
                        reaction_source = damageSource;
                        if (projectileOwner != 0) {
                            if (projectileOwner->actor.kind == 1) {
                                if ((u32)projectileOwner->actor.flags & 0x300000u) {
                                    creditedPlayer = projectileOwner;
                                } else if (projectileOwner->actor.type == 1036) {
                                    creditedPlayer = ((SharedPlayer *)(projectileOwner->actor.behavior.animation));
#line 444
                                }
                            }
                            projectileType = reaction_source->modelIndex;
                            /* An owner that is no player, such as a device, has no statistics to credit. */
                            if (creditedPlayer != 0 && ((projectileType == 1003) || (projectileType == 1046)) && (wasAlive != 0) && (Playerai_IsPlayerInactive(damagedPlayer) != 0)) {
                                specialHitStatistics = ((void *)(creditedPlayer->record));
#line 449
                                specialHitStatistics->rewardStatistic = (s16) (specialHitStatistics->rewardStatistic + 1);
                            }
                            facingSine = sinf(attacker->actor.yaw);
                            sourceForwardProjection = ((damagedPlayer->actor.position0.x - reaction_source->position0.x) * -facingSine) + ((damagedPlayer->actor.position0.z - reaction_source->position0.z) * -cosf(attacker->actor.yaw));
                            if (sourceForwardProjection < g_playerDamageRearProjectionThreshold) {

                                damagedPlayer->specialState = 1;
                            } else if (sourceForwardProjection > g_playerDamageFrontProjectionThreshold) {

                                damagedPlayer->specialState = 2;
                            } else {
                                goto block_69;
                            }
                        }
                    }
                } else {
                    if ((u32)damageSource->flags & 0x300000u) {
                        creditedPlayer = ((SharedPlayer *)(damageSource->behavior.animation));
#line 467
                    }
block_69:
                    damagedPlayer->specialState = 0;
                }
            } else {
                creditedPlayer = damagedPlayer;
            }
            if (creditedPlayer != 0) {
                if (packet != 0) {
                    attributionSource = packet->sourceObject;
#line 477
                    projectile_present = attributionSource != 0;
                    do {
                      if (!projectile_present) { break; }
                      if (attributionSource->kind == 2) {
                        hitCounterIndex = attributionSource->modelIndex;
                        switch (hitCounterIndex) {
                            case 1028:
                            case 1039:
                                goto block_88;
                            case 1026:
                            case 1063:
                                goto block_87;
                            default:
                                if (!((u32)packet->damageFlags & 0x100000u)) {
                                    hitCounterIndex = creditedPlayer->playerIndex;
                                    goto block_86;
                                }
                                goto block_87;
                        }
                    }
                    } while (0);
                    if ((attributionSource != 0) && (attributionSource->kind == 1) && ((u32)attributionSource->flags & 0x300000u)) {
                        attributed_actor = ((SharedPlayer *)(attributionSource->behavior.animation));
#line 500
                        if (!((u32)packet->damageFlags & 0x100000u)) {
                            hitCounterIndex = attributed_actor->playerIndex;
block_86:
                            ++g_playerHitCounts[hitCounterIndex];

                        }
                    }
                    goto block_87;
                }
block_87:
                if (creditedPlayer != 0) {
block_88:
                    if ((creditedPlayer != damagedPlayer) && (damagedPlayer->computerControlled != 0)) {
                        damagedPlayer->aiController->lastAttacker = creditedPlayer;
#line 514
                        damagedPlayer->aiController->attackedTimer = 500;
#line 515
                    }
                    if ((creditedPlayer != 0) && (damagedPlayer->health == 0)) {
                        countedDeathStatistics = ((void *)(damagedPlayer->record));
#line 518
                        if (countedDeathStatistics->counted == 0) {
                            countedDeathStatistics->counted = 1U;
                            killerPlayerIndex = Player_GetPlayerIndex(&g_gameSession.menu[0], creditedPlayer);
                            victimKillStatistics = ((void *)(damagedPlayer->record));
#line 522
                            if ((victimKillStatistics->fragTagEnabled == 1) && ((g_gameSettings.counters.m_bFragTagOn) != 0)) {
                                victimKillStatistics->killsSpecial[killerPlayerIndex]++;
                            } else {
                                ((Shared_PlayerSettingsRecord *)(damagedPlayer->record))->killsNormal[killerPlayerIndex]++;
#line 526
                            }
                            victimPlayerIndex = Player_GetPlayerIndex(&g_gameSession.menu[0], damagedPlayer);
                            if ((((Shared_PlayerSettingsRecord *)(damagedPlayer->record))->fragTagEnabled == 1) && ((g_gameSettings.counters.m_bFragTagOn) != 0)) {
#line 529
                                ((Shared_PlayerSettingsRecord *)(creditedPlayer->record))->deathsSpecial[victimPlayerIndex]++;
#line 530
                            } else {
                                ((Shared_PlayerSettingsRecord *)(creditedPlayer->record))->deathsNormal[victimPlayerIndex]++;
#line 532
                            }
                            Player_PostKillMessages(damagedPlayer, creditedPlayer, packet);
                            if (creditedPlayer != 0) {
                                statisticsValue = (creditedPlayer->killHistoryIndex + 1) % 8;
                                creditedPlayer->killHistoryIndex = statisticsValue;
                                if (creditedPlayer->killHistory[statisticsValue] != NULL &&
                                    creditedPlayer->killHistoryTail == statisticsValue) {
                                    creditedPlayer->killHistoryTail = Player_KillHistoryNext(statisticsValue);
                                }
                                ((creditedPlayer->killHistory[statisticsValue]) = (damagedPlayer));
#line 544
                                creditedPlayer->killHistoryTimers[creditedPlayer->killHistoryIndex] = 0xFF;
                            }
                            if (damagedPlayer != 0) {
                                ((damagedPlayer->lastKiller) = (creditedPlayer));
#line 548
                                damagedPlayer->deathReactionVariant = (s32) (Graphu64_NextEventRandom() % 7);
                            }
                            if (killerPlayerIndex == victimPlayerIndex) {
                                suicideStatistics = ((void *)(damagedPlayer->record));
#line 552
                                suicideStatistics->total = (s16) (suicideStatistics->total + 1);
                                suicideScoreStatistics = ((void *)(damagedPlayer->record));
#line 554
                                statisticsValue = suicideScoreStatistics->score - 1;
                                suicideScoreStatistics->score = (s16) statisticsValue;
                                statisticsValue = g_gameSettings.counters.teams;
                                if (statisticsValue != 0) {
                                    suicideTeam = ((Shared_PlayerSettingsRecord *)(damagedPlayer->record))->rank;
#line 559

                                    if (suicideTeam >= 0) {
                                        if (suicideTeam < 5) {
                                            teamScoreSlot = &g_gameSettings.counters.scores[suicideTeam];

                                            if (g_gameSettings.counters.m_bCTFOn == 0) {
                                                if (g_gameSettings.counters.m_bFragTagOn != 0) {

                                                } else {
                                                    goto block_134;
                                                }
                                            }
                                        }
                                    }
                                }
                            } else {
                                victimDeathStatistics = ((void *)(damagedPlayer->record));
#line 576
                                victimDeathStatistics->unknown02 = (s16) (victimDeathStatistics->unknown02 + 1);
                                /* A level with no navigation graph has no node to count at. */
                                actorStatisticsNode = Portal_FindSearchNode(&g_navigationGraph, damagedPlayer->aiController->current);
#line 578
                                if (actorStatisticsNode != 0) {
                                    actorStatisticsNode->ticks = (s32) (actorStatisticsNode->ticks + 1);
                                }
                                actorStatisticsNode = Portal_FindSearchNode(&g_navigationGraph, creditedPlayer->aiController->current);
#line 580
                                if (actorStatisticsNode != 0) {
                                    actorStatisticsNode->delay = (s32) (actorStatisticsNode->delay + 1);
                                }
                                if (((Shared_PlayerSettingsRecord *)(damagedPlayer->record))->fragTagEnabled == 1) {
#line 582
                                    if (g_matchRoundCounters.m_bFragTagOn != 0) {
                                        specialKillStatistics = ((void *)(creditedPlayer->record));
#line 584
                                        ((creditedPlayer->lastCountRuleVictim) = (damagedPlayer));
#line 585
                                        specialKillStatistics->resultScore = (s16) (specialKillStatistics->resultScore + 1);
                                        specialScoreStatistics = ((void *)(creditedPlayer->record));
#line 587
                                        statisticsValue = specialScoreStatistics->score + 1;
                                        specialScoreStatistics->score = (s16) statisticsValue;
                                        statisticsValue = g_gameSettings.counters.teams;
                                        if (statisticsValue != 0) {
                                            specialKillerTeam = ((Shared_PlayerSettingsRecord *)(creditedPlayer->record))->rank;
#line 592
                                            score_owner_6 = ((Shared_PlayerSettingsRecord *)(damagedPlayer->record))->rank;
#line 593

                                            if (specialKillerTeam >= 0) {
                                                if (specialKillerTeam < 5) {
                                                    first_score_slot = &g_gameSettings.counters.scores[specialKillerTeam];

                                                    if (score_owner_6 != specialKillerTeam) {
                                                        do {
                                                            *first_score_slot = *first_score_slot + 1;
                                                            goto reaction_statistics_done;
                                                        } while (0);
                                                    }
                                                }
                                            }
                                        }
                                    } else if (g_matchRoundCounters.m_bCTFOn != 0) {
                                        ((creditedPlayer->lastSquadVictim) = (damagedPlayer));
#line 610
                                    } else {
                                        goto block_124;
                                    }
                                } else {
block_124:
                                    if (g_gameSettings.counters.teams != 0) {
                                        killerTeamStatistics = ((void *)(creditedPlayer->record));
#line 617
                                        if (killerTeamStatistics->rank == ((Shared_PlayerSettingsRecord *)(damagedPlayer->record))->rank) {
#line 618
                                            killerTeamStatistics->score = (s16) (killerTeamStatistics->score - 1);
                                        } else {
                                            killerTeamStatistics->score = (s16) (killerTeamStatistics->score + 1);
                                        }
                                    } else {
                                        killerScoreStatistics = ((void *)(creditedPlayer->record));
#line 624
                                        killerScoreStatistics->score = (s16) (killerScoreStatistics->score + 1);
                                    }
                                    if (g_gameSettings.counters.teams != 0) {
                                        killerTeam = ((Shared_PlayerSettingsRecord *)(creditedPlayer->record))->rank;
#line 628
                                        score_owner_8 = ((Shared_PlayerSettingsRecord *)(damagedPlayer->record))->rank;
#line 629

                                        if (killerTeam >= 0) {
                                            if (killerTeam < 5) {
                                                teamScoreSlot = &g_gameSettings.counters.scores[killerTeam];

                                                if (score_owner_8 != killerTeam) {
                                                    *teamScoreSlot = *teamScoreSlot + 1;
                                                } else {
block_134:
                                                    *teamScoreSlot = *teamScoreSlot - 1;
                                                }

                                            }
                                        }
                                    }
                                }
                            }
reaction_statistics_done:
                            Particle_RetireOwnedActors(&g_world.batchSlotPool, damagedPlayer);
                            Particle_ReleaseOwnerListOneEffects(&g_world.batchSlotPool, damagedPlayer);
#line 649
                        }
                    }
                }
            }
        }
    }
}

/** The bone of a base body that holds the gun. */
enum { BODY_GUN_BONE = 16 };

/* Draws the pack weapon a body holds, by the matrix of its gun or of the gun bone. False for a weapon of the cartridge. */
static bool draw_pack_weapon(SharedPlayer *player, const void *gun) {
    const WeaponOperations *const operations = Weapon_Operations(player, player->selectedWeapon);
    if (operations == NULL) return false;
    const LevelActor *const body = &player->actor;
    const u8 *const bones = body->animationMatrices;
    operations->drawHeld(player, gun != NULL ? gun : bones + BODY_GUN_BONE * 64, &body->lighting[g_lightingBufferIndex]);
    return true;
}

extern void **Gobjinst_RequestAnimatedModelVariant(LevelActor *, s32);
extern void Cache_UnlockResource(void *, void *);
/* Draws the body the lookup names and the held weapon. A pack character brings its own records for the weapon. */
static void draw_body_and_weapon(LevelActor *actor,
                                 struct Dest *animationContext,
                                 struct ActorRenderSettings *settings, const FighterBody *look)
{
    Lookup *context = (Lookup *)settings;
    SharedPlayer *player;
    void **resource;
    s32 temporaryFlag, model;

    player = ((SharedPlayer *)(actor->behavior.animation));
#line 666
    if (0.0f < player->jumpCooldown) {
        temporaryFlag = 1;
        if ((u32)player->fxFlags & 0x8000u) temporaryFlag = 0;
        else player->fxFlags = (s32)((u32)player->fxFlags | 0x8000u);
        g_menuModelFillColor[0] = 0.0f;
        g_menuModelFillEnabled = 3;
        if ((u32)player->fxFlags & 0x4000u) {
            g_menuModelFillColor[2] = 0.0f;
            g_menuModelFillColor[1] = 150.0f;
        } else {
            g_menuModelFillColor[1] = 0.0f;
            g_menuModelFillColor[2] = 150.0f;
        }
        if (!Player_IsHumanSeat(player) || player->view == NULL) g_menuModelFillColor[3] = 70.0f;
        else g_menuModelFillColor[3] = (u8)((struct GameplayCamera *)(player->view))->fadeState;
#line 681
        g_menuModelFillColor[4] = 128.0f;
        if (g_matchRoundCounters.m_bFragTagOn && ((Shared_PlayerSettingsRecord *)(player->record))->fragTagEnabled) actor->team = (s8)MatchRules_GetFragTagPalette(&g_matchRoundCounters);
#line 683
        else actor->team = (s8)((struct ActorDefinitionHeader *)(actor->definition))->first;
#line 684
        Geometry_DrawActorModelParts(((void **)(context->value)), player, ((void *)(actor->animationMatrices)), 1,
#line 685
                       &actor->lighting[g_lightingBufferIndex], 0, actor->renderPass);
        g_menuModelFillEnabled = 0;
        if (temporaryFlag) player->fxFlags = (s32)((u32)player->fxFlags & ~0x8000u);
        if ((u32)(player->slot - 17) < 2) return;
    if (player->slot == 15) return;
    if (((Shared_PlayerSettingsRecord *)(player->record))->fragTagEnabled && g_gameSettings.counters.m_bFragTagOn) return;
#line 691
    if (player->health == 0) return;
    if (player->actor.type == g_fragTagModelId) return;
    if ((u32)player->fxFlags & 0x20u) return;
    if (draw_pack_weapon(player, look ? look->gun : NULL)) return;
    { s32 weaponModel = Weapon_Info(player, player->selectedWeapon)->fields.model;
    model = weaponModel - 1203;
    if (player->selectedWeapon >= 16) model = weaponModel - 1205; }
        goto weapon;
    } else {
        if (g_gameSettings.local) {
            if (((Shared_PlayerSettingsRecord *)(player->record))->fragTagEnabled && g_gameSettings.counters.m_bFragTagOn && player->health == 0) return;
#line 701
            if (g_gameSettings.local && (player->roundResetWordB || player->actor.type == g_playerSpecialModelIds[1]) &&
                player->health == 0) return;
        }
        if ((u32)player->fxFlags & 0x20u) Player_DrawTintedPlayer(actor, animationContext, context);
        else {
            if (g_matchRoundCounters.m_bFragTagOn && ((Shared_PlayerSettingsRecord *)(player->record))->fragTagEnabled) actor->team = (s8)MatchRules_GetFragTagPalette(&g_matchRoundCounters);
#line 707
            else actor->team = (s8)((struct ActorDefinitionHeader *)(actor->definition))->first;
#line 708
            Geometry_DrawActorModelParts(((void **)(context->value)), player, ((void *)(actor->animationMatrices)), 1,
#line 709
                           &actor->lighting[g_lightingBufferIndex], 0, actor->renderPass);
            if (0.0f < player->fxLevel) {
                Geometry_DrawTintedModelParts(((void **)(context->value)), player, ((void *)(actor->animationMatrices)), 1,
#line 712
                    &actor->lighting[g_lightingBufferIndex], 0, actor->renderPass, player->fxColor[0],
                    player->fxColor[1], player->fxColor[2], (s32)((u32)(s32)player->fxLevel & 255u));
            }
        }
    }
    if ((u32)(player->slot - 17) < 2) return;
    if (player->slot == 15) return;
    if (((Shared_PlayerSettingsRecord *)(player->record))->fragTagEnabled && g_gameSettings.counters.m_bFragTagOn) return;
#line 720
    if (player->health == 0) return;
    if (player->actor.type == g_fragTagModelId) return;
    if ((u32)player->fxFlags & 0x20u) return;
    if (draw_pack_weapon(player, look ? look->gun : NULL)) return;
    model = Weapon_Info(player, player->selectedWeapon)->fields.model;
    model -= 1203;
    if (player->selectedWeapon >= 16) model -= 2;
weapon:
    if (model >= 0) {
        resource = Gobjinst_RequestAnimatedModelVariant(actor, model);
        if (resource) {
            Geometry_DrawModelResource(resource, look ? look->gun : ((void *)(actor->animationMatrices)), 1,
#line 731
                            &actor->lighting[g_lightingBufferIndex], 0, actor->renderPass);
            Cache_UnlockResource(0, (void *)resource);
        }
    }
}

/* The base parts that show a carried flag. A pack model has none. */
static bool flag_parts(uint32_t mode, uint32_t part, void *context) {
    (void)part;
    (void)context;
    return (mode & (uint32_t)GEOMETRY_PART_MODE_MASK) == 0x30u;
}

/* A pack character is drawn by the same code, with its model and records in place of the base ones for that long. */
void Player_DrawPlayerBodyAndWeapon(LevelActor *actor,
                                    struct Dest *animationContext,
                                    struct ActorRenderSettings *settings)
{
    Lookup *context = (Lookup *)settings;
    SharedPlayer *player = ((SharedPlayer *)(actor->behavior.animation));
    FighterBody look;
    if (Fighter_HasFallen(player))
        return; /* Fighter_DrawFallen draws its body */
    /* The shooter of its shots is the player (add_particle_light). */
    R_ModelShooter((uint64_t)(uintptr_t)player);
    /* The body comes after its feet as the eye does, so it does not jump on stairs and facets. */
    Geometry_LiftSet(player->eyeLag);
    if (!Fighter_BodyOf(player, &look)) {
        draw_body_and_weapon(actor, animationContext, settings, NULL);
        Geometry_LiftSet(0.0f);
        R_ModelShooter(0);
        return;
    }
    void *const resource = context->value;
    void *const matrices = actor->animationMatrices;
    context->value = (void *)look.resource;
    actor->animationMatrices = look.body;
    draw_body_and_weapon(actor, animationContext, settings, &look);
    context->value = resource;
    actor->animationMatrices = matrices;
    if (g_matchRoundCounters.m_bCTFOn != 0 && player->record->fragTagEnabled == 1 && player->health != 0 &&
        ((uint32_t)player->fxFlags & 0x20u) == 0)
        Geometry_DrawResourceParts((void **)resource, look.flag, 1, &actor->lighting[g_lightingBufferIndex], actor->renderPass, 0,
                                   flag_parts, 0);
    Geometry_LiftSet(0.0f);
    R_ModelShooter(0);
}

/* 802192C0_3.CPP */
void Playerai_InitializeMovementAndAim(void *playerObject) {
    SharedPlayer *player = playerObject;
    void *attributes;
    void *state = player->tuning;
    f32 zero;
    f32 default_value;
    f32 tail_value;
    s32 type;
    if (player->computerControlled != 0 || player->playerIndex < 0 || player->playerIndex >= 4) {
        attributes = g_botControllerProfile;
    } else {
        s32 index = player->playerIndex;
        attributes = &g_controllerProfiles[index];
    }
    ContPad_InitControllerInput(state, attributes);
#line 760
    player->movementSpeed = 0;
    player->sideSpeed = 0;
    player->verticalSpeed = 0;
    player->lastVerticalSpeed = 0;
    player->onGround = 1;
    player->forwardBoostSpeed = 0;
    player->boostStrength = 0;
    player->boostCooldown = 0;
    player->jumpDelay = 0;
    player->bobStrength = 0;
    player->bobSpeed = 0;
    player->locked = 0;
    player->frozen = 0;
    player->viewPitch = 0;
    player->state70C = 0;
    player->state710 = 0;
    player->state714 = 0;
    player->pitch = 0;
    player->kickPitch = 0;
    player->strideRoll = 0;
    player->sway[0] = 0;
    player->sway[1] = 0;
    player->sway[2] = 0;
    player->weaponOffset.x = 0;
    player->weaponOffset.y = Playerai_GetObjectOwnerHeight(player);
    default_value = g_playerInitialMotionScale;
    player->weaponOffset.z = 0;
    player->velocity.x = player->velocity.y = player->velocity.z = 0;
    player->velocityScale = default_value;
    player->cameraHeightOffset = 0;
    Player_EyeReset(player);
    player->movementRate = default_value;
    player->movementPosition = player->actor.position0;
    player->previousTargetPosition = player->actor.position0;
    player->movementTimeScale = 0;
    if (((uintptr_t)(player->actor.definition))!= 0) {
#line 797
        player->heightDelta = (((struct ModelBlend *)(player->actor.definition)))->height;
#line 798
    } else {
        player->heightDelta = 0;
    }
    player->carriedVelocity.z = 0;
    zero = player->carriedVelocity.z;
    tail_value = g_playerInitialAimScale;
    type = 2;
    player->crouch = 0;
    player->forceCrouch = 0;
    player->swim = 0;
    player->smoothedZoom = 0;
    player->targetZoom = 0;
    player->zoomed = 0;
    player->icons = 0;
    player->controllerTimer = 0;
    player->controllerOwner = 0;
    player->carried = -1;
    player->carriedPosition.x = 0;
    player->carriedPosition.y = 0;
    player->carriedPosition.z = 0;
    player->carriedVelocity.x = 0;
    player->carriedVelocity.y = 0;
    player->aimRotation.x = player->aimRotation.y = player->aimRotation.z = zero;
    player->aimRotation.w = tail_value;
    player->candidateTarget = 0;
    player->target = -1;
    player->targetPosition.x = zero;
    player->targetPosition.y = zero;
    player->targetPosition.z = zero;
    player->smoothVelocity.x = zero;
    player->smoothVelocity.y = zero;
    player->smoothVelocity.z = zero;
    Player_SetPlayerState(player, player, type);
    player->mount = 0;
    player->rideTime = zero;
    player->bump = zero;
    player->surfaced = zero;
    player->collisionState = 0;
    (((Shared_PlayerSettingsRecord *)(player->record)))->counted = 0;
#line 839
    player->lift = zero;
    player->score = 0;
}

extern int use_hd_weapon_models(int player_weapon_class_mode);
extern int use_hd_actor_weapon_models(int computer, int player_weapon_class_mode);
CQuatern Gobjinst_BuildActorAimQuaternion(void *actor);
void *Playerai_GetWeaponFireMode(SharedPlayer *aimPlayer, s32 weaponId);
void Player_GetPlayerViewTranslation(void *player, f32 *origin);
s32 Particle_SpawnEffectGroup(EffectSystem *sys, LevelActor *source, LevelActor *owner, s32 *refCount, void *followTarget, s32 kind, CVector3 inheritedVelocity, CQuatern rotation, CVector3 pos, CVector3 *aim, s32 requestedMode, s32 spawnFlags);

/* Reads the three classes a player of this kind fires, up to the first missing one. */
static __inline__ s32 containsFire(const WeaponRecordClasses *classes, bool ownClasses, s32 effect) {
    const void *entries[3];
    for (s32 i = 0; i < 3; i++) {
        entries[i] = classes->computerClasses[i];
    }
    if (ownClasses) {
        entries[0] = classes->weaponClass;
        entries[1] = classes->alternateClass;
        entries[2] = classes->thirdClass;
    }
    for (s32 i = 0; i < 3 && entries[i] != 0; i++) {
        if (((const s16 *)entries[i])[2] == effect) {
            return 1;
        }
    }
    return 0;
}
#line 864
void Playerai_DispatchWeaponFireEffect(SharedPlayer *aimPlayer, s32 effect) {

    GameplayCamera *weapon;
    s16 *mode;
    CVector3 direction;
    CVector3 position;
    CQuatern aim;
    s32 value; void *extra; f32 timer;
    f32 amount;
    s16 *ammo;
    weapon = ((GameplayCamera *)(aimPlayer->view));
#line 870
    if (aimPlayer->actionState < 2 || (s16)aimPlayer->actionState == 16 || (s16)aimPlayer->actionState == 17) return;
    /* The animations of the carrier name effects of its own weapon. */
    if (Weapon_Operations(aimPlayer, aimPlayer->selectedWeapon) != NULL) return;
    aim = Gobjinst_BuildActorAimQuaternion(aimPlayer);
    if (effect == 1081 || effect == 1220 || effect == 1074 || effect == 1251 ||
        effect == 1049 || effect == 1235 || effect == 1061 || effect == 1226) aimPlayer->weapon.behavior.fireMode = 2;
    mode = (s16 *)Playerai_GetWeaponFireMode(aimPlayer, aimPlayer->selectedWeapon);
    if (effect == 1081 || effect == 1220 || effect == 1074 || effect == 1251 ||
        effect == 1049 || effect == 1235 || effect == 1061 || effect == 1226) aimPlayer->weapon.behavior.fireMode = 1;
    if (mode) {
        WeaponRecord *table = Weapon_Info(aimPlayer, aimPlayer->selectedWeapon);
        const bool ownClasses =
            use_hd_actor_weapon_models(!Player_IsHumanSeat(aimPlayer),g_gameSession.players->active.count) != 0;
        if (containsFire(&table->classes, ownClasses, effect)) goto fire;
#line 882
    }
    if (aimPlayer->selectedWeapon != 0 && aimPlayer->selectedWeapon != 16) goto spawn;
fire:
    if (weapon) aim = aimPlayer->aimRotation;
    if (aimPlayer->selectedWeapon != 0 && aimPlayer->selectedWeapon != 16) {
        ammo = &aimPlayer->ammo[mode[0]];
        *ammo = (s16)(*ammo - (u16)mode[3]);
        if (*ammo < 0) *ammo = 0;
        if (*ammo == 0) {
            if (aimPlayer->slots[aimPlayer->selectedWeapon].category == 3 || aimPlayer->slots[aimPlayer->selectedWeapon].category == 7) {
                aimPlayer->slots[aimPlayer->selectedWeapon].kind = 0;
                aimPlayer->slots[aimPlayer->selectedWeapon].category = -1;
            }
        }
    }
    if (aimPlayer->slot == 17) {
        if (aimPlayer->animationId == 4100) {timer=aimPlayer->actor.currentTrack.time; amount = g_playerWeaponFire1004Duration;}
        else if (aimPlayer->animationId == 4000) {timer=aimPlayer->actor.currentTrack.time; amount = g_playerWeaponFireFA0Duration;}
        else {
            if (aimPlayer->weapon.behavior.state == 8) aimPlayer->animationId = 4100;
            else aimPlayer->animationId = 4000;
            goto clear;
        }
        goto consume;
    }
    switch (aimPlayer->animationId) {
    case 1: aimPlayer->animationId = 4400; goto clear;
    case 4400: timer = aimPlayer->actor.currentTrack.time; amount = g_playerWeaponFire1130Duration; goto consume;
    case 2600: aimPlayer->animationId = 4405; goto clear;
    case 4405: timer = aimPlayer->actor.currentTrack.time; amount = g_playerWeaponFire1135Duration; goto consume;
    case 20: aimPlayer->animationId = 4420; goto clear;
    case 4420: timer = aimPlayer->actor.currentTrack.time; amount = g_playerWeaponFire1144Duration; goto consume;
    default: break;
    }
    if (aimPlayer->selectedWeapon == 0 && aimPlayer->weapon.behavior.state == 8) {
        aimPlayer->animationId = 24158;
        goto clear;
    }
    switch (aimPlayer->animationId) {
    case 24158: timer = aimPlayer->actor.currentTrack.time; amount = g_playerWeaponFire5E5EDuration; goto consume;
    case 24100:
    case 24101:
    case 24102: aimPlayer->animationId = 24150; goto clear;
    case 24105: aimPlayer->animationId = 24153; goto clear;
    case 24106: aimPlayer->animationId = 24154; goto clear;
    case 24154: timer = aimPlayer->actor.currentTrack.time; amount = g_playerWeaponFire5E5ADuration; goto consume;
    case 24107: aimPlayer->animationId = 24155; goto clear;
    case 24108: aimPlayer->animationId = 24156; goto clear;
    case 24109: aimPlayer->animationId = 24157; goto clear;
    case 24150:
    case 24153:
    case 24155:
    case 24156:
    case 24157: goto ordinary;
    default: aimPlayer->actor.currentTrack.blending = 0; goto spawn;
    }
ordinary:
    timer=aimPlayer->actor.currentTrack.time; amount = g_playerWeaponFireDefaultDuration;
consume:
    if (!(amount <= timer)) { aimPlayer->actor.currentTrack.blending = 0; goto spawn; }
    aimPlayer->actor.currentTrack.time = timer-amount;
clear:
    aimPlayer->actor.currentTrack.blending = 0;
spawn:
    if (weapon && weapon->bobSuppressed != 1) direction = weapon->position;
    else Player_GetPlayerViewTranslation(aimPlayer, &direction.x);
    position = aimPlayer->actor.position1;
    extra = 0;
    if (aimPlayer->icons == 2) extra = ((void *)(aimPlayer->controllerOwner));
#line 946
    Particle_SpawnEffectGroup(&g_world.batchSlotPool, aimPlayer, aimPlayer, 0, extra, effect, position, aim,
#line 947
                     direction, &aimPlayer->aimPoint, -1, ((u32)aimPlayer->actor.motionState & 0x1000u) ? 5 : 1);
    if (effect == 1044 || effect == 1069) {
        s32 shots = aimPlayer->weapon.behavior.fireEnabled - 1;
        if (shots < 0) shots = 0;
        aimPlayer->weapon.behavior.fireEnabled = shots;
    }
    if (aimPlayer->selectedWeapon != 9 && aimPlayer->selectedWeapon != 21 && aimPlayer->selectedWeapon != 20)
        g_playerCountedShots[aimPlayer->playerIndex]++;
}

/* The rounds one weapon pickup of an ammunition class grants. */
static s32 pickup_rounds(s32 ammoClass) {
    for (s32 i = 0; i < PICKUP_WEAPON_COUNT; i++) {
        if (g_pickupWeaponDefinitions[i].ammoSlot == ammoClass) {
            return g_pickupWeaponDefinitions[i].ammoCount;
        }
    }
    G_Fatal("no weapon pickup grants ammunition class %d", (int)ammoClass);
}

/* The bit of the ammunition class one fire mode of a weapon draws on, none for a mode without ammunition. */
static u32 ammo_class_bit(const void *mode) {
    return mode != nullptr ? 1U << (u32) * (const s16 *)mode : 0U;
}

/* A person holding a drawn Quickmatch rack spawns with one weapon pickup of each ammunition class the rack draws on, held to
 * the capacity of the character, and with none of the others. Quickmatch is a local multiplayer match: a trial and a mission
 * arm a seat their own way and leave the mark of an earlier match unread. */
static void supply_drawn_rack(SharedPlayer *actor) {
    if (g_gameSettings.local != 1 || g_gameSettings.controllerMode != 0 || !Player_IsHumanSeat(actor)) {
        return;
    }
    const Shared_PlayerSettingsRecord *record = actor->record;
    if (record->drawnRack == 0) {
        return;
    }
    u32 drawn = 0;
    for (size_t weapon = 0; weapon < sizeof record->weapons; weapon++) {
        if (record->weapons[weapon] == 1) {
            const WeaponRecord *info = Weapon_Info(actor, (s32)weapon);
            drawn |= ammo_class_bit(info->classes.weaponClass) | ammo_class_bit(info->classes.alternateClass);
        }
    }
    for (s32 ammoClass = 0; ammoClass < AMMO_CLASS_COUNT; ammoClass++) {
        s32 rounds = 0;
        if ((drawn & 1U << (u32)ammoClass) != 0) {
            const s32 capacity = Player_GetAmmoCapacity(actor, ammoClass);
            rounds = pickup_rounds(ammoClass);
            rounds = rounds < capacity ? rounds : capacity;
        }
        actor->ammo[ammoClass] = (s16)rounds;
    }
}

/* Resets a player record for a new round: clears the ammo and the 22 action slots, marks every action but the first
   unavailable when the match is local and the player has a definition and no bonus, calls the setup for the current mode,
   sets the starting ammo by whether the player has a definition (and by the drawn rack of a Quickmatch seat), and chooses the starting weapon (fixed for states 17 and
   18, none for a bonus profile, the low half of the second loadout word of the definition when the player is a computer, else the first
   action marked 1) before loading the weapon's animation table and count. */
extern int Weapon_HoldPinned(void *player);
extern void Achieve_ApplyPlayerOptionOverrides(SharedPlayer *);
extern void Achieve_EnableLevelWeapons(SharedPlayer *);

void Player_ResetPlayerWeapons(SharedPlayer *player) {
    SharedPlayer *actor = player;
    Shared_Game *game;
    s32 i;
    s32 j;
    s32 k;
    WeaponRecord *weaponInfo;
    AiCharacterDefinition *definition;
    for (i = 6; i >= 0; i--) {
        actor->ammo[i] = 0;
    }
    for (i = 21; i >= 0; i--) {
        actor->slots[i].kind = 0;
    }
    game = &g_gameSettings;
    if (game->local == 1 && ((uintptr_t)(actor->actor.definition))!= 0) {
#line 980
        if (game->counters.m_bFragTagOn == 0 || ((Shared_PlayerSettingsRecord *)(actor->record))->fragTagEnabled == 0) {
#line 981
            for (j = 1; j < 22; j++) {
                actor->slots[j].kind = 0;
                actor->slots[j].category = -1;
            }
        }
        switch (g_gameSettings.controllerMode) {
        case 1:
            Achieve_ApplyProfileWeaponUnlocks(player);
            break;
        case 4:
            Achieve_EnableLevelWeapons(actor);
            break;
        default:
            Achieve_ApplyPlayerOptionOverrides(actor);
            break;
        }
    }
    if (((uintptr_t)(actor->actor.definition))== 0) {
#line 999
        actor->ammo[0] = 100;
        actor->ammo[1] = 100;
        actor->ammo[2] = 50;
    } else {
        actor->ammo[0] = 50;
        actor->ammo[1] = 0;
        actor->ammo[2] = 0;
        actor->ammo[3] = 0;
        supply_drawn_rack(actor);
    }
    PackArms_Arm(actor);
    if (actor->slot == 17) {
        actor->requestedWeapon = 16;
        actor->selectedWeapon = 16;
        actor->queuedAction = 16;
        actor->lastAction = 16;
    } else if (actor->slot == 18) {
        actor->requestedWeapon = 17;
        actor->selectedWeapon = 17;
        actor->queuedAction = 17;
        actor->lastAction = 17;
    } else if (g_gameSettings.counters.m_bFragTagOn != 0 && ((Shared_PlayerSettingsRecord *)(actor->record))->fragTagEnabled != 0) {
#line 1019
        actor->selectedWeapon = 0;
        actor->requestedWeapon = 0;
        actor->queuedAction = 0;
        actor->lastAction = actor->selectedWeapon;
    } else {
        if (!Player_IsTrialSide(actor)) {
            definition = ((AiCharacterDefinition *)(actor->actor.definition));
#line 1026
            if (definition != 0 && definition->loadout != 0) {
                /* The level data names the weapon. A name outside the weapon table starts with the first one. */
                s32 loadoutWeapon = (s32)(u16)definition->loadout[1] - 1219;
                if (loadoutWeapon < 0 || loadoutWeapon >= (s32)(sizeof actor->slots / sizeof actor->slots[0])) {
                    loadoutWeapon = 0;
                }
                actor->requestedWeapon = (s16)loadoutWeapon;
                actor->selectedWeapon = actor->requestedWeapon;
            } else {
                actor->requestedWeapon = 0;
                actor->selectedWeapon = 0;
            }
        } else {
            k = Weapon_InPlace(actor, 1);
            if (k >= 0) {
                actor->requestedWeapon = (s16)k;
                actor->selectedWeapon = (s16)k;
            } else {
                actor->requestedWeapon = 0;
                actor->selectedWeapon = 0;
            }
        }
        actor->queuedAction = actor->selectedWeapon;
        actor->lastAction = actor->selectedWeapon;
    }
    if (Weapon_HoldPinned(player)) {
        /* A runner match pinned this seat: it starts the round with that weapon in hand. */
        actor->requestedWeapon = ((SharedPlayer *)player)->requestedWeapon;
        actor->selectedWeapon = actor->requestedWeapon;
        actor->queuedAction = actor->requestedWeapon;
        actor->lastAction = actor->requestedWeapon;
    }
    if (game->local != 0) {
        weaponInfo = Weapon_Info(actor, actor->requestedWeapon);
        actor->weapon.behavior.table = weaponInfo->states;
        weaponInfo = Weapon_Info(actor, actor->selectedWeapon);
        actor->weapon.behavior.updateAngle = weaponInfo->update;
    }
}

extern void Player_ReleaseObjectHandles(void *);
extern void Scene_SetSelection(void *, s32, s32);
extern f32 Graphu64_GetPointDistance(void *, void *);
extern s32 Portal_FindNearestPointIndex(void *, void *);
extern void Control_SetProfileMode(void *, s32);
extern void Player_InitActorHudState(void *);
/* Places the player at the matching level spawn. In multiplayer, choose the last
 * point tied for the greatest distance to its nearest player. Fall back when no
 * point is available, then update the controller's current cell. The single-player arm opens with a dead
 * conditional store: its join label ends cse's path, so the mismatch call keeps passing world (s1) instead
 * of being cross-jumped into the fallback's &g_world_AchieveUpdateresultsscreen call; flow and jump2 remove it. */
void Player_PlacePlayerAtSpawnPoint(SharedPlayer *player, s32 model, s32 scale, s32 reset) {
    Shared_World *world;
    Shared_Placed single;
    Shared_Placed points[32];
    s32 count;
    s32 best;
    s32 i;
    f32 bestDistance;
    f32 distance;
    SharedPlayer *other;
    void *floor;
    s32 cell;
    Player_ReleaseObjectHandles(player);
    Control_SetProfileMode(((void *)(((SharedPlayer *)player)->controller)), 0);
#line 1084
    world = &g_world;
    if (reset) {
    }
    if (g_gameSettings.local) {
        count = Scene_FindPlacedObjectsByKey(world, -1, model, points, 32);
        best = -1;
        bestDistance = 0.0f;
        for (i = 0; i < count; i++) {
            distance = k_spawnNearestPlayerInitialDistance;
            for (other = ((SharedPlayer *)(g_transientPlayerList)); other; other = ((SharedPlayer *)(other->next))) {
#line 1096
                f32 d = Graphu64_GetPointDistance(&points[i].pos, &other->actor.position0);
                if (d < distance) distance = d;
            }
            if (bestDistance <= distance) {
                bestDistance = distance;
                best = i;
            }
        }
        if (best == -1) goto fallback;
        ((SharedPlayer *)player)->weapon.position0 = points[best].pos;
        ((SharedPlayer *)player)->actor.position0 = ((SharedPlayer *)player)->weapon.position0;
        ((LevelActor *)player)->yaw = ((SharedPlayer *)player)->weapon.yaw = points[best].heading;
        floor = Scene_FindFloorPolygon(&g_world, &((SharedPlayer *)player)->actor.position0);
    } else {
        if (model != 0 && player != 0) {
            floor = 0;
        }
        if (Scene_FindPlacedObjectsByKey(world, -1, model, &single, 1) == 0) {
            goto fallback;
        }
        if (single.kind != g_world.level) {
            Scene_SetSelection(world, model, scale);
            goto done;
        }
        ((SharedPlayer *)player)->weapon.position0 = single.pos;
        ((SharedPlayer *)player)->actor.position0 = ((SharedPlayer *)player)->weapon.position0;
        ((LevelActor *)player)->yaw = ((SharedPlayer *)player)->weapon.yaw = single.heading;
        floor = Scene_GetModelSectionTwoRecord(world, single.pad12);
    }
    ((SharedPlayer *)player)->weapon.model = floor;
    ((SharedPlayer *)player)->actor.model = floor;
    Player_InitActorHudState(player);
    goto done;
fallback:
    Scene_SetSelection(&g_world, model, scale);
done:
    {
        /* The player stands at its spawn: its camera, body and held weapon start fresh with no smear. */
        R_InterpGlobalCutOwner((uint64_t)(uintptr_t)player);
        R_InterpGlobalCutOwner((uint64_t)(uintptr_t)&((SharedPlayer *)player)->weapon);
        R_InterpGlobalCutOwner((uint64_t)(uintptr_t)((SharedPlayer *)player)->view);
        Fighter_Placed(player);
        Player_EyeReset(player);
    }
    cell = Portal_FindNearestPointIndex(&g_navigationGraph, &((SharedPlayer *)player)->actor.position0);
    (((AiController *)(((SharedPlayer *)player)->aiController)))->current = cell;
#line 1134
}

/* 800C73E8.CPP */
/* ROM-grounded data: src/g_PlayeraiInitializeMovementAndAimConstantWordsUsRev1_Playerai.c */
const float g_PlayeraiInitializeMovementAndAimConstantWordsUsRev1[2] = {
    1.0f, 1.0f,
};

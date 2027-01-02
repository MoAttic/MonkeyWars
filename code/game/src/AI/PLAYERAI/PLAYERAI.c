#include <math.h>
#include <stddef.h>
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "PORT/MATCH_ROLES.H"
#include "PORT/MATCH_SCORE.H"
#include "PORT/CAREER_TALLY.H"
#include "PORT/HUMAN_SEAT.H"
#include "PORT/TRIAL_PARTNER.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/MELEE_VOCALS.H"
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
#include "PORT/SPAWN_CROWD.H"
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
#include "PORT/PLAYER_BODY.H"
#include "PORT/PLAYER_EYE.H"
#include "AI/PLAYERAI/PLAYERAI.H"
#include "../PLAYER/PLAYERAI_SHARED.H"

/* 802192C0.CPP */
/* Steps an animation cursor one frame: looks up the clip in g_world_AchieveUpdateresultsscreen, keeps the previous frame,
   and moves forward in states 1 and 2 or backward in states 3 and 4; at either end a looping clip
   (mode 1) wraps and a ping-pong clip (mode 0) reverses direction. */

extern Clip *Scene_GetPlatformRoute(char *, s32);

void Playerai_AdvanceRouteCursor(Cursor *cursor) {
    Clip *clip;
    s32 frames;
    s32 state;

    clip = Scene_GetPlatformRoute((char *)&g_world, cursor->clip);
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
    return Scene_GetPlatformRoutePoint((char *)&g_world, cursor->clip, cursor->frame);
}

void *Playerai_GetRouteCursorNextPoint(Cursor *cursor) {
    return Scene_GetPlatformRoutePoint((char *)&g_world, cursor->clip, cursor->previous);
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

extern void *g_tagKillerMessage, *g_tagVictimMessage, *g_captureFlagKillerMessage[3], *g_captureFlagKillerFollowupMessage;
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

static void showKillMessage(SharedPlayer *player) {
    if (((uintptr_t)(player->view))) {
        Gsky_PostScaledScreenMessage(g_gameSession.players, ((void *)(player->view)), killMessage(player), 1.5f);
    }
}

/* Shows one line that names the other player of the fall. */
static void showKillLineAbout(SharedPlayer *player, void *text, const SharedPlayer *other) {
    Player_ComposeKillLine(killMessage(player), PLAYER_KILL_MESSAGE_SIZE, reactionText(text, &g_gameSettings),
                           Fighter_Label(other->record));
    showKillMessage(player);
}

static void showKillFollowup(SharedPlayer *player, void *text) {
    CopyString(killMessage(player), reactionText(text, &g_gameSettings));
    showKillMessage(player);
}

static void showCaptureFlagKill(SharedPlayer *a, SharedPlayer *b) {
    showKillLineAbout(a, (void *)g_captureFlagKillerMessage, b);
    nextMessage(&a->messageNext);
    showKillFollowup(a, (void *)&g_captureFlagKillerFollowupMessage);
    nextMessage(&a->messageNext);
    showKillLineAbout(b, (void *)&g_tagVictimMessage, a);
    nextMessage(&b->messageNext);
    showKillFollowup(b, (void *)&g_captureFlagVictimFollowupMessage);
}

void Player_PostKillMessages(SharedPlayer *a,SharedPlayer *b,Shared_ReactionInteraction *unused) {
    (void)unused;
    if (!g_gameSettings.local) return;
    if (a!=b) {
        if (!G_IsHunted(a->record)) return;
        if (G_FragTagRuns()) {
            showKillLineAbout(a, (void *)&g_tagKillerMessage, b);
            nextMessage(&a->messageNext);
            showKillLineAbout(b, (void *)&g_tagVictimMessage, a);
        } else {
            showCaptureFlagKill(a, b);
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


static void Playerai_SlowDown(SharedPlayer *player) {
    const f32 slowed = player->timeScale + g_playerDamageStunIncrement[0];
    player->timeScale = slowed < g_playerMinimumAccumulatedStun ? g_playerMinimumAccumulatedStun : slowed;
}

/* A player who takes these hits as health gains them up to the maximum instead of losing them. */
static void Playerai_AbsorbAsHealth(SharedPlayer *player, struct Shared_ReactionInteraction *packet) {
    if (!((u32)player->fxFlags & 0x1000u)) {
        return;
    }
    if (player->health > 0) {
        const s32 healed = player->health + packet->damage;
        s32 most = Player_GetMaxHealth(player);
        if (healed < most) {
            most = healed;
        }
        player->health = most;
    }
    packet->damage = 0;
}

/* Whether a projectile of this model only stuns. */
static bool Playerai_OnlyStuns(s32 model) {
    static const s16 stunners[] = {1051, 1052, 1053, 1245, 1246, 1247};
    for (size_t i = 0; i < sizeof stunners / sizeof stunners[0]; i++) {
        if (stunners[i] == model) {
            return true;
        }
    }
    return false;
}

/* What the kind of a projectile does before its damage counts. Returns false for one that only stuns. */
static bool Playerai_ApplyProjectileKind(SharedPlayer *player, struct Shared_ReactionInteraction *packet) {
    const LevelActor *object = packet->sourceObject;

    if (object == 0 || object->kind != 2) {
        return true;
    }
    if (Playerai_OnlyStuns((s32)object->modelIndex)) {
        if (player->health > 0) {
            Playerai_ApplyStun(player, 2.5f);
        }
        return false;
    }
    switch ((s32)object->modelIndex) {
    case 1029:
    case 1242:
        if (player->health > 0) {
            Playerai_SlowDown(player);
        }
        packet->damage = 256;
        break;
    case 1026:
    case 1028:
    case 1084:
        Playerai_AbsorbAsHealth(player, packet);
        break;
    case 1074:
    case 1251:
        packet->damage = 0;
        break;
    default:
        break;
    }
    return true;
}

/* The kind of hit that the ground or the state of a player forces, or -1. */
static s32 Playerai_ForcedDamageKind(const SharedPlayer *player) {
    s32 kind = -1;
    u16 *sourceHandle = ((u16 *)(player->actor.model));

    if (sourceHandle != 0) {
        const Shared_Surface *sourceFlags = Scene_GetModelRecordByIndexPointer(&g_world, sourceHandle);
        if (sourceFlags != 0 && ((u32)sourceFlags->flags52 & 0x40u)) {
            kind = 23;
        }
    }
    if (player->actionState == 32) {
        kind = 32;
    }
    return kind;
}

/* The player or device owner that a projectile credits, counted for the reward of an explosive. */
static SharedPlayer *Playerai_ProjectileOwnerPlayer(const LevelActor *projectile) {
    SharedPlayer *owner = ((const Shared_Particle *)(const void *)projectile)->owner;

    if (owner->actor.kind != 1) {
        return 0;
    }
    if ((u32)owner->actor.flags & 0x300000u) {
        return owner;
    }
    if (owner->actor.type == 1036) {
        return ((SharedPlayer *)(owner->actor.behavior.animation));
    }
    return 0;
}

/* Credits a projectile's owner and turns the hit player by the side the projectile came from. */
static SharedPlayer *Playerai_CreditProjectile(const SharedPlayer *attacker, SharedPlayer *damaged,
                                               const LevelActor *projectile, bool wasAlive) {
    if (((const Shared_Particle *)(const void *)projectile)->owner == 0) {
        return 0;
    }
    SharedPlayer *credited = Playerai_ProjectileOwnerPlayer(projectile);
    const u16 type = (u16)projectile->modelIndex;
    const bool explosive = type == 1003 || type == 1046;
    /* An owner that is no player, such as a device, has no statistics to credit. */
    if (credited != 0 && explosive && wasAlive) {
        if (Playerai_IsPlayerInactive(damaged) != 0) {
            Shared_PlayerSettingsRecord *statistics = ((void *)(credited->record));
            statistics->rewardStatistic = (s16) (statistics->rewardStatistic + 1);
        }
    }
    const f32 facingSine = sinf(attacker->actor.yaw);
    const f32 forward = ((damaged->actor.position0.x - projectile->position0.x) * -facingSine) +
                        ((damaged->actor.position0.z - projectile->position0.z) * -cosf(attacker->actor.yaw));
    if (forward < g_playerDamageRearProjectionThreshold) {
        damaged->specialState = 1;
    } else if (forward > g_playerDamageFrontProjectionThreshold) {
        damaged->specialState = 2;
    } else {
        damaged->specialState = 0;
    }
    return credited;
}

/* The player that a hit is credited to: with no source, the hit player. */
static SharedPlayer *Playerai_FindCredit(const SharedPlayer *attacker, SharedPlayer *damaged,
                                         const LevelActor *source, bool wasAlive) {
    if (source == 0) {
        return damaged;
    }
    if (source->kind == 1) {
        damaged->specialState = 0;
        return (u32)source->flags & 0x300000u ? ((SharedPlayer *)(source->behavior.animation)) : 0;
    }
    if (source->kind == 2) {
        return Playerai_CreditProjectile(attacker, damaged, source, wasAlive);
    }
    return 0;
}

/* Counts the hits each player lands, for the sources that count. */
static void Playerai_CountHit(const SharedPlayer *credited, const struct Shared_ReactionInteraction *packet) {
    const LevelActor *source = packet->sourceObject;
    s32 index;

    if (source == 0) {
        return;
    }
    if (source->kind == 2) {
        switch ((s32)source->modelIndex) {
        case 1026:
        case 1028:
        case 1039:
        case 1063:
            return;
        default:
            index = credited->playerIndex;
            break;
        }
    } else if (source->kind == 1 && ((u32)source->flags & 0x300000u)) {
        index = ((const SharedPlayer *)(source->behavior.animation))->playerIndex;
    } else {
        return;
    }
    if (!((u32)packet->damageFlags & 0x100000u)) {
        ++g_playerHitCounts[index];
    }
}

static void Playerai_RememberVictim(SharedPlayer *credited, SharedPlayer *damaged) {
    const s32 slot = (credited->killHistoryIndex + 1) % 8;

    credited->killHistoryIndex = slot;
    if (credited->killHistory[slot] != NULL && credited->killHistoryTail == slot) {
        credited->killHistoryTail = Player_KillHistoryNext(slot);
    }
    ((credited->killHistory[slot]) = (damaged));
    credited->killHistoryTimers[credited->killHistoryIndex] = 0xFF;
}

/* A fall to another player: the counts of the players, of their nodes and of the match rules. */
static void Playerai_CountDefeat(SharedPlayer *damaged, SharedPlayer *credited) {
    Shared_PlayerSettingsRecord *statistics = ((void *)(damaged->record));
    statistics->unknown02 = (s16) (statistics->unknown02 + 1);
    /* A level with no navigation graph has no node to count at. */
    NavigationSearchNode *node = Portal_FindSearchNode(&g_navigationGraph, damaged->aiController->current);
    if (node != 0) {
        node->ticks = (s32) (node->ticks + 1);
    }
    node = Portal_FindSearchNode(&g_navigationGraph, credited->aiController->current);
    if (node != 0) {
        node->delay = (s32) (node->delay + 1);
    }
    if (G_IsMonkey(damaged->record)) {
        credited->lastCountRuleVictim = damaged;
    } else if (G_HasFlag(damaged->record)) {
        credited->lastSquadVictim = damaged;
    }
}

/* The statistics, messages and match rules of one player's fall, counted once. */
static void Playerai_CountFall(SharedPlayer *damaged, SharedPlayer *credited,
                               struct Shared_ReactionInteraction *packet) {
    Shared_PlayerSettingsRecord *record = ((void *)(damaged->record));

    if (record->counted != 0) {
        return;
    }
    record->counted = 1U;
    const s32 killer = Player_GetPlayerIndex(&g_gameSession.menu[0], credited);
    if (G_IsMonkey(damaged->record)) {
        record->killsSpecial[killer]++;
    } else {
        record->killsNormal[killer]++;
    }
    const s32 victim = Player_GetPlayerIndex(&g_gameSession.menu[0], damaged);
    if (G_IsMonkey(damaged->record)) {
        ((Shared_PlayerSettingsRecord *)(credited->record))->deathsSpecial[victim]++;
    } else {
        ((Shared_PlayerSettingsRecord *)(credited->record))->deathsNormal[victim]++;
    }
    Player_PostKillMessages(damaged, credited, packet);
    Playerai_RememberVictim(credited, damaged);
    ((damaged->lastKiller) = (credited));
    damaged->deathReactionVariant = (s32) (Graphu64_NextEventRandom() % 7);
    if (killer == victim) {
        record->total = (s16) (record->total + 1);
    } else {
        Playerai_CountDefeat(damaged, credited);
    }
    Career_CountFall(credited->record, damaged->record, G_IsMonkey(damaged->record));
    G_MatchFall(damaged->record, credited->record);
    Particle_RetireOwnedActors(&g_world.batchSlotPool, damaged);
    Particle_ReleaseOwnerListOneEffects(&g_world.batchSlotPool, damaged);
}

void Playerai_ApplyDamagePacket(struct LevelActor *levelActor,
                                struct Dest *damageState,
                                struct CDamageInfo_t *damageInfo) {
    (void)damageState;
    SharedPlayer *attacker = (SharedPlayer *)levelActor;
    struct Shared_ReactionInteraction *packet = (struct Shared_ReactionInteraction *)damageInfo;

    if (packet == 0 || Cinema_IsSequenceInWindow() != 0) {
        return;
    }
    if (Cinema_IsSequenceActive() != 0 || ((u32)g_gameSettings.flags & 1u)) {
        return;
    }
    SharedPlayer *damaged = ((SharedPlayer *)(attacker->actor.behavior.animation));
    const bool wasAlive = damaged->health > 0;
    const s32 kind = Playerai_ForcedDamageKind(damaged);

    if (!Playerai_ApplyProjectileKind(damaged, packet)) {
        return;
    }
    Playerai_CreditDamageSource(damaged, packet);
    Player_ApplyPlayerDamage(damaged, attacker, packet->damage, packet->damageFlags, kind);

    SharedPlayer *credited = Playerai_FindCredit(attacker, damaged, packet->sourceObject, wasAlive);
    if (credited == 0) {
        return;
    }
    Playerai_CountHit(credited, packet);
    if (credited != damaged && wasAlive) {
        MeleeVocals_Hit(credited);
    }
    if ((credited != damaged) && (damaged->computerControlled != 0)) {
        damaged->aiController->lastAttacker = credited;
        damaged->aiController->attackedSeconds = 5.0f / 3.0f;
    }
    if (damaged->health == 0) {
        Playerai_CountFall(damaged, credited, packet);
    }
}

/** The bone of a base body that holds the gun. */
enum { BODY_GUN_BONE = 16 };

/* Draws the pack weapon a body holds, by the matrix of its gun or of the gun bone. False for a weapon of the cartridge. */
static bool draw_pack_weapon(SharedPlayer *player, const FighterBody *look) {
    const WeaponOperations *const operations = Weapon_Operations(player, player->selectedWeapon);
    if (operations == NULL) return false;
    const LevelActor *const body = &player->actor;
    const u8 *const bones = body->animationMatrices;
    const void *const gun = look != NULL ? (const void *)look->gun : bones + (ptrdiff_t)BODY_GUN_BONE * 64;
    operations->drawHeld(player, gun, &body->lighting[g_lightingBufferIndex]);
    return true;
}

extern void **Gobjinst_RequestAnimatedModelVariant(LevelActor *, s32);
extern void Cache_UnlockResource(void *, void *);
static void draw_parts(LevelActor *actor, SharedPlayer *player, const Lookup *context) {
    actor->team = Player_BodyPart(player);
    Geometry_DrawActorModelParts(((void **)(context->value)), player, ((void *)(actor->animationMatrices)), 1,
                                 &actor->lighting[g_lightingBufferIndex], 0, actor->renderPass);
}

/* How far the colour of a stun covers a body, of 255. */
#define STUN_TINT 70.0f

/* A stunned body flashes in one colour, the same for a person and a bot, seen from their own view or not. */
static void draw_stunned_body(LevelActor *actor, SharedPlayer *player, const Lookup *context) {
    const bool temporary = !((u32)player->fxFlags & 0x8000u);
    const bool green = ((u32)player->fxFlags & 0x4000u) != 0;

    player->fxFlags = ((u32)player->fxFlags | 0x8000u);
    g_menuModelFillColor[0] = 0.0f;
    g_menuModelFillEnabled = 3;
    g_menuModelFillColor[1] = green ? 150.0f : 0.0f;
    g_menuModelFillColor[2] = green ? 0.0f : 150.0f;
    g_menuModelFillColor[3] = STUN_TINT;
    g_menuModelFillColor[4] = 128.0f;
    draw_parts(actor, player, context);
    g_menuModelFillEnabled = 0;
    if (temporary) {
        player->fxFlags = ((u32)player->fxFlags & ~0x8000u);
    }
}

/* Whether a fallen body of a local match is gone from the floor. */
static bool is_body_gone(const SharedPlayer *player) {
    if (!g_gameSettings.local || player->health != 0) {
        return false;
    }
    if (G_IsMonkey(player->record)) {
        return true;
    }
    return player->roundResetWordB || player->actor.type == g_playerSpecialModelIds[1];
}

static void draw_live_body(LevelActor *actor, struct Dest *animationContext, SharedPlayer *player, Lookup *context) {
    if ((u32)player->fxFlags & 0x20u) {
        Player_DrawTintedPlayer(actor, animationContext, context);
        return;
    }
    draw_parts(actor, player, context);
    if (0.0f < player->fxLevel) {
        Geometry_DrawTintedModelParts(((void **)(context->value)), player, ((void *)(actor->animationMatrices)), 1,
            &actor->lighting[g_lightingBufferIndex], 0, actor->renderPass, player->fxColor[0],
            player->fxColor[1], player->fxColor[2], (u8)(s32)((u32)(s32)player->fxLevel & 255u));
    }
}

static bool holds_weapon(const SharedPlayer *player) {
    if ((u32)(player->slot - 17) < 2 || player->slot == 15) {
        return false;
    }
    if (G_IsMonkey(player->record)) {
        return false;
    }
    if (player->health == 0 || player->actor.type == g_fragTagModelId) {
        return false;
    }
    return !((u32)player->fxFlags & 0x20u);
}

static void draw_cartridge_weapon(LevelActor *actor, SharedPlayer *player, const FighterBody *look) {
    s32 model = Weapon_Info(player, player->selectedWeapon)->fields.model;

    model -= 1203;
    if (player->selectedWeapon >= 16) {
        model -= 2;
    }
    if (model < 0) {
        return;
    }
    void **resource = Gobjinst_RequestAnimatedModelVariant(actor, model);
    if (resource) {
        Geometry_DrawModelResource(resource, look ? look->gun : ((void *)(actor->animationMatrices)), 1,
                                   &actor->lighting[g_lightingBufferIndex], 0, actor->renderPass);
        Cache_UnlockResource(0, (void *)resource);
    }
}

/* Draws the body the lookup names and the held weapon. A pack character brings its own records for the weapon. */
static void draw_body_and_weapon(LevelActor *actor,
                                 struct Dest *animationContext,
                                 struct ActorRenderSettings *settings, const FighterBody *look)
{
    Lookup *context = (Lookup *)settings;
    SharedPlayer *player = ((SharedPlayer *)(actor->behavior.animation));

    if (0.0f < player->jumpCooldown) {
        draw_stunned_body(actor, player, context);
    } else {
        if (is_body_gone(player)) {
            return;
        }
        draw_live_body(actor, animationContext, player, context);
    }
    if (!holds_weapon(player) || draw_pack_weapon(player, look)) {
        return;
    }
    draw_cartridge_weapon(actor, player, look);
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
    if (G_HasFlag(player->record) && player->health != 0 &&
        ((uint32_t)player->fxFlags & 0x20u) == 0)
        Geometry_DrawResourceParts((void **)resource, look.flag, 1, &actor->lighting[g_lightingBufferIndex], actor->renderPass, 0,
                                   flag_parts, 0);
    Geometry_LiftSet(0.0f);
    R_ModelShooter(0);
}

/* 802192C0_3.CPP */
void Playerai_InitializeMovementAndAim(void *playerObject) {
    SharedPlayer *player = playerObject;
    f32 zero;
    f32 tail_value;
    s32 type;
    Playerai_ResetMotionState(player, g_playerInitialMotionScale);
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

/* Whether an effect of a weapon's animation belongs to its second mode. */
static bool effect_of_second_mode(s32 effect) {
    static const s16 effects[] = {1081, 1220, 1074, 1251, 1049, 1235, 1061, 1226};
    for (size_t i = 0; i < sizeof effects / sizeof effects[0]; i++) {
        if (effects[i] == effect) {
            return true;
        }
    }
    return false;
}
#line 864
/* Whether pressing fire has the effect of a shot: an effect of the weapon's own fire classes, or a melee weapon. */
static bool Playerai_EffectFires(SharedPlayer *aimPlayer, const s16 *mode, s32 effect) {
    if (mode) {
        WeaponRecord *table = Weapon_Info(aimPlayer, aimPlayer->selectedWeapon);
        const bool ownClasses =
            use_hd_actor_weapon_models(!Player_IsHumanSeat(aimPlayer),g_gameSession.players->active.count) != 0;
        if (Playerai_ClassesContain(&table->classes, ownClasses, effect)) {
            return true;
        }
    }
    return aimPlayer->selectedWeapon == 0 || aimPlayer->selectedWeapon == 16;
}

/* Takes the rounds of one shot. A weapon of a temporary category is dropped with its last round. */
static void Playerai_SpendRounds(SharedPlayer *aimPlayer, const s16 *mode) {
    s16 *ammo = &aimPlayer->ammo[mode[0]];

    *ammo = (s16)(*ammo - (u16)mode[3]);
    if (*ammo < 0) {
        *ammo = 0;
    }
    if (*ammo != 0) {
        return;
    }
    const s32 weapon = aimPlayer->selectedWeapon;
    if (aimPlayer->slots[weapon].category == 3 || aimPlayer->slots[weapon].category == 7) {
        aimPlayer->slots[weapon].kind = 0;
        aimPlayer->slots[weapon].category = -1;
    }
}

/* The turns of the two-hand combination animations. Returns how long the running one plays, or null. */
static const f32 *Playerai_StepComboAnimation(SharedPlayer *aimPlayer) {
    static const s32 turns[][2] = {{24100, 24150}, {24101, 24150}, {24102, 24150}, {24105, 24153},
                                   {24106, 24154}, {24107, 24155}, {24108, 24156}, {24109, 24157}};

    for (size_t i = 0; i < sizeof turns / sizeof turns[0]; i++) {
        if (aimPlayer->animationId == turns[i][0]) {
            aimPlayer->animationId = turns[i][1];
            return nullptr;
        }
    }
    switch (aimPlayer->animationId) {
    case 24158:
        return &g_playerWeaponFire5E5EDuration;
    case 24154:
        return &g_playerWeaponFire5E5ADuration;
    case 24150:
    case 24153:
    case 24155:
    case 24156:
    case 24157:
        return &g_playerWeaponFireDefaultDuration;
    default:
        return nullptr;
    }
}

/* Moves the firing animation on. Returns how long the running one plays, or null when none is to be cut short. */
static const f32 *Playerai_StepFireAnimation(SharedPlayer *aimPlayer) {
    if (aimPlayer->slot == 17) {
        if (aimPlayer->animationId == 4100) {
            return &g_playerWeaponFire1004Duration;
        }
        if (aimPlayer->animationId == 4000) {
            return &g_playerWeaponFireFA0Duration;
        }
        aimPlayer->animationId = aimPlayer->weapon.behavior.state == 8 ? 4100 : 4000;
        return nullptr;
    }
    switch (aimPlayer->animationId) {
    case 1:
        aimPlayer->animationId = 4400;
        return nullptr;
    case 4400:
        return &g_playerWeaponFire1130Duration;
    case 2600:
        aimPlayer->animationId = 4405;
        return nullptr;
    case 4405:
        return &g_playerWeaponFire1135Duration;
    case 20:
        aimPlayer->animationId = 4420;
        return nullptr;
    case 4420:
        return &g_playerWeaponFire1144Duration;
    default:
        break;
    }
    if (aimPlayer->selectedWeapon == 0 && aimPlayer->weapon.behavior.state == 8) {
        aimPlayer->animationId = 24158;
        return nullptr;
    }
    return Playerai_StepComboAnimation(aimPlayer);
}

static void Playerai_SpawnFireParticles(SharedPlayer *aimPlayer, GameplayCamera *weapon, CQuatern aim, s32 effect) {
    CVector3 direction;

    if (weapon && weapon->bobSuppressed != 1) {
        direction = weapon->position;
    } else {
        Player_GetPlayerViewTranslation(aimPlayer, &direction.x);
    }
    const CVector3 position = aimPlayer->actor.position1;
    void *extra = 0;
    if (aimPlayer->icons == 2) {
        extra = ((void *)(aimPlayer->controllerOwner));
    }
    Particle_SpawnEffectGroup(&g_world.batchSlotPool, (LevelActor *)aimPlayer, (LevelActor *)aimPlayer, 0, extra, effect, position, aim,
                     direction, &aimPlayer->aimPoint, -1, ((u32)aimPlayer->actor.motionState & 0x1000u) ? 5 : 1);
}

/* Spends the rounds of a shot and keeps the fire animation of the player running. */
static void Playerai_TakeShot(SharedPlayer *aimPlayer, const s16 *mode) {
    if (aimPlayer->selectedWeapon != 0 && aimPlayer->selectedWeapon != 16) {
        Playerai_SpendRounds(aimPlayer, mode);
    }
    const f32 *duration = Playerai_StepFireAnimation(aimPlayer);
    if (duration != nullptr && *duration <= aimPlayer->actor.currentTrack.time) {
        aimPlayer->actor.currentTrack.time -= *duration;
    }
    aimPlayer->actor.currentTrack.blending = 0;
}

/* Takes one of the enabled shots of the held weapon, down to none. */
static void Playerai_UseEnabledShot(SharedPlayer *aimPlayer) {
    s32 shots = aimPlayer->weapon.behavior.fireEnabled - 1;
    if (shots < 0) {
        shots = 0;
    }
    aimPlayer->weapon.behavior.fireEnabled = shots;
}

/* Whether the shots of a weapon count in the record of a player. */
static bool Playerai_ShotCounts(s32 weaponId) {
    switch (weaponId) {
    case 9:
    case 20:
    case 21:
        return false;
    default:
        return true;
    }
}

void Playerai_DispatchWeaponFireEffect(SharedPlayer *aimPlayer, s32 effect) {
    GameplayCamera *weapon = ((GameplayCamera *)(aimPlayer->view));
    const s16 action = (s16)aimPlayer->actionState;

    if (aimPlayer->actionState < 2 || action == 16 || action == 17) {
        return;
    }
    /* The animations of the carrier name effects of its own weapon. */
    if (Weapon_Operations(aimPlayer, aimPlayer->selectedWeapon) != NULL) {
        return;
    }
    CQuatern aim = Gobjinst_BuildActorAimQuaternion(aimPlayer);
    const bool second = effect_of_second_mode(effect);
    if (second) {
        aimPlayer->weapon.behavior.fireMode = 2;
    }
    const s16 *mode = (const s16 *)Playerai_GetWeaponFireMode(aimPlayer, aimPlayer->selectedWeapon);
    if (second) {
        aimPlayer->weapon.behavior.fireMode = 1;
    }
    if (Playerai_EffectFires(aimPlayer, mode, effect)) {
        Fighter_Fired(aimPlayer, 1 + (int)second);
        if (weapon) {
            aim = aimPlayer->aimRotation;
        }
        Playerai_TakeShot(aimPlayer, mode);
    }
    Playerai_SpawnFireParticles(aimPlayer, weapon, aim, effect);
    if (effect == 1044 || effect == 1069) {
        Playerai_UseEnabledShot(aimPlayer);
    }
    if (Playerai_ShotCounts(aimPlayer->selectedWeapon)) {
        g_playerCountedShots[aimPlayer->playerIndex]++;
    }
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

/* Whether a player fights on the side of a Trials run: a person, the bot chosen for Player 2 or an ally. */
static bool plays_run(const SharedPlayer *actor) {
    return g_gameSettings.local == 1 && g_gameSettings.controllerMode == PARTNER_MODE_RUN && Player_IsTrialSide(actor);
}

/* A person holding a drawn Quickmatch rack, and a player of a run that brought a supply, spawns with one weapon pickup of each
 * ammunition class the rack draws on, held to the capacity of the character, and with none of the others. A trial of the
 * cartridge and a mission arm a seat their own way and leave the mark of an earlier match unread. */
static void supply_drawn_rack(SharedPlayer *actor) {
    const bool quickmatch = g_gameSettings.local == 1 && g_gameSettings.controllerMode == 0 && Player_IsHumanSeat(actor);
    if (!quickmatch && !plays_run(actor)) {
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

/* The weapon a player takes in hand: the one of the first place, as on the cartridge. The rack of a run may leave that place
 * empty, so its player takes the first weapon in the order of the columns of the chooser. */
static s32 weapon_in_hand(const SharedPlayer *actor) {
    static const u8 columns[] = {1, 2, 5, 6, 4};
    s32 weapon = Weapon_InPlace(actor, columns[0]);
    for (size_t i = 1; weapon < 0 && plays_run(actor) && i < sizeof columns; i++) {
        weapon = Weapon_InPlace(actor, columns[i]);
    }
    return weapon;
}

/* A player of a run fires the weapon in hand at once: each ammunition class it draws on holds one weapon pickup at least. */
static void supply_run_weapon(SharedPlayer *actor, s32 weapon) {
    enum { LAST_CARRIED = 15 };
    const bool carried = weapon > 0 && weapon <= LAST_CARRIED;
    if (!plays_run(actor) || actor->actor.definition == nullptr || !carried) {
        return;
    }
    const WeaponRecord *info = Weapon_Info(actor, weapon);
    const u32 classes = ammo_class_bit(info->classes.weaponClass) | ammo_class_bit(info->classes.alternateClass);
    for (s32 ammoClass = 0; ammoClass < AMMO_CLASS_COUNT; ammoClass++) {
        if ((classes & 1U << (u32)ammoClass) != 0) {
            const s32 capacity = Player_GetAmmoCapacity(actor, ammoClass);
            const s32 pickup = pickup_rounds(ammoClass);
            const s32 rounds = pickup < capacity ? pickup : capacity;
            if (actor->ammo[ammoClass] < rounds) {
                actor->ammo[ammoClass] = (s16)rounds;
            }
        }
    }
}

/* Resets a player record for a new round: clears the ammo and the 22 action slots, marks every action but the first
   unavailable when the match is local and the player has a definition and no bonus, calls the setup for the current mode,
   sets the starting ammo by whether the player has a definition (and by the drawn rack of a Quickmatch seat or the supply of a run), and chooses the starting weapon (fixed for states 17 and
   18, none for a bonus profile, the low half of the second loadout word of the definition when the player is a computer, else the first
   action marked 1) before loading the weapon's animation table and count. */
extern int Weapon_HoldPinned(void *player);
extern void Achieve_ApplyPlayerOptionOverrides(SharedPlayer *);
extern void Achieve_EnableLevelWeapons(SharedPlayer *);

/* A local match arms a player with a definition from its own lists alone. */
static void reset_match_slots(SharedPlayer *actor) {
    if (!G_IsMonkey(actor->record)) {
        for (s32 slot = 1; slot < 22; slot++) {
            actor->slots[slot].kind = 0;
            actor->slots[slot].category = -1;
        }
    }
    switch (g_gameSettings.controllerMode) {
    case 1:
        Achieve_ApplyProfileWeaponUnlocks(actor);
        break;
    case 4:
        Achieve_EnableLevelWeapons(actor);
        break;
    default:
        Achieve_ApplyPlayerOptionOverrides(actor);
        break;
    }
}

static void supply_start_ammo(SharedPlayer *actor) {
    if (((uintptr_t)(actor->actor.definition)) == 0) {
        actor->ammo[0] = 100;
        actor->ammo[1] = 100;
        actor->ammo[2] = 50;
        return;
    }
    actor->ammo[0] = 50;
    actor->ammo[1] = 0;
    actor->ammo[2] = 0;
    actor->ammo[3] = 0;
    supply_drawn_rack(actor);
}

/* The level data names a computer player's weapon. A name outside the weapon table starts with the first one. */
static s32 level_weapon(const SharedPlayer *actor) {
    const AiCharacterDefinition *definition = ((const AiCharacterDefinition *)(actor->actor.definition));
    if (definition == 0) {
        return 0;
    }
    const s32 named = (s32)(u16)definition->loadout[1] - 1219;
    if (named < 0 || named >= (s32)(sizeof actor->slots / sizeof actor->slots[0])) {
        return 0;
    }
    return named;
}

/* The weapon a round starts with. */
static s32 starting_weapon(SharedPlayer *actor) {
    const s32 built_in = Weapon_BuiltIn(actor->slot);
    if (built_in != WEAPON_NOT_BUILT_IN) {
        return built_in;
    }
    if (G_IsMonkey(actor->record)) {
        return 0;
    }
    if (!Player_IsTrialSide(actor)) {
        return level_weapon(actor);
    }
    const s32 carried = weapon_in_hand(actor);
    supply_run_weapon(actor, carried);
    return carried >= 0 ? carried : Weapon_Melee(actor);
}

static void take_weapon(SharedPlayer *actor, s32 weapon) {
    actor->requestedWeapon = (s16)weapon;
    actor->selectedWeapon = (s16)weapon;
    actor->queuedAction = (s16)weapon;
    actor->lastAction = (s16)weapon;
}

void Player_ResetPlayerWeapons(SharedPlayer *player) {
    SharedPlayer *actor = player;
    Shared_Game *game = &g_gameSettings;

    for (s32 i = 6; i >= 0; i--) {
        actor->ammo[i] = 0;
    }
    for (s32 i = 21; i >= 0; i--) {
        actor->slots[i].kind = 0;
    }
    /* A melee weapon of a pack took the place of the Warhammer in the life before. The record says again who has it. */
    actor->slots[WEAPON_MELEE_WARHAMMER].category = WEAPON_PLACE_MELEE;
    if (game->local == 1 && ((uintptr_t)(actor->actor.definition))!= 0) {
        reset_match_slots(actor);
    }
    supply_start_ammo(actor);
    PackArms_Arm(actor);
    take_weapon(actor, starting_weapon(actor));
    if (Weapon_HoldPinned(player)) {
        /* A runner match pinned this seat: it starts the round with that weapon in hand. */
        take_weapon(actor, actor->requestedWeapon);
    }
    if (game->local != 0) {
        Weapon_Bind(actor, &actor->weapon.behavior);
    }
}

extern void Player_ReleaseObjectHandles(void *);
extern void Scene_SetSelection(void *, s32, s32);
extern f32 Graphu64_GetPointDistance(void *, void *);
extern s32 Portal_FindNearestPointIndex(void *, void *);
extern void Control_SetProfileMode(void *, s32);
extern void Player_InitActorHudState(void *);
/** Puts a player's body and held weapon on a floor polygon and readies its view and HUD there. */
static void stand_player(SharedPlayer *player, const CVector3 *place, f32 yaw, void *floor) {
    player->weapon.position0 = *place;
    player->actor.position0 = *place;
    ((LevelActor *)player)->yaw = player->weapon.yaw = yaw;
    player->weapon.model = floor;
    player->actor.model = floor;
    Player_InitActorHudState(player);
}

/** What follows every placement: no smear to the new place, a body that starts fresh and the nearest nav point. */
static void placed_player(SharedPlayer *player) {
    R_InterpGlobalCutOwner((uint64_t)(uintptr_t)player);
    R_InterpGlobalCutOwner((uint64_t)(uintptr_t)&player->weapon);
    R_InterpGlobalCutOwner((uint64_t)(uintptr_t)player->view);
    Fighter_Placed(player);
    Player_EyeReset(player);
    ((AiController *)player->aiController)->current =
        Portal_FindNearestPointIndex(&g_navigationGraph, &player->actor.position0);
}

void Player_PlacePlayerAt(SharedPlayer *player, CVector3 *place, f32 yaw) {
    Player_ReleaseObjectHandles(player);
    Control_SetProfileMode((void *)player->controller, 0);
    stand_player(player, place, yaw, Scene_FindFloorPolygon(&g_world, place));
    placed_player(player);
}

/** Stands a player of a crowded match on a free place. */
static void return_to_crowd(SharedPlayer *player, const Shared_Placed *points, s32 count) {
    SpawnPlace place = G_SpawnReturn(player, points, count);
    stand_player(player, &place.at, points[place.start].heading, Scene_FindFloorPolygon(&g_world, &place.at));
}

/* The spawn point farthest from its nearest player, the last of a tie. The cartridge looks at the first 32. */
static s32 farthest_spawn(const Shared_Placed *points, s32 count) {
    s32 best = -1;
    f32 bestDistance = 0.0f;

    for (s32 i = 0; i < count && i < 32; i++) {
        f32 distance = k_spawnNearestPlayerInitialDistance;
        CVector3 at = points[i].pos;
        for (SharedPlayer *other = ((SharedPlayer *)(g_transientPlayerList)); other;
             other = ((SharedPlayer *)(other->next))) {
            const f32 d = Graphu64_GetPointDistance((void *)&at, &other->actor.position0);
            if (d < distance) {
                distance = d;
            }
        }
        if (bestDistance <= distance) {
            bestDistance = distance;
            best = i;
        }
    }
    return best;
}

/* Places a player of a multiplayer match. Returns false when the level has no point for it. */
static bool place_in_match(SharedPlayer *player, s32 model) {
    Shared_Placed points[SPAWN_STARTS_MOST];
    const s32 count = Scene_FindPlacedObjectsByKey(&g_world, -1, model, points, SPAWN_STARTS_MOST);

    if (count <= 0) {
        return false;
    }
    if (G_SpawnCrowded(count)) {
        return_to_crowd(player, points, count);
        return true;
    }
    const s32 best = farthest_spawn(points, count);
    if (best == -1) {
        return false;
    }
    stand_player(player, &points[best].pos, points[best].heading, Scene_FindFloorPolygon(&g_world, &points[best].pos));
    return true;
}

/* Places the single player at the level's point. Returns false when the level of the point is not loaded. */
static bool place_alone(SharedPlayer *player, s32 model) {
    Shared_Placed single;

    if (Scene_FindPlacedObjectsByKey(&g_world, -1, model, &single, 1) == 0 || single.kind != g_world.level) {
        return false;
    }
    stand_player(player, &single.pos, single.heading, Scene_GetModelSectionTwoRecord(&g_world, single.pad12));
    return true;
}

/* Places the player at the matching level spawn. A crowded match takes a free place (PORT/SPAWN_CROWD.H). Any other
 * multiplayer match chooses the last point tied for the greatest distance to its nearest player. Fall back when no
 * point is available, then update the controller's current cell. */
void Player_PlacePlayerAtSpawnPoint(SharedPlayer *player, s32 model, s32 scale, s32 reset) {
    (void)reset;
    Player_ReleaseObjectHandles(player);
    Control_SetProfileMode(((void *)(((SharedPlayer *)player)->controller)), 0);
    const bool placed = g_gameSettings.local ? place_in_match(player, model) : place_alone(player, model);
    if (!placed) {
        Scene_SetSelection(&g_world, model, scale);
    }
    placed_player(player);
}

/* 800C73E8.CPP */
/* ROM-grounded data: src/g_PlayeraiInitializeMovementAndAimConstantWordsUsRev1_Playerai.c */
const float g_PlayeraiInitializeMovementAndAimConstantWordsUsRev1[2] = {
    1.0f, 1.0f,
};

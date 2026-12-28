#ifndef COMMON_CALLBACK_TYPES_H
#define COMMON_CALLBACK_TYPES_H
#include <stdint.h>
/* The one signature of each callback family the game dispatches through a table or a record field. A handler takes every
 * parameter of its family, also the ones it has no use for, so each call matches the function it reaches. */
struct ActorRenderSettings;
struct CDamageInfo_t;
struct CItemInfo_t;
struct Dest;
struct GameplayCamera;
struct GameSession;
struct LevelActor;
struct MenuBuildEntry;
struct MenuBuildState;
struct MessageList;
struct ResourceLoadRequest;
struct SharedPlayer;
struct Shared_PoseContext;
struct Trigger;

/* An actor kind's setup and start, a state's enter and update, the transform builder and the weapon spin update. */
typedef void ActorStateCallback(struct LevelActor *actor, struct Dest *behavior);
/* Picks the animation a state starts with. */
typedef int ActorAnimationCallback(struct LevelActor *actor, struct Dest *behavior);
typedef void ActorDrawCallback(struct LevelActor *actor, struct Dest *behavior, struct ActorRenderSettings *settings);
typedef void ActorHitCallback(struct LevelActor *actor, struct Dest *behavior, struct CDamageInfo_t *damage);
/* The contact is the collision response the actor moved with, or the particle that hit it. */
typedef void ActorContactCallback(struct LevelActor *actor, struct Dest *behavior, void *contact);
/* Turns one bone matrix while the pose of an actor is built. */
typedef void ActorPoseCallback(float (*matrix)[4], struct Shared_PoseContext *event);
/* The two effects of a trigger: on an actor of the running level, and on one of another level. */
typedef void ActorTriggerCallback(struct LevelActor *actor, struct Dest *behavior, struct Trigger *trigger);
typedef void LevelTriggerCallback(struct Trigger *trigger);
typedef void PlayerStateCallback(struct SharedPlayer *player, struct LevelActor *body);
/* Runs a player state for one frame. The step is the player's own, slowed, hastened or stunned. */
typedef void PlayerStateUpdate(struct SharedPlayer *player, struct LevelActor *body, float frameStep);
typedef void PlayerBehaviorCallback(struct SharedPlayer *player);
typedef void SessionCallback(struct GameSession *session);
typedef void CameraModeCallback(struct GameplayCamera *camera);
/* Decodes a loaded resource. The argument is the owner of the request, a record or a bank number. */
typedef void CacheDecodeCallback(uintptr_t argument, struct ResourceLoadRequest *request);
typedef int RecordCompareCallback(void *left, void *right);
typedef void RecordSwapCallback(void *left, void *right);
/* A menu calls these through its definition: setup, close and draw, and the check that asks an open menu to close. */
typedef void MenuListCallback(struct MenuBuildState *menu, struct MessageList *list);
typedef int MenuHoldCallback(struct MenuBuildState *menu, struct MessageList *list);
/* A menu calls these through each item. The draw takes the measured place of the entry and the bounds of the whole menu.
 * The confirm tells whether the menu closes. */
typedef void MenuEntryDrawCallback(struct MenuBuildEntry *entry, struct CItemInfo_t *placed, struct CItemInfo_t *bounds,
                                   struct MenuBuildState *menu);
typedef void MenuEntryUpdateCallback(struct MenuBuildEntry *entry, struct MenuBuildState *menu, struct MessageList *list);
typedef int MenuEntryConfirmCallback(struct MenuBuildEntry *entry, struct MenuBuildState *menu, struct MessageList *list);

/* What an actor kind runs when its record is built and when the placed actor starts. */
struct ActorKindOperations {
    ActorStateCallback *initialize, *start;
};
struct ActorTriggerOperations {
    ActorTriggerCallback *actor;
    LevelTriggerCallback *level;
};
extern struct ActorKindOperations g_actorDefinitionTable;
extern struct ActorKindOperations *g_actorTypeOperations[];
extern struct ActorTriggerOperations *g_actorTriggerDispatchTables[];
#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef LEVEL_OBJECTS_SUPPORT_H
#define LEVEL_OBJECTS_SUPPORT_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* The game headers build on TYPES.H, so it stays in its own block ahead of them. */
#include "TYPES.H"

#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LEVEL_PLACEMENT.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

enum { MAX_PLAYERS = 8, MAX_PLACED = 80, LOG_LIMIT = 64 };

/* The game units under test. */
extern void Player_PlacePlayerAtSpawnPoint(SharedPlayer *player, s32 model, s32 scale, s32 reset);
extern void Player_PlacePlayerAt(SharedPlayer *player, CVector3 *place, f32 yaw);
extern void Player_PlacePlayerForRound(SharedPlayer *player);
extern void Player_ResetRespawnedPlayer(SharedPlayer *player);
extern s32 Scene_FindPlacedObjectsByKey(void *world, s32 kind, s32 key, Shared_Placed *out,
                                        s32 max);
extern s32 Scene_FindNearestPlacedObject(Shared_World *world, f32 *position, s32 kind,
                                         Shared_Placed *out);
extern void Scene_SetSelection(void *storage, int selection, int mode);
extern void Scene_ResetSelectionState(char *state);
extern void Scene_UpdateSelectionTransition(Shared_World *scene);
extern void Scene_UpdateMovementTriggers(Shared_World *world, LevelActor *actor, CVector3 *before,
                                         CVector3 *after);
extern void Statinst_InitPlacedProp(PlacedProp *prop, PlacedPropRecord *record, s32 owner,
                                    char *segments);
extern void Statinst_InitializePlacedProp(PlacedProp *prop, PackedPlacedPropDefinition *record,
                                          s32 owner, char *segments, f32 spacing);
extern s32 Statinst_UpdateDistanceFade(void *prop, void *camera);
extern void Statinst_DispatchAttachmentEvents(void *object, s32 all);
extern void Com_RngReseed(uint64_t seed);

/* What the wrapped calls saw since the last World_Reset. */
typedef struct Recorder {
    int released, hudStarted, sounds, lastSound, cameraRefreshes, trackKey;
    int loads, loadLevel, loadAllow;
    int states;
    int stateTrigger[LOG_LIMIT], stateMode[LOG_LIMIT];
    int effects;
    int effectType[LOG_LIMIT];
    f32 effectX[LOG_LIMIT];
    int requests, unlocks;
    int healthInits, weaponResets, navResets;
} Recorder;

extern Recorder g_recorder;
extern SharedPlayer g_players[MAX_PLAYERS];
extern Shared_PlayerSettingsRecord g_records[MAX_PLAYERS];
extern AiController g_controllers[MAX_PLAYERS];
extern LevelActor *g_triggerActors;
extern PropGeometry g_geometry;
extern void *g_attachmentTable;
extern void *g_attachmentModel;

/* Clears the world, the settings, the players and the recorder. */
void World_Reset(void);
/* Links players 0 to count-1 into the list of living players, all at the origin. */
void World_SetPlayers(int count);
/* Installs a level's placed objects. The keys must be sorted. */
void World_SetPlaced(const s32 *keys, const Shared_Placed *objects, int count);
/* A placed object on the ground plane. */
#define PLACED(x_, z_, heading_, kind_)                                                            \
    ((Shared_Placed){.pos = {(x_), 0.0f, (z_)}, .heading = (heading_), .kind = (kind_)})
extern float g_frameElapsedTime;
/* The floor the wrapped collision returns for a position. */
void *Floor_Of(const CVector3 *position);

uint64_t Digest_Bytes(uint64_t digest, const void *data, size_t size);
#define DIGEST(digest, value) ((digest) = Digest_Bytes((digest), &(value), sizeof(value)))

void Test_Spawn(void);
void Test_Warp(void);
void Test_Objects(void);
void Test_Determinism(void);

#endif

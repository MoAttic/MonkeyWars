#include "PORT/STORAGE_VIEW.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GROUP.H"
#include "CAMERA/COLLISION_SWEEP_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/WORLD.H"
#include "COMMON/ENTRYRECAT8V4.H"
#include "TYPES.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "CAMERA/CCINEMA_UPDATESEQUENCE.H"
#include "MENU/TRACK_LOADTRACKSEQUENCE.H"
#include "MENU/MENU_PROCESSTRACKITEMEVENTS.H"
extern void Cache_ReleaseResource(void *cache, void *resource);

/* Starts the round once: unless already started, optionally resets the lead player (Playerai_ResetControllerMotion and its
 * three counters) and the player group, then when a new target id is pending selects it through
 * Scene_FindNearestPlacedObject_CcinemaUpdatesequence and Scene_LoadLevelResources, records the start time from Track_HasNoTrackRequestItems, marks the round started with
 * no pending target and copies the viewport rectangle into the active camera as floats. */













extern GUEST_PTR_FIELD(void *) g_transientPlayerList;
#define g_transientPlayerList STORAGE_VIEW(g_transientPlayerList, Group)

#if __SIZEOF_POINTER__ > 4
extern struct { N64cGuestPtr camera; } g_gameplayCameraList;
#else
#line 35
extern GUEST_PTR_FIELD(void *) g_gameplayCameraList;
#define g_gameplayCameraList STORAGE_VIEW(g_gameplayCameraList, struct { struct GameplayCamera *camera; })
#endif
#line 36

extern char g_controllerRumblePool;

#undef g_activeLinkSequenceId
extern unsigned char g_activeLinkSequenceId[];
#define g_activeLinkSequenceId STORAGE_VIEW(g_activeLinkSequenceId, struct MemoryUsageStats)

extern struct MemoryUsageStats g_activeSequenceTargetFound;

extern char g_nearestPlacedObjectResult;

#undef g_activeActorKind
extern unsigned char g_activeActorKind[];
#define g_activeActorKind STORAGE_VIEW(g_activeActorKind, struct MemoryUsageStats)

extern void Playerai_ResetControllerMotion(void *);

extern void Gsky_ActivateAllMessagePools(s32 messageOwner);

extern void Rumble_FreeAllPoolNodes(void *);

extern s32 Scene_FindNearestPlacedObject(void *, Vec3Words *, s32, void *);

extern void Scene_LoadLevelResources(void *, s32, s32);

extern s32 Track_HasNoTrackRequestItems(void);


extern u32 Cinema_GetPlaybackPauseState(void);

extern float g_frameElapsedTime;

/* Advances the current audio cue once per new frame: when CCinema_ProcessPendingTrack has no resource to release, the
 * cue's position steps by the frame time (as Cinema_AdvanceSequenceTime, stopping the round via CCinema_EnterSequenceScene past its
 * threshold and looping or holding at its length) and Menu_ProcessTrackItemEvents runs; a fading cue loses twice the
 * frame's fade step and, once below -0.5, stops fading and, if playing, runs its start and stop callbacks
 * (Cinema_InitializeSequenceOnce, Cinema_CloseSequenceOnce) and releases its sound; otherwise a playing, unpaused, non-looping cue with
 * no pending game event fires its cue callback past its cue point and, past its length, releases its sound
 * and fires its end callback; a still-playing cue then refreshes channel 10 through Cache_SetResourceActivityState. */
typedef void (*FuncPtr)(void);

extern s32 g_gameFrameCounter;

extern GameState g_gameStateBlock;

extern void Cinema_CloseSequenceOnce(void);


extern void Cache_SetResourceActivityState(unsigned int);

void CCinema_EnterSequenceScene(void) {
    Vec3Words origin;
    struct GameplayCamera *camera;
    Player *player;
    Group *group;
    s32 target;
    s32 found;
    Shared_World *table;

#if __SIZEOF_POINTER__ > 4
    target = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->targetD8;
#else
#line 91
    target = g_cinemaSequenceState->targetD8;
#endif
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->sequenceStarted != 0) {
#else
#line 92
    if (g_cinemaSequenceState->sequenceStarted != 0) {
#endif
        return;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->pending != 0) {
#else
#line 95
    if (g_cinemaSequenceState->pending != 0) {
#endif
        group = &g_transientPlayerList;
#if __SIZEOF_POINTER__ > 4
        player = GUEST_GET(group->lead, Player *);
#else
#line 97
        player = group->lead;
#endif
#line 98
        if (player != 0) {
            Playerai_ResetControllerMotion(player);
            player->weaponSpinStep = 0.0f;
            player->weaponSpin = 0.0f;
            player->weaponReset = 0;
        }
#if __SIZEOF_POINTER__ > 4
        Gsky_ActivateAllMessagePools(GUEST_WORD(s32, group->members));
#else
#line 104
        Gsky_ActivateAllMessagePools(GUEST_WORD(int, group->members));
#endif
#line 105
        Rumble_FreeAllPoolNodes(&g_controllerRumblePool);
    }
    if (target != -1) {
        table = &g_world;
        if (g_activeLinkSequenceId.value != target) {
            origin.w[0] = 0;
            origin.w[1] = 0;
            origin.w[2] = 0;
            found = Scene_FindNearestPlacedObject(table, &origin, target, &g_nearestPlacedObjectResult);
            g_activeActorKind.value = found;
            g_activeSequenceTargetFound.value = found != 0;
            Scene_LoadLevelResources(table, target, found != 0);
        }
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->noPendingTrackRequests = Track_HasNoTrackRequestItems();
#else
#line 119
    g_cinemaSequenceState->noPendingTrackRequests = Track_HasNoTrackRequestItems();
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->sequenceAdvanceRequested = 1;
#else
#line 120
    g_cinemaSequenceState->sequenceAdvanceRequested = 1;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->targetD8 = -1;
#else
#line 121
    g_cinemaSequenceState->targetD8 = -1;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->sequenceStarted = 1;
#else
#line 122
    g_cinemaSequenceState->sequenceStarted = 1;
#endif
#if __SIZEOF_POINTER__ > 4
    camera = GUEST_GET(g_gameplayCameraList.camera, struct GameplayCamera *);
#else
#line 123
    camera = g_gameplayCameraList.camera;
#endif
#line 124
    if (camera != 0) {
#if __SIZEOF_POINTER__ > 4
        camera->viewWidth = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->loopBounds[1];
#else
#line 125
        camera->viewWidth = g_cinemaSequenceState->loopBounds[1];
#endif
#if __SIZEOF_POINTER__ > 4
        camera->viewHeight = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->loopBounds[2];
#else
#line 126
        camera->viewHeight = g_cinemaSequenceState->loopBounds[2];
#endif
#if __SIZEOF_POINTER__ > 4
        camera->viewLeft = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->loopBounds[3];
#else
#line 127
        camera->viewLeft = g_cinemaSequenceState->loopBounds[3];
#endif
#if __SIZEOF_POINTER__ > 4
        camera->viewTop = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->loopBounds[4];
#else
#line 128
        camera->viewTop = g_cinemaSequenceState->loopBounds[4];
#endif
    }
}

s32 CCinema_ProcessPendingTrack(void) {
    s32 none;
    f32 value;
    f32 limit;
    Shared_MenuContext *record;

    none = -1;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->resourceDC == none) {
#else
#line 139
    if (g_cinemaSequenceState->resourceDC == none) {
#endif
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    Track_LoadTrackSequence(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->resourceDC);
#else
#line 142
    Track_LoadTrackSequence(g_cinemaSequenceState->resourceDC);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->resourceDC = none;
#else
#line 143
    g_cinemaSequenceState->resourceDC = none;
#endif
    if (Cinema_IsSequenceActive() != 0) {
        if (Cinema_GetPlaybackPauseState() != 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time20 = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time;
#else
#line 146
            g_cinemaSequenceState->time20 = g_cinemaSequenceState->time;
#endif
        } else {
#if __SIZEOF_POINTER__ > 4
            record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
#else
#line 148
            record = g_cinemaSequenceState;
#endif
            record->time20 = *(volatile f32 *)&record->time;
            record->time += g_frameElapsedTime * g_cinemaSequenceTimeScale;
            if (record->start <= record->time) {
                CCinema_EnterSequenceScene();
            }
#if __SIZEOF_POINTER__ > 4
            value = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time;
#else
#line 154
            value = g_cinemaSequenceState->time;
#endif
#if __SIZEOF_POINTER__ > 4
            limit = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->clipEnd;
#else
#line 155
            limit = g_cinemaSequenceState->clipEnd;
#endif
            if (limit <= value) {
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->loopBounds[0] == 1) {
#else
#line 157
                if (g_cinemaSequenceState->loopBounds[0] == 1) {
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time = value - limit;
#else
#line 158
                    g_cinemaSequenceState->time = value - limit;
#endif
                } else {
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time = limit;
#else
#line 160
                    g_cinemaSequenceState->time = limit;
#endif
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->sequenceEndRequested != 0) {
#else
#line 161
                    if (g_cinemaSequenceState->sequenceEndRequested != 0) {
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->state3C = 1;
#else
#line 162
                        g_cinemaSequenceState->state3C = 1;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->sequenceEndRequested = 0;
#else
#line 163
                        g_cinemaSequenceState->sequenceEndRequested = 0;
#endif
                    }
                }
            }
        }
    }
    Menu_ProcessTrackItemEvents();
    return 1;
}

void CCinema_UpdateSequence(void) {
    Shared_MenuContext *record;
    f32 value;
    f32 limit;

    if (g_cinemaLastUpdatedFrame == g_gameFrameCounter) {
        return;
    }
    g_cinemaLastUpdatedFrame = g_gameFrameCounter;
    if (CCinema_ProcessPendingTrack() == 0) {
        if (Cinema_IsSequenceActive() != 0) {
            if (Cinema_GetPlaybackPauseState() != 0) {
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time20 = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time;
#else
#line 185
                g_cinemaSequenceState->time20 = g_cinemaSequenceState->time;
#endif
            } else {
#if __SIZEOF_POINTER__ > 4
                record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
#else
#line 187
                record = g_cinemaSequenceState;
#endif
                record->time20 = *(volatile f32 *)&record->time;
                record->time += g_frameElapsedTime * 0.06666667f;
                if (record->start <= record->time) {
                    CCinema_EnterSequenceScene();
                }
#if __SIZEOF_POINTER__ > 4
                value = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time;
#else
#line 193
                value = g_cinemaSequenceState->time;
#endif
#if __SIZEOF_POINTER__ > 4
                limit = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->clipEnd;
#else
#line 194
                limit = g_cinemaSequenceState->clipEnd;
#endif
                if (limit <= value) {
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->loopBounds[0] == 1) {
#else
#line 196
                    if (g_cinemaSequenceState->loopBounds[0] == 1) {
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time = value - limit;
#else
#line 197
                        g_cinemaSequenceState->time = value - limit;
#endif
                    } else {
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time = limit;
#else
#line 199
                        g_cinemaSequenceState->time = limit;
#endif
#if __SIZEOF_POINTER__ > 4
                        if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->sequenceEndRequested != 0) {
#else
#line 200
                        if (g_cinemaSequenceState->sequenceEndRequested != 0) {
#endif
#if __SIZEOF_POINTER__ > 4
                            GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->state3C = 1;
#else
#line 201
                            g_cinemaSequenceState->state3C = 1;
#endif
#if __SIZEOF_POINTER__ > 4
                            GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->sequenceEndRequested = 0;
#else
#line 202
                            g_cinemaSequenceState->sequenceEndRequested = 0;
#endif
                        }
                    }
                }
            }
        }
        Menu_ProcessTrackItemEvents();
    }
    CCinema_ProcessPendingTrack();
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->fadeRequested != 0 && (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->fade -= 2.0f * (g_frameElapsedTime * 0.06666667f)) < -0.5f) {
#else
#line 211
    if (g_cinemaSequenceState->fadeRequested != 0 && (g_cinemaSequenceState->fade -= 2.0f * (g_frameElapsedTime * 0.06666667f)) < -0.5f) {
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->fadeRequested = 0;
#else
#line 212
        g_cinemaSequenceState->fadeRequested = 0;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->fade = 0.0f;
#else
#line 213
        g_cinemaSequenceState->fade = 0.0f;
#endif
        if (Cinema_IsSequenceActive() != 0) {
            Cinema_InitializeSequenceOnce(1);
            Cinema_CloseSequenceOnce();
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->owner)!= 0) {
#else
#line 217
            if (g_cinemaSequenceState->owner != 0) {
#endif
#line 218
#if __SIZEOF_POINTER__ > 4
                Cache_ReleaseResource(0, GUEST_GET(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->owner, void *));
#else
#line 218
                Cache_ReleaseResource(0, g_cinemaSequenceState->owner);
#endif
#line 219
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->owner, 0);
#else
#line 220
            g_cinemaSequenceState->owner = 0;
#endif
#line 221
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->resource, 0);
#else
#line 221
            g_cinemaSequenceState->resource = 0;
#endif
#line 222
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->active = 0;
#else
#line 222
            g_cinemaSequenceState->active = 0;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->state3C = 0;
#else
#line 223
            g_cinemaSequenceState->state3C = 0;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->fadeRequested = 0;
#else
#line 224
            g_cinemaSequenceState->fadeRequested = 0;
#endif
        }
        return;
    }
    CCinema_ProcessPendingTrack();
    if (Cinema_IsSequenceActive() != 0 && Cinema_GetPlaybackPauseState() == 0 && g_gameStateBlock.busy == 0 && g_gameStateBlock.paused == 0 &&
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->loopBounds[0] == 0) {
#else
#line 230
        g_cinemaSequenceState->loopBounds[0] == 0) {
#endif
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time >= GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->end && GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->initialized44 == 0) {
#else
#line 231
        if (g_cinemaSequenceState->time >= g_cinemaSequenceState->end && g_cinemaSequenceState->initialized44 == 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            FuncPtr cue = GUEST_GET_CB(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->callback10, FuncPtr);
#else
#line 232
            FuncPtr cue = g_cinemaSequenceState->callback10;
#endif
#line 233

            if (cue != 0) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET_WORD(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->callback10, 0);
#else
#line 235
                g_cinemaSequenceState->callback10 = 0;
#endif
#line 236
                cue();
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->initialized44 = 1;
#else
#line 238
            g_cinemaSequenceState->initialized44 = 1;
#endif
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time >= GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->clipEnd && GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->closed == 0) {
#else
#line 240
        if (g_cinemaSequenceState->time >= g_cinemaSequenceState->clipEnd && g_cinemaSequenceState->closed == 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->owner)!= 0) {
#else
#line 241
            if (g_cinemaSequenceState->owner != 0) {
#endif
#line 242
#if __SIZEOF_POINTER__ > 4
                Cache_ReleaseResource(0, GUEST_GET(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->owner, void *));
#else
#line 242
                Cache_ReleaseResource(0, g_cinemaSequenceState->owner);
#endif
#line 243
            }
            {
#if __SIZEOF_POINTER__ > 4
                FuncPtr end = GUEST_GET_CB(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->onClose, FuncPtr);
#else
#line 245
                FuncPtr end = g_cinemaSequenceState->onClose;
#endif
#line 246

#if __SIZEOF_POINTER__ > 4
                GUEST_SET_WORD(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->owner, 0);
#else
#line 247
                g_cinemaSequenceState->owner = 0;
#endif
#line 248
#if __SIZEOF_POINTER__ > 4
                GUEST_SET_WORD(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->resource, 0);
#else
#line 248
                g_cinemaSequenceState->resource = 0;
#endif
#line 249
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->active = 0;
#else
#line 249
                g_cinemaSequenceState->active = 0;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->state3C = 0;
#else
#line 250
                g_cinemaSequenceState->state3C = 0;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->fadeRequested = 0;
#else
#line 251
                g_cinemaSequenceState->fadeRequested = 0;
#endif
                if (end != 0) {
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET_WORD(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->onClose, 0);
#else
#line 253
                    g_cinemaSequenceState->onClose = 0;
#endif
#line 254
                    end();
                }
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->closed = 1;
#else
#line 257
            g_cinemaSequenceState->closed = 1;
#endif
        }
    }
    CCinema_ProcessPendingTrack();
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->active != 0) {
#else
#line 261
    if (g_cinemaSequenceState->active != 0) {
#endif
        Cache_SetResourceActivityState(10);
    }
}

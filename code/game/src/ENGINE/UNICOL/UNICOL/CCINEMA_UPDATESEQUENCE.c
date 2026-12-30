#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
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
#include "PORT/SHOWCASE.H"
extern void Cache_ReleaseResource(void *cache, void *resource);

/* Starts the round once: unless already started, optionally resets the lead player (Playerai_ResetControllerMotion and its
 * three counters) and the player group, then when a new target id is pending selects it through
 * Scene_FindNearestPlacedObject_CcinemaUpdatesequence and Scene_LoadLevelResources, records the start time from Track_HasNoTrackRequestItems, marks the round started with
 * no pending target and copies the viewport rectangle into the active camera as floats. */













#include "COMMON/GAME_SESSION.H"
#line 36



extern struct MemoryUsageStats g_activeSequenceTargetFound;

extern char g_nearestPlacedObjectResult;


extern void Playerai_ResetControllerMotion(void *);

extern void Gsky_ActivateAllMessagePools(struct ScreenMessageOwner *owner);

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
    SharedPlayer *player;
    s32 target;
    s32 found;
    Shared_World *table;

    target = ((Shared_MenuContext *)(g_cinemaSequenceState))->targetD8;
    if (((Shared_MenuContext *)(g_cinemaSequenceState))->sequenceStarted != 0) {
        return;
    }
    if (((Shared_MenuContext *)(g_cinemaSequenceState))->pending != 0) {
        player = g_gameSession.menu->m_ActiveList.head;
#line 98
        if (player != 0) {
            Playerai_ResetControllerMotion(player);
            player->weapon.behavior.pitch = 0.0f;
            player->weapon.behavior.charge = 0.0f;
            player->weapon.behavior.fireCounter = 0;
        }
        Gsky_ActivateAllMessagePools(g_gameSession.players);
#line 105
        Rumble_FreeAllPoolNodes(&g_controllerRumblePool);
    }
    if (target != -1) {
        table = &g_world;
        if (g_world.level != target) {
            origin.w[0] = 0;
            origin.w[1] = 0;
            origin.w[2] = 0;
            found = Scene_FindNearestPlacedObject(table, &origin, target, &g_nearestPlacedObjectResult);
            g_world.selectionValues[0] = found;
            g_activeSequenceTargetFound.value = found != 0;
            Scene_LoadLevelResources(table, target, found != 0);
        }
    }
    ((Shared_MenuContext *)(g_cinemaSequenceState))->noPendingTrackRequests = (u32)Track_HasNoTrackRequestItems();
    ((Shared_MenuContext *)(g_cinemaSequenceState))->sequenceAdvanceRequested = 1;
    ((Shared_MenuContext *)(g_cinemaSequenceState))->targetD8 = -1;
    ((Shared_MenuContext *)(g_cinemaSequenceState))->sequenceStarted = 1;
    camera = ((struct GameplayCamera *)(g_gameSession.players->active.head));
#line 124
    if (camera != 0) {
        camera->viewWidth = (f32)((Shared_MenuContext *)(g_cinemaSequenceState))->loopBounds[1];
        camera->viewHeight = (f32)((Shared_MenuContext *)(g_cinemaSequenceState))->loopBounds[2];
        camera->viewLeft = (f32)((Shared_MenuContext *)(g_cinemaSequenceState))->loopBounds[3];
        camera->viewTop = (f32)((Shared_MenuContext *)(g_cinemaSequenceState))->loopBounds[4];
    }
}

s32 CCinema_ProcessPendingTrack(void) {
    s32 none;
    f32 value;
    f32 limit;
    Shared_MenuContext *record;

    none = -1;
    if (((Shared_MenuContext *)(g_cinemaSequenceState))->resourceDC == none) {
        return 0;
    }
    Track_LoadTrackSequence(((Shared_MenuContext *)(g_cinemaSequenceState))->resourceDC);
    ((Shared_MenuContext *)(g_cinemaSequenceState))->resourceDC = none;
    if (Cinema_IsSequenceActive() != 0) {
        if (Cinema_GetPlaybackPauseState() != 0) {
            ((Shared_MenuContext *)(g_cinemaSequenceState))->time20 = ((Shared_MenuContext *)(g_cinemaSequenceState))->time;
        } else {
            record = ((Shared_MenuContext *)(g_cinemaSequenceState));
            record->time20 = *(volatile f32 *)&record->time;
            record->time += g_frameElapsedTime * g_cinemaSequenceTimeScale;
            if (record->start <= record->time) {
                CCinema_EnterSequenceScene();
            }
            value = ((Shared_MenuContext *)(g_cinemaSequenceState))->time;
            limit = ((Shared_MenuContext *)(g_cinemaSequenceState))->clipEnd;
            if (limit <= value) {
                if (((Shared_MenuContext *)(g_cinemaSequenceState))->loopBounds[0] == 1) {
                    ((Shared_MenuContext *)(g_cinemaSequenceState))->time = value - limit;
                } else {
                    ((Shared_MenuContext *)(g_cinemaSequenceState))->time = limit;
                    if (((Shared_MenuContext *)(g_cinemaSequenceState))->sequenceEndRequested != 0) {
                        ((Shared_MenuContext *)(g_cinemaSequenceState))->state3C = 1;
                        ((Shared_MenuContext *)(g_cinemaSequenceState))->sequenceEndRequested = 0;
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
                ((Shared_MenuContext *)(g_cinemaSequenceState))->time20 = ((Shared_MenuContext *)(g_cinemaSequenceState))->time;
            } else {
                record = ((Shared_MenuContext *)(g_cinemaSequenceState));
                record->time20 = *(volatile f32 *)&record->time;
                if (G_ShowcaseIntroLoop()) {
                    record->time = G_ShowcaseIntroTime(record->time, g_frameElapsedTime * 0.06666667f, record->start,
                                                       record->end < record->clipEnd ? record->end : record->clipEnd);
                } else {
                    record->time += g_frameElapsedTime * 0.06666667f;
                }
                if (record->start <= record->time) {
                    CCinema_EnterSequenceScene();
                }
                value = ((Shared_MenuContext *)(g_cinemaSequenceState))->time;
                limit = ((Shared_MenuContext *)(g_cinemaSequenceState))->clipEnd;
                if (limit <= value) {
                    if (((Shared_MenuContext *)(g_cinemaSequenceState))->loopBounds[0] == 1) {
                        ((Shared_MenuContext *)(g_cinemaSequenceState))->time = value - limit;
                    } else {
                        ((Shared_MenuContext *)(g_cinemaSequenceState))->time = limit;
                        if (((Shared_MenuContext *)(g_cinemaSequenceState))->sequenceEndRequested != 0) {
                            ((Shared_MenuContext *)(g_cinemaSequenceState))->state3C = 1;
                            ((Shared_MenuContext *)(g_cinemaSequenceState))->sequenceEndRequested = 0;
                        }
                    }
                }
            }
        }
        Menu_ProcessTrackItemEvents();
    }
    CCinema_ProcessPendingTrack();
    s32 faded = 0;
    if (((Shared_MenuContext *)(g_cinemaSequenceState))->fadeRequested != 0) {
        ((Shared_MenuContext *)(g_cinemaSequenceState))->fade -= 2.0f * (g_frameElapsedTime * 0.06666667f);
        faded = ((Shared_MenuContext *)(g_cinemaSequenceState))->fade < -0.5f;
    }
    if (faded) {
        ((Shared_MenuContext *)(g_cinemaSequenceState))->fadeRequested = 0;
        ((Shared_MenuContext *)(g_cinemaSequenceState))->fade = 0.0f;
        if (Cinema_IsSequenceActive() != 0) {
            Cinema_InitializeSequenceOnce(1);
            Cinema_CloseSequenceOnce();
            if (((uintptr_t)(((Shared_MenuContext *)(g_cinemaSequenceState))->owner))!= 0) {
#line 218
                Cache_ReleaseResource(0, ((void *)(((Shared_MenuContext *)(g_cinemaSequenceState))->owner)));
#line 219
            }
            ((((Shared_MenuContext *)(g_cinemaSequenceState))->owner) = (void *)(0));
#line 221
            ((((Shared_MenuContext *)(g_cinemaSequenceState))->resource) = (void *)(0));
#line 222
            ((Shared_MenuContext *)(g_cinemaSequenceState))->active = 0;
            ((Shared_MenuContext *)(g_cinemaSequenceState))->state3C = 0;
            ((Shared_MenuContext *)(g_cinemaSequenceState))->fadeRequested = 0;
        }
        return;
    }
    CCinema_ProcessPendingTrack();
    if (Cinema_IsSequenceActive() != 0 && Cinema_GetPlaybackPauseState() == 0 && g_gameStateBlock.busy == 0 && g_gameStateBlock.paused == 0 &&
        ((Shared_MenuContext *)(g_cinemaSequenceState))->loopBounds[0] == 0) {
        if (((Shared_MenuContext *)(g_cinemaSequenceState))->time >= ((Shared_MenuContext *)(g_cinemaSequenceState))->end && ((Shared_MenuContext *)(g_cinemaSequenceState))->initialized44 == 0) {
            FuncPtr cue = ((FuncPtr)(((Shared_MenuContext *)(g_cinemaSequenceState))->callback10));
#line 233

            if (cue != 0) {
                ((((Shared_MenuContext *)(g_cinemaSequenceState))->callback10) = (void *)(0));
#line 236
                cue();
            }
            ((Shared_MenuContext *)(g_cinemaSequenceState))->initialized44 = 1;
        }
        if (((Shared_MenuContext *)(g_cinemaSequenceState))->time >= ((Shared_MenuContext *)(g_cinemaSequenceState))->clipEnd && ((Shared_MenuContext *)(g_cinemaSequenceState))->closed == 0) {
            if (((uintptr_t)(((Shared_MenuContext *)(g_cinemaSequenceState))->owner))!= 0) {
#line 242
                Cache_ReleaseResource(0, ((void *)(((Shared_MenuContext *)(g_cinemaSequenceState))->owner)));
#line 243
            }
            {
                FuncPtr end = ((FuncPtr)(((Shared_MenuContext *)(g_cinemaSequenceState))->onClose));
#line 246

                ((((Shared_MenuContext *)(g_cinemaSequenceState))->owner) = (void *)(0));
#line 248
                ((((Shared_MenuContext *)(g_cinemaSequenceState))->resource) = (void *)(0));
#line 249
                ((Shared_MenuContext *)(g_cinemaSequenceState))->active = 0;
                ((Shared_MenuContext *)(g_cinemaSequenceState))->state3C = 0;
                ((Shared_MenuContext *)(g_cinemaSequenceState))->fadeRequested = 0;
                if (end != 0) {
                    ((((Shared_MenuContext *)(g_cinemaSequenceState))->onClose) = (void *)(0));
#line 254
                    end();
                }
            }
            ((Shared_MenuContext *)(g_cinemaSequenceState))->closed = 1;
        }
    }
    CCinema_ProcessPendingTrack();
    if (((Shared_MenuContext *)(g_cinemaSequenceState))->active != 0) {
        Cache_SetResourceActivityState(10);
    }
}

#include <stdio.h>
#include "COMMON/GROUP.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "TYPES.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ACCESS_S8_10F.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "MENU/TRACK_UPDATETRACKCAMERA.H"
#include "COMMON/FUNCPTR.H"
#include "CAMERA/EXTERNS.H"
#include "COMMON/CACHE_RELEASERESOURCE.H"
#include "CINEMA/CINEMA.H"
#include "include_asm.h"
#include "CAMERA/CCINEMA_UPDATESEQUENCE.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/LEVEL_TOUR.H"
#include "PORT/SHOWCASE.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/GAME_SYSTEM_CALLS.H"
#include "ENGINE/CINEMA/CINEMA/CINEMA.H"

/* 80243A80_8.CPP */
/** Read the word at offset 0x38 from the globally selected record. */

/* Reports whether the globally selected record is active (its word at 0x38 is non-zero) and its
   value at 0x1C lies between the bounds at 0x30 and 0x34. */

void Cinema_EndSequence(void) {
    if (Cinema_IsSequenceActive() != 0) {
        void *owner;
        Shared_MenuContext *record;

        Cinema_InitializeSequenceOnce(1);
        Cinema_CloseSequenceOnce();
        owner = ((Shared_MenuContext *)(g_cinemaSequenceState))->owner;
        if (owner != NULL) {
            Cache_ReleaseResource(0, owner);
        }
        record = ((Shared_MenuContext *)(g_cinemaSequenceState));
        ((record->owner) = (void *)(0));
#line 37
        ((record->resource) = (void *)(0));
#line 38
        record->active = 0;
        record->state3C = 0;
        record->fadeRequested = 0;
    }
}

void Cinema_RequestSequenceFade(void) {
    /* A looped level flyover stays until g_introLoop is 0, whatever is pressed. */
    if (!G_ShowcaseIntroLoop() && Cinema_IsSequenceActive() != 0 && ((Shared_MenuContext *)(g_cinemaSequenceState))->fadeRequested == 0) {
        f32 requestedFade = k_cinemaFadeRequestValue_de;
        ((Shared_MenuContext *)(g_cinemaSequenceState))->fadeRequested = 1;
        ((Shared_MenuContext *)(g_cinemaSequenceState))->fade = requestedFade;
    }
}

int Cinema_HasSequenceResource(void) {
    return ((Shared_MenuContext *)(g_cinemaSequenceState))->resourceDC != -1;
}

int Cinema_IsSequenceActive(void) {
    Shared_MenuContext *record = ((Shared_MenuContext *)(g_cinemaSequenceState));
    return record->active;
}

int Cinema_IsSequenceInWindow(void) {
    Shared_MenuContext *record = ((Shared_MenuContext *)(g_cinemaSequenceState));
    float time;
    int inSequenceWindow = 0;

    if (record->active != 0) {
        time = record->time;
        if (record->start <= time && time <= record->end) {
            inSequenceWindow = 1;
        }
    }
    return inSequenceWindow;
}

s32 Cinema_HasSequenceEnded(void) {
    if (((Shared_MenuContext *)(g_cinemaSequenceState))->active != 0) {
        if (((Shared_MenuContext *)(g_cinemaSequenceState))->time > ((Shared_MenuContext *)(g_cinemaSequenceState))->end) {
            return 1;
        }
        return 0;
    }
    return 1;
}

/* 80243A80_9.CPP */
/* Calls Track_UpdateTrackCamera when the globally selected record's word at 0x38 is non-zero. */

/* Calls Track_DrawTrackOverlay when the globally selected record's word at 0x38 is non-zero. */

/** Clear the global word at VRAM 0x800E2838. */

/* Reports whether Cinema_IsSequenceInWindow accepts the globally selected record and bit 2 of its word at 0x74
   is set. */

/* Returns the globally selected record's word at 0xAC while its word at 0x38 is non-zero, and 0
   otherwise. */

/* Returns the globally selected record's word at 0xA8 while its word at 0x38 is non-zero, and 0
   otherwise. */

extern f32 Track_EvaluateTrackScalar(f32 time);

/** Clear the word at offset 0x100 in the active object. */


/* Returns the globally selected record's float at 0xA0 scaled by g_cinemaTrackScalarScale. */

/* Returns the state object's word at its measured value field. */

s32 Cinema_IsSequenceIdle(void) {
    s32 result;
    result = 0;
    if (Cinema_IsSequenceActive() == 0) {
        result = Cinema_HasSequenceResource() == 0;
    }
    return result;
}

/** Return the word at offset 0x3C of the current global object. */
unsigned int Cinema_GetPlaybackPauseState(void) {
    return (unsigned int)((Shared_MenuContext *)(g_cinemaSequenceState))->state3C;
}

void Cinema_UpdateSequenceTrack(void *camera) {
    Shared_MenuContext *record = ((Shared_MenuContext *)(g_cinemaSequenceState));
    if (record->active != 0) {
        Track_UpdateTrackCamera(camera);
    }
}

extern void CCinema_DrawMessages(void);

/**
 * Draws what lies over the view of an intro. A camera track brings its colour, its fade and the lines of the match. The tour
 * of a pack arena is no track, so the lines are drawn for it alone.
 * @param view The view.
 */
void Cinema_DrawSequenceOverlay(struct ScreenRectangle *view) {
    Shared_MenuContext *record = ((Shared_MenuContext *)(g_cinemaSequenceState));
    if (record->active != 0) {
        Track_DrawTrackOverlay((struct GameplayCamera *)view);
    } else if (G_LevelTourFlies(nullptr)) {
        CCinema_DrawMessages();
    }
}

/** Set the global word at VRAM 0x800E2838 to one. */
void Cinema_SetPlaybackFlag(void) {
    g_cinemaPlaybackFlag = 1;
}

void Cinema_ClearPlaybackFlag(void) {
    g_cinemaPlaybackFlag = 0;
}

/** Return the current global object word. */
unsigned int Cinema_GetPlaybackFlag(void) {
    return (unsigned int)g_cinemaPlaybackFlag;
}

void Cinema_ClearPlaybackPauseState(void) {
    ((Shared_MenuContext *)(g_cinemaSequenceState))->state3C = 0;
}

int Cinema_IsSequenceFlagTwoSet(void) {
    Shared_MenuContext *record;
    if (Cinema_IsSequenceInWindow() == 0) {
        return 0;
    }
    record = ((Shared_MenuContext *)(g_cinemaSequenceState));
    if (((u32)record->spec.flags & 2U) != 0U) {
        return 1;
    }
    return 0;
}

int Cinema_GetActiveSettingOne(void) {
    Shared_MenuContext *record = ((Shared_MenuContext *)(g_cinemaSequenceState));
    return record->active != 0 ? (int)record->spec.settings[1] : 0;
}

int Cinema_GetActiveSettingZero(void) {
    Shared_MenuContext *record = ((Shared_MenuContext *)(g_cinemaSequenceState));
    return record->active != 0 ? (int)record->spec.settings[0] : 0;
}

void Cinema_SetLetterboxState(void *letterboxEnabled) {
    ((g_cinemaLetterboxEnabled) = (letterboxEnabled));
}

f32 Cinema_GetSequenceResponse(void) {
    Shared_MenuContext *record = ((Shared_MenuContext *)(g_cinemaSequenceState));
    f32 response;

    if (record->active == 0) {
        return k_cinemaInactiveResponse_de;
    }
    response = record->response;
    if (!(k_cinemaResponseThreshold_de < response)) {
        return Track_EvaluateTrackScalar(record->time);
    }
    return response;
}

void Cinema_SetResponse(float responseValue) {
    ((Shared_MenuContext *)(g_cinemaSequenceState))->response = responseValue;
}

void Cinema_ClearResponse(void) {
    ((Shared_MenuContext *)(g_cinemaSequenceState))->response = 0.0f;
}

void Cinema_SetLoopMode(int loopMode) {
    ((Shared_MenuContext *)(g_cinemaSequenceState))->loopBounds[0] = loopMode;
}

/** Copy a two-word record into the global record and clear two trailing fields. */
void Cinema_ResetViewport(void) {
    Shared_MenuContext *record = ((Shared_MenuContext *)(g_cinemaSequenceState));
    int hi = g_hudReferenceViewportHeight;
    int lo = g_hudReferenceViewportWidth;
    record->loopBounds[2] = hi;
    record->loopBounds[1] = lo;
    record->loopBounds[3] = 0;
    record->loopBounds[4] = 0;
}

#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
/* The viewport a full screen page hides: how many pages hold it hidden, and the viewport the record asked for while
   it was hidden (Cinema_SetViewport order: width, height, left, top). */
static int s_viewportHolds;
static int s_viewportAsked[4];
static int s_viewportAskedValid;

/* Writes the viewport into the record's tail and into the running camera, which copied it when the sequence began. */
static void Cinema_ApplyViewport(const int viewport[4]) {
    Shared_MenuContext *record = ((Shared_MenuContext *)(g_cinemaSequenceState));
    GameplayCamera *camera;
    record->loopBounds[2] = viewport[1];
    record->loopBounds[1] = viewport[0];
    record->loopBounds[3] = viewport[2];
    record->loopBounds[4] = viewport[3];
    camera = g_gameSession.players->active.head;
    if (camera != 0 && record->sequenceStarted != 0) {
        camera->viewWidth = (f32)viewport[0];
        camera->viewHeight = (f32)viewport[1];
        camera->viewLeft = (f32)viewport[2];
        camera->viewTop = (f32)viewport[3];
    }
}

/* A full screen page now covers the sequence's viewport: park it as one pixel off the reference frame, so no preview
   draws and the aspect stays finite. Holds nest; the record keeps what it was last asked for. */
void Cinema_SuspendViewport(void) {
    Shared_MenuContext *record = ((Shared_MenuContext *)(g_cinemaSequenceState));
    if (s_viewportHolds++ != 0) {
        return;
    }
    if (!s_viewportAskedValid) {
        s_viewportAsked[0] = record->loopBounds[1];
        s_viewportAsked[1] = record->loopBounds[2];
        s_viewportAsked[2] = record->loopBounds[3];
        s_viewportAsked[3] = record->loopBounds[4];
        s_viewportAskedValid = 1;
    }
    const int parked[4] = {1, 1, g_hudReferenceViewportWidth, g_hudReferenceViewportHeight};
    Cinema_ApplyViewport(parked);
}

/* The page is gone: the last hold puts back what was asked for. */
void Cinema_ResumeViewport(void) {
    if (s_viewportHolds == 0) {
        return;
    }
    s_viewportHolds--;
    if (s_viewportHolds == 0 && s_viewportAskedValid) {
        s_viewportAskedValid = 0;
        Cinema_ApplyViewport(s_viewportAsked);
    }
}

/** Store four incoming words into the global record's tail fields. */
void Cinema_SetViewport(int viewportWidth, int viewportHeight, int viewportLeft, int viewportTop) {
    Shared_MenuContext *record = ((Shared_MenuContext *)(g_cinemaSequenceState));
    /* A viewport of no size would give the sequence camera an aspect that is no number: hold it at one pixel. */
    if (viewportWidth < 1 || viewportHeight < 1) {
        viewportWidth = 1;
        viewportHeight = 1;
    }
    if (s_viewportHolds != 0) {
        s_viewportAsked[0] = viewportWidth;
        s_viewportAsked[1] = viewportHeight;
        s_viewportAsked[2] = viewportLeft;
        s_viewportAsked[3] = viewportTop;
        s_viewportAskedValid = 1;
        return;
    }
    record->loopBounds[2] = viewportHeight;
    record->loopBounds[1] = viewportWidth;
    record->loopBounds[3] = viewportLeft;
    record->loopBounds[4] = viewportTop;
}

void Cinema_AddMessage(const char *goal) {
    Shared_MenuContext *record = ((Shared_MenuContext *)(g_cinemaSequenceState));
    int idx = record->messageCount;
    const int lines = (int)(sizeof record->messages / sizeof record->messages[0]);
    if (idx < 0 || idx >= lines) {
        G_Fatal("Cinema_AddMessage: line %d of %d", idx, lines);
    }
    (void)snprintf(record->messages[idx], sizeof record->messages[idx], "%s", goal);
    record = ((Shared_MenuContext *)(g_cinemaSequenceState));
    record->messageCount = record->messageCount + 1;
}

void Cinema_ClearMessageCount(void) {
    ((Shared_MenuContext *)(g_cinemaSequenceState))->messageCount = 0;
}

float Cinema_GetScaledSequenceValue(void) {
    Shared_MenuContext *record = ((Shared_MenuContext *)(g_cinemaSequenceState));
    return (record->spec.scaleA0) * (g_cinemaTrackScalarScale);
}

/** Return the word at offset 0xB0 of the current global object. */
unsigned int Cinema_GetSequenceProperty(void) {
    return ((Shared_MenuContext *)(g_cinemaSequenceState))->spec.unknown48;
}

s32 Cinema_GetSequenceRequest(void) {
    return ((Shared_MenuContext *)(g_cinemaSequenceState))->requestE0;
}

/* Returns the word at offset 0xE0 of the object g_cinemaSequenceState points to. The interval also holds an
   empty function with no symbol of its own, compiled here as the file-local stub after it. */

void Cinema_ReleaseSequenceContext(void) {
    void *owner = ((Shared_MenuContext *)(g_cinemaSequenceState))->owner;
    Shared_MenuContext *record;
    if (owner != NULL) {
        Cache_ReleaseResource(0, owner);
    }
    record = ((Shared_MenuContext *)(g_cinemaSequenceState));
    ((record->owner) = (void *)(0));
#line 292
    ((record->resource) = (void *)(0));
#line 293
    record->active = 0;
    record->state3C = 0;
    record->fadeRequested = 0;
    s_viewportAskedValid = 0;
}

/* 80243A80_10.CPP */
void Cinema_InitializeSequenceOnce(s32 unused) {
    (void)unused;
    Shared_MenuContext *record;
    Shared_MenuVoidCallback fn;

    record = ((Shared_MenuContext *)(g_cinemaSequenceState));
    if (record->initialized44 == 0) {
        fn = ((Shared_MenuVoidCallback)(record->callback10));
#line 306
        if (fn != 0) {
            ((record->callback10) = (void *)(0));
#line 308
            fn();
        }
        record = ((Shared_MenuContext *)(g_cinemaSequenceState));
        record->initialized44 = 1;
    }
}

void Cinema_CloseSequenceOnce(void) {
    if (((Shared_MenuContext *)(g_cinemaSequenceState))->closed == 0) {
        {
            void *owner = ((void *)(((Shared_MenuContext *)(g_cinemaSequenceState))->owner));
#line 319
            if (owner != 0) {
                Cache_ReleaseResource(0, owner);
            }
        }
        {
            void *record = ((Shared_MenuContext *)(g_cinemaSequenceState));
            FuncPtr fn = ((FuncPtr)(((Shared_MenuContext *)(record))->onClose));
#line 326

            ((((Shared_MenuContext *)(record))->owner) = (void *)(0));
#line 328
            ((((Shared_MenuContext *)(record))->resource) = (void *)(0));
#line 329
            ((Shared_MenuContext *)(record))->active = 0;
            ((Shared_MenuContext *)(record))->state3C = 0;
            ((Shared_MenuContext *)(record))->fadeRequested = 0;
            if (fn != 0) {
                ((((Shared_MenuContext *)(record))->onClose) = (void *)(0));
#line 334
                fn();
            }
        }
        ((Shared_MenuContext *)(g_cinemaSequenceState))->closed = 1;
    }
}

/* 80243A80_11.CPP */
extern float g_frameElapsedTime;

/** Read the word at offset 0x38 from the globally selected record. */

void Cinema_AdvanceSequenceTime(void) {
    f32 value;
    f32 limit;
    Shared_MenuContext *record;

    if (Cinema_IsSequenceActive() != 0) {
        if (Cinema_GetPlaybackPauseState() != 0) {
            ((Shared_MenuContext *)(g_cinemaSequenceState))->time20 = ((Shared_MenuContext *)(g_cinemaSequenceState))->time;
            return;
        }
        record = ((Shared_MenuContext *)(g_cinemaSequenceState));
        record->time20 = *(volatile f32 *)&record->time;
        record->time += g_frameElapsedTime * g_cinemaTimeScale;
        if (record->start <= record->time) {
            CCinema_EnterSequenceScene();
        }
        value = ((Shared_MenuContext *)(g_cinemaSequenceState))->time;
        limit = ((Shared_MenuContext *)(g_cinemaSequenceState))->clipEnd;
        if (limit <= value) {
            if (((Shared_MenuContext *)(g_cinemaSequenceState))->loopBounds[0] == 1) {
                ((Shared_MenuContext *)(g_cinemaSequenceState))->time = value - limit;
                return;
            }
            ((Shared_MenuContext *)(g_cinemaSequenceState))->time = limit;
            if (((Shared_MenuContext *)(g_cinemaSequenceState))->sequenceEndRequested != 0) {
                ((Shared_MenuContext *)(g_cinemaSequenceState))->state3C = 1;
                ((Shared_MenuContext *)(g_cinemaSequenceState))->sequenceEndRequested = 0;
            }
        }
    }
}

int Cinema_GetSequenceActiveState(void) {
    Shared_MenuContext *record = ((Shared_MenuContext *)(g_cinemaSequenceState));
    return record->active;
}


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

/* 80243A80_8.CPP */
/** Read the word at offset 0x38 from the globally selected record. */

/* Reports whether the globally selected record is active (its word at 0x38 is non-zero) and its
   value at 0x1C lies between the bounds at 0x30 and 0x34. */

void Cinema_EndSequence(void) {
    if (Cinema_IsSequenceActive() != 0) {
        s32 owner;
        Shared_MenuContext *record;

        Cinema_InitializeSequenceOnce(1);
        Cinema_CloseSequenceOnce();
#if __SIZEOF_POINTER__ > 4
        owner = ((s32)GUEST_GET_WORD(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->owner));
#else
#line 31
        owner = (s32)g_cinemaSequenceState->owner;
#endif
#line 32
        if (owner != 0) {
            Cache_ReleaseResource(0, GUEST_PTR(owner, void *));
#line 34
        }
#if __SIZEOF_POINTER__ > 4
        record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
#else
#line 35
        record = g_cinemaSequenceState;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(record->owner, 0);
#else
#line 36
        record->owner = 0;
#endif
#line 37
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(record->resource, 0);
#else
#line 37
        record->resource = 0;
#endif
#line 38
        record->active = 0;
        record->state3C = 0;
        record->fadeRequested = 0;
    }
}

void Cinema_RequestSequenceFade(void) {
#if __SIZEOF_POINTER__ > 4
    if (Cinema_IsSequenceActive() != 0 && Cinema_IsFadeAllowed() != 0 && GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->fadeRequested == 0) {
#else
#line 45
    if (Cinema_IsSequenceActive() != 0 && Cinema_IsFadeAllowed() != 0 && g_cinemaSequenceState->fadeRequested == 0) {
#endif
        f32 requestedFade = k_cinemaFadeRequestValue_de;
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->fadeRequested = 1;
#else
#line 47
        g_cinemaSequenceState->fadeRequested = 1;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->fade = requestedFade;
#else
#line 48
        g_cinemaSequenceState->fade = requestedFade;
#endif
    }
}

/** Return the constant success result used by callers at VRAM 0x80245754. */
int Cinema_IsFadeAllowed(void) {
    return 1;
}

int Cinema_HasSequenceResource(void) {
#if __SIZEOF_POINTER__ > 4
    return GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->resourceDC != -1;
#else
#line 58
    return g_cinemaSequenceState->resourceDC != -1;
#endif
}

int Cinema_IsSequenceActive(void) {
#if __SIZEOF_POINTER__ > 4
    Shared_MenuContext *record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
#else
#line 62
    Shared_MenuContext *record = g_cinemaSequenceState;
#endif
    return record->active;
}

int Cinema_IsSequenceInWindow(void) {
#if __SIZEOF_POINTER__ > 4
    Shared_MenuContext *record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
#else
#line 67
    Shared_MenuContext *record = g_cinemaSequenceState;
#endif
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
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->active != 0) {
#else
#line 81
    if (g_cinemaSequenceState->active != 0) {
#endif
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time > GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->end) {
#else
#line 82
        if (g_cinemaSequenceState->time > g_cinemaSequenceState->end) {
#endif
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

extern void XPlus_CopyString(void *destination, const void *source);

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
#if __SIZEOF_POINTER__ > 4
    return GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->state3C;
#else
#line 127
    return g_cinemaSequenceState->state3C;
#endif
}

void Cinema_UpdateSequenceTrack(void *camera) {
#if __SIZEOF_POINTER__ > 4
    Shared_MenuContext *record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
#else
#line 131
    Shared_MenuContext *record = g_cinemaSequenceState;
#endif
    if (record->active != 0) {
        Track_UpdateTrackCamera(camera);
    }
}

/* The view arrives in the first argument and is passed on to the overlay: the cartridge code leaves the argument
   register untouched between the two calls. */
void Cinema_DrawSequenceOverlay(struct ScreenRectangle *view) {
#if __SIZEOF_POINTER__ > 4
    Shared_MenuContext *record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
#else
#line 140
    Shared_MenuContext *record = g_cinemaSequenceState;
#endif
    if (record->active != 0) {
        Track_DrawTrackOverlay(view);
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
    return g_cinemaPlaybackFlag;
}

void Cinema_ClearPlaybackPauseState(void) {
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->state3C = 0;
#else
#line 161
    g_cinemaSequenceState->state3C = 0;
#endif
}

int Cinema_IsSequenceFlagTwoSet(void) {
    Shared_MenuContext *record;
    if (Cinema_IsSequenceInWindow() == 0) {
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
#else
#line 169
    record = g_cinemaSequenceState;
#endif
    if ((record->spec.flags & 2) != 0) {
        return 1;
    }
    return 0;
}

int Cinema_GetActiveSettingOne(void) {
#if __SIZEOF_POINTER__ > 4
    Shared_MenuContext *record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
#else
#line 177
    Shared_MenuContext *record = g_cinemaSequenceState;
#endif
    int cond = record->active != 0;
    if (cond) {
        if (record) {
            return record->spec.settings[1];
        } else {
            return record->spec.settings[1];
        }
    }
    return 0;
}

int Cinema_GetActiveSettingZero(void) {
#if __SIZEOF_POINTER__ > 4
    Shared_MenuContext *record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
#else
#line 190
    Shared_MenuContext *record = g_cinemaSequenceState;
#endif
    int cond = record->active != 0;
    if (cond) {
        if (record) {
            return record->spec.settings[0];
        } else {
            return record->spec.settings[0];
        }
    }
    return 0;
}

void Cinema_SetLetterboxState(void *letterboxEnabled) {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_cinemaLetterboxEnabled, letterboxEnabled);
#else
#line 203
    g_cinemaLetterboxEnabled = letterboxEnabled;
#endif
}

f32 Cinema_GetSequenceResponse(void) {
#if __SIZEOF_POINTER__ > 4
    Shared_MenuContext *record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
#else
#line 207
    Shared_MenuContext *record = g_cinemaSequenceState;
#endif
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
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->response = responseValue;
#else
#line 221
    g_cinemaSequenceState->response = responseValue;
#endif
}

void Cinema_ClearResponse(void) {
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->response = 0.0f;
#else
#line 225
    g_cinemaSequenceState->response = 0.0f;
#endif
}

void Cinema_SetLoopMode(int loopMode) {
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->loopBounds[0] = loopMode;
#else
#line 229
    g_cinemaSequenceState->loopBounds[0] = loopMode;
#endif
}

/** Copy a two-word record into the global record and clear two trailing fields. */
void Cinema_ResetViewport(void) {
#if __SIZEOF_POINTER__ > 4
    Shared_MenuContext *record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
#else
#line 234
    Shared_MenuContext *record = g_cinemaSequenceState;
#endif
    int hi = g_hudReferenceViewportHeight;
    int lo = g_hudReferenceViewportWidth;
    record->loopBounds[2] = hi;
    record->loopBounds[1] = lo;
    record->loopBounds[3] = 0;
    record->loopBounds[4] = 0;
}

#if __SIZEOF_POINTER__ > 4
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GLOBALS.H" /* g_gameplayCameraList, whose first field is the camera */
/* The viewport a full screen page hides: how many pages hold it hidden, and the viewport the record asked for while
   it was hidden (Cinema_SetViewport order: width, height, left, top). */
static int s_viewportHolds;
static int s_viewportAsked[4];
static int s_viewportAskedValid;

/* Writes the viewport into the record's tail and into the running camera, which copied it when the sequence began. */
static void Cinema_ApplyViewport(int width, int height, int left, int top) {
    Shared_MenuContext *record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
    GameplayCamera *camera;
    record->loopBounds[2] = height;
    record->loopBounds[1] = width;
    record->loopBounds[3] = left;
    record->loopBounds[4] = top;
    camera = GUEST_GET(*(N64cGuestPtr *)(void *)&g_gameplayCameraList, GameplayCamera *);
    if (camera != 0 && record->sequenceStarted != 0) {
        camera->viewWidth = (f32)width;
        camera->viewHeight = (f32)height;
        camera->viewLeft = (f32)left;
        camera->viewTop = (f32)top;
    }
}

/* A full screen page now covers the sequence's viewport: park it as one pixel off the reference frame, so no preview
   draws and the aspect stays finite. Holds nest; the record keeps what it was last asked for. */
void Cinema_SuspendViewport(void) {
    Shared_MenuContext *record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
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
    Cinema_ApplyViewport(1, 1, g_hudReferenceViewportWidth, g_hudReferenceViewportHeight);
}

/* The page is gone: the last hold puts back what was asked for. */
void Cinema_ResumeViewport(void) {
    if (s_viewportHolds == 0 || --s_viewportHolds != 0) {
        return;
    }
    if (s_viewportAskedValid) {
        s_viewportAskedValid = 0;
        Cinema_ApplyViewport(s_viewportAsked[0], s_viewportAsked[1], s_viewportAsked[2], s_viewportAsked[3]);
    }
}
#endif

/** Store four incoming words into the global record's tail fields. */
void Cinema_SetViewport(int viewportWidth, int viewportHeight, int viewportLeft, int viewportTop) {
#if __SIZEOF_POINTER__ > 4
    Shared_MenuContext *record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
    if (s_viewportHolds != 0) {
        s_viewportAsked[0] = viewportWidth;
        s_viewportAsked[1] = viewportHeight;
        s_viewportAsked[2] = viewportLeft;
        s_viewportAsked[3] = viewportTop;
        s_viewportAskedValid = 1;
        return;
    }
#else
#line 245
    Shared_MenuContext *record = g_cinemaSequenceState;
#endif
    record->loopBounds[2] = viewportHeight;
    record->loopBounds[1] = viewportWidth;
    record->loopBounds[3] = viewportLeft;
    record->loopBounds[4] = viewportTop;
}

void Cinema_AddMessage(const char *goal) {
#if __SIZEOF_POINTER__ > 4
    Shared_MenuContext *record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
#else
#line 253
    Shared_MenuContext *record = g_cinemaSequenceState;
#endif
    int idx = record->messageCount;
    XPlus_CopyString(record->messages[idx], goal);
#if __SIZEOF_POINTER__ > 4
    record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
#else
#line 256
    record = g_cinemaSequenceState;
#endif
    record->messageCount = record->messageCount + 1;
}

void Cinema_ClearMessageCount(void) {
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->messageCount = 0;
#else
#line 261
    g_cinemaSequenceState->messageCount = 0;
#endif
}

float Cinema_GetScaledSequenceValue(void) {
#if __SIZEOF_POINTER__ > 4
    Shared_MenuContext *record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
#else
#line 265
    Shared_MenuContext *record = g_cinemaSequenceState;
#endif
    return (record->spec.scaleA0) * (g_cinemaTrackScalarScale);
}

/** Return the word at offset 0xB0 of the current global object. */
unsigned int Cinema_GetSequenceProperty(void) {
#if __SIZEOF_POINTER__ > 4
    return GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->spec.unknown48;
#else
#line 271
    return g_cinemaSequenceState->spec.unknown48;
#endif
}

s32 Cinema_GetSequenceRequest(void) {
#if __SIZEOF_POINTER__ > 4
    return GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->requestE0;
#else
#line 275
    return g_cinemaSequenceState->requestE0;
#endif
}

/* Returns the word at offset 0xE0 of the object g_cinemaSequenceState points to. The interval also holds an
   empty function with no symbol of its own, compiled here as the file-local stub after it. */

static void Cinema_NoOperation(void) {
}

void Cinema_ReleaseSequenceContext(void) {
#if __SIZEOF_POINTER__ > 4
    int owner = ((s32)GUEST_GET_WORD(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->owner));
#else
#line 285
    int owner = (s32)g_cinemaSequenceState->owner;
#endif
#line 286
    Shared_MenuContext *record;
    if (owner != 0) {
        Cache_ReleaseResource(0, GUEST_PTR(owner, void *));
#line 289
    }
#if __SIZEOF_POINTER__ > 4
    record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
#else
#line 290
    record = g_cinemaSequenceState;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(record->owner, 0);
#else
#line 291
    record->owner = 0;
#endif
#line 292
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(record->resource, 0);
#else
#line 292
    record->resource = 0;
#endif
#line 293
    record->active = 0;
    record->state3C = 0;
    record->fadeRequested = 0;
#if __SIZEOF_POINTER__ > 4
    s_viewportAskedValid = 0;
#endif
}

/* 80243A80_10.CPP */
void Cinema_InitializeSequenceOnce(s32 unused) {
    Shared_MenuContext *record;
    Shared_MenuVoidCallback fn;

#if __SIZEOF_POINTER__ > 4
    record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
#else
#line 303
    record = g_cinemaSequenceState;
#endif
    if (record->initialized44 == 0) {
#if __SIZEOF_POINTER__ > 4
        fn = GUEST_GET_CB(record->callback10, Shared_MenuVoidCallback);
#else
#line 305
        fn = record->callback10;
#endif
#line 306
        if (fn != 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(record->callback10, 0);
#else
#line 307
            record->callback10 = 0;
#endif
#line 308
            fn();
        }
#if __SIZEOF_POINTER__ > 4
        record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
#else
#line 310
        record = g_cinemaSequenceState;
#endif
        record->initialized44 = 1;
    }
}

void Cinema_CloseSequenceOnce(void) {
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->closed == 0) {
#else
#line 316
    if (g_cinemaSequenceState->closed == 0) {
#endif
        {
#if __SIZEOF_POINTER__ > 4
            void *owner = GUEST_GET(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->owner, void *);
#else
#line 318
            void *owner = g_cinemaSequenceState->owner;
#endif
#line 319
            if (owner != 0) {
                Cache_ReleaseResource(0, owner);
            }
        }
        {
#if __SIZEOF_POINTER__ > 4
            void *record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
#else
#line 324
            void *record = g_cinemaSequenceState;
#endif
#if __SIZEOF_POINTER__ > 4
            FuncPtr fn = GUEST_GET_CB(((Shared_MenuContext *)(record))->onClose, FuncPtr);
#else
#line 325
            FuncPtr fn = ((Shared_MenuContext *)(record))->onClose;
#endif
#line 326

#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(((Shared_MenuContext *)(record))->owner, 0);
#else
#line 327
            ((Shared_MenuContext *)(record))->owner = 0;
#endif
#line 328
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(((Shared_MenuContext *)(record))->resource, 0);
#else
#line 328
            ((Shared_MenuContext *)(record))->resource = 0;
#endif
#line 329
            ((Shared_MenuContext *)(record))->active = 0;
            ((Shared_MenuContext *)(record))->state3C = 0;
            ((Shared_MenuContext *)(record))->fadeRequested = 0;
            if (fn != 0) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET_WORD(((Shared_MenuContext *)(record))->onClose, 0);
#else
#line 333
                ((Shared_MenuContext *)(record))->onClose = 0;
#endif
#line 334
                fn();
            }
        }
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->closed = 1;
#else
#line 337
        g_cinemaSequenceState->closed = 1;
#endif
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
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time20 = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time;
#else
#line 353
            g_cinemaSequenceState->time20 = g_cinemaSequenceState->time;
#endif
            return;
        }
#if __SIZEOF_POINTER__ > 4
        record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
#else
#line 356
        record = g_cinemaSequenceState;
#endif
        record->time20 = *(volatile f32 *)&record->time;
        record->time += g_frameElapsedTime * g_cinemaTimeScale;
        if (record->start <= record->time) {
            CCinema_EnterSequenceScene();
        }
#if __SIZEOF_POINTER__ > 4
        value = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time;
#else
#line 362
        value = g_cinemaSequenceState->time;
#endif
#if __SIZEOF_POINTER__ > 4
        limit = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->clipEnd;
#else
#line 363
        limit = g_cinemaSequenceState->clipEnd;
#endif
        if (limit <= value) {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->loopBounds[0] == 1) {
#else
#line 365
            if (g_cinemaSequenceState->loopBounds[0] == 1) {
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time = value - limit;
#else
#line 366
                g_cinemaSequenceState->time = value - limit;
#endif
                return;
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time = limit;
#else
#line 369
            g_cinemaSequenceState->time = limit;
#endif
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->sequenceEndRequested != 0) {
#else
#line 370
            if (g_cinemaSequenceState->sequenceEndRequested != 0) {
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->state3C = 1;
#else
#line 371
                g_cinemaSequenceState->state3C = 1;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->sequenceEndRequested = 0;
#else
#line 372
                g_cinemaSequenceState->sequenceEndRequested = 0;
#endif
            }
        }
    }
}

int Cinema_GetSequenceActiveState(void) {
#if __SIZEOF_POINTER__ > 4
    Shared_MenuContext *record = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *);
#else
#line 379
    Shared_MenuContext *record = g_cinemaSequenceState;
#endif
    return record->active;
}

#if defined(VERSION_US)
unsigned int k_CinemaEncodedWords[2] = {
    0x00940A00, 0x08001800,
};
#endif

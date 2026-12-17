#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_PARAMSRECAT8V3_H
#define COMMON_PARAMSRECAT8V3_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"

struct SoundPlayerWordParameterEvent;
struct SoundPlayerWordParameterEvent {
    s16 f0;
    s32 f4;
    s32 f8;
};

union ALSndpEvent;
union ALSndpEvent {
    ALEvent msg;
    struct {
        s16 type;
        GUEST_PTR_FIELD(void *) state; /* a guest word on 64 bit: the event is queued in guest memory */
    } common;
};

struct ALSndPlayer;
struct ALSndPlayer {
    ALPlayer_s node;
    ALEventQueue evtq;
    ALEvent nextEvent;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr drvr;
#else
#line 27
    void *drvr;
#endif
#line 28
    s32 target;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sndState;
#else
#line 29
    void *sndState;
#endif
#line 30
    s32 maxSounds;
    s32 frameTime;
    s32 nextDelta;
    s32 curTime;
};

struct ALSndPlayer;
union ALSndpEvent;




struct SoundPlayerByteParameterEvent;
typedef struct SoundPlayerByteParameterEvent SoundPlayerByteParameterEvent;

struct ALSndPlayer;
typedef struct ALSndPlayer ALSndPlayer;


union ALSndpEvent;
typedef union ALSndpEvent ALSndpEvent;



struct SoundPlayerByteParameterEvent;
struct SoundPlayerByteParameterEvent {
    s16 f0;
    s32 f4;
    s8 f8;
};

struct SoundPlayerWordParameterEvent;
typedef struct SoundPlayerWordParameterEvent SoundPlayerWordParameterEvent;


extern const f32 g_soundPlayerMinimumPitch;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_PARAMSRECAT8V3_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_PARAMSRECAT8V3_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

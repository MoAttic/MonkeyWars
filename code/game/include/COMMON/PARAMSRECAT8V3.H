#include "PORT/PTR_OPS.H"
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
        void * state; /* a guest word on 64 bit: the event is queued in guest memory */
    } common;
};

struct ALSndPlayer;
struct ALSndPlayer {
    ALPlayer_s node;
    ALEventQueue evtq;
    ALEvent nextEvent;
    void *drvr;
#line 28
    s32 target;
    void *sndState;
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
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

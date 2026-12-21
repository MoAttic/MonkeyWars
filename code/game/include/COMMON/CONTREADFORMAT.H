#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_CONTREADFORMAT_H
#define COMMON_CONTREADFORMAT_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
struct ContReadFormat;
typedef struct ContReadFormat ContReadFormat;

struct ALSynthalSndpNew;
struct ALSynthalSndpNew {
    void *head;
#line 11
};

struct ALSndPlayeralSndpNew;
struct ALSynthalSndpNew;
struct ALSndPlayeralSndpNew {
    ALPlayer_s14 node;
    ALEventQueue evtq;
    ALEvent nextEvent;
    void *drvr;
#line 20
    s32 target;
    void *sndState;
#line 22
    s32 maxSounds;
    s32 frameTime;
    s32 nextDelta;
    s32 curTime;
};

struct ALGlobalsalSndpNew;
typedef struct ALGlobalsalSndpNew ALGlobalsalSndpNew;

extern int g_controllerInitialized;

struct ALSndpConfig;
struct ALSndpConfig {
    s32 maxSounds;
    s32 maxEvents;
    void *heap;
#line 38
};

struct ALSoundState;
typedef struct ALSoundState ALSoundState;

struct ALSndPlayeralSndpNew;
typedef struct ALSndPlayeralSndpNew ALSndPlayeralSndpNew;

struct ALSndpConfig;
typedef struct ALSndpConfig ALSndpConfig;

struct ALSynthalSndpNew;
typedef struct ALSynthalSndpNew ALSynthalSndpNew;

struct ALGlobalsalSndpNew;
struct ALGlobalsalSndpNew {
    ALSynthalSndpNew drvr;
};

struct ContReadFormat;
struct ContReadFormat {
    u8 dummy;
    u8 txsize;
    u8 rxsize;
    u8 cmd;
    u16 button;
    s8 stick_x;
    s8 stick_y;
};

struct ContPad;
struct ContPad {
    u16 button;
    s8 stick_x;
    s8 stick_y;
    u8 error;
};


struct ALSoundState;
struct ALSoundState {
    ALVoice_s voice;
    void *sound;
#line 81
    s16 priority;
    f32 pitch;
    s32 state;
    s16 vol;
    u8 pan;
    u8 fxMix;
};


struct ContPad;
typedef struct ContPad ContPad;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

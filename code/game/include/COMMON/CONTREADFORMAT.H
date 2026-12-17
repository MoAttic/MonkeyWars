#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_CONTREADFORMAT_H
#define COMMON_CONTREADFORMAT_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
struct ContReadFormat;
typedef struct ContReadFormat ContReadFormat;

struct ALSynthalSndpNew;
struct ALSynthalSndpNew {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr head;
#else
#line 10
    ALPlayer_s14 *head;
#endif
#line 11
};

struct ALSndPlayeralSndpNew;
struct ALSynthalSndpNew;
struct ALSndPlayeralSndpNew {
    ALPlayer_s14 node;
    ALEventQueue evtq;
    ALEvent nextEvent;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr drvr;
#else
#line 19
    struct ALSynthalSndpNew *drvr;
#endif
#line 20
    s32 target;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sndState;
#else
#line 21
    void *sndState;
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr heap;
#else
#line 37
    ALHeap *heap;
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sound;
#else
#line 80
    void *sound;
#endif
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
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_CONTREADFORMAT_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_CONTREADFORMAT_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

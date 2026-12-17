#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_OBJRECAT26DD8_H
#define COMMON_OBJRECAT26DD8_H
#include "TYPES.H"
/* Independent simulation-time scale, adjacent to the current time step. */
extern f32 g_roundTimerStep;
#include "COMMON/ITEMRECAT20V1.H"

struct SessionInitializeHandler;
struct RoundSessionItemStateView;
typedef struct RoundSessionItemStateView RoundSessionItemStateView;

struct SessionInitializeHandler {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr callback;
#else
#line 13
    void (*callback)(void *sessionContext);
#endif
#line 14
    s32 reservedWordFirst;
    s32 reservedWordSecond;
};

struct SessionInitializeHandler;
typedef struct SessionInitializeHandler SessionInitializeHandler;



struct SequencePromptStateView;
typedef struct SequencePromptStateView SequencePromptStateView;


struct Prompt;
typedef struct Prompt Prompt;

struct Prompt;

struct SequencePromptStateView;





extern float g_creditsInitialLineTimer;












extern float g_creditsLineTimer;







/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_OBJRECAT26DD8_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_OBJRECAT26DD8_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

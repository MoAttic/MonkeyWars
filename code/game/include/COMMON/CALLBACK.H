#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_CALLBACK_H
#define COMMON_CALLBACK_H
#include "TYPES.H"
struct Callback;
typedef struct Callback Callback;


typedef struct ControllerAxisState {
    s16 oldX, oldY, oldZ;
    s16 x, y, z;
} ControllerAxisState;

struct Callback;
struct Callback {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr callback;
#else
#line 15
    s32 (*callback)(void);
#endif
#line 16
    /* 8029A324: base + 4 + device * 0xC0 + axis * 12. */
    ControllerAxisState axes[16][16];
    u8 flags[64]; /* 0xC04: 16 groups of four dispatch flags; allocation is 0xC44 */
};


struct ScreenEventTreeNode;
typedef struct ScreenEventTreeNode ScreenEventTreeNode;

extern float g_streamFloatPairInitialValue;




struct StreamBuffer;



struct ScreenEventTreeNode;
struct ScreenEventTreeNode {
    s32 headerWord;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr left;
#else
#line 37
    struct ScreenEventTreeNode *left;
#endif
#line 38
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr right;
#else
#line 38
    struct ScreenEventTreeNode *right;
#endif
#line 39
    s16 value;
    u16 type;
    u16 alphaAndPadding;
    u16 flags;
};








/* Sequential read/write buffer, allocated by StreamBufferAllocate and freed by
 * StreamBufferFree; read and append cursors are independent. */
typedef struct StreamBuffer {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr data;
#else
#line 55
    u8 *data;
#endif
#line 56
    s32 capacity;
    s32 readPosition;
    s32 writePosition;
} StreamBuffer;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_controllerEventState;
#else
#line 86
extern Callback *g_controllerEventState;
#endif
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_CALLBACK_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_CALLBACK_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

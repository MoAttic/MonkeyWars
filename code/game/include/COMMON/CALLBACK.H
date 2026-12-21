#include "PORT/PTR_OPS.H"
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
    void *callback;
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
    void *left;
#line 38
    void *right;
#line 39
    s16 value;
    u16 type;
    u16 alphaAndPadding;
    u16 flags;
};








/* Sequential read/write buffer, allocated by StreamBufferAllocate and freed by
 * StreamBufferFree; read and append cursors are independent. */
typedef struct StreamBuffer {
    void *data;
#line 56
    s32 capacity;
    s32 readPosition;
    s32 writePosition;
} StreamBuffer;
extern void *g_controllerEventState;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

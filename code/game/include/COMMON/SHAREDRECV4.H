#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_SHAREDRECV4_H
#define COMMON_SHAREDRECV4_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
typedef void ( *SharedRecV4)(void *, signed int, void *);



struct AudioVoiceAllocationUpdate;
typedef struct AudioVoiceAllocationUpdate AudioVoiceAllocationUpdate;





typedef void ( *SharedRecV7)(void *, signed int, void *);


struct AudioVoiceAllocationUpdate;
struct AudioVoiceAllocationUpdate {
    void *next;
#line 41
    s32 delta;
    s16 type;
    union {
        f32 f;
        s32 i;
    } data;
    union {
        f32 f;
        s32 i;
    } moredata;
};

typedef void ( *SharedRecV5)(void *, signed int, void *);





typedef void ( *SharedRecV8)(void *, signed int, void *);



#if defined(__has_include)
#endif
#endif

#include "include_asm.h"
#include "TYPES.H"
#include "TYPES.H"
#include "n64c_guest_os.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/CARTRIDGEREADWORKER.H"

/* Steps an object's nesting count at 0x1C up and back down while it is nonzero, each step bracketed by __osDisableInt_Mutex and __osRestoreInt: going up past one calls osRecvMesg_Mutex, and coming down to anything but zero calls osSendMesg_Mutex. */
typedef struct Object {
    char pad0[0x1C];
    s32 depth;
} Object;


void Mutex_WaitUntilReleased(Object *obj) {

    if (obj->depth == 0) {
        return;
    }
    if (++obj->depth != 1) {
        osRecvMesg(obj, 0, 1);
    } else {
    }
    if (--obj->depth != 0) {
        osSendMesg(obj, 0, 1);
        return;
    }
}

void Mutex_InitializeQueueLock(MenuRules *menuRules) {
    menuRules->locked = 0;
    osCreateMesgQueue(menuRules, &menuRules->message, 1);
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_CACHE_MUTEX_MUTEX_C.H")
#include "../../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_CACHE_MUTEX_MUTEX_C.H"
#endif
#endif
/* end of guest layout checks */

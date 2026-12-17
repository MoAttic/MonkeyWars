#include "COMMON/WORLDSORTENTRY.H"
#include "COMMON/RESULTS.H"
#include "TYPES.H"
#include "TYPES.H"
#include "n64c_guest_os.h"

#if __SIZEOF_POINTER__ > 4
void Sched_SendSchedulerTask(struct OSSched *scheduler, void *taskMessage) {
    osSendMesg((struct OSMesgQueue *)&scheduler->commandQueue, GUEST_WORD(OSMesg, taskMessage), 1);
    osSendMesg((struct OSMesgQueue *)&scheduler->interruptQueue, (OSMesg)6, 1);
}
#else
#line 7
void Sched_SendSchedulerTask(s32 schedulerAddress, s32 taskMessage) {
    osSendMesg((char *)&((struct OSSched *)schedulerAddress)->commandQueue, GUEST_PTR(taskMessage, void *), 1);
    osSendMesg((char *)&((struct OSSched *)schedulerAddress)->interruptQueue, GUEST_PTR(6, void *), 1);
}
#endif
#line 10

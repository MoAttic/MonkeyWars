#include "COMMON/WORLDSORTENTRY.H"
#include "COMMON/RESULTS.H"
#include "TYPES.H"
#include "TYPES.H"
#include "n64c_guest_os.h"

void Sched_SendSchedulerTask(struct OSSched *scheduler, void *taskMessage) {
    osSendMesg((struct OSMesgQueue *)&scheduler->commandQueue, ((OSMesg)(taskMessage)), 1);
    osSendMesg((struct OSMesgQueue *)&scheduler->interruptQueue, (OSMesg)6, 1);
}
#line 10

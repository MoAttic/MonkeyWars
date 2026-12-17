#ifndef SCENE_SCHED_GETCOMMANDQUEUE_H
#define SCENE_SCHED_GETCOMMANDQUEUE_H
#include "TYPES.H"
struct SchedulerCommandQueueView {
    char pad0[0x78];
    char commandQueue;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCENE_SCHED_GETCOMMANDQUEUE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCENE_SCHED_GETCOMMANDQUEUE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

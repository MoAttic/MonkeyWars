/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_SCHEDULER_OPERATIONS_H
#define COMMON_SCHEDULER_OPERATIONS_H
#include "COMMON/WORLDSORTENTRY.H"
void osScAddClient(OSSched *scheduler, OSScClientWork *client, OSMesgQueue *queue);
void osScRemoveClient(struct OSSched *scheduler, void *client);
extern OSSched g_systemScheduler;
extern OSMesgQueue g_gameSchedulerMessageQueue;
extern OSScClientWork g_gameSchedulerClient;
int Sched_GetInterruptQueueAddress(int scheduler);
void *Sched_GetTaskWithAvailableFramebuffer(struct OSScTask_s *scheduler);
void *Sched_GetCommandQueue(void *scheduler);
s32 Sched_SelectRunnableTasks(struct OSSched *scheduler, struct OSScTask_s **rsp,
                             struct OSScTask_s **rdp, s32 mask);
void Sched_StartSelectedTasks(struct OSSched *scheduler, struct OSScTask_s *rsp,
                             struct OSScTask_s *rdp);
s32 Sched_CompleteTaskAndSwapBuffer(void *scheduler, void *task);
#endif

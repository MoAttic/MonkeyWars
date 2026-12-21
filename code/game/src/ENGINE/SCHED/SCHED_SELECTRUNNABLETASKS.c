#include "PORT/STORAGE_VIEW.H"
#include "n64c_guest_os.h"
#include "include_asm.h"
#include "COMMON/WORLDSORTENTRY.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/OSTASK_T.H"
#include "COMMON/OSVISCALE.H"
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "COMMON/LLDIVRESULT.H"
#include "TYPES.H"
#include "TYPES.H"
#include "COMMON/BOOT_TV_TYPE.H"
#include "acmd.h"
#include "TYPES.H"
#include "n64c_guest_os.h"
#include "COMMON/SCHEDULER_OPERATIONS.H"
#include "TYPES.H"
#include "n64c_guest_os.h"
#include "COMMON/OSTASK_T.H"
#include "n64c_guest_os.h"
#include "TYPES.H"
#include "n64c_guest_os.h"
extern uintptr_t g_schedulerPendingFramebuffer, g_schedulerDisplayedFramebuffer;
/* Initialises a panel: marks it active, clears its counters, lays out its two eight-slot rows, binds text 0x29B to 0x29D and 0x29A with the given style byte to the first row, and builds its element list from the PanelElementTemplate template. */




extern void osSetEventMesg(s32 slot, char *row, s32 text);

extern void Boot_DisplaySetEvent(char *row, s32 text, s32 style);

extern void Sys_TaskCreate(void *thread, int id, int priority, void *queue,
                               void (*step)(void *message, unsigned guest_word, void *arg), void *arg);
extern void Sched_TaskStep(void *message, unsigned guest_word, void *scheduler);


s32 Sched_SelectRunnableTasks(OSSched *scheduler, OSScTask_s **rspTaskOut, OSScTask_s **rdpTaskOut, s32 processorMask) {
    OSScTask_s *gfxListHead;
    OSScTask_s *audioListHead;
    OSScTask_s *next;
    OSScTask_s *runnableGraphicsTask;
    s32 initialProcessorMask;
    s32 graphicsTaskFlags;
    s32 state;
    s32 availableProcessors;

    availableProcessors = processorMask;
    gfxListHead = ((OSScTask_s *)(scheduler->gfxListHead));
#line 50
    audioListHead = ((OSScTask_s *)(scheduler->audioListHead));
#line 51
    initialProcessorMask = availableProcessors;
    if ((scheduler->doAudio != 0) && (availableProcessors & 2)) {
        if ((gfxListHead == 0) || !(gfxListHead->flags & 0x10)) {
            *rspTaskOut = audioListHead;
            scheduler->doAudio = 0;
            next = ((OSScTask_s *)(((struct OSScTask_s *)(scheduler->audioListHead))->next));
#line 57
            availableProcessors &= ~2;
            ((scheduler->audioListHead) = (next));
#line 59
            if (next == 0) {
                ((scheduler->audioListTail) = (void *)(0));
#line 61
            }
        } else {
            *rspTaskOut = gfxListHead;
            availableProcessors &= ~2;
        }
    } else {
        if (gfxListHead == 0) {
            runnableGraphicsTask = 0;
        } else if ((uintptr_t)gfxListHead->framebuffer == g_schedulerDisplayedFramebuffer) {
            runnableGraphicsTask = 0;
        } else if (gfxListHead->framebuffer == Boot_DisplayCurrent()) {
            runnableGraphicsTask = 0;
        } else if ((uintptr_t)gfxListHead->framebuffer == g_schedulerPendingFramebuffer) {
            runnableGraphicsTask = 0;
        } else {
            runnableGraphicsTask = gfxListHead;
        }
        if (runnableGraphicsTask != 0) {
            graphicsTaskFlags = gfxListHead->flags & 7;
            switch (graphicsTaskFlags) {
            case 1:
            case 4:
            case 5:
                break;
            case 3:
                if (gfxListHead->state & 0x20) {
                    if (availableProcessors & 2) {
                        *rspTaskOut = gfxListHead;
                        availableProcessors &= ~2;
                        if (gfxListHead->state & 1) {
                            *rdpTaskOut = gfxListHead;
                            availableProcessors &= ~1;
                        }
                        ((scheduler->gfxListHead) = (((struct OSScTask_s *)(((struct OSScTask_s *)(scheduler->gfxListHead))->next))));
#line 95
                        if (((uintptr_t)(scheduler->gfxListHead))== 0) {
#line 96
                            ((scheduler->gfxListTail) = (void *)(0));
#line 97
                        }
                    }
                } else if (availableProcessors == 3) {
                    *rdpTaskOut = gfxListHead;
                    *rspTaskOut = gfxListHead;
                    ((scheduler->gfxListHead) = (((struct OSScTask_s *)(((struct OSScTask_s *)(scheduler->gfxListHead))->next))));
#line 103
                    availableProcessors = 0;
                    if (((uintptr_t)(scheduler->gfxListHead))== 0) {
#line 105
                        ((scheduler->gfxListTail) = (void *)(0));
#line 106
                    }
                }
                break;
            case 2:
            case 6:
            case 7:
                state = gfxListHead->state;
                if (state & 2) {
                    if (availableProcessors & 2) {
                        *rspTaskOut = gfxListHead;
                        availableProcessors &= ~2;
                    }
                } else if ((state & 1) && (availableProcessors & 1)) {
                    *rdpTaskOut = gfxListHead;
                    ((scheduler->gfxListHead) = (((struct OSScTask_s *)(((struct OSScTask_s *)(scheduler->gfxListHead))->next))));
#line 121
                    availableProcessors &= ~1;
                    if (((uintptr_t)(scheduler->gfxListHead))== 0) {
#line 123
                        ((scheduler->gfxListTail) = (void *)(0));
#line 124
                    }
                }
                break;
            }
        }
    }
    if (availableProcessors != initialProcessorMask) {
        availableProcessors = Sched_SelectRunnableTasks(scheduler, rspTaskOut, rdpTaskOut, availableProcessors);
    }
    return availableProcessors;
}

void Sched_InitializeSchedulerThread(Panel *panel, s32 threadStack, s32 priority, s32 unusedVideoMode, unsigned char style) {
    panel->active = 1;
    panel->curRSPTask = 0;
    panel->curRDPTask = 0;
    panel->clientList = 0;
    panel->frameCount = 0;
    panel->audioListHead = 0;
    panel->gfxListHead = 0;
    panel->audioListTail = 0;
    panel->gfxListTail = 0;
    panel->doAudio = 0;
    panel->mode = 4;
    osCreateMesgQueue(panel->row0, panel->row0Slots, 8);
    osCreateMesgQueue(panel->row1, panel->row1Slots, 8);
    osSetEventMesg(4, panel->row0, 667);
    osSetEventMesg(14, panel->row0, 669);
    Boot_DisplaySetEvent(panel->row0, 666, style);
    (void)threadStack; /* the scheduler is a native task: no thread and no stack */
    Sys_TaskCreate(panel->elements, 7, priority, panel->row0, Sched_TaskStep, panel);
    osStartThread(panel->elements);
}

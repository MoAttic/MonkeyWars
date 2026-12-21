/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef NATIVE_GUEST_OS_H
#define NATIVE_GUEST_OS_H
/* Original 32-bit C ABI imports. Written from the callers and the shim's public
 * API, not vendor headers. The linker binds these names to the native shim.
 * A guest owns its record layouts; pointers and message words cross unchanged.
 * Include this only in guest units, never beside the native n64c_os.h model. */
struct OSMesgQueue;
struct OSPfs;
#if __SIZEOF_POINTER__ > 4
typedef unsigned int OSMesg;
#else
typedef void *OSMesg;
#endif
typedef unsigned int OSIntMask;
void osCreateMesgQueue(struct OSMesgQueue *queue, OSMesg *storage, int count);
int osSendMesg(struct OSMesgQueue *queue, OSMesg message, int flags);
int osRecvMesg(struct OSMesgQueue *queue, OSMesg *message, int flags);
int __osSiRawStartDma(int direction, void *buffer);
void osStartThread(void *thread);
/* A thread whose whole body is "wait on queue, handle each message, loop", as a task with no thread and no stack. The step
 * gets the message pointer, its guest word and arg, and must not block. */
void n64c_native_task_create(void *thread, int id, int priority, void *queue,
                             void (*step)(void *message, unsigned guest_word, void *arg), void *arg);
/* A step that can be run again opts in with n64c_native_task_async(1). A request that would wait is then issued without
 * waiting and noted by n64c_native_task_miss. The step asks for another run with n64c_native_task_restart. */
int n64c_native_task_active(void);
/* In a step: are the pager mapped pages of a range in? When not, the first missing page is asked of the pager and the step
 * leaves the read for a later run, since a step has no thread a miss could stop. Outside a step always yes. */
int n64c_native_task_pages_ready(const void *start, unsigned long bytes);
/* True once after a pages_ready that answered no: the caller reads and clears it to know a page was asked for. */
int n64c_native_task_take_page_wait(void);
int n64c_native_task_async(int on);
int n64c_native_task_async_active(void);
void n64c_native_task_miss(void);
unsigned n64c_native_task_take_misses(void);
void n64c_native_task_restart(void);
int n64c_native_task_take_restart(void);
unsigned int osGetThreadId(void *thread);
#if __SIZEOF_POINTER__ > 4
void *__osGetCurrFaultedThread(void);
#else
int __osGetCurrFaultedThread(void);
#endif
void osInitialize(void);
int __osSiRawReadIo(unsigned int address, unsigned int *value);
int __osSiRawWriteIo(unsigned int address, unsigned int value);
void osYieldThread(void);
unsigned int osVirtualToPhysical(void *address);
void osUnmapTLBAll(void);
void n64c_vi_black(int enabled);
void *n64c_vi_current_framebuffer(void);
void n64c_vi_set_special_features(int features);
unsigned int osAiGetStatus(void);
int osPfsInitPak(void *queue, struct OSPfs *pak, int channel);
#endif

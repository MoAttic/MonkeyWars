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
void Sys_TaskCreate(void *thread, int id, int priority, void *queue,
                             void (*step)(void *message, unsigned guest_word, void *arg), void *arg);
/* A step that can be run again opts in with Sys_TaskAsync(1). A request that would wait is then issued without
 * waiting and noted by Sys_TaskMiss. The step asks for another run with Sys_TaskRestart. */
int Sys_TaskActive(void);
int Sys_TaskAsync(int on);
int Sys_TaskAsyncActive(void);
void Sys_TaskMiss(void);
unsigned Sys_TaskTakeMisses(void);
void Sys_TaskRestart(void);
int Sys_TaskTakeRestart(void);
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

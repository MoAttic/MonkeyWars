/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Windows backend of the host seam, process part (os/n64c_host.h): guest stacks and threads and the stderr log. Apart from
 * os_win32.c, which needs the address-window module, so the scheduler links without it. */
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "n64c_host.h"
#include "stack_place.h"
#include <fcntl.h>
#include <io.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

int n64c_host_traced(void) { return IsDebuggerPresent(); }
typedef struct { int (*body)(int, char **); int argc; char **argv; int status; } Run;
static DWORD WINAPI run_thread(void *arg)
{
    Run *run=arg;
    run->status=run->body(run->argc,run->argv);
    return 0;
}
int n64c_host_run(int (*body)(int, char **), int argc, char **argv)
{
    Run run={body,argc,argv,1};
    HANDLE thread=CreateThread(NULL,16u<<20,run_thread,&run,STACK_SIZE_PARAM_IS_A_RESERVATION,NULL);
    if (!thread) return body(argc,argv);
    WaitForSingleObject(thread,INFINITE);
    CloseHandle(thread);
    return run.status;
}

/* A waitable timer with the high-resolution flag (Windows 10 1803 and later; the default timer ticks every 15.6 ms), else
 * a plain one, then a short sleep and a spin for the last millisecond. */
void n64c_host_sleep_until(const struct timespec *due)
{
    static HANDLE timer;
    static int tried;
    for (;;) {
        struct timespec now;
        clock_gettime(CLOCK_MONOTONIC,&now);
        const long long ns=(long long)(due->tv_sec-now.tv_sec)*1000000000ll+(due->tv_nsec-now.tv_nsec);
        if (ns<=0) return;
        if (!tried) {
            tried=1;
            timer=CreateWaitableTimerExW(NULL,NULL,0x2 /* CREATE_WAITABLE_TIMER_HIGH_RESOLUTION */,TIMER_ALL_ACCESS);
            if (!timer) timer=CreateWaitableTimerW(NULL,FALSE,NULL);
        }
        if (timer && ns>200000) {
            LARGE_INTEGER relative;
            relative.QuadPart=-(ns/100); /* 100 ns units, negative: relative */
            if (SetWaitableTimer(timer,&relative,0,NULL,NULL,FALSE)) {
                WaitForSingleObject(timer,INFINITE);
                continue;
            }
        }
        if (ns>1500000) Sleep((DWORD)(ns/1000000-1));
    }
}

#if defined(__x86_64__)
/* Each slot runs on its own stack in one range below the guest windows, the same layout as Linux (os_posix_proc.c), so the
 * pointers to its locals the game stores in guest records have guest words. The range is at 0x60000000 (below the guest
 * windows at 0x80000000, above the image at 0x10000000) when it is free: the launching process reserves it in the suspended
 * program before its loader runs (os_win32.c), and main reserves it again before SDL, OpenGL or an audio driver loads. A
 * driver, overlay or DLL that holds 0x60000000 anyway (error 487) moves the range to the nearest free one (os/stack_place.h).
 * winpthreads takes only a stack size, so a guest thread starts on the stack the system gives it and enters its slot stack
 * through call_on_stack. */
static unsigned char *guest_stacks;
static size_t guest_stacks_bytes;
static char stack_moved[512]; /* the line that names a moved range, written by the first n64c_host_guest_stack */
static int stack_take(void *context,uintptr_t at,size_t bytes)
{
    (void)context;
    void *got=VirtualAlloc((void *)at,bytes,MEM_RESERVE,PAGE_NOACCESS);
    if (got && got!=(void *)at) { VirtualFree(got,0,MEM_RELEASE);return 0; }
    return got!=NULL;
}
/* The first region VirtualQuery finds in use in [at, at+bytes), which is the lowest. */
static int stack_busy(void *context,uintptr_t at,size_t bytes,uintptr_t *lo,uintptr_t *hi)
{
    (void)context;
    MEMORY_BASIC_INFORMATION info;
    for (uintptr_t p=at;p<at+bytes;p=(uintptr_t)info.BaseAddress+info.RegionSize) {
        if (!VirtualQuery((void *)p,&info,sizeof info) || !info.RegionSize) return 0;
        if (info.State!=MEM_FREE) {
            *lo=(uintptr_t)info.BaseAddress;
            *hi=*lo+info.RegionSize;
            return 1;
        }
    }
    return 0;
}
/* The launching process reserved exactly the stacks' range at 0x60000000 in this one before its loader ran: take it over. */
static int stack_adopt(size_t total)
{
    if (!getenv("N64C_LAUNCHED")) return 0;
    MEMORY_BASIC_INFORMATION info;
    return VirtualQuery((void *)N64C_STACK_PREFERRED,&info,sizeof info) && info.State==MEM_RESERVE && info.Type==MEM_PRIVATE &&
           (uintptr_t)info.AllocationBase==N64C_STACK_PREFERRED && (uintptr_t)info.BaseAddress==N64C_STACK_PREFERRED &&
           info.RegionSize==total;
}
int n64c_host_guest_stack_reserve(size_t slot_bytes)
{
    if (guest_stacks) return 1;
    const size_t total=((size_t)N64C_GUEST_STACK_SLOTS*slot_bytes+N64C_STACK_GRANULE-1)&~(size_t)(N64C_STACK_GRANULE-1);
    uintptr_t at=N64C_STACK_PREFERRED;
    if (!stack_adopt(total)) {
        const N64cStackPlaceOps ops={NULL,stack_take,stack_busy};
        at=n64c_stack_place(&ops,total);
        if (!at) return 0;
    }
    guest_stacks=(unsigned char *)at;
    guest_stacks_bytes=total;
    if (at!=N64C_STACK_PREFERRED) {
        /* Name what holds 0x60000000: its region and, for an image, the module (a driver's DLL). */
        MEMORY_BASIC_INFORMATION info={0};
        char owner[MAX_PATH]="";
        uintptr_t lo=0,hi=0;
        const int found=stack_busy(NULL,N64C_STACK_PREFERRED,total,&lo,&hi) && VirtualQuery((void *)lo,&info,sizeof info);
        HMODULE module;
        if (found && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                        (const char *)info.AllocationBase,&module))
            GetModuleFileNameA(module,owner,sizeof owner);
        if (found)
            snprintf(stack_moved,sizeof stack_moved,"guest-stack: 0x%08lx is taken (%#llx-%#llx state 0x%lx type 0x%lx%s%s), "
                     "the guest thread stacks are at 0x%08lx",(unsigned long)N64C_STACK_PREFERRED,(unsigned long long)lo,
                     (unsigned long long)hi,(unsigned long)info.State,(unsigned long)info.Type,owner[0] ? " " : "",owner,
                     (unsigned long)at);
        else
            snprintf(stack_moved,sizeof stack_moved,"guest-stack: 0x%08lx is taken, the guest thread stacks are at 0x%08lx",
                     (unsigned long)N64C_STACK_PREFERRED,(unsigned long)at);
    }
    return 1;
}
void *n64c_host_guest_stack(int slot,size_t bytes,size_t slot_bytes,size_t guard_bytes)
{
    if (!guest_stacks && !n64c_host_guest_stack_reserve(slot_bytes)) {
        /* Every range of the band is held in part: there is no place where the stack locals have guest words. */
        fprintf(stderr,"boot-missing: guest-stack-address (no free %lu MiB range between 0x%08lx and 0x%08lx)\n",
                (unsigned long)((size_t)N64C_GUEST_STACK_SLOTS*slot_bytes>>20),(unsigned long)N64C_STACK_FLOOR,
                (unsigned long)N64C_STACK_CEILING);
        fflush(stderr);
        _Exit(78);
    }
    if (stack_moved[0]) {
        fprintf(stderr,"%s\n",stack_moved);
        fflush(stderr);
        stack_moved[0]=0;
    }
    if (slot<0 || (size_t)slot*slot_bytes+guard_bytes+bytes>guest_stacks_bytes) abort();
    unsigned char *base=guest_stacks+(size_t)slot*slot_bytes+guard_bytes; /* the guard below stays reserved: an overflow faults */
    if (VirtualAlloc(base,bytes,MEM_COMMIT,PAGE_READWRITE)!=base) abort();
    return base;
}
int n64c_host_in_guest_stack(uintptr_t addr)
{
    if (!guest_stacks) return 0;
    const uintptr_t base=(uintptr_t)guest_stacks;
    return addr>=base && addr-base<guest_stacks_bytes;
}
int n64c_host_guest_stack_range(uintptr_t *lo,uintptr_t *hi)
{
    if (!guest_stacks) return 0;
    *lo=(uintptr_t)guest_stacks;
    *hi=(uintptr_t)guest_stacks+guest_stacks_bytes;
    return 1;
}

/* entry(arg) with rsp at top (16 byte aligned) and the callee's 32 byte home area below it. The frame keeps the caller's rsp
 * in rbp and says so in its unwind data, so an unwind or an exception dispatch walks from the slot stack back to the thread's
 * own frames (the crash report's filter sits there). */
void *n64c_host_call_on_stack(void *top,void *(*entry)(void *),void *arg);
__asm__(".text\n"
        ".globl n64c_host_call_on_stack\n"
        ".def n64c_host_call_on_stack; .scl 2; .type 32; .endef\n"
        ".seh_proc n64c_host_call_on_stack\n"
        "n64c_host_call_on_stack:\n"
        "    pushq %rbp\n"
        "    .seh_pushreg %rbp\n"
        "    movq %rsp, %rbp\n"
        "    .seh_setframe %rbp, 0\n"
        "    .seh_endprologue\n"
        "    leaq -32(%rcx), %rsp\n"
        "    movq %r8, %rcx\n"
        "    callq *%rdx\n"
        "    movq %rbp, %rsp\n"
        "    popq %rbp\n"
        "    retq\n"
        ".seh_endproc\n");

typedef struct { void *(*entry)(void *); void *arg; unsigned char *bottom, *top; } GuestStart;
static void *guest_start(void *p)
{
    const GuestStart start=*(GuestStart *)p;
    free(p);
    /* Exception dispatch and unwinding accept a frame only between the thread's StackLimit and StackBase. While the guest runs
     * those bounds take in both stacks: the slot stack and the system stack the entry frames are on. */
    NT_TIB *tib;
    __asm__("movq %%gs:0x30, %0" : "=r"(tib)); /* NT_TIB.Self: the thread's own TIB (gs addresses it on x64) */
    void *const limit=tib->StackLimit, *const base=tib->StackBase;
    tib->StackLimit=(unsigned char *)limit<start.bottom ? limit : start.bottom;
    tib->StackBase=(unsigned char *)base>start.top ? base : start.top;
    void *result=n64c_host_call_on_stack(start.top,start.entry,start.arg);
    tib->StackLimit=limit;
    tib->StackBase=base;
    return result;
}
int n64c_host_guest_thread(pthread_t *thread,void *stack,size_t bytes,void *(*entry)(void *),void *arg)
{
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr,stack ? 64u<<10 : bytes); /* the entry frames only, when the guest runs on its slot stack */
    int status;
    if (stack) {
        GuestStart *start=malloc(sizeof *start);
        if (!start) abort();
        *start=(GuestStart){entry,arg,stack,(unsigned char *)stack+bytes};
        status=pthread_create(thread,&attr,guest_start,start);
        if (status) free(start);
    } else {
        status=pthread_create(thread,&attr,entry,arg);
    }
    pthread_attr_destroy(&attr);
    return status;
}
#else
int n64c_host_guest_stack_reserve(size_t slot_bytes) { (void)slot_bytes; return 1; } /* the system places i386 stacks */
void *n64c_host_guest_stack(int slot,size_t bytes,size_t slot_bytes,size_t guard_bytes)
{
    (void)slot;(void)bytes;(void)slot_bytes;(void)guard_bytes;
    return NULL; /* i386 stores host pointers, which fit a guest word wherever the system places the stack */
}
int n64c_host_in_guest_stack(uintptr_t addr) { (void)addr; return 0; }
int n64c_host_guest_stack_range(uintptr_t *lo, uintptr_t *hi) { (void)lo; (void)hi; return 0; }
int n64c_host_guest_thread(pthread_t *thread,void *stack,size_t bytes,void *(*entry)(void *),void *arg)
{
    (void)stack;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr,bytes);
    const int status=pthread_create(thread,&attr,entry,arg);
    pthread_attr_destroy(&attr);
    return status;
}
#endif
/* Windows writes stderr to the log file itself: the program is a GUI process with no console to copy to, and a
 * file written by the process is complete even when it ends in a crash (a copying thread could lose the tail). */
void n64c_host_tee_stderr(const char *path)
{
    /* The program has no console, so the C runtime's stderr may be a closed stream: reopen it on the file itself. */
    if (!freopen(path,"wb",stderr)) return;
    setvbuf(stderr,NULL,_IONBF,0);
}
#endif /* _WIN32 */

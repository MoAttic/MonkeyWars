/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Linux backend of the host seam, process part (os/n64c_host.h): the guest stacks below 0x80000000 and the stderr tee. Kept
 * apart from os_posix.c, which needs the address-window module, so the scheduler links without it. */
#define _GNU_SOURCE
#include "n64c_host.h"
#if defined(__linux__)
#include <errno.h>
#include "stack_place.h"
#include "../core/sys_wake.h"
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>

int n64c_host_process_start(int argc, char **argv) { (void)argc; (void)argv; return -1; }
int n64c_host_run(int (*body)(int, char **), int argc, char **argv) { return body(argc, argv); }
/* A debugger holds the process: /proc/self/status names a tracer. */
int n64c_host_traced(void)
{
    char text[2048];
    const int fd = open("/proc/self/status", O_RDONLY | O_CLOEXEC);
    if (fd < 0) return 0;
    const ssize_t got = read(fd, text, sizeof text - 1);
    (void)close(fd);
    if (got <= 0) return 0;
    text[got] = 0;
    return n64c_host_tracer_in_status(text);
}

void n64c_host_sleep_until(const struct timespec *due)
{
    /* The pacing wait is cut short by a quit (sys_wake.h): poll the wake pipe's read end for the time left, so a window
     * that ran ahead of its clock (a seek to a poll, then a hold) does not sleep through SIGTERM. A readable pipe returns
     * at once, and the frame loop then closes. */
    for (;;) {
        struct timespec now,left;
        clock_gettime(CLOCK_MONOTONIC,&now);
        left.tv_sec=due->tv_sec-now.tv_sec;
        left.tv_nsec=due->tv_nsec-now.tv_nsec;
        if (left.tv_nsec<0) { left.tv_sec--;left.tv_nsec+=1000000000l; }
        if (left.tv_sec<0) return;
        struct pollfd wake={.fd=Sys_WakeFd(),.events=POLLIN};
        if (ppoll(&wake,1,&left,NULL)>0 && (wake.revents&POLLIN)) return;
    }
}

/* Each slot runs on its own stack (a guard below each) in one range below the guest windows, at 0x60000000 (between the i386
 * brk heap and the top-down mmap area) when it is free, so the host addresses the game stores in guest RAM (pointers to its
 * locals) are guest words and do not depend on host allocation order or ASLR. Anything that already holds 0x60000000 (a
 * library, the Android emulator's address space) moves the range to the nearest free one (os/stack_place.h). */
static unsigned char *guest_stacks;
static size_t guest_stacks_bytes;
static char stack_moved[192]; /* the line that names a moved range, written by the first n64c_host_guest_stack */
static int stack_take(void *context,uintptr_t at,size_t bytes)
{
    (void)context;
    void *got=mmap((void *)at,bytes,PROT_NONE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE|MAP_FIXED_NOREPLACE,-1,0);
    if (got==MAP_FAILED) return 0;
    if (got!=(void *)at) { (void)munmap(got,bytes);return 0; } /* a kernel before 4.17 reads the flag as a hint */
    return 1;
}
/* The lowest line of /proc/self/maps that overlaps [at, at+bytes) (the file lists mappings in address order). */
static int stack_busy(void *context,uintptr_t at,size_t bytes,uintptr_t *lo,uintptr_t *hi)
{
    (void)context;
    FILE *maps=fopen("/proc/self/maps","re");
    if (!maps) return 0;
    char line[256];
    int found=0,start=1;
    while (!found && fgets(line,sizeof line,maps)) {
        const int line_start=start;
        start=strchr(line,'\n')!=NULL; /* a long path continues on the next read: only a line's start names a range */
        unsigned long long a,b;
        if (!line_start || sscanf(line,"%llx-%llx",&a,&b)!=2) continue;
        if (a<(unsigned long long)at+bytes && b>at) {
            *lo=(uintptr_t)a;
            *hi=b>(unsigned long long)UINTPTR_MAX ? UINTPTR_MAX : (uintptr_t)b;
            found=1;
        }
    }
    fclose(maps);
    return found;
}
int n64c_host_guest_stack_reserve(size_t slot_bytes)
{
    if (guest_stacks) return 1;
    const N64cStackPlaceOps ops={NULL,stack_take,stack_busy};
    const size_t total=(size_t)N64C_GUEST_STACK_SLOTS*slot_bytes;
    const uintptr_t at=n64c_stack_place(&ops,total);
    if (!at) return 0;
    guest_stacks=(unsigned char *)at;
    guest_stacks_bytes=(total+N64C_STACK_GRANULE-1)&~(size_t)(N64C_STACK_GRANULE-1);
    if (at!=N64C_STACK_PREFERRED) {
        uintptr_t lo=0,hi=0;
        if (stack_busy(NULL,N64C_STACK_PREFERRED,total,&lo,&hi))
            snprintf(stack_moved,sizeof stack_moved,"guest-stack: 0x%08lx is taken (%#lx-%#lx is mapped), the guest thread stacks are at 0x%08lx",
                     (unsigned long)N64C_STACK_PREFERRED,(unsigned long)lo,(unsigned long)hi,(unsigned long)at);
        else
            snprintf(stack_moved,sizeof stack_moved,"guest-stack: 0x%08lx is taken, the guest thread stacks are at 0x%08lx",
                     (unsigned long)N64C_STACK_PREFERRED,(unsigned long)at);
    }
    return 1;
}
#if defined(__ANDROID__)
/* Android loads the game as a library into a process the emulator's goldfish address space and the GPU driver already use:
 * the stacks are held when the library loads, beside the guest windows (os_posix.c hold_windows). */
__attribute__((constructor)) static void hold_guest_stacks(void) { (void)n64c_host_guest_stack_reserve(N64C_GUEST_STACK_SLOT); }
#endif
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
    unsigned char *base=guest_stacks+(size_t)slot*slot_bytes+guard_bytes;
    if (mprotect(base,bytes,PROT_READ|PROT_WRITE)) abort();
    return base;
}
int n64c_host_in_guest_stack(uintptr_t addr)
{
    if (!guest_stacks || !guest_stacks_bytes) return 0;
    const uintptr_t base=(uintptr_t)guest_stacks;
    if (base>=(uintptr_t)0x80000000u || guest_stacks_bytes>(uintptr_t)0x80000000u-base) return 0;
    return addr>=base && addr-base<guest_stacks_bytes;
}

int n64c_host_guest_stack_range(uintptr_t *lo,uintptr_t *hi)
{
    if (!guest_stacks || !guest_stacks_bytes) return 0;
    const uintptr_t base=(uintptr_t)guest_stacks;
    if (base>=(uintptr_t)0x80000000u || guest_stacks_bytes>(uintptr_t)0x80000000u-base) return 0;
    *lo=base;
    *hi=base+guest_stacks_bytes;
    return 1;
}
static ucontext_t run_caller, run_guest;
static void (*run_fn)(void *);
static void *run_arg;
static void run_entry(void) { run_fn(run_arg); }
static void (*yield_fn)(void *);
static void *yield_arg;
static int yield_pending;
void n64c_host_run_on_stack(void *stack,size_t bytes,void (*fn)(void *),void *arg)
{
    if (!stack) {
        fn(arg);
        return;
    }
    run_fn=fn;
    run_arg=arg;
    if (getcontext(&run_guest)!=0) abort();
    run_guest.uc_stack.ss_sp=stack;
    run_guest.uc_stack.ss_size=bytes;
    run_guest.uc_link=&run_caller;
    makecontext(&run_guest,run_entry,0);
    for (;;) {
        if (swapcontext(&run_caller,&run_guest)!=0) abort();
        if (!yield_pending) break; /* the call ended */
        yield_pending=0;
        yield_fn(yield_arg); /* the game asked for a turn of the host: it goes on when the turn ends */
    }
}
void n64c_host_call_on_caller(void (*fn)(void *),void *arg)
{
    yield_fn=fn;
    yield_arg=arg;
    yield_pending=1;
    if (swapcontext(&run_guest,&run_caller)!=0) abort();
}

static pid_t tee_child;
static int original_stderr;

/* Returning from main must mean both destinations already have the final diagnostic. */
static void finish_tee(void)
{
    fflush(stderr);
    int restored;
    do {
        restored=dup2(original_stderr,STDERR_FILENO);
    } while (restored<0 && errno==EINTR);
    if (restored<0) close(STDERR_FILENO);
    close(original_stderr);
    while (waitpid(tee_child,NULL,0)<0 && errno==EINTR) {}
}

static void write_all(int fd,const char *buf,size_t size)
{
    while (size) {
        ssize_t n=write(fd,buf,size);
        if (n<0 && errno==EINTR) continue;
        if (n<=0) break;
        buf+=n;
        size-=(size_t)n;
    }
}

/* The child can still drain the pipe on a fatal exit. On normal exit the parent reaps it. */
void n64c_host_tee_stderr(const char *path)
{
    if (tee_child) return;
    if (fcntl(STDERR_FILENO,F_GETFD)<0 && errno==EBADF) {
        if (freopen(path,"w",stderr)) setvbuf(stderr,NULL,_IONBF,0);
        return;
    }
    int log=open(path,O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC,0644),fds[2];
    if (log<0) return;
    if (pipe(fds)) { close(log);return; }
    fflush(stderr);
    pid_t pid=fork();
    if (pid<0) { close(log);close(fds[0]);close(fds[1]);return; }
    if (!pid) {
        close(fds[1]);
        if (log!=STDIN_FILENO && fds[0]!=STDIN_FILENO) close(STDIN_FILENO);
        if (log!=STDOUT_FILENO && fds[0]!=STDOUT_FILENO) close(STDOUT_FILENO);
        signal(SIGINT,SIG_IGN);
        signal(SIGTERM,SIG_IGN);
        signal(SIGHUP,SIG_IGN);
        signal(SIGPIPE,SIG_IGN);
        char buf[4096];
        for (ssize_t n;(n=read(fds[0],buf,sizeof buf))!=0;) {
            if (n<0) {
                if (errno==EINTR) continue;
                break;
            }
            write_all(STDERR_FILENO,buf,(size_t)n);
            write_all(log,buf,(size_t)n);
        }
        _exit(0);
    }
    close(fds[0]);
    close(log);
    original_stderr=fcntl(STDERR_FILENO,F_DUPFD_CLOEXEC,3);
    if (original_stderr>=0 && atexit(finish_tee)==0) {
        tee_child=pid;
        if (dup2(fds[1],STDERR_FILENO)>=0) setvbuf(stderr,NULL,_IONBF,0);
    } else if (original_stderr>=0) {
        close(original_stderr);
    }
    close(fds[1]);
    if (!tee_child)
        while (waitpid(pid,NULL,0)<0 && errno==EINTR) {}
}
#endif /* __linux__ */

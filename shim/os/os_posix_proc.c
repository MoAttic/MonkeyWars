/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Linux backend of the host seam, process part (os/n64c_host.h): the fixed-address guest stacks and the stderr tee. Kept
 * apart from os_posix.c, which needs the address-window module, so the scheduler links without it. */
#define _GNU_SOURCE
#include "n64c_host.h"
#if defined(__linux__)
#include <errno.h>
#include "../core/n64c_wake.h"
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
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
    /* The pacing wait is cut short by a quit (n64c_wake.h): poll the wake pipe's read end for the time left, so a window
     * that ran ahead of its clock (a seek to a poll, then a hold) does not sleep through SIGTERM. A readable pipe returns
     * at once, and the frame loop then closes. */
    for (;;) {
        struct timespec now,left;
        clock_gettime(CLOCK_MONOTONIC,&now);
        left.tv_sec=due->tv_sec-now.tv_sec;
        left.tv_nsec=due->tv_nsec-now.tv_nsec;
        if (left.tv_nsec<0) { left.tv_sec--;left.tv_nsec+=1000000000l; }
        if (left.tv_sec<0) return;
        struct pollfd wake={.fd=n64c_wake_fd(),.events=POLLIN};
        if (ppoll(&wake,1,&left,NULL)>0 && (wake.revents&POLLIN)) return;
    }
}

/* Each slot runs on its own stack at a fixed host address (a guard page below each), so host addresses the game
 * stores in guest RAM (pointers to its locals) do not depend on host allocation order or ASLR. */
#define STACK_BASE ((uintptr_t)0x60000000u) /* between the i386 brk heap and the top-down mmap area; guest windows start at 0x80000000 */
static unsigned char *guest_stacks;
static size_t guest_stacks_bytes;
void *n64c_host_guest_stack(int slot,size_t bytes,size_t slot_bytes,size_t guard_bytes)
{
    if (!guest_stacks) {
        const size_t total=64u*slot_bytes;
        const int flags=MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE;
        void *at=mmap((void *)STACK_BASE,total,PROT_NONE,flags|MAP_FIXED_NOREPLACE,-1,0);
        if (at!=(void *)STACK_BASE) {
            const char *why=at==MAP_FAILED ? strerror(errno) : "the kernel placed it elsewhere";
            if (at!=MAP_FAILED) (void)munmap(at,total);
            /* The game keeps pointers to its stack locals in guest RAM, so a stack anywhere else would make every run
             * differ. A taken address is a launch error, named, never a run that only looks the same. */
            fprintf(stderr,"boot-missing: guest-stack-address (0x%08lx is taken: %s)\n",(unsigned long)STACK_BASE,why);
            fflush(stderr);
            _Exit(78);
        }
        guest_stacks=at;
        guest_stacks_bytes=total;
    }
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
int n64c_host_guest_thread(pthread_t *thread,void *stack,size_t bytes,void *(*entry)(void *),void *arg)
{
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    if (stack)
        pthread_attr_setstack(&attr,stack,bytes);
    else
        pthread_attr_setstacksize(&attr,bytes);
    const int status=pthread_create(thread,&attr,entry,arg);
    pthread_attr_destroy(&attr);
    return status;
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

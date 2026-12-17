/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The fixed-address guest thread stacks (os/n64c_host.h): the stack of a slot lies at its fixed host address, and a taken
 * address is a named launch stop (boot-missing: guest-stack-address, exit 78), never a stack placed elsewhere. Each case
 * runs in its own child so the stop can end it. */
#define _GNU_SOURCE
#include "../os/n64c_host.h"
#if defined(__linux__)
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

enum { SLOT_BYTES = 0x100000, STACK_BYTES = 0x20000, GUARD_BYTES = 0x10000 };
#define FIXED_BASE ((uintptr_t)0x60000000u)

static int checks;
#define CHECK(value) do { checks++; if (!(value)) { fprintf(stderr, "FAIL guest_stack:%d: %s\n", __LINE__, #value); _exit(1); } } while (0)

/* Runs body in a child and returns its exit status, with what it wrote to stderr in text. */
static int child(void (*body)(void), char *text, size_t cap)
{
    int fds[2];
    if (pipe(fds) != 0) return -1;
    const pid_t pid = fork();
    if (pid == 0) {
        close(fds[0]);
        dup2(fds[1], STDERR_FILENO);
        body();
        _exit(0);
    }
    close(fds[1]);
    size_t used = 0;
    ssize_t got;
    while (used + 1 < cap && (got = read(fds[0], text + used, cap - 1 - used)) > 0) used += (size_t)got;
    text[used] = 0;
    close(fds[0]);
    int status = 0;
    if (waitpid(pid, &status, 0) != pid) return -1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
}

static void free_address(void)
{
    unsigned char *stack = n64c_host_guest_stack(0, STACK_BYTES, SLOT_BYTES, GUARD_BYTES);
    CHECK(stack == (unsigned char *)FIXED_BASE + GUARD_BYTES);
    stack[0] = 1;
    stack[STACK_BYTES - 1] = 2;
    CHECK(n64c_host_in_guest_stack((uintptr_t)stack) && !n64c_host_in_guest_stack(FIXED_BASE - 1));
    unsigned char *second = n64c_host_guest_stack(1, STACK_BYTES, SLOT_BYTES, GUARD_BYTES);
    CHECK(second == stack + SLOT_BYTES);
}

static void taken_address(void)
{
    void *block = mmap((void *)FIXED_BASE, 0x1000, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    CHECK(block == (void *)FIXED_BASE);
    (void)n64c_host_guest_stack(0, STACK_BYTES, SLOT_BYTES, GUARD_BYTES);
    _exit(0); /* reached only when the stack floated: the parent reads exit 0 as the failure */
}

/* The program image is linked at a fixed address, as the game's is (cmake/decomp.cmake links -no-pie). A position-independent
 * image goes wherever the kernel's randomization puts it, and on i386 that range reaches the fixed stack range: a guest
 * thread test would then stop on guest-stack-address in some runs and pass in others. ELF e_type: 2 fixed, 3 relocatable. */
static void fixed_image(void)
{
    unsigned char header[18];
    const int fd = open("/proc/self/exe", O_RDONLY);
    CHECK(fd >= 0);
    CHECK(read(fd, header, sizeof header) == (ssize_t)sizeof header);
    close(fd);
    CHECK(memcmp(header, "\177ELF", 4) == 0);
    CHECK((header[16] | header[17] << 8) == 2);
}

int main(void)
{
    char text[512];
    fixed_image();
    CHECK(child(free_address, text, sizeof text) == 0);
    CHECK(child(taken_address, text, sizeof text) == 78);
    CHECK(strstr(text, "boot-missing: guest-stack-address") != NULL);
    printf("guest_stack: %d checks\n", checks);
    return 0;
}
#else
int main(void) { return 0; }
#endif

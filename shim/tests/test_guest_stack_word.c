/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A guest thread's locals have guest words. The game keeps pointers to its stack locals in guest records (the placed object
 * walk links nodes of a local array through 32-bit words), so on a 64-bit host every guest thread must run on a slot stack the
 * guest word encoding covers, and a word must lead back to the same local. No POSIX process calls: the same file runs on Linux
 * and on Windows (under wine when cross built). A 32-bit host stores host pointers and has nothing to encode. */
#include "../core/n64c_internal.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef _WIN32
/* The game's named stop (boot/missing.c), which the shim names without a weak reference on Windows (n64c_diag.h). */
long long n64c_boot_missing(const char *symbol)
{
    fprintf(stderr,"boot-missing: %s\n",symbol);
    _Exit(78);
}
#endif

#if __SIZEOF_POINTER__ > 4
static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr,"FAIL:%d:%s\n",__LINE__,#x); exit(1); } } while (0)

extern unsigned int n64c_guest_word(const void *host);
extern void *n64c_guest_pointer(unsigned int word);

static OSThread first, second;
static unsigned seen;

static void local_words(void *arg)
{
    volatile int local[4] = {1, 2, 3, 4};
    const unsigned int word = n64c_guest_word((const void *)&local[2]);
    CHECK(word != 0);
    CHECK(n64c_guest_pointer(word) == (void *)&local[2]);
    CHECK(n64c_guest_word((const void *)&local[3]) == word + sizeof local[0]);
    seen |= (unsigned)(uintptr_t)arg;
}

int main(void)
{
    n64c_sched_reset();
    osCreateThread(&first, 1, local_words, (void *)1, NULL, 20);
    osCreateThread(&second, 2, local_words, (void *)2, NULL, 10);
    osStartThread(&first);
    osStartThread(&second);
    n64c_sched_run_idle();
    CHECK(seen == 3 && n64c_sched_alive() == 0);
    n64c_sched_reset();
    printf("guest stack words checks=%u; two guest threads\n", checks);
    return 0;
}
#else
int main(void)
{
    printf("guest stack words: a 32-bit host stores host pointers\n");
    return 0;
}
#endif

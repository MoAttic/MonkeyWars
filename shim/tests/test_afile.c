/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The background file writer: a save returns at once, the file is replaced whole or not at all, a burst of saves for one
 * file is one write, and the shutdown leaves nothing unwritten. Nothing here waits on a clock: the writer is held and
 * released with a gate. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "../../code/afile/native_afile.h"
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

/* Not the test's own name: ctest runs in the build folder, where n64c_test_afile is the test binary itself. */
static const char *dir = "n64c_test_afile.d";
static const char *path = "n64c_test_afile.d/save.bin";
static const char *tmp = "n64c_test_afile.d/save.bin.tmp";

static int slurp(const char *p, char *out, size_t cap)
{
    FILE *f = fopen(p, "rb");
    if (!f)
        return -1;
    size_t n = fread(out, 1, cap - 1, f);
    fclose(f);
    out[n] = 0;
    return (int)n;
}

/* A commit the test holds: it records what it was given and waits at the gate until the test opens it. */
static pthread_mutex_t gate_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t gate_cv = PTHREAD_COND_INITIALIZER;
static int gate_open, entered, commits, fail_next;
static char seen[8][64];
static int seen_has_base[8];
static char seen_base[8][64];
static int gated_commit(const char *p, const void *data, size_t length, const void *base, size_t base_length,
                        int has_base)
{
    (void)p;
    pthread_mutex_lock(&gate_lock);
    int idx = commits < 8 ? commits : 7;
    snprintf(seen[idx], sizeof seen[0], "%.*s", (int)length, (const char *)data);
    seen_has_base[idx] = has_base;
    snprintf(seen_base[idx], sizeof seen_base[0], "%.*s", (int)(has_base > 0 ? base_length : 0),
             has_base > 0 && base ? (const char *)base : "");
    commits++;
    entered = 1;
    pthread_cond_broadcast(&gate_cv);
    while (!gate_open)
        pthread_cond_wait(&gate_cv, &gate_lock);
    int fail = 0;
    if (fail_next > 0) {
        fail_next--;
        fail = 1;
    }
    pthread_mutex_unlock(&gate_lock);
    if (fail) {
        errno = EIO;
        return -1;
    }
    return 0;
}
static void wait_entered(void)
{
    pthread_mutex_lock(&gate_lock);
    while (!entered)
        pthread_cond_wait(&gate_cv, &gate_lock);
    pthread_mutex_unlock(&gate_lock);
}
static void open_gate(void)
{
    pthread_mutex_lock(&gate_lock);
    gate_open = 1;
    pthread_cond_broadcast(&gate_cv);
    pthread_mutex_unlock(&gate_lock);
}

static int put(const char *p, const char *text, NativeAFileJob **job)
{
    *job = native_afile_submit(p, text, strlen(text), NULL, 0, NATIVE_AFILE_UNCHECKED, native_afile_replace);
    return *job != NULL;
}

int main(void)
{
    char got[256];
    NativeAFileJob *job;
    remove(tmp);
    rmdir(tmp);
    remove(path);
    rmdir(dir);
    CHECK(mkdir(dir, 0777) == 0);

    /* atomic persistence: the file is whole after the save, no staging file is left, the old file's mode is kept */
    CHECK(put(path, "first", &job));
    CHECK(native_afile_wait(job) == 0);
    native_afile_release(job);
    CHECK(slurp(path, got, sizeof got) == 5 && !strcmp(got, "first"));
    CHECK(access(tmp, F_OK) != 0);
    CHECK(chmod(path, 0640) == 0);
    CHECK(put(path, "second", &job) && native_afile_wait(job) == 0);
    native_afile_release(job);
    struct stat st;
    CHECK(stat(path, &st) == 0 && (st.st_mode & 07777) == 0640);

    /* a save that fails leaves the old file whole and reports it */
    CHECK(mkdir(tmp, 0777) == 0); /* a folder in the staging name fails the open for any user */
    CHECK(put(path, "lost", &job));
    CHECK(native_afile_wait(job) != 0);
    native_afile_release(job);
    CHECK(slurp(path, got, sizeof got) == 6 && !strcmp(got, "second"));
    CHECK(native_afile_flush() == -1); /* the failure is reported once ... */
    CHECK(native_afile_flush() == 0);  /* ... and then it is told */
    CHECK(rmdir(tmp) == 0);

    /* a stale staging file from a run that died is overwritten, never read as the save */
    {
        FILE *f = fopen(tmp, "wb");
        CHECK(f != NULL);
        fputs("torn", f);
        fclose(f);
    }
    CHECK(put(path, "third", &job) && native_afile_wait(job) == 0);
    native_afile_release(job);
    CHECK(slurp(path, got, sizeof got) == 5 && !strcmp(got, "third") && access(tmp, F_OK) != 0);

    /* write coalescing: while the first save is held in the writer, a burst of saves for the same file is queued. The
     * caller never waits, a reader sees the newest bytes, and the burst is one write of the last bytes. */
    NativeAFileStats before, after;
    native_afile_stats(&before);
    NativeAFileJob *held = native_afile_submit(path, "held", 4, NULL, 0, NATIVE_AFILE_UNCHECKED, gated_commit);
    CHECK(held != NULL);
    wait_entered(); /* the writer is inside the first save, and stays there */
    NativeAFileJob *burst[5];
    char text[16];
    for (int i = 0; i < 5; i++) {
        snprintf(text, sizeof text, "burst%d", i);
        burst[i] = native_afile_submit(path, text, strlen(text), NULL, 0, NATIVE_AFILE_UNCHECKED, gated_commit);
        CHECK(burst[i] != NULL);
        CHECK(native_afile_poll(burst[i], NULL) > 0); /* queued, not written, and the call came back */
    }
    void *peek = NULL;
    size_t peek_length = 0;
    CHECK(native_afile_peek(path, &peek, &peek_length) && peek_length == 6 && !memcmp(peek, "burst4", 6));
    free(peek);
    CHECK(native_afile_poll(held, NULL) > 0);
    open_gate();
    CHECK(native_afile_flush() == 0);
    CHECK(native_afile_wait(held) == 0);
    for (int i = 0; i < 5; i++) {
        CHECK(native_afile_wait(burst[i]) == 0); /* every caller's handle resolves with the one write */
        native_afile_release(burst[i]);
    }
    native_afile_release(held);
    native_afile_stats(&after);
    CHECK(commits == 2 && !strcmp(seen[0], "held") && !strcmp(seen[1], "burst4"));
    CHECK(after.submitted - before.submitted == 6 && after.coalesced - before.coalesced == 4);
    CHECK(after.committed - before.committed == 2);
    CHECK(native_afile_peek(path, &peek, &peek_length) == 0); /* nothing is queued once it is written */

    /* the gated commits wrote nothing: the file still holds the last real save */
    CHECK(slurp(path, got, sizeof got) == 5 && !strcmp(got, "third"));

    /* base rollback on failure: when a running job fails, a successor job whose base came from peeking it inherits
     * the failed job's base instead of the uncommitted bytes (both queued behind it and submitted right after). */
    gate_open = entered = commits = 0;
    fail_next = 1;
    held = native_afile_submit(path, "v1", 2, NULL, 0, 0, gated_commit);
    CHECK(held != NULL);
    wait_entered();
    NativeAFileJob *follow = native_afile_submit(path, "v2", 2, "v1", 2, 1, gated_commit);
    CHECK(follow != NULL);
    open_gate();
    CHECK(native_afile_wait(held) != 0);
    CHECK(native_afile_wait(follow) == 0);
    native_afile_release(held);
    native_afile_release(follow);
    CHECK(native_afile_flush() == -1);
    CHECK(commits == 2 && seen_has_base[0] == 0 && seen_has_base[1] == 0);

    gate_open = entered = commits = 0;
    fail_next = 1;
    held = native_afile_submit(path, "v3", 2, NULL, 0, 0, gated_commit);
    CHECK(held != NULL);
    wait_entered();
    open_gate();
    CHECK(native_afile_wait(held) != 0);
    native_afile_release(held);
    CHECK(native_afile_flush() == -1);
    follow = native_afile_submit(path, "v4", 2, "v3", 2, 1, gated_commit);
    CHECK(follow != NULL && native_afile_wait(follow) == 0);
    native_afile_release(follow);
    CHECK(native_afile_flush() == 0);
    CHECK(commits == 2 && seen_has_base[0] == 0 && seen_has_base[1] == 0);

    /* clean shutdown: saves still queued when the writer is stopped are on the disk when the shutdown returns */
    remove(path);
    gate_open = entered = commits = 0;
    held = native_afile_submit(path, "held", 4, NULL, 0, NATIVE_AFILE_UNCHECKED, gated_commit);
    wait_entered();
    CHECK(put(path, "queued-1", &job));
    native_afile_release(job);
    CHECK(put(path, "queued-2", &job));
    native_afile_release(job);
    char other[128];
    snprintf(other, sizeof other, "%s.other", path);
    CHECK(put(other, "other-file", &job));
    native_afile_release(job);
    open_gate();
    native_afile_shutdown(); /* returns only when the queue is on the disk */
    CHECK(slurp(other, got, sizeof got) == 10 && !strcmp(got, "other-file"));
    native_afile_release(held);
    /* the gated commit never wrote the file: the replace commit of the last save did, with the last bytes */
    CHECK(slurp(path, got, sizeof got) == 8 && !strcmp(got, "queued-2"));
    CHECK(access(tmp, F_OK) != 0);

    /* the writer starts again after a shutdown */
    CHECK(put(path, "again", &job) && native_afile_wait(job) == 0);
    native_afile_release(job);
    CHECK(slurp(path, got, sizeof got) == 5 && !strcmp(got, "again"));
    native_afile_shutdown();

    remove(path);
    remove(other);
    rmdir(dir);
    if (fails) { printf("%d failures\n", fails); return 1; }
    printf("test_afile ok\n");
    return 0;
}
#else
int main(void) { return 0; }
#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "native_afile.h"
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

struct NativeAFileJob {
    struct NativeAFileJob *next;
    char *path;
    unsigned char *data, *base;
    size_t length, base_length;
    int has_base;
    NativeAFileCommit commit;
    int state, error; /* 1 queued or running, 0 committed, -1 failed */
    int refs;
};

typedef struct {
    char *path;
    unsigned char *data, *base;
    size_t length, base_length;
    int has_base;
} FailedBase;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t work = PTHREAD_COND_INITIALIZER; /* the writer waits here for a save */
static pthread_cond_t idle = PTHREAD_COND_INITIALIZER; /* a save finished */
static NativeAFileJob *head, *tail, *running;
static pthread_t writer;
static int started, stopping, failed_since_flush, exit_hooked;
static NativeAFileStats stats;
static char last_failed[4096];
static int last_failed_error;
static FailedBase last_failed_base;

static int bytes_equal(const void *a, size_t a_len, const void *b, size_t b_len)
{
    return a_len == b_len && (!a_len || !memcmp(a, b, a_len));
}
static void clear_failed_base(void) /* lock held */
{
    free(last_failed_base.path);
    free(last_failed_base.data);
    free(last_failed_base.base);
    memset(&last_failed_base, 0, sizeof last_failed_base);
}

static void job_unref(NativeAFileJob *job) /* lock held */
{
    if (--job->refs > 0)
        return;
    free(job->path);
    free(job->data);
    free(job->base);
    free(job);
}
static unsigned char *copy_bytes(const void *bytes, size_t length)
{
    unsigned char *copy = malloc(length ? length : 1);
    if (copy && length)
        memcpy(copy, bytes, length);
    return copy;
}
static void record_failed_base(const NativeAFileJob *job) /* lock held */
{
    clear_failed_base();
    if (job->has_base < 0)
        return;
    char *path = (char *)copy_bytes(job->path, strlen(job->path) + 1);
    unsigned char *data = copy_bytes(job->data, job->length);
    unsigned char *base = job->has_base > 0 ? copy_bytes(job->base, job->base_length) : NULL;
    if (!path || !data || (job->has_base > 0 && !base)) {
        free(path);
        free(data);
        free(base);
        return;
    }
    last_failed_base.path = path;
    last_failed_base.data = data;
    last_failed_base.length = job->length;
    last_failed_base.base = base;
    last_failed_base.base_length = job->has_base > 0 ? job->base_length : 0;
    last_failed_base.has_base = job->has_base;
}
/* A queued save whose base came from peeking a job that then failed must check against what the failed job expected on
 * disk, not the failed job's uncommitted bytes. */
static void rollback_queued_base(const NativeAFileJob *failed) /* lock held */
{
    if (failed->has_base < 0)
        return;
    for (NativeAFileJob *j = head; j; j = j->next) {
        if (strcmp(j->path, failed->path) || j->has_base <= 0)
            continue;
        if (!bytes_equal(j->base, j->base_length, failed->data, failed->length))
            continue;
        unsigned char *base = failed->has_base > 0 ? copy_bytes(failed->base, failed->base_length) : NULL;
        if (failed->has_base > 0 && !base)
            return;
        free(j->base);
        j->base = base;
        j->base_length = failed->has_base > 0 ? failed->base_length : 0;
        j->has_base = failed->has_base;
    }
}
/* Commit a save and record how it went. The lock is not held on entry. */
static void commit_job(NativeAFileJob *job)
{
    errno = 0;
    int result = job->commit(job->path, job->data, job->length, job->base, job->base_length, job->has_base);
    int saved = errno ? errno : EIO;
    pthread_mutex_lock(&lock);
    job->state = result == 0 ? 0 : -1;
    job->error = result == 0 ? 0 : saved;
    if (result == 0) {
        stats.committed++;
        if (!strcmp(last_failed, job->path))
            last_failed[0] = 0;
        if (last_failed_base.path && !strcmp(last_failed_base.path, job->path))
            clear_failed_base();
    } else {
        stats.failed++;
        failed_since_flush = 1;
        rollback_queued_base(job);
        record_failed_base(job);
        if (strcmp(last_failed, job->path) || last_failed_error != saved) { /* a retry that fails alike is not said twice */
            fprintf(stderr, "n64c: cannot save %s: %s\n", job->path, strerror(saved));
            snprintf(last_failed, sizeof last_failed, "%s", job->path);
            last_failed_error = saved;
        }
    }
    if (running == job)
        running = NULL;
    job_unref(job);
    pthread_cond_broadcast(&idle);
    pthread_mutex_unlock(&lock);
}
static void *writer_main(void *arg)
{
    (void)arg;
    pthread_mutex_lock(&lock);
    for (;;) {
        while (!head && !stopping)
            pthread_cond_wait(&work, &lock);
        if (!head)
            break; /* stopping, and the queue is empty */
        NativeAFileJob *job = head;
        head = job->next;
        if (!head)
            tail = NULL;
        job->next = NULL;
        running = job;
        pthread_mutex_unlock(&lock);
        commit_job(job);
        pthread_mutex_lock(&lock);
    }
    pthread_mutex_unlock(&lock);
    return NULL;
}
static int start_writer(void) /* lock held */
{
    if (started)
        return 0;
    stopping = 0;
    if (pthread_create(&writer, NULL, writer_main, NULL) != 0)
        return -1;
    started = 1;
    if (!exit_hooked) {
        exit_hooked = 1;
        atexit(native_afile_shutdown);
    }
    return 0;
}
static NativeAFileJob *job_new(const char *path, const void *data, size_t length, const void *base, size_t base_length,
                             int has_base, NativeAFileCommit commit)
{
    NativeAFileJob *job = calloc(1, sizeof *job);
    if (!job)
        return NULL;
    job->path = (char *)copy_bytes(path, strlen(path) + 1);
    job->data = copy_bytes(data, length);
    job->base = has_base > 0 ? copy_bytes(base, base_length) : NULL;
    if (!job->path || !job->data || (has_base > 0 && !job->base)) {
        free(job->path);
        free(job->data);
        free(job->base);
        free(job);
        return NULL;
    }
    job->length = length;
    job->base_length = has_base > 0 ? base_length : 0;
    job->has_base = has_base;
    job->commit = commit;
    job->state = 1;
    job->refs = 2; /* the caller's handle and the queue's */
    return job;
}
NativeAFileJob *native_afile_submit(const char *path, const void *data, size_t length, const void *base,
                                size_t base_length, int has_base, NativeAFileCommit commit)
{
    pthread_mutex_lock(&lock);
    stats.submitted++;
    for (NativeAFileJob *j = head; j; j = j->next) { /* the running save has begun: only a waiting one takes new bytes */
        if (strcmp(j->path, path))
            continue;
        unsigned char *fresh = copy_bytes(data, length);
        if (!fresh)
            break;
        free(j->data);
        j->data = fresh;
        j->length = length;
        j->refs++;
        stats.coalesced++;
        pthread_mutex_unlock(&lock);
        return j;
    }
    /* If the caller peeked a save that failed before this submit took the lock, check against that failed save's
     * real on-disk base instead of its uncommitted bytes. */
    if (!(running && !strcmp(running->path, path)) && has_base > 0 && last_failed_base.path &&
        !strcmp(last_failed_base.path, path) &&
        bytes_equal(base, base_length, last_failed_base.data, last_failed_base.length)) {
        base = last_failed_base.base;
        base_length = last_failed_base.base_length;
        has_base = last_failed_base.has_base;
    }
    NativeAFileJob *job = job_new(path, data, length, base, base_length, has_base, commit);
    if (!job) {
        pthread_mutex_unlock(&lock);
        return NULL;
    }
    if (start_writer() != 0) { /* no thread: the save is made here, as it was before the writer existed */
        pthread_mutex_unlock(&lock);
        commit_job(job);
        return job;
    }
    if (tail)
        tail->next = job;
    else
        head = job;
    tail = job;
    pthread_cond_signal(&work);
    pthread_mutex_unlock(&lock);
    return job;
}
int native_afile_poll(NativeAFileJob *job, int *errno_out)
{
    pthread_mutex_lock(&lock);
    int state = job->state;
    if (errno_out)
        *errno_out = job->error;
    pthread_mutex_unlock(&lock);
    return state;
}
int native_afile_wait(NativeAFileJob *job)
{
    pthread_mutex_lock(&lock);
    while (job->state > 0)
        pthread_cond_wait(&idle, &lock);
    int state = job->state, error = job->error;
    pthread_mutex_unlock(&lock);
    errno = error;
    return state == 0 ? 0 : -1;
}
void native_afile_release(NativeAFileJob *job)
{
    if (!job)
        return;
    pthread_mutex_lock(&lock);
    job_unref(job);
    pthread_mutex_unlock(&lock);
}
int native_afile_peek(const char *path, void **data, size_t *length)
{
    int found = 0;
    pthread_mutex_lock(&lock);
    NativeAFileJob *newest = running && !strcmp(running->path, path) ? running : NULL;
    for (NativeAFileJob *j = head; j; j = j->next)
        if (!strcmp(j->path, path))
            newest = j;
    if (newest) {
        unsigned char *copy = copy_bytes(newest->data, newest->length);
        if (copy) {
            *data = copy;
            *length = newest->length;
            found = 1;
        }
    }
    pthread_mutex_unlock(&lock);
    return found;
}
int native_afile_flush(void)
{
    pthread_mutex_lock(&lock);
    while (head || running)
        pthread_cond_wait(&idle, &lock);
    int failed = failed_since_flush;
    failed_since_flush = 0;
    pthread_mutex_unlock(&lock);
    return failed ? -1 : 0;
}
void native_afile_shutdown(void)
{
    pthread_mutex_lock(&lock);
    if (!started) {
        pthread_mutex_unlock(&lock);
        return;
    }
    stopping = 1;
    pthread_cond_signal(&work);
    pthread_t thread = writer;
    pthread_mutex_unlock(&lock);
    pthread_join(thread, NULL); /* the writer drains the queue before it returns */
    pthread_mutex_lock(&lock);
    started = 0;
    stopping = 0;
    if (head && start_writer() != 0) { /* a save that arrived while the writer was leaving */
        NativeAFileJob *job = head;
        head = tail = NULL;
        while (job) {
            NativeAFileJob *next = job->next;
            job->next = NULL;
            pthread_mutex_unlock(&lock);
            commit_job(job);
            pthread_mutex_lock(&lock);
            job = next;
        }
    }
    if (!head && !running)
        clear_failed_base();
    pthread_mutex_unlock(&lock);
}
void native_afile_stats(NativeAFileStats *out)
{
    pthread_mutex_lock(&lock);
    *out = stats;
    pthread_mutex_unlock(&lock);
}

#ifndef _WIN32
/* The folder of path, written into folder. Only POSIX needs it, to sync the folder after a rename. */
static void folder_of(const char *path, char *folder, size_t size)
{
    snprintf(folder, size, "%s", path);
    char *slash = strrchr(folder, '/');
    if (!slash)
        snprintf(folder, size, ".");
    else if (slash == folder)
        slash[1] = 0;
    else
        *slash = 0;
}
#endif
int native_afile_replace(const char *path, const void *data, size_t length, const void *base, size_t base_length,
                       int has_base)
{
    (void)base;
    (void)base_length;
    (void)has_base;
    char tmp[4096 + 8];
    if (snprintf(tmp, sizeof tmp, "%s.tmp", path) >= (int)sizeof tmp) {
        errno = ENAMETOOLONG;
        return -1;
    }
    FILE *f = fopen(tmp, "wb");
    if (!f)
        return -1;
    int ok = fwrite(data, 1, length, f) == length && fflush(f) == 0;
    if (ok) {
#ifdef _WIN32
        ok = _commit(_fileno(f)) == 0;
#else
        ok = fsync(fileno(f)) == 0;
#endif
    }
    int saved = errno;
    if (fclose(f) != 0 && ok) {
        ok = 0;
        saved = errno;
    }
#ifndef _WIN32
    struct stat st;
    if (ok && stat(path, &st) == 0)
        (void)chmod(tmp, st.st_mode & 07777); /* the replacement keeps the old file's permissions */
#endif
    if (ok) {
#ifdef _WIN32
        ok = MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
        if (!ok)
            saved = EIO;
#else
        ok = rename(tmp, path) == 0;
        saved = errno;
#endif
    }
    if (!ok) {
        remove(tmp);
        errno = saved;
        return -1;
    }
#ifndef _WIN32
    char folder[4096];
    folder_of(path, folder, sizeof folder);
    int dir = open(folder, O_RDONLY);
    if (dir >= 0) {
        (void)fsync(dir); /* best effort: the file is already whole and in place */
        close(dir);
    }
#endif
    return 0;
}

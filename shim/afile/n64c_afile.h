/* SPDX-License-Identifier: GPL-3.0-or-later */
/* n64c_afile: the background file writer. A save is handed over as bytes and returns at once. One writer thread runs
 * each save's commit function (the atomic replace, the fsync) so the game and window threads never wait on a disk or
 * a share. Saves for one path that are still waiting are coalesced: the newest bytes replace the older ones, so a
 * burst of saves is one write. A flush or the shutdown waits for every save to be committed. */
#ifndef N64C_AFILE_H
#define N64C_AFILE_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Replaces the whole file at path with data. Runs on the writer thread. base is what the caller read from the file
 * before it made data: has_base 1 the file must still hold those bytes, 0 the file must not exist, -1 no check.
 * Returns 0, or -1 with errno set. */
typedef int (*N64cAFileCommit)(const char *path, const void *data, size_t length, const void *base, size_t base_length,
                               int has_base);
typedef struct N64cAFileJob N64cAFileJob;
#define N64C_AFILE_UNCHECKED (-1)

/* Queues a save and returns a handle (give it to n64c_afile_release), or NULL when memory is gone. A save for the
 * same path that has not started yet takes the newest data and keeps the oldest base. */
N64cAFileJob *n64c_afile_submit(const char *path, const void *data, size_t length, const void *base,
                                size_t base_length, int has_base, N64cAFileCommit commit);
/* 1 while the save is queued or running, 0 when committed, -1 when it failed (errno_out gets the errno). */
int n64c_afile_poll(N64cAFileJob *job, int *errno_out);
/* Blocks until the save is committed (0) or failed (-1, errno set). */
int n64c_afile_wait(N64cAFileJob *job);
void n64c_afile_release(N64cAFileJob *job);
/* The newest bytes queued or running for path (malloc'd, free it), so a reader sees its own saves. 0 when none. */
int n64c_afile_peek(const char *path, void **data, size_t *length);
/* Waits until every queued save is committed. Returns -1 when any save failed since the last flush, else 0. */
int n64c_afile_flush(void);
/* Flushes, then stops the writer thread. A later submit starts it again. Also runs at exit. */
void n64c_afile_shutdown(void);
typedef struct {
    unsigned long submitted, coalesced, committed, failed;
} N64cAFileStats;
void n64c_afile_stats(N64cAFileStats *out);

/* The commit for a plain file: PATH.tmp in the same folder is written and flushed to the disk, renamed over PATH, and
 * the folder is flushed, so a stop at any point leaves the old file or the new one, never a torn one. The new file
 * keeps the old file's permissions. */
int n64c_afile_replace(const char *path, const void *data, size_t length, const void *base, size_t base_length,
                       int has_base);
#ifdef __cplusplus
}
#endif
#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _GNU_SOURCE /* the cores of a process */
#include "soft/soft_pool.h"

#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>

/* One lock guards everything. A part is claimed and counted under it, so a thread that wakes late
 * finds no part left and never touches work that is over. */
struct SoftPool {
    pthread_mutex_t lock;
    pthread_cond_t wake; /* a part is free, or the pool stops */
    pthread_cond_t done; /* the last part has ended */
    MoTechWork work;
    void *context;
    uint32_t parts, claimed, ended;
    bool stops;
    uint32_t started; /* threads beside the caller of a run */
    pthread_t threads[MOTECH_WORKERS_MOST];
};

/** Ends the program when a lock failed, which a live pool never sees. */
static void must(int failed) {
    if (failed != 0)
        abort();
}

/** The cores that the group of the process gets, rounded up, and the most of a pool without a
 * limit. */
static uint32_t group_cores(void) {
    FILE *limit = fopen("/sys/fs/cgroup/cpu.max", "re");
    if (limit == nullptr)
        return MOTECH_WORKERS_MOST;
    char line[64] = "";
    const bool filled = fgets(line, sizeof line, limit) != nullptr;
    const bool read = fclose(limit) == 0 && filled;
    char *rest = line;
    const unsigned long quota = read ? strtoul(line, &rest, 10) : 0; /* max is no number */
    const unsigned long period = strtoul(rest, nullptr, 10);
    if (quota == 0 || period == 0 || quota / period >= MOTECH_WORKERS_MOST)
        return MOTECH_WORKERS_MOST;
    return (uint32_t)((quota + period - 1u) / period);
}

uint32_t Soft_PoolCores(void) {
    cpu_set_t cores;
    must(sched_getaffinity(0, sizeof cores, &cores));
    const uint32_t count = (uint32_t)CPU_COUNT(&cores);
    const uint32_t most = group_cores();
    return count < most ? count : most;
}

/** Does parts until none is left. The caller holds the lock. */
static void take_parts(SoftPool *pool) {
    while (pool->claimed < pool->parts) {
        const uint32_t part = pool->claimed++;
        const MoTechWork work = pool->work;
        void *context = pool->context;
        must(pthread_mutex_unlock(&pool->lock));
        work(context, part);
        must(pthread_mutex_lock(&pool->lock));
        if (++pool->ended == pool->parts)
            must(pthread_cond_signal(&pool->done));
    }
}

/** The body of a thread. */
static void *serve(void *user) {
    SoftPool *pool = user;
    must(pthread_mutex_lock(&pool->lock));
    while (!pool->stops) {
        take_parts(pool);
        if (!pool->stops)
            must(pthread_cond_wait(&pool->wake, &pool->lock));
    }
    must(pthread_mutex_unlock(&pool->lock));
    return nullptr;
}

/** Shares a piece of work and returns after its last part. */
static void run_work(void *self, MoTechWork work, void *context, uint32_t parts) {
    SoftPool *pool = self;
    must(pthread_mutex_lock(&pool->lock));
    pool->work = work;
    pool->context = context;
    pool->claimed = 0;
    pool->ended = 0;
    pool->parts = parts;
    must(pthread_cond_broadcast(&pool->wake));
    take_parts(pool);
    while (pool->ended < pool->parts)
        must(pthread_cond_wait(&pool->done, &pool->lock));
    must(pthread_mutex_unlock(&pool->lock));
}

SoftPool *Soft_PoolCreate(uint32_t threads) {
    if (threads < 1 || threads > MOTECH_WORKERS_MOST)
        return nullptr;
    SoftPool *pool = calloc(1, sizeof *pool);
    if (pool == nullptr)
        return nullptr;
    must(pthread_mutex_init(&pool->lock, nullptr));
    must(pthread_cond_init(&pool->wake, nullptr));
    must(pthread_cond_init(&pool->done, nullptr));
    while (pool->started + 1u < threads) {
        if (pthread_create(&pool->threads[pool->started], nullptr, serve, pool) != 0) {
            Soft_PoolDestroy(pool);
            return nullptr;
        }
        pool->started++;
    }
    return pool;
}

void Soft_PoolDestroy(SoftPool *pool) {
    if (pool == nullptr)
        return;
    must(pthread_mutex_lock(&pool->lock));
    pool->stops = true;
    must(pthread_cond_broadcast(&pool->wake));
    must(pthread_mutex_unlock(&pool->lock));
    for (uint32_t i = 0; i < pool->started; i++)
        must(pthread_join(pool->threads[i], nullptr));
    must(pthread_cond_destroy(&pool->done));
    must(pthread_cond_destroy(&pool->wake));
    must(pthread_mutex_destroy(&pool->lock));
    free(pool);
}

MoTechWorkers Soft_PoolWorkers(SoftPool *pool) {
    return (MoTechWorkers){.table = MOTECH_TABLE_HEADER(MoTechWorkers),
                           .self = pool,
                           .threads = pool->started + 1u,
                           .run = run_work};
}

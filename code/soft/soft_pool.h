/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The threads of the software picture, which takes them as the worker table of the engine
 * (motech/workers.h) and starts none itself. The pool stands on the threads of POSIX alone, so the
 * Tiny benchmark needs no other library for it.
 */
#ifndef SOFT_POOL_H
#define SOFT_POOL_H

#include <stdint.h>

#include "motech/workers.h"

/** A fixed number of threads that share one piece of work at a time. */
typedef struct SoftPool SoftPool;

/**
 * Counts the processor cores this process may use: those it may run on, or fewer when its group has
 * a limit (cpu.max). A container may hide that limit from it.
 * @return The count, from 1 to MOTECH_WORKERS_MOST.
 */
uint32_t Soft_PoolCores(void);

/**
 * Starts a pool.
 * @param threads How many threads work at once, from 1 to MOTECH_WORKERS_MOST. The caller of a run
 * is one of them.
 * @return The pool, nullptr for another count, without memory and when the system gave no thread.
 */
[[nodiscard]] SoftPool *Soft_PoolCreate(uint32_t threads);

/**
 * Ends the threads and frees a pool.
 * @param pool The pool, or nullptr for none.
 */
void Soft_PoolDestroy(SoftPool *pool);

/**
 * Gives the worker table of a pool.
 * @param pool The pool, which outlives every user of the table.
 * @return The table.
 */
MoTechWorkers Soft_PoolWorkers(SoftPool *pool);

#endif

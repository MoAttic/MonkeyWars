/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The threads of the Tiny benchmark. The picture takes them as the worker table of the
 * engine (motech/workers.h) and starts none itself. The pool of the game stands on SDL, which the
 * benchmark does not link.
 */
#ifndef TINY_POOL_H
#define TINY_POOL_H

#include <stdint.h>

#include "motech/workers.h"

/** A fixed number of threads that share one piece of work at a time. */
typedef struct TinyPool TinyPool;

/**
 * Counts the processor cores this process may run on.
 * @return The count, from 1 to MOTECH_WORKERS_MOST.
 */
uint32_t Tiny_PoolCores(void);

/**
 * Starts a pool.
 * @param threads How many threads work at once, from 1 to MOTECH_WORKERS_MOST. The caller of a run
 * is one of them.
 * @return The pool, nullptr for another count, without memory and when the system gave no thread.
 */
[[nodiscard]] TinyPool *Tiny_PoolCreate(uint32_t threads);

/**
 * Ends the threads and frees a pool.
 * @param pool The pool, or nullptr for none.
 */
void Tiny_PoolDestroy(TinyPool *pool);

/**
 * Gives the worker table of a pool.
 * @param pool The pool, which outlives every user of the table.
 * @return The table.
 */
MoTechWorkers Tiny_PoolWorkers(TinyPool *pool);

#endif

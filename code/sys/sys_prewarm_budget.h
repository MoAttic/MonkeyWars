/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_PREWARM_BUDGET_H
#define SYS_PREWARM_BUDGET_H
#include <stdbool.h>
#include <stdint.h>

/* How much memory the pipeline prewarm may take. A software Vulkan keeps its own copy of the shader for each pipeline it
 * makes (about 4 MiB each on lavapipe), which a small board cannot spare without bound. The prewarm
 * makes the states in table order (sys_pipeline_states.h) and stops once the memory it has taken is half of the room the
 * process had when it began. States it did not make are made when first used, as before. */

/* Whether another state may be made. `limit` is the most memory the process may use (0 when nothing is known, which
 * bounds nothing), `start` the process's memory when the prewarm began and `now` its memory now, all in bytes. */
static inline bool sys_prewarm_may_continue(uint64_t limit, uint64_t start, uint64_t now) {
    if (limit == 0 || now <= start)
        return true;
    if (limit <= start)
        return false;
    return now - start < (limit - start) / 2u;
}

/* The smaller of two limits, where 0 means no limit. */
static inline uint64_t sys_prewarm_tighter(uint64_t a, uint64_t b) {
    if (a == 0)
        return b;
    if (b == 0)
        return a;
    return a < b ? a : b;
}

/* The limit for the prewarm from what the system says: `available` is the memory the system can still give (MemAvailable,
 * which in a container is the container's own room after what it already uses), `used` the process's memory now and
 * `cgroup` the smallest cgroup limit above it. The room is the available memory past what the process holds, and the
 * limit is the smaller of that and the cgroup's. 0 for unknown in any of them. A container whose cgroup says max but whose
 * meminfo is its own thus keeps to its own room. */
static inline uint64_t sys_prewarm_limit(uint64_t available, uint64_t used, uint64_t cgroup) {
    return sys_prewarm_tighter(cgroup, available ? used + available : 0);
}

/* The most staging memory one run of a texture upload takes. A larger set goes in runs, each finished before the next. */
#define SYS_UPLOAD_RUN_BYTES UINT64_C(1048576)

/* Whether a texture of `next` bytes joins a run that holds `held`. The first texture of a run always does, so a texture
 * larger than a run goes alone. */
static inline bool sys_upload_fits(uint64_t held, uint64_t next) {
    return held == 0 || (held <= SYS_UPLOAD_RUN_BYTES && next <= SYS_UPLOAD_RUN_BYTES - held);
}

#endif

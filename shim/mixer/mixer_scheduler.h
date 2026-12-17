/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef MIXER_SCHEDULER_H
#define MIXER_SCHEDULER_H

#include "mixout.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct MixerScheduler MixerScheduler;
typedef int32_t (*MixerPlayerCallback)(void *context);
typedef enum {
    MIXER_SCHEDULE_OK, MIXER_SCHEDULE_STALLED, MIXER_SCHEDULE_INVALID
} MixerScheduleResult;

/* The scheduler and all callbacks belong to one thread. Player callbacks may
 * add/remove players, but may not pull recursively or destroy the scheduler. */
MixerScheduler *mixer_scheduler_create(uint32_t rate, size_t capacity, MixoutPull render, void *context);
void mixer_scheduler_destroy(MixerScheduler *scheduler);
uint64_t mixer_scheduler_now(const MixerScheduler *scheduler);
/* New players are prepended and due at the current frame. Zero means failure. */
uint64_t mixer_scheduler_add(MixerScheduler *scheduler, MixerPlayerCallback callback, void *context);
bool mixer_scheduler_remove(MixerScheduler *scheduler, uint64_t id);

/* Render stereo, running due callbacks before their first affected sample.
 * Fill any unrendered suffix with silence on failure. Negative delays disable
 * the offending player and report INVALID; a zero-delay cycle reports STALLED. */
MixerScheduleResult mixer_scheduler_pull(MixerScheduler *scheduler, float *stereo, size_t frames);
#endif

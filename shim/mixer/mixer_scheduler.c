/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "mixer_scheduler.h"

#include <stdlib.h>
#include <string.h>

enum { MICROS_PER_SECOND = 1000000, MAX_CALLBACKS_AT_FRAME = 4096 };

typedef struct {
    uint64_t id, deadline;
    uint32_t carry;
    MixerPlayerCallback callback;
    void *context;
} Player;

struct MixerScheduler {
    uint32_t rate;
    uint64_t serial, frame;
    size_t capacity;
    MixoutPull render;
    void *context;
    bool pulling;
    Player players[];
};

MixerScheduler *mixer_scheduler_create(uint32_t rate, size_t capacity, MixoutPull render, void *context)
{
    if (!rate || !capacity || !render || capacity > (SIZE_MAX - sizeof(MixerScheduler)) / sizeof(Player))
        return NULL;
    MixerScheduler *scheduler = calloc(1, sizeof *scheduler + capacity * sizeof(Player));
    if (scheduler) {
        scheduler->rate = rate;
        scheduler->capacity = capacity;
        scheduler->render = render;
        scheduler->context = context;
    }
    return scheduler;
}

void mixer_scheduler_destroy(MixerScheduler *scheduler) { free(scheduler); }
uint64_t mixer_scheduler_now(const MixerScheduler *scheduler) { return scheduler->frame; }

uint64_t mixer_scheduler_add(MixerScheduler *scheduler, MixerPlayerCallback callback, void *context)
{
    if (!callback || scheduler->serial == UINT64_MAX) return 0;
    for (size_t i = 0; i < scheduler->capacity; ++i) {
        Player *player = &scheduler->players[i];
        if (!player->id) {
            *player = (Player){.id = ++scheduler->serial, .deadline = scheduler->frame,
                               .callback = callback, .context = context};
            return player->id;
        }
    }
    return 0;
}

bool mixer_scheduler_remove(MixerScheduler *scheduler, uint64_t id)
{
    if (!id) return false;
    for (size_t i = 0; i < scheduler->capacity; ++i) {
        Player *player = &scheduler->players[i];
        if (player->id == id) {
            player->id = 0;
            return true;
        }
    }
    return false;
}

static Player *earliest(MixerScheduler *scheduler)
{
    Player *best = NULL;
    for (size_t i = 0; i < scheduler->capacity; ++i) {
        Player *player = &scheduler->players[i];
        if (player->id && (!best || player->deadline < best->deadline ||
                           (player->deadline == best->deadline && player->id > best->id)))
            best = player;
    }
    return best;
}

MixerScheduleResult mixer_scheduler_pull(MixerScheduler *scheduler, float *stereo, size_t frames)
{
    if ((frames && !stereo) || scheduler->pulling || frames > SIZE_MAX / (2 * sizeof(float)) ||
        frames > UINT64_MAX - scheduler->frame)
        return MIXER_SCHEDULE_INVALID;

    scheduler->pulling = true;
    const uint64_t end = scheduler->frame + frames;
    unsigned callbacks = 0;
    MixerScheduleResult result = MIXER_SCHEDULE_OK;
    while (scheduler->frame < end) {
        Player *player = earliest(scheduler);
        if (!player || player->deadline > scheduler->frame) {
            const uint64_t next = player && player->deadline < end ? player->deadline : end;
            const size_t count = (size_t)(next - scheduler->frame);
            scheduler->render(scheduler->context, stereo, count);
            stereo += 2 * count;
            scheduler->frame = next;
            callbacks = 0;
            continue;
        }
        if (callbacks++ == MAX_CALLBACKS_AT_FRAME) {
            result = MIXER_SCHEDULE_STALLED;
            break;
        }
        const uint64_t id = player->id;
        const int32_t delay = player->callback(player->context);
        if (player->id != id) continue; /* removal/replacement during the callback */
        if (delay < 0) {
            player->id = 0;
            result = MIXER_SCHEDULE_INVALID;
            break;
        }
        const uint64_t ticks = (uint64_t)delay * scheduler->rate + player->carry;
        const uint64_t advance = ticks / MICROS_PER_SECOND;
        player->carry = (uint32_t)(ticks % MICROS_PER_SECOND);
        if (advance > UINT64_MAX - player->deadline) {
            player->id = 0;
            result = MIXER_SCHEDULE_INVALID;
            break;
        }
        player->deadline += advance;
    }
    if (scheduler->frame < end)
        memset(stereo, 0, (size_t)(end - scheduler->frame) * 2 * sizeof(float));
    scheduler->pulling = false;
    return result;
}

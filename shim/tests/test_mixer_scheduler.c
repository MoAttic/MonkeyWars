/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../mixer/mixer_scheduler.h"
#include "test_check.h"

typedef struct {
    MixerScheduler *scheduler;
    unsigned count, value;
    uint64_t frame[16];
    unsigned order[16];
} Fixture;

typedef struct {
    Fixture *fixture;
    unsigned value;
    int32_t delay;
    uint64_t id, remove;
    void *add;
} Fake;

static void render(void *context, float *out, size_t count)
{
    Fixture *f = context;
    for (size_t i = 0; i < count * 2; ++i) out[i] = (float)f->value;
}

static int32_t player(void *context)
{
    Fake *p = context;
    Fixture *f = p->fixture;
    Test_Check(f->count < 16, "event log bounds");
    f->frame[f->count] = mixer_scheduler_now(f->scheduler);
    f->order[f->count++] = p->value;
    f->value = p->value;
    if (p->remove) {
        Test_Check(mixer_scheduler_remove(f->scheduler, p->remove), "remove another player");
        Test_Check(mixer_scheduler_remove(f->scheduler, p->id), "remove self");
        Test_Check(mixer_scheduler_add(f->scheduler, player, p->add) != 0, "prepend during callback");
    }
    return p->delay;
}

static int32_t stalled(void *context) { (void)context; return 0; }

int main(void)
{
    Fixture f = {0};
    f.scheduler = mixer_scheduler_create(1000, 3, render, &f);
    Test_Check(f.scheduler != NULL, "scheduler");
    Fake a = {.fixture = &f, .value = 1, .delay = 2250};
    Fake b = {.fixture = &f, .value = 2, .delay = 1500};
    a.id = mixer_scheduler_add(f.scheduler, player, &a);
    b.id = mixer_scheduler_add(f.scheduler, player, &b);
    float out[12];
    Test_Check(mixer_scheduler_pull(f.scheduler, out, 2) == MIXER_SCHEDULE_OK, "first block");
    Test_Check(out[0] == 1 && out[2] == 2 && f.count == 3, "prepend and first deadlines");
    Test_Check(mixer_scheduler_pull(f.scheduler, out, 4) == MIXER_SCHEDULE_OK, "second block");
    const unsigned order[] = {2, 1, 2, 1, 2, 2, 1};
    const uint64_t time[] = {0, 0, 1, 2, 3, 4, 4};
    Test_Check(f.count == sizeof order / sizeof order[0], "event count");
    for (size_t i = 0; i < f.count; ++i)
        Test_Check(f.frame[i] == time[i] && f.order[i] == order[i], "carry and stable ties");
    Test_Check(mixer_scheduler_now(f.scheduler) == 6, "frame counter");

    Fake next = {.fixture = &f, .value = 4, .delay = 10000};
    Fake changer = {.fixture = &f, .value = 3, .delay = -1, .remove = b.id, .add = &next};
    changer.id = mixer_scheduler_add(f.scheduler, player, &changer);
    Test_Check(changer.id && !mixer_scheduler_add(f.scheduler, player, &next), "fixed registration capacity");
    Test_Check(mixer_scheduler_pull(f.scheduler, out, 1) == MIXER_SCHEDULE_OK, "callback mutation");
    Test_Check(f.count == 10 && f.order[7] == 3 && f.order[8] == 4 && f.order[9] == 1,
               "replacement handled immediately, removed deadline skipped");
    Test_Check(!mixer_scheduler_remove(f.scheduler, changer.id), "stale player id");
    uint64_t spin = mixer_scheduler_add(f.scheduler, stalled, NULL);
    Test_Check(spin && mixer_scheduler_pull(f.scheduler, out, 1) == MIXER_SCHEDULE_STALLED, "bounded stall");
    Test_Check(out[0] == 0 && out[1] == 0 && mixer_scheduler_now(f.scheduler) == 7, "stalled suffix is silent");
    Test_Check(mixer_scheduler_remove(f.scheduler, spin), "remove stalled callback");
    mixer_scheduler_destroy(f.scheduler);
    puts("mixer_scheduler ok");
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_simloop.h"
#include "audio/s_thread.h"
#include "sys/sys_jobs.h"
#include "sys/sys_thread.h"
#include <stdlib.h>
#include <string.h>

/* The simulation thread owns the Com_Sim and the write side of the queue. The present thread, when there is one, owns
 * the read side and nothing else: it reads only published packets, which the simulation never touches again until
 * present gives them back. Counters live on the simulation thread. */

struct Com_SimLoop {
    Com_SimLoopConfig config;
    Com_Sim sim;
    R_FrameQueue *queue;
    Sys_Thread *present;
    uint64_t last_ns;
    bool started;
    uint64_t frames;
};

/**
 * The default clock of a loop.
 *
 * @param context Unused.
 * @return Sys_ThreadClock nanoseconds.
 */
static uint64_t thread_clock(void *context) {
    (void)context;
    return Sys_ThreadClock();
}

/**
 * The body of the present thread: presents each frame the queue hands over until it closes.
 *
 * @param context The loop.
 * @return 0.
 */
static int present_main(void *context) {
    Com_SimLoop *loop = context;
    const R_FramePacket *packet;
    while ((packet = R_FrameQueueBeginRead(loop->queue, R_FRAMEQUEUE_FOREVER)) != NULL) {
        loop->config.present(loop->config.context, packet);
        R_FrameQueueEndRead(loop->queue, packet);
    }
    return 0;
}

/**
 * Starts a loop.
 *
 * @param config The simulation, callbacks, clock, queue and mode, copied.
 * @return The loop, or NULL when a part is missing or refused, or the OS gave no thread or memory.
 */
Com_SimLoop *Com_SimLoopStart(const Com_SimLoopConfig *config) {
    if (!config || !config->build || !config->present || !config->initial_state)
        return NULL;
    Com_SimLoop *loop = calloc(1, sizeof *loop);
    if (!loop)
        return NULL;
    loop->config = *config;
    if (!loop->config.clock)
        loop->config.clock = thread_clock;
    const unsigned depth = config->queue_depth ? config->queue_depth : R_FRAMEQUEUE_TRIPLE;
    loop->queue = R_FrameQueueCreate(depth, config->policy);
    if (!loop->queue || !Com_SimInit(&loop->sim, &config->sim, config->initial_state)) {
        R_FrameQueueDestroy(loop->queue);
        free(loop);
        return NULL;
    }
    if (config->smp && !(loop->present = Sys_ThreadStart("render-present", present_main, loop))) {
        Com_SimClose(&loop->sim);
        R_FrameQueueDestroy(loop->queue);
        free(loop);
        return NULL;
    }
    return loop;
}

/**
 * Stops a loop: present finishes the published frames, its thread joins, and everything is freed.
 *
 * @param loop The loop, may be NULL.
 * @return The counters after the drain, zeroes for NULL.
 */
Com_SimLoopStats Com_SimLoopStop(Com_SimLoop *loop) {
    if (!loop)
        return (Com_SimLoopStats){0};
    R_FrameQueueClose(loop->queue);
    (void)Sys_ThreadJoin(loop->present);
    const Com_SimLoopStats stats = Com_SimLoopGetStats(loop);
    Com_SimClose(&loop->sim);
    R_FrameQueueDestroy(loop->queue);
    free(loop);
    return stats;
}

/**
 * Runs one host frame on the simulation thread.
 *
 * @param loop The loop.
 * @return The ticks it ran, the fraction it built at and whether a packet went out.
 */
Com_SimLoopFrame Com_SimLoopRunFrame(Com_SimLoop *loop) {
    const uint64_t now = loop->config.clock(loop->config.clock_context);
    const uint64_t elapsed = loop->started && now > loop->last_ns ? now - loop->last_ns : 0;
    loop->started = true;
    loop->last_ns = now;
    loop->frames++;
    const Com_SimFrame advanced = Com_SimAdvance(&loop->sim, elapsed);
    Com_SimLoopFrame frame = {advanced.steps, advanced.alpha, advanced.dropped_ns, loop->sim.tick, false};

    R_FramePacket *packet = R_FrameQueueBeginWrite(loop->queue);
    if (!packet)
        return frame;
    packet->tick = loop->sim.tick;
    packet->alpha = advanced.alpha;
    packet->built_ns = now;
    if (!loop->config.build(loop->config.context, &loop->sim, advanced.alpha, packet)) {
        R_FrameQueueCancelWrite(loop->queue, packet);
        return frame;
    }
    R_FrameQueuePublish(loop->queue, packet);
    frame.published = true;
    if (!loop->present) {
        const R_FramePacket *read = R_FrameQueueBeginRead(loop->queue, 0);
        if (read) {
            loop->config.present(loop->config.context, read);
            R_FrameQueueEndRead(loop->queue, read);
        }
    }
    return frame;
}

/**
 * Gives a loop's simulation.
 *
 * @param loop The loop.
 * @return The simulation, read only, for the simulation thread.
 */
const Com_Sim *Com_SimLoopSim(const Com_SimLoop *loop) {
    return &loop->sim;
}

/**
 * Tells whether present runs on its own thread.
 *
 * @param loop The loop.
 * @return True for r_smp.
 */
bool Com_SimLoopIsSmp(const Com_SimLoop *loop) {
    return loop->present != NULL;
}

/**
 * Reads a loop's counters, on the simulation thread.
 *
 * @param loop The loop.
 * @return The frame and tick counts and the queue's counters.
 */
Com_SimLoopStats Com_SimLoopGetStats(Com_SimLoop *loop) {
    return (Com_SimLoopStats){loop->frames, loop->sim.tick, R_FrameQueueGetStats(loop->queue)};
}

/**
 * Validates a 0 or 1 switch.
 *
 * @param context Unused.
 * @param value The proposed value.
 * @return True for "0" or "1".
 */
static bool valid_switch(void *context, const char *value) {
    (void)context;
    return value && (strcmp(value, "0") == 0 || strcmp(value, "1") == 0);
}

/**
 * Validates a com_workerThreads value.
 *
 * @param context Unused.
 * @param value The proposed value.
 * @return True for -1 through SYS_JOBS_MAX_WORKERS written as a whole number.
 */
static bool valid_workers(void *context, const char *value) {
    (void)context;
    if (!value || !*value)
        return false;
    const int parsed = Sys_JobsParseWorkers(value);
    if (parsed == SYS_JOBS_AUTO)
        return strcmp(value, "-1") == 0;
    return parsed <= SYS_JOBS_MAX_WORKERS;
}

/**
 * Registers one threading cvar with its validator, resetting a value the validator refuses.
 *
 * @param vars The cvar table.
 * @param name The cvar.
 * @param value Its default.
 * @param validate Its validator.
 * @return False when the table is full or the default is refused.
 */
static bool register_checked(Com_Cvars *vars, const char *name, const char *value, Com_CvarValidateFn validate) {
    if (!Com_CvarRegister(vars, name, value, COM_CVAR_ARCHIVE))
        return false;
    const Com_Cvar *var = Com_CvarFind(vars, name);
    if (var && var->validate == validate)
        return true;
    if (Com_CvarSetValidator(vars, name, validate, NULL))
        return true;
    return Com_CvarSet(vars, name, value) && Com_CvarSetValidator(vars, name, validate, NULL);
}

/**
 * Registers the threading cvars.
 *
 * @param vars The cvar table.
 * @return False when the table is full or a value is refused.
 */
bool Com_ThreadingRegisterCvars(Com_Cvars *vars) {
    return register_checked(vars, SYS_CVAR_WORKER_THREADS, SYS_WORKER_THREADS_DEFAULT, valid_workers) &&
           register_checked(vars, R_CVAR_SMP, R_SMP_DEFAULT, valid_switch) &&
           register_checked(vars, S_CVAR_THREADED, S_THREADED_DEFAULT, valid_switch);
}

/**
 * Reads a switch cvar.
 *
 * @param vars The cvar table.
 * @param name The cvar.
 * @param fallback Its default.
 * @return True for "1".
 */
static bool read_switch(const Com_Cvars *vars, const char *name, const char *fallback) {
    const Com_Cvar *var = Com_CvarFind(vars, name);
    return strcmp(var ? var->value : fallback, "1") == 0;
}

/**
 * Reads the threading cvars.
 *
 * @param vars The cvar table.
 * @return The settings, defaults for missing cvars.
 */
Com_ThreadingSettings Com_ThreadingSettingsRead(const Com_Cvars *vars) {
    const Com_Cvar *workers = Com_CvarFind(vars, SYS_CVAR_WORKER_THREADS);
    return (Com_ThreadingSettings){
        .worker_threads = Sys_JobsParseWorkers(workers ? workers->value : SYS_WORKER_THREADS_DEFAULT),
        .smp = read_switch(vars, R_CVAR_SMP, R_SMP_DEFAULT),
        .audio_threaded = read_switch(vars, S_CVAR_THREADED, S_THREADED_DEFAULT),
    };
}

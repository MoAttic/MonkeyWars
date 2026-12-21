/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COM_SIMLOOP_H
#define COM_SIMLOOP_H
#include "qcommon/com_public.h"
#include "qcommon/com_sim.h"
#include "renderer/r_framequeue.h"

/* The frame coordinator: one fixed tick simulation producer, one render and present consumer.
 *
 * Each host frame, Com_SimLoopRunFrame reads the clock, feeds the elapsed time to the fixed tick accumulator
 * (Com_SimAdvance runs the whole ticks that came due, never a fraction), and has the game build one immutable frame
 * packet from the previous and current states at the presentation fraction. The packet goes through the frame queue
 * to present, which runs on its own thread with r_smp 1, or right after the build on the frame thread with r_smp 0.
 * The simulation never waits for present under MAILBOX, so a slow GPU frame drops a picture and never a tick, and
 * present never sees a state the simulation is still writing.
 *
 * The threading cvars are read once at start: changing com_workerThreads, r_smp or s_threaded takes effect when the
 * subsystem restarts, as a Quake 3 latched cvar does. */

/* The game's frame builder, on the simulation thread: fill packet (R_FramePacketCapture) from sim->previous and
 * sim->current blended at alpha. tick, alpha and built_ns are already set. False drops the frame. */
typedef bool (*Com_SimLoopBuildFn)(void *context, const Com_Sim *sim, double alpha, R_FramePacket *packet);
/* Submits and presents one packet, on the present thread (r_smp 1) or the frame thread (r_smp 0). */
typedef void (*Com_SimLoopPresentFn)(void *context, const R_FramePacket *packet);
/* Monotonic nanoseconds. */
typedef uint64_t (*Com_SimLoopClockFn)(void *context);

typedef struct {
    Com_SimConfig sim;
    const void *initial_state;
    Com_SimLoopBuildFn build;
    Com_SimLoopPresentFn present;
    void *context;               /* passed to build and present */
    Com_SimLoopClockFn clock;    /* NULL: Sys_ThreadClock */
    void *clock_context;
    unsigned queue_depth;        /* R_FRAMEQUEUE_DOUBLE or R_FRAMEQUEUE_TRIPLE, 0 for triple */
    R_FrameQueuePolicy policy;   /* MAILBOX for play, FIFO for capture */
    bool smp;                    /* r_smp: present on its own thread */
} Com_SimLoopConfig;

typedef struct {
    uint32_t steps;      /* ticks this frame ran */
    double alpha;        /* the presentation fraction the packet was built at */
    uint64_t dropped_ns; /* wall time this frame gave up to a stall */
    uint64_t tick;       /* ticks run so far */
    bool published;      /* the build made a packet */
} Com_SimLoopFrame;

typedef struct {
    uint64_t frames; /* Com_SimLoopRunFrame calls */
    uint64_t ticks;  /* simulation ticks run */
    R_FrameQueueStats queue;
} Com_SimLoopStats;

typedef struct Com_SimLoop Com_SimLoop;

/* Starts the simulation and, with smp, the present thread. NULL for a missing build or present, a simulation
 * Com_SimInit refuses, a bad depth or policy, no thread or no memory. */
Com_SimLoop *Com_SimLoopStart(const Com_SimLoopConfig *config);
/* Closes the queue, lets present finish what was published, joins its thread and frees everything. Answers the final
 * counters, which count the frames the drain presented or dropped. NULL answers zeroes. */
Com_SimLoopStats Com_SimLoopStop(Com_SimLoop *loop);
/* One host frame on the simulation thread: advance by the clock, build, publish, and present inline without smp. */
Com_SimLoopFrame Com_SimLoopRunFrame(Com_SimLoop *loop);
const Com_Sim *Com_SimLoopSim(const Com_SimLoop *loop);
bool Com_SimLoopIsSmp(const Com_SimLoop *loop);
Com_SimLoopStats Com_SimLoopGetStats(Com_SimLoop *loop);

/* The threading cvars as one start reads them. */
typedef struct {
    int worker_threads;  /* com_workerThreads: SYS_JOBS_AUTO, 0 or a count */
    bool smp;            /* r_smp */
    bool audio_threaded; /* s_threaded */
} Com_ThreadingSettings;

/* Registers com_workerThreads, r_smp and s_threaded, archived, with validators that refuse a value outside their
 * range. False when the table is full or a value already set is refused. */
bool Com_ThreadingRegisterCvars(Com_Cvars *vars);
/* Reads the three cvars. Missing ones read as their defaults. */
Com_ThreadingSettings Com_ThreadingSettingsRead(const Com_Cvars *vars);
#endif

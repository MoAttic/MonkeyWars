/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The harness of the input determinism suite: a running digest, poisoned runs and the frame
 * loop of the Input plugin at an odd tick rate.
 */
#ifndef DET_SUPPORT_H
#define DET_SUPPORT_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "in_test_support.h"

/** A running 64 bit FNV-1a digest. */
typedef struct DetHash {
    uint64_t value;
} DetHash;

/** What one fresh process reports. */
typedef struct DetResult {
    uint64_t trace; /* everything the run observed, frame by frame */
    uint64_t state; /* where the run ended, which no tick rate may change */
} DetResult;

/** One run: the tick rate and which of the inputs to feed. */
typedef struct DetRun {
    unsigned hz;
    unsigned variant;
    uint8_t poison;
} DetRun;

typedef DetResult (*DetScenario)(const DetRun *run);

/** A scripted step of a timeline, due at a time whatever the tick rate. */
typedef struct DetStep {
    unsigned at_ms;
    int kind;
    int a;
    int b;
} DetStep;

/**
 * Starts a digest.
 * @return The empty digest.
 */
DetHash Det_Start(void);

/**
 * Adds bytes to a digest.
 * @param hash The digest.
 * @param data The bytes.
 * @param size Number of bytes.
 */
void Det_Bytes(DetHash *hash, const void *data, size_t size);

/**
 * Adds one number to a digest.
 * @param hash The digest.
 * @param value The number.
 */
void Det_U64(DetHash *hash, uint64_t value);

/**
 * Adds the bits of a float to a digest.
 * @param hash The digest.
 * @param value The float.
 */
void Det_F32(DetHash *hash, float value);

/**
 * Adds a string and its end to a digest.
 * @param hash The digest.
 * @param text The string.
 */
void Det_Text(DetHash *hash, const char *text);

/** What one program of the suite feeds the matrix: the run and its number of input variants. */
typedef struct DetSuite {
    DetScenario scenario;
    unsigned variants; /* 2 to 4 */
} DetSuite;

/**
 * Each program defines its suite, and the harness holds main. The matrix is every input variant at
 * 37, 60, 144 and 984 Hz, each in two processes poisoned with 0xA5 and 0x5A. "run <rate> <variant>
 * <poison> <folder>", all three as indices, writes the result of one. "check <folder>" fails unless
 * both processes of a pair agree, every variant of a rate differs from the others, and every
 * variant ends in one state at all rates.
 */
extern const DetSuite det_suite;

/**
 * Counts the frames a span of time holds.
 * @param hz Tick rate.
 * @param milliseconds The span.
 * @return The number of frames.
 */
unsigned Det_Frames(unsigned hz, unsigned milliseconds);

/**
 * Takes the next step of a timeline that is due at a frame.
 * @param steps The timeline, in time order.
 * @param count Number of steps.
 * @param next Index of the first step not taken, moved on.
 * @param hz Tick rate.
 * @param frame Zero based frame.
 * @return The step, or nullptr when none is due.
 */
const DetStep *Det_Due(const DetStep *steps, size_t count, size_t *next, unsigned hz,
                       unsigned frame);

/**
 * Creates the engine and builds the Input plugin on it.
 */
void Det_PluginStart(void);

/**
 * Shuts the plugin and the engine down.
 */
void Det_PluginStop(void);

/**
 * Sets a cvar of the engine.
 * @param name Cvar name.
 * @param value New value.
 */
void Det_Cvar(const char *name, const char *value);

/**
 * Polls one frame of the plugin and digests every event it hands out.
 * @param hash The digest.
 * @return The number of events.
 */
unsigned Det_Frame(DetHash *hash);

/**
 * Digests what one game tick reads: the pad of every player, poisoned before each read, and the
 * menu state of every seat.
 * @param hash The digest.
 * @param poison Fill byte of the frames handed to the plugin.
 */
void Det_Pads(DetHash *hash, uint8_t poison);

#endif

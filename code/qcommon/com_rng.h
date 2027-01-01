/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COM_RNG_H
#define COM_RNG_H
/**
 * @module The random numbers of the game, in two layers over the MoTech generator.
 *
 * Shared decides the match: one 28 byte record that travels with every snapshot. Keyed draws serve code a predicted
 * input command can reach, the authority stream serves code only the host runs. The event generator is the second
 * generator of the original game, which picks the Frag Tag skin, the ammo a death drops, the death reaction and the
 * special pickup. Local serves the client and the menus: one generator per module, which never moves the Shared record
 * and is never saved with the match.
 *
 * Com_RngReseed starts both layers and the engine calls it at boot. Any other call before it stops the program, there
 * is no default seed. Both layers belong to the simulation thread.
 */
#include <stddef.h>
#include <stdint.h>

#include "motech/rng.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Bytes of a Shared snapshot: the seed, the step, the authority state and the 4 byte event state, lowest byte first. */
#define COM_RNG_SNAPSHOT_BYTES 28u

/** The modules that own a Local generator. Each one is keyed by its label in com_rng.c. */
typedef enum Com_RngModule {
    COM_RNG_QUICKMATCH, /* monkeywars.quickmatch: the Quickmatch setup draw */
    COM_RNG_NOISE,      /* monkeywars.noise: the noise alpha compare of the renderer */
    COM_RNG_SPRITE,     /* monkeywars.sprite: the frame pick of a drawn particle sprite */
    COM_RNG_RIBBON,     /* monkeywars.ribbon: the frame pick of a drawn ribbon */
    COM_RNG_CAMERA,     /* monkeywars.camera: the random shakes of a view */
    COM_RNG_QUIP,       /* monkeywars.quip: which line a character says at the sight of an enemy */
    COM_RNG_MODULE_COUNT
} Com_RngModule;

/**
 * Restarts the Shared record at step 0, the event generator and every Local generator from one seed.
 * @param seed Seed of the run.
 */
void Com_RngReseed(uint64_t seed);

/**
 * Restarts what a match draws from, for a match that repeats from a seed of its own: all that Com_RngReseed does but the draw of the
 * Quickmatch setups, which goes on with the seed of the run, or each Quickmatch after the same match would be the same. It keeps what
 * Com_RngHold kept.
 * @param seed Seed of the match.
 */
void Com_RngReseedMatch(uint64_t seed);

/** Moves the Shared record to the next step. The game calls it once, at the top of each fixed tick. */
void Com_RngSharedAdvance(void);

/**
 * Gives the step the Shared record stands at.
 * @return Fixed ticks since the last reseed.
 */
[[nodiscard]] uint64_t Com_RngSharedStep(void);

/**
 * Gives a generator for one key. Equal seed, step, entity and tag give equal draws in any call order.
 * @param step Com_RngSharedStep for world code, the sequence number of the input command for predicted code.
 * @param entity Number of the entity that draws.
 * @param tag Number of the call site. Two sites that share a tag, a step and an entity draw the same numbers.
 * @return A generator of its own, which leaves the Shared record unchanged.
 */
[[nodiscard]] MoTechRng Com_RngSharedKeyed(uint64_t step, uint32_t entity, uint32_t tag);

/**
 * Gives the stream for code that only the host runs.
 * @return The authority stream inside the Shared record, so each draw lands in the next snapshot.
 */
[[nodiscard]] MoTechRng *Com_RngSharedAuthority(void);

/**
 * Draws from the event generator. A draw leaves the authority stream unchanged and the other way round.
 * @return A number from 0 to 0x7FFF.
 */
[[nodiscard]] uint32_t Com_RngSharedEvent(void);

/**
 * Writes the Shared record in its canonical byte form, equal on every platform.
 * @param bytes Room for COM_RNG_SNAPSHOT_BYTES bytes.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID without room.
 */
[[nodiscard]] int Com_RngSharedWrite(uint8_t *bytes);

/**
 * Reads the Shared record back, so later draws repeat those that followed the write. Local generators do not move.
 * @param bytes Bytes of Com_RngSharedWrite.
 * @param size Number of bytes, which must be COM_RNG_SNAPSHOT_BYTES.
 * @return MOTECH_OK, MOTECH_ERR_INVALID without bytes or MOTECH_ERR_FORMAT on another size. A refusal changes nothing.
 */
[[nodiscard]] int Com_RngSharedRead(const uint8_t *bytes, size_t size);

/**
 * Keeps the draws of the Shared record and of every Local generator as the start of a match leaves them. The menu goes on
 * until the round loads, and the world behind it draws from the same streams, its alpha noise once a tick. Com_RngResume
 * takes them up again. A reseed and a snapshot read drop what is kept.
 */
void Com_RngHold(void);

/**
 * Goes on with the draws Com_RngHold kept, so a round draws the same numbers however long the menu took. The step
 * stays as it is. It works once for each hold, and without one it changes nothing.
 */
void Com_RngResume(void);

/**
 * Gives the Local generator of a module. Code that decides the match never calls it.
 * @param module Module that draws. A number outside the enum stops the program.
 * @return The generator, which lives as long as the program.
 */
[[nodiscard]] MoTechRng *Com_RngLocal(Com_RngModule module);

#ifdef __cplusplus
}
#endif

#endif

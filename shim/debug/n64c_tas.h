/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_TAS_H
#define N64C_TAS_H
#include "../input/n64c_cont.h"
#include <stddef.h>
#include <stdio.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Called once per guest controller poll with the pads (an array of n64c_tas_pads() entries) after the live
 * input source; replays or records them per N64C_TAS_PLAY / N64C_TAS_RECORD. */
void n64c_tas_poll(OSContPad *pad);
/* Controllers the guest sees: N64C_PADS (1..4, default 1). A movie line and a recorded line hold that many
 * "BUTTONS X Y" triples; live datagrams may end in a pad index ("SEQ BUTTONS X Y [PAD]"). */
int n64c_tas_pads(void);
/* With N64C_TAS_SHOT_EVERY=N and N64C_TAS_SHOT_DIR, every Nth poll asks the frame loop for a picture: this
 * returns that poll's number once (then -1) and the folder to write poll-<n>.ppm into. */
long n64c_tas_take_shot(void);
const char *n64c_tas_shot_dir(void);
/* N64C_TAS_SHOT_AT=3,17,400 (with N64C_TAS_SHOT_DIR): those polls save the picture at 640 VI ticks by
 * the mode's scanout height. The same frame queues window-<n>.ppm for its flip at the drawable size with options included. */
int n64c_tas_shot_window(long poll);
/* N64C_TAS_TRACE_DRAWS=POLL:PATH: the first graphics task at or after controller poll POLL writes its draw trace
 * (n64c_dltrace.h) to PATH. Returns the open file once, when that task is due, else NULL; the caller closes it. */
FILE *n64c_tas_draw_trace(void);
/* With N64C_INPUT, the SEQ of the newest live input a poll applied (0 before any). */
unsigned long n64c_tas_live_seq(void);
/* 1 once live input (N64C_INPUT) drives the pads: from the start without a movie, else after a "take" or at poll
 * N64C_TAS_TAKE_AT. */
/* The poll gate (n64c_tas.c): the epoch moves whenever the gate closes or opens, so the frame loop restarts its pacing
 * instead of catching up on the time spent held; while seeking the run is unpaced. */
unsigned n64c_tas_gate_epoch(void);
int n64c_tas_gate_seeking(void);
int n64c_tas_live_taken(void);
/* 1 after a "release" datagram handed a taken run back: neutral input, the run's own speed, recording goes on. */
int n64c_tas_live_released(void);
/* 1 when a recorded movie (N64C_TAS_PLAY) is driving the pads; always 0 in release builds. */
int n64c_tas_playing(void);
/* How many controller polls the guest has made so far (the number of the newest hash line): the poll a sanitizer
 * report belongs to. */
long n64c_tas_poll_count(void);
/* The hash N64C_TAS_HASH writes per poll, over any bytes (exposed for tests and tools). */
uint64_t n64c_tas_hash_bytes(const void *data, size_t bytes);
/* The word a host code address reads as in the RDRAM hash and dump ("CODE"). */
#define N64C_TAS_CODE_WORD 0x434F4445u
/* Replace each of count words in [lo, hi) with N64C_TAS_CODE_WORD; answers how many were replaced. */
size_t n64c_tas_canon_code(uint32_t *words, size_t count, uintptr_t lo, uintptr_t hi);
/* Replace each of count words that is a callback token (n64c_memory.h) with N64C_TAS_CODE_WORD, the word a 32 bit build's
 * host code address reads as, so the hash and dump of the two builds agree; answers how many were replaced. */
size_t n64c_tas_canon_tokens(uint32_t *words, size_t count);
/* The tag of a pin token (n64c_guest_pin in n64c_memory.c): a 64 bit build names a host object a guest record holds by such a
 * word. Replace each of count words with that tag by N64C_TAS_CODE_WORD, as the address of the object reads on a 32 bit build. */
#define N64C_TAS_PIN_TAG 0xCE000000u
size_t n64c_tas_canon_pins(uint32_t *words, size_t count);
/* The word a pointer into a guest thread stack reads as in the RDRAM hash and dump ("STKW"): the game stores the address of a
 * local of its thread, and the two builds lay the frames out differently, so the address differs by the depth of the call. */
#define N64C_TAS_STACK_WORD 0x53544B57u
/* Replace each of count words in [lo, hi) with N64C_TAS_STACK_WORD; answers how many were replaced. */
size_t n64c_tas_canon_stack(uint32_t *words, size_t count, uintptr_t lo, uintptr_t hi);
/* Guest address ranges [lo, hi) the hash and dump skip (N64C_TAS_SKIP "lo-hi,lo-hi" in hex): words the two builds hold
 * differently by design, such as the pager's page residency under the native audio of the 64 bit build. */
#define N64C_TAS_SKIP_MAX 64
#define N64C_TAS_EXPR_MAX 128
/* A range is fixed (lo, hi) or read from the build at every poll: start and size name a guest address and a byte count by
 * an expression over hex numbers, + and *, where [E] is the guest word at address E. A buffer the game allocates, named by
 * the word that holds its address and sized by the word that holds its length, then needs no address of its own. */
typedef struct { uint32_t lo, hi; char start[N64C_TAS_EXPR_MAX], size[N64C_TAS_EXPR_MAX]; } N64cTasSkip;
/* Parse spec into out (at most max ranges, ascending order not needed); answers the count, or -1 for a bad spec. A range is
 * "lo-hi" or "START:SIZE" (the two expressions above). */
int n64c_tas_skip_parse(const char *spec, N64cTasSkip *out, int max);
/* Evaluate the expression at p over the words (the RDRAM from guest address base); answers 0 and the value in *out, -1 for a
 * bad expression and -2 when a word it reads lies outside the words or off a word boundary. */
int n64c_tas_expr_eval(const char *p, const uint32_t *words, size_t count, uint32_t base, uint64_t *out);
/* Turn each range of in into the fixed range out[i] it names over these words: a range that reads outside them, holds no word
 * or is empty becomes the empty range 0-0. Read every range before any is zeroed, so one range never changes another. */
void n64c_tas_skip_resolve(const uint32_t *words, size_t count, uint32_t base, const N64cTasSkip *in, int n, N64cTasSkip *out);
/* Zero the words of the skipped ranges (words hold the RDRAM from guest address base) and store in hashes[i] the hash of the
 * range i before it was zeroed, so a range that never differs between two builds can be told. Answers the words zeroed. */
size_t n64c_tas_skip_apply(uint32_t *words, size_t count, uint32_t base, const N64cTasSkip *ranges, int n, uint64_t *hashes);
#ifdef __cplusplus
}
#endif
#endif

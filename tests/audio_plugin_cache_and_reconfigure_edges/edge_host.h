/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A fake engine host for the audio plugin suites: an in memory pack, cvars, a real console
 * and a log.
 */
#ifndef AUDIO_EDGE_HOST_H
#define AUDIO_EDGE_HOST_H

#include <stddef.h>
#include <stdint.h>

#include "motech/console.h"
#include "motech/engine.h"

/** What the host saw, and the knobs that make it refuse. */
typedef struct EdgeHost {
    size_t reads;           /* pack_read calls */
    size_t outstanding;     /* pack buffers handed out and not freed */
    size_t errors;          /* error lines logged */
    char last_error[320];   /* the latest error line */
    char printed[256];      /* the latest console line */
    size_t prints;          /* console lines */
    const char *no_cvar;    /* a cvar whose registration fails, or null */
    const char *no_command; /* a command whose registration fails, or null */
} EdgeHost;

extern EdgeHost edge;

/** Forgets every asset and counter and builds a fresh console. */
void edge_reset(void);
/** Frees the assets and the console. */
void edge_free(void);
/** The host table. */
const MoTechHost *edge_host(void);
/** The console the commands are registered on. */
MoTechConsole *edge_console(void);
/** A registered cvar, or null. */
MoTechCvar *edge_cvar(const char *name);

/** Puts a copy of bytes into the pack under a path, replacing what was there. */
void edge_put(const char *path, const void *data, size_t size);
/** Puts a mono 16 bit WAV of one constant value into the pack. */
void edge_put_wav(const char *path, size_t frames, int16_t value);
/** Rewrites the sample rate in the header of a WAV of edge_put_wav. */
void edge_set_wav_rate(const char *path, uint32_t rate);
/** Removes a path from the pack. */
void edge_drop(const char *path);
/** Puts the music bank, its three samples and the songs music/a.mid and music/b.mid into the pack.
 */
void edge_put_music(void);
/** Puts data/audio/cues.json with the looping track 1 (music/a.mid) and the track 2 (music/b.mid).
 */
void edge_put_tracks(void);

#endif

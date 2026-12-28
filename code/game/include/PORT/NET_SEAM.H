/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_NET_SEAM_H
#define PORT_NET_SEAM_H
/**
 * @module Where a network match reaches into the game. The table is there only while a match runs, so each use costs one
 * test of a pointer in a game that is played alone. NET/NET_GAME.c fills it.
 *
 * On the host the match decides the input of every fighter that a person drives. On a joined machine the game is a shadow:
 * it plays the pictures, sounds and weapons of the match, and the host alone decides places, health, actions and scores.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct SharedPlayer;

typedef struct NetSeam {
    uint64_t seed; /* the draws of the match start take it, so every machine seats the same fighters */
    bool shadow;   /* this machine joined, so it decides nothing */
    void (*seat)(void);                           /* the player settings of the match are filled */
    bool (*command)(struct SharedPlayer *player); /* gives a fighter its input. False leaves it to the pad or the bot */
    void (*follow)(void);                         /* the fighters stepped, so a shadow takes the word of the host */
} NetSeam;

/** The seam of the running network match, NULL without one. */
extern const NetSeam *g_netSeam;

/** Tells whether another machine decides this match. */
static inline bool Net_SeamShadow(void) {
    return g_netSeam != NULL && g_netSeam->shadow;
}

#endif

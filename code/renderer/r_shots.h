/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The lights of combat by the light spec of Ruling 3110. Every effect that shines falls into one row, which states its
 * strength at one metre, its size, its reach and how it fades. Colours are linear.
 */
#ifndef R_SHOTS_H
#define R_SHOTS_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/** A row of the spec. */
typedef struct R_Shot {
    float strength; /* light on a surface that faces it one metre away */
    float size;     /* metres */
    float range;    /* metres */
    float color[3]; /* linear, read only when own_color is set */
    bool own_color; /* the row states the colour, else it is that of the effect */
    bool burst;     /* full for 60 ms, gone at 400 ms */
    unsigned flags; /* R_LIGHT_* kind and shadow flag */
    float life;     /* seconds of a flash, which falls from its first frame. 0 for a light that lasts as its effect does */
} R_Shot;

/**
 * Finds the light of an effect.
 * @param type Effect type.
 * @return Its row, or null for an effect that gives no light, such as gas, dust or a mine that waits.
 */
const R_Shot *R_ShotFor(unsigned type);

/** The lamp that a player carries, which the flashlight pickup gives. */
const R_Shot *R_ShotCarriedLamp(void);

/**
 * Gives the share of its strength that a shot still has.
 * @param shot Row of the effect.
 * @param seconds Age of the effect.
 * @return From 1 down to 0 for a flash or a burst, 1 for any other light.
 */
float R_ShotShare(const R_Shot *shot, float seconds);

/**
 * Turns a colour as the screen shows it into linear light.
 * @param shown Colour from 0 to 1 a channel.
 * @param linear Receives the light.
 */
void R_ShotLinear(const float shown[3], float linear[3]);

#ifdef __cplusplus
}
#endif

#endif

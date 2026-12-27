/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The lights of combat by the dynamic light spec. Every effect that shines falls into one row, which states its
 * strength at one metre, its size, its reach and how it fades. Colours are linear.
 */
#ifndef R_SHOTS_H
#define R_SHOTS_H

#include <stdbool.h>

#include "r_rig.h"

#ifdef __cplusplus
extern "C" {
#endif

/** World units in a metre. */
#define R_SHOT_METRE ((float)R_RIG_UNITS_PER_METRE)
/** What the body that fired takes of a light it holds. The flash is for the room, and up close it would turn the body white. */
#define R_SHOT_SELF_SHARE 0.2f

/** A row of the spec. */
typedef struct R_Shot {
    float strength; /* light on a surface that faces it one metre away */
    float size;     /* metres */
    float range;    /* metres */
    float color[3]; /* linear, read only when own_color is set */
    bool own_color; /* the row states the colour, else it is that of the effect */
    bool burst;     /* full for 60 ms, gone at 400 ms */
    bool held;      /* it leaves the hands of its shooter, whose body takes only R_SHOT_SELF_SHARE of it */
    unsigned flags; /* R_LIGHT_* kind and shadow flag */
    float life;     /* seconds of a flash, which falls from its first frame. 0 for a light that lasts as its effect does */
    float lead;     /* metres from the effect to its light: a flash toward the aim, a shot along its way, a burst off the wall */
    float glow;     /* 0 to 1, how far the sprite of a flash is lifted toward full brightness */
    float hand;     /* strength of the light that a flash adds on the first person weapon alone, 0 for none */
} R_Shot;

/**
 * Finds the light of an effect.
 * @param type Effect type.
 * @return Its row, or null for an effect that gives no light, such as gas, dust or a mine that waits.
 */
const R_Shot *R_ShotFor(unsigned type);

/** Whether an effect type is an explosion: the types of the blast row, not the coloured bursts of energy weapons. */
bool R_ShotIsBlast(unsigned type);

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
 * Places the light of a shot off its effect, lead metres toward a point and at most half the way there, so a light that moves
 * toward the aim never stands in the wall that it aims at.
 * @param shot Row of the effect.
 * @param at Place of the effect.
 * @param toward The point. The place itself moves nothing.
 * @param out Receives the place of the light.
 */
void R_ShotPlace(const R_Shot *shot, const float at[3], const float toward[3], float out[3]);

/**
 * Gives the light that a flash adds on the weapon in the hand. It stands nearer to the eye, so the sides that the player sees
 * catch it, and shines on nothing else.
 * @param shot Row of the effect, or null.
 * @param out Receives its row, whose lead goes toward the eye.
 * @return False when the shot adds none.
 */
bool R_ShotInHand(const R_Shot *shot, R_Shot *out);

/**
 * Gives how far the sprite of an effect is lifted toward full brightness.
 * @param shot Row of the effect, or null.
 * @param frames Life of the sprite, fifteen to a second. Smoke and casings of the same effect live longer than a flash.
 * @return From 0 for a sprite that keeps its colours to 1.
 */
float R_ShotGlow(const R_Shot *shot, int frames);

/**
 * Lifts one channel of a colour. Black stays black and full stays full, so the colour keeps its hue.
 * @param channel The channel.
 * @param glow From R_ShotGlow.
 * @return The lifted channel.
 */
unsigned char R_ShotLift(unsigned char channel, float glow);

/**
 * Lifts the fade of a flash toward opaque, as R_ShotLift lifts its colour.
 * @param alpha Alpha the fades left, 0 to 255.
 * @param glow From R_ShotGlow.
 * @return The lifted alpha.
 */
float R_ShotFade(float alpha, float glow);

/** The streak of a bullet, which the cartridge does not draw. The Artist asks for it short, thin, faint and gone fast. */
#define R_SHOT_TRACER_LENGTH 200.0f /* world units, four metres: the longest streak */
#define R_SHOT_TRACER_STEP 100.0f   /* the least last step of a bullet, so the slow smoke of its effect stays a puff */
#define R_SHOT_TRACER_WIDTH 0.5f    /* share of the width of the sprite */
#define R_SHOT_TRACER_OPACITY 0.6f  /* share of the alpha of the sprite at the head */
#define R_SHOT_TRACER_TIME 4.0f     /* life of a particle, fifteen to a second, at which the streak is gone */
#define R_SHOT_TRACER_RED 255       /* the pale gold white of the light of a gun, as the screen shows it */
#define R_SHOT_TRACER_GREEN 237
#define R_SHOT_TRACER_BLUE 209

/**
 * Tells whether an effect type is the bullet of a gun. A flash of the same type is none, which its glow tells.
 * @param type Effect type.
 */
bool R_ShotTracer(unsigned type);

/**
 * Places the quad of a streak, whose corners stand at -1 and 1 in x and y: y 1 on the bullet, y -1 back along its last step,
 * R_SHOT_TRACER_LENGTH away at most, and x across, turned to the eye.
 * @param from Where the last step of the bullet began.
 * @param to Where the bullet is.
 * @param eye Where the viewer is.
 * @param half_width Half the width of the streak.
 * @param matrix Receives the placement, row vectors with the translation in the last row.
 * @return False for a step under R_SHOT_TRACER_STEP, and for a streak seen end on or of no width.
 */
bool R_ShotStreak(const float from[3], const float to[3], const float eye[3], float half_width, float matrix[16]);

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

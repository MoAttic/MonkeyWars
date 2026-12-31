/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A cast for the tests of game units: fixture:scout with number 64 alone, until a test asks for the others.
 */
#ifndef CAST_FAKE_H
#define CAST_FAKE_H

#include <stddef.h>

/** The places of the cast: two fighters of one pack and one of another. */
enum { CAST_FAKE_SCOUT, CAST_FAKE_BRUTE, CAST_FAKE_ROOK, CAST_FAKE_MOST };

/**
 * Sets how many of the cast there are.
 * @param count From 1 to CAST_FAKE_MOST.
 */
void CastFake_Grow(size_t count);

/**
 * Closes a fighter as an unlock step that is not done does, or opens it again.
 * @param index Its place in the cast.
 * @param locked True to close it.
 */
void CastFake_Lock(size_t index, bool locked);

#endif

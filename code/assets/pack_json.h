/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The checks that the strict JSON readers of the pack share. Each takes nullptr for a missing member and refuses it.
 */
#ifndef PACK_JSON_H
#define PACK_JSON_H

#include <math.h>
#include <stddef.h>
#include <string.h>

#include "qcommon/com_json.h"

/**
 * Tells whether an object holds only the named members.
 * @param object The object.
 * @param names The allowed member names, null terminated.
 * @return True for an object with no other member.
 */
static inline bool Pack_JsonOnly(const Com_Json *object, const char *const *names) {
    if (!Com_JsonIsObject(object))
        return false;
    for (size_t i = 0; i < Com_JsonSize(object); ++i) {
        const char *key = Com_JsonKeyAt(object, i, nullptr);
        bool known = false;
        for (const char *const *name = names; *name && !known; ++name)
            known = strcmp(key, *name) == 0;
        if (!known)
            return false;
    }
    return true;
}

/**
 * Reads a finite number that is at least low.
 * @param value The value, or nullptr for a missing member.
 * @param low The smallest value taken.
 * @param out Receives the number.
 * @return True when the value is such a number.
 */
static inline bool Pack_JsonFloat(const Com_Json *value, double low, float *out) {
    if (!Com_JsonIsNumber(value))
        return false;
    const double read = Com_JsonGetNumber(value);
    if (!isfinite(read) || read < low)
        return false;
    *out = (float)read;
    return isfinite(*out);
}

/**
 * Reads an array of three finite numbers.
 * @param value The value, or nullptr for a missing member.
 * @param out Receives the numbers.
 * @return True when the value is such an array.
 */
static inline bool Pack_JsonVec3(const Com_Json *value, float out[3]) {
    if (!Com_JsonIsArray(value) || Com_JsonSize(value) != 3)
        return false;
    for (size_t i = 0; i < 3; ++i)
        if (!Pack_JsonFloat(Com_JsonAt(value, i), -HUGE_VAL, &out[i]))
            return false;
    return true;
}

/**
 * Tells whether a member is the named string.
 * @param value The value, or nullptr for a missing member.
 * @param text The string.
 * @return True on a match.
 */
static inline bool Pack_JsonIs(const Com_Json *value, const char *text) {
    const char *read = Com_JsonGetString(value, nullptr);
    return read && strcmp(read, text) == 0;
}

#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file com_opaque.h
 * @brief The one place where a pointer loses its const: for a C interface that takes plain void * and does not write
 * through it, such as the context of a callback, and for free.
 */
#ifndef COM_OPAQUE_H
#define COM_OPAQUE_H
#include <stdint.h>

/**
 * Passes a read only pointer to an interface that has no const in its type.
 * @param pointer The pointer, NULL included. What it points at is still not to be written.
 * @return The same pointer.
 */
static inline void *Com_Opaque(const void *pointer) {
    return (void *)(uintptr_t)pointer;
}

#endif

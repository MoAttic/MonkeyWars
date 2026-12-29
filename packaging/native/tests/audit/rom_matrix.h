/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A table of named cases, such as the editions of a ROM, run through the MoTech parameterized harness. Every case
 * runs, also after a failure, so one run names each case that fails.
 */
#ifndef ROM_MATRIX_H
#define ROM_MATRIX_H

#include <stddef.h>

/** The most names one table holds. */
enum { ROM_MATRIX_LIMIT = 64 };

/** Judges one case and returns true when it passed. */
typedef bool (*RomMatrixCheck)(const char *name, void *user);

/**
 * Runs check once for each name in table order and prints the name of each failing case.
 * @return true when every case ran and passed. A table that is missing, empty, holds a missing name or is longer than
 *         ROM_MATRIX_LIMIT runs no case and fails, as does a missing check.
 */
[[nodiscard]] bool rom_matrix_run(const char *const *names, size_t count, RomMatrixCheck check, void *user);

#endif

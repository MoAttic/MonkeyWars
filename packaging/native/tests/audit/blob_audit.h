/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module Whether the bytes of a pack entry are what its name says, so a blob is never taken for another kind. */
#ifndef BLOB_AUDIT_H
#define BLOB_AUDIT_H

#include <stddef.h>

/**
 * Judges one entry by the ending of its name: .png, .wav, .mid, .glb, .json and .txt have a fixed form, .bin only has to
 * hold bytes. Any other ending fails.
 * @return nullptr when the bytes fit the name, else what is wrong.
 */
[[nodiscard]] const char *blob_audit(const char *name, const void *data, size_t size);

#endif

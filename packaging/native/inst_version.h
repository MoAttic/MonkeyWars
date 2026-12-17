/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_VERSION_H
#define INST_VERSION_H

extern const char inst_build_version[];

/* Positive for a newer candidate, negative for an older one. Unknown is neutral. */
int inst_version_compare(const char *candidate, const char *installed);

#endif

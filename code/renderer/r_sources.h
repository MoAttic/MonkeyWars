/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_SOURCES_H
#define R_SOURCES_H
/* Where the guest triangles still come from: the measure the native world cutover is planned on (card xcNMc5gz-DPj).
 * The gbi.h command macros report each display list call, segment load and triangle command the game writes, with the
 * source file that writes it. A call's target is scanned once as the RSP would run it (nested calls followed, segment
 * addresses resolved through the segment loads seen so far) and its triangle commands are counted to the file that made
 * the call. Counting stops after a bounded number of calls, so a run pays for it only at its start, and a report line per
 * source file goes to stderr. */
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Gives the host memory of a guest word (an address in KSEG0), or NULL when it names no memory the scan may read. */
typedef const void *(*R_SourceResolve)(void *user, uint32_t word);

/* The triangle commands of a list and of the lists it calls, as the RSP runs them: a G_TRI1 counts one, a G_TRI2 or a
 * G_QUAD two. A call or branch to a segment address is resolved through segments (16 base words, 0 when not loaded).
 * The scan stops at G_ENDDL, at a branch's end, past max_commands commands in all or past eight levels of calls. */
unsigned long R_SourceListTriangles(const void *list, const uint32_t segments[16], R_SourceResolve resolve, void *user,
                                    size_t max_commands);

/* The game's reports (gbi.h). */
void R_SourceSegment(unsigned int segment, unsigned int base);
void R_SourceCall(unsigned int target, const char *file);
void R_SourceTriangles(unsigned int count, const char *file);

/* The counts so far of one source file: calls made, triangle commands written directly and triangle commands reached
 * through its calls. False when the file reported nothing. */
int R_SourceCounts(const char *file, unsigned long *calls, unsigned long *direct, unsigned long *called);
/* Forgets every count and segment, and counts again from the start. */
void R_SourceReset(void);

#ifdef __cplusplus
}
#endif

#endif

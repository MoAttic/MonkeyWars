/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the parts of the text suite share: the transcript of every produced byte and the memory
 * fill. */
#ifndef QCOMMON_TEXT_SUITE_H
#define QCOMMON_TEXT_SUITE_H

#include <stddef.h>

#include "test_check.h"

/** The byte every output buffer and fresh heap block holds before the code under test writes it. */
extern unsigned char suite_fill;

/** Appends bytes to the transcript of this run, with their length so two records never run
 * together. */
void Suite_Record(const void *bytes, size_t size);

/** Appends a text to the transcript, nullptr as its own record. */
void Suite_Note(const char *text);

/** Appends a number to the transcript. */
void Suite_Number(long long number);

/** Fills a buffer with the current fill byte. */
void Suite_Poison(void *buffer, size_t size);

/** Checks that the bytes from offset to size still hold the fill byte. */
void Suite_Untouched(const void *buffer, size_t offset, size_t size, const char *description);

void Suite_Strings(void);
void Suite_Config(void);
void Suite_Paths(void);

#endif

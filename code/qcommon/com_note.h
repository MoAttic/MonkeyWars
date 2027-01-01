/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Notes of the run: what the game did on a normal path, such as the match it drew or the threads it started. A
 * note goes to the session log alone, so a bug report holds it. stderr holds warnings and errors, and nothing else.
 */
#ifndef COM_NOTE_H
#define COM_NOTE_H

/** The longest note with its end, in bytes. A longer one is cut. */
enum { COM_NOTE_BYTES = 512 };

/**
 * Takes one note.
 * @param line The text with no line end.
 */
typedef void (*Com_NoteSink)(const char *line);

/**
 * Sets where the notes go. Set it before the threads of the game start.
 * @param sink The taker, or nullptr to drop every note, as before the first call.
 */
void Com_NoteTo(Com_NoteSink sink);

/**
 * Writes one note of the run. A warning or an error goes to stderr instead.
 * @param format printf style format with no line end.
 */
[[gnu::format(printf, 1, 2)]] void Com_Note(const char *format, ...);

#endif

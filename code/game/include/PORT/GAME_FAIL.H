#ifndef PORT_GAME_FAIL_H
#define PORT_GAME_FAIL_H
/**
 * @module Fatal error exit of the game module.
 */

/**
 * Logs one message through the engine host and aborts the process. The game has no fallback for a failed load, a missing
 * pool or a broken invariant, so it stops where the fault is found.
 * @param format printf style message text.
 */
_Noreturn void G_Fatal(const char *format, ...) __attribute__((format(printf, 1, 2)));

#endif

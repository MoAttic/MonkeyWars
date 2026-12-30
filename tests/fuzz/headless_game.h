/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real game library at its first menu, with no window, no sound, no file and no cartridge. */
#ifndef FUZZ_HEADLESS_GAME_H
#define FUZZ_HEADLESS_GAME_H

/** Starts the game in the state that every input starts from. */
void Fuzz_GameOpen(void);

/** Closes every screen, with the sweep that may run over them, and forgets how the last match started. */
void Fuzz_GameClear(void);

/** Closes every screen, ends the match and takes the engine down. */
void Fuzz_GameClose(void);

#endif

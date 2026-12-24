#ifndef PORT_CHEATS_H
#define PORT_CHEATS_H

/* What the Cheats screen asks of the game: the four cartridge cheats and the code that opens them all. The screen reads and writes these and keeps no game state of its own. */

enum { CHEAT_COUNT = 4 };

/* Cheat i is on in the game's settings. */
int Cheat_IsOn(int i);
/* Turn cheat i on or off. A locked cheat stays as it is. */
void Cheat_Set(int i, int on);
/* The earned total of achievements that unlocks cheat i. */
int Cheat_Need(int i);
/* The total the screen measures against: the profiles' earned achievements, or the most there are once the code or
 * ENABLE ALL CHEATS opened everything. */
int Cheat_Total(void);
/* Cheat i is still locked at the current total. */
int Cheat_Locked(int i);
/* The controller's buttons as the Cheats screen sees them: the unlock code opens every cheat. Nonzero when it did. */
int Cheat_Enter(unsigned buttons);
/* The buttons held on the controllers now, taken as the code. Nonzero when they were it. */
int Cheat_Poll(void);
/* Opens every cheat as the unlock code does, for the cheat console. It stays open until Cheat_Reset, as the Cheats screen calls
 * when it opens. */
void Cheat_UnlockAll(void);
/* The code is cleared, as when the screen opens. */
void Cheat_Reset(void);
/* Line i of the cartridge's credits, or a null pointer for the one past the last. No call goes further. */
const char *Credits_Line(int i);

#endif

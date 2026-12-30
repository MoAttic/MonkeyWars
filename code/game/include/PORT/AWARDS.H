#ifndef PORT_AWARDS_H
#define PORT_AWARDS_H

/* What the award console asks of the game (code/qcommon/com_award.h): one bit of a player profile's award banks, read and
 * written where the cartridge keeps it. The banks are numbered as Com_AwardBank numbers them. Defined in
 * code/game/src/AI/PLAYERPROFILE/PLAYERPROFILE.c. */

enum { AWARD_BADGE = 0, AWARD_MEDAL = 1, AWARD_ICON = 2, AWARD_UNLOCK = 3 };
#include "qcommon/com_seat.h"
enum { AWARD_PROFILES = COM_SEAT_LOCAL_MAX };

/* The profile slot holds a player. */
int Award_Present(int profile);
/* Award index of the bank is held by the profile. 0 for a profile or an award out of range. */
int Award_Get(int profile, int bank, int index);
/* Grants or revokes an award. Nothing changes for a profile that is not in use or an award out of range. */
void Award_Set(int profile, int bank, int index, int on);

#endif

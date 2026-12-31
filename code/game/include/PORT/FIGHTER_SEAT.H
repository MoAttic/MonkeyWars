/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Who sits in a seat: a character of the cartridge or a pack character, which is a look on a base body.
 */
#ifndef PORT_FIGHTER_SEAT_H
#define PORT_FIGHTER_SEAT_H

struct Shared_PlayerSettingsRecord;
/* The base character every pack character plays as. */
enum { FIGHTER_BODY_CHARACTER = 1 };
/* Gives a seat the character of a number: 0 to 18 of the cartridge, from 64 on of a pack. It sets character and look, and for a
 * pack character the name too, cut to 8 bytes. It stops the game on a number that names nobody. */
void Fighter_Seat(struct Shared_PlayerSettingsRecord *record, int number);
int Fighter_Number(const struct Shared_PlayerSettingsRecord *record);
/* The name to show: the title of a pack character in full, the name of the character for a boss or a champion, which is a seat
 * with a control mode, else the name of the record. A pack that leaves takes its title with it. */
const char *Fighter_Label(const struct Shared_PlayerSettingsRecord *record);
/* The portrait number for UI_PortraitKey: an archive record, or 10000 plus the number of a pack character. */
int Fighter_Portrait(const struct Shared_PlayerSettingsRecord *record);

#endif

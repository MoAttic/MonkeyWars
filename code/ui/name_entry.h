/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Physical keyboard typing for the name of a new player on Player Select (screen 19), beside the gamepad letter row.
 * Pure C, no SDL. The input layer offers each typed key while the player the keyboard types for enters a name.
 * PlayerSelect_Keys takes the keys once a frame and applies them to the same name the letter row edits, so keys and pad steps
 * interleave on one buffer with no mode switch. */
#ifndef NAME_ENTRY_H
#define NAME_ENTRY_H
#include "qcommon/com_seat.h"
#ifdef __cplusplus
extern "C" {
#endif

#define NAME_ENTRY_PLAYERS COM_SEAT_LOCAL_MAX

enum {
    NAME_KEY_CHAR,      /* a letter of a pak name, digit or space, upper case */
    UI_NAME_KEY_BACKSPACE, /* drop the character before the cursor */
    NAME_KEY_CONFIRM,   /* Enter: take the name */
    UI_NAME_KEY_CANCEL     /* Escape: leave the name entry */
};

typedef struct NameKey {
    int kind;
    int ch;
} NameKey;

/* The character a key types, as a code point: the letters A to Z and the accented letters of the cartridge (qcommon/com_pakname.h)
 * in upper case, digits and space as they are, else 0. */
int name_entry_char(int ch);

/* The game calls this every frame with the bitmask of players whose panel is entering a name (bit p for player p,
 * 0 when none). */
void name_entry_set_active(unsigned mask);
/* The input layer calls this once per sample with the player the keyboard plays for (from 0, -1 for none). Repeated
 * input ticks between game frames keep the entry up and keep queued keys intact. Keys queued for a panel that left
 * the entry, or for a player the keyboard no longer plays for, are dropped. */
void name_entry_tick(int keyboard_player);
int name_entry_screen_up(void);

/* The input layer offers a key. Returns 1 when the entry is up and took it, so the key must not also act as a bind. */
int name_entry_offer(int kind, int ch);
/* The game takes the next key queued for a player. Returns 0 when there is none. */
int name_entry_take(int player, NameKey *key);
/* Drops queued keys and the screen marks. */
void name_entry_reset(void);

#ifdef __cplusplus
}
#endif
#endif

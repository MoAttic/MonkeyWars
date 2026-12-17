/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Physical keyboard typing for the Controller Pak profile name entry (PAKInterface, a player panel in state 12), beside
 * the canonical gamepad letter picker. Pure C, no SDL. The input layer offers each typed key while the panel of the
 * player the keyboard plays for is entering a name. The screen's frame update takes the keys for that panel and applies
 * them to the same name record the picker edits, so keys and pad steps interleave on one buffer with no mode switch. */
#ifndef N64C_NAME_ENTRY_H
#define N64C_NAME_ENTRY_H
#ifdef __cplusplus
extern "C" {
#endif

#define N64C_NAME_ENTRY_PLAYERS 4

enum {
    N64C_NAME_KEY_CHAR,      /* a letter, digit or space, upper case */
    N64C_NAME_KEY_BACKSPACE, /* drop the character before the cursor */
    N64C_NAME_KEY_CONFIRM,   /* Enter: take the name */
    N64C_NAME_KEY_CANCEL     /* Escape: leave the name entry */
};

typedef struct N64cNameKey {
    int kind;
    int ch;
} N64cNameKey;

/* The character a key types: letters upper case, digits and space as they are, else 0. */
int n64c_name_entry_char(int ch);

/* The game calls this every frame with the bitmask of players whose panel is entering a name (bit p for player p,
 * 0 when none). */
void n64c_name_entry_set_active(unsigned mask);
/* The input layer calls this once per sample with the player the keyboard plays for (0 to 3, -1 for none). Repeated
 * input ticks between game frames keep the entry up and keep queued keys intact. Keys queued for a panel that left
 * the entry, or for a player the keyboard no longer plays for, are dropped. */
void n64c_name_entry_tick(int keyboard_player);
int n64c_name_entry_screen_up(void);

/* The input layer offers a key. Returns 1 when the entry is up and took it, so the key must not also act as a bind. */
int n64c_name_entry_offer(int kind, int ch);
/* The game takes the next key queued for a player. Returns 0 when there is none. */
int n64c_name_entry_take(int player, N64cNameKey *key);
/* Drops queued keys and the screen marks. */
void n64c_name_entry_reset(void);

#ifdef __cplusplus
}
#endif
#endif

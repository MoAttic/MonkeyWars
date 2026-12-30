/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The award console: badge, medal, icon and unlock commands over the player profiles, so every combination a
 * profile can hold is set from the console and tested the same way every time. Each bank is a row of bits in the
 * profile (one bit per award). The commands know nothing of the game: a store answers whether a profile exists and
 * reads and writes one bit, so a unit test fakes it. Plain data with no game and no disk.
 *
 *   badge list [profile]            what the profile holds, as a mask and a count
 *   badge grant <n|all> [profile]   set one award, or every one
 *   badge revoke <n|all> [profile]  clear one award, or every one
 *   badge mask <hex> [profile]      set the whole bank to the mask, bit n is award n
 *   badge all [profile]             the same as mask with every bit set
 *   badge none [profile]            the same as mask 0
 *
 * medal, icon and unlock take the same words. profile is 0 to 7, or all, and is all when left out. */
#ifndef COM_AWARD_H
#define COM_AWARD_H
#include <stdbool.h>
#include <stdint.h>

#include "motech/console.h"
#include "qcommon/com_seat.h"

enum { COM_PROFILES = COM_SEAT_LOCAL_MAX };

typedef enum {
    COM_AWARD_BADGE,  /* one per character, earned by playing it twice */
    COM_AWARD_MEDAL,  /* the match medals */
    COM_AWARD_ICON,   /* one per character kind finished with */
    COM_AWARD_UNLOCK, /* the profile's unlock flags */
    COM_AWARD_BANKS
} Com_AwardBank;

/* The command name of a bank and how many awards it holds (at most 64). */
const char *Com_AwardBankName(Com_AwardBank bank);
int Com_AwardBankCount(Com_AwardBank bank);

typedef struct {
    bool (*present)(void *context, int profile); /* the profile slot is in use */
    bool (*get)(void *context, int profile, Com_AwardBank bank, int index);
    void (*set)(void *context, int profile, Com_AwardBank bank, int index, bool on);
} Com_AwardStore;

struct Com_AwardConsole;
/* What one registered command carries: the console and the bank it edits. */
typedef struct {
    struct Com_AwardConsole *console;
    Com_AwardBank bank;
} Com_AwardSlot;
typedef struct Com_AwardConsole {
    MoTechConsole *console;
    Com_AwardStore store;
    void *context;
    Com_AwardSlot slots[COM_AWARD_BANKS];
} Com_AwardConsole;
enum { COM_AWARD_LINE = 256 };

/* The bank as a mask, bit n set when award n is held. */
uint64_t Com_AwardMask(const Com_AwardConsole *console, int profile, Com_AwardBank bank);
/* Sets the bank to the mask: bits past the bank's count are dropped. False when the profile is not present. */
bool Com_AwardSetMask(const Com_AwardConsole *console, int profile, Com_AwardBank bank, uint64_t mask);

/* Registers badge, medal, icon and unlock through motech_console_register. False, with none registered, when a name is
 * taken or memory runs out. The struct must outlive the registration: the commands carry its address. */
bool Com_AwardConsoleInit(Com_AwardConsole *award, MoTechConsole *console, const Com_AwardStore *store, void *context);
/* Removes the commands this struct registered. */
void Com_AwardConsoleShutdown(Com_AwardConsole *award);
#endif

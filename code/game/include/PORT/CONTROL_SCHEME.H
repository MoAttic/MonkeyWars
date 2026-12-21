/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_CONTROL_SCHEME_H
#define PORT_CONTROL_SCHEME_H

#include "COMMON/GAMEPLAY_SETTINGS.H"

enum { PC_CONTROL_SCHEME = 2 };

extern int IN_LookCurrentScheme(int player);
extern int IN_LookScheme(int player, int scheme);

/* Every player plays the PC scheme (PC_CONTROL_SCHEME, no look spring): the Game Bindings pages edit the binds in
 * config.cfg and no other scheme exists. A profile record always shows that scheme. */
static inline void Port_ShowProfileScheme(signed char *schemeByte, unsigned char *springByte, int player) {
    (void)player;
    *schemeByte = PC_CONTROL_SCHEME;
    *springByte = 0;
}

static inline void Port_StoreProfileScheme(int player, int scheme) {
    (void)scheme;
    (void)IN_LookScheme(player, PC_CONTROL_SCHEME);
}

#endif

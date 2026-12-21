/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_CONTROL_SCHEME_H
#define PORT_CONTROL_SCHEME_H

#include "COMMON/GAMEPLAY_SETTINGS.H"

enum { PC_CONTROL_SCHEME = 2 };

extern int mwui_control_scheme(void);
extern int IN_LookCurrentScheme(int player);
extern int IN_LookScheme(int player, int scheme);

/* Native builds supersede legacy control setups with Player Options (Game Bindings + Input Devices) and keep every
   player in Modern (PC_CONTROL_SCHEME, no legacy look-spring). Without a host scheme (1:1 build), the record stays as is. */
static inline void Port_ShowProfileScheme(signed char *schemeByte, unsigned char *springByte, int player) {
    (void)player;
    if (mwui_control_scheme() < 0)
        return;
    *schemeByte = PC_CONTROL_SCHEME;
    *springByte = 0;
}

static inline void Port_StoreProfileScheme(int player, int scheme) {
    (void)scheme;
    if (mwui_control_scheme() >= 0)
        IN_LookScheme(player, PC_CONTROL_SCHEME);
}

#endif

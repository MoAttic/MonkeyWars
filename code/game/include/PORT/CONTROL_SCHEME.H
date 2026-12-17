/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_CONTROL_SCHEME_H
#define PORT_CONTROL_SCHEME_H

#include "COMMON/GAMEPLAY_SETTINGS.H"

enum { PC_CONTROL_SCHEME = 2 };

#if RAGE_NATIVE_SETTINGS
extern int n64c_control_scheme(void);
extern int n64c_look_current_scheme(int player);
extern int n64c_look_scheme(int player, int scheme);

/* While the host sets the scheme, the look module holds the layout of each player and the game reads it there
   (ENGINE/CONTPAD). A profile slot's record bytes are the menu's own: its screen shows the player's layout when it
   opens and hands the player's choice back when it is stored. The look spring is off in the PC layout, which has none.
   Without a host scheme the record is the layout, as it is in the 1:1 build. */
static inline void Port_ShowProfileScheme(signed char *schemeByte, unsigned char *springByte, int player) {
    int layout;
    if (n64c_control_scheme() < 0)
        return;
    layout = n64c_look_current_scheme(player);
    *schemeByte = layout;
    if (layout == PC_CONTROL_SCHEME)
        *springByte = 0;
}

static inline void Port_StoreProfileScheme(int player, int scheme) {
    if (n64c_control_scheme() >= 0)
        n64c_look_scheme(player, scheme);
}
#endif

#endif

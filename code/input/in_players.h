/* SPDX-License-Identifier: GPL-3.0-or-later */
/** The local pads, apart from the input map, so that a header of pad records needs only the seat numbers. */
#ifndef IN_PLAYERS_H
#define IN_PLAYERS_H

#include "qcommon/com_seat.h"

/** Local players with a pad of their own, each with a port, a pad record and a profile. */
enum { IN_PLAYERS = COM_SEAT_LOCAL_MAX };

#endif

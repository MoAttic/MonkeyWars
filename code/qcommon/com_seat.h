/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file com_seat.h
 * @brief The Player Seat contract. A seat is one local player position, numbered 0 to count - 1. Every per seat
 * resource (input device, Controller Pak slot, field of view, invert Y, HUD layout and profile) is held by the seat
 * and by nothing else, so no global toggle can speak for two seats.
 */
#ifndef COM_SEAT_H
#define COM_SEAT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

/** The seats of a match, people and bots. Every table of seats, views and player records takes its length from this number.
 * It is a macro so that a help text can hold it, as COM_SEAT_MAX_TEXT. */
#define COM_SEAT_MAX 16
#define COM_SEAT_QUOTE(number) #number
#define COM_SEAT_TEXT(number) COM_SEAT_QUOTE(number)
#define COM_SEAT_MAX_TEXT COM_SEAT_TEXT(COM_SEAT_MAX)

/** The people one machine seats, each with a pad, a profile, a card and a view of its own. It is a choice of the menus:
 * every table of local players takes its length from it, so another number needs no other edit. */
#define COM_SEAT_LOCAL_MAX 8
#define COM_SEAT_LOCAL_MAX_TEXT COM_SEAT_TEXT(COM_SEAT_LOCAL_MAX)
_Static_assert(COM_SEAT_LOCAL_MAX <= COM_SEAT_MAX, "every person of a machine has a seat in a match");

enum { COM_SEAT_PROFILE_BYTES = 32, COM_SEAT_NO_DEVICE = -1 };

typedef enum {
    COM_SEAT_OK = 0,
    COM_SEAT_ERR_RANGE = -1,     /* a seat index, count or slot outside its range */
    COM_SEAT_ERR_DUPLICATE = -2, /* a device or Controller Pak slot another seat already holds */
    COM_SEAT_ERR_INVALID = -3    /* a value the field cannot hold */
} Com_SeatStatus;

typedef enum {
    COM_HUD_LAYOUT_CENTRE = 0, /* the 4:3 inset of the cartridge */
    COM_HUD_LAYOUT_CORNERS,
    COM_HUD_LAYOUT_COUNT
} Com_HudLayout;

typedef struct {
    int index;                                /* seat number, 0 to count - 1 */
    int input_device;                         /* device id, COM_SEAT_NO_DEVICE while none is bound */
    int pak_slot;                             /* Controller Pak slot, the seat's in_pakN cvar is pak_slot + 1 */
    int fov_degrees;                          /* vertical field of view, 0 keeps the scene default */
    bool invert_y;                            /* look stick inversion of this seat */
    Com_HudLayout hud_layout;                 /* HUD placement of this seat */
    char profile[COM_SEAT_PROFILE_BYTES];     /* player profile name, empty while none is chosen */
} Com_Seat;

typedef struct {
    Com_Seat seats[COM_SEAT_MAX];
    int count;
} Com_SeatTable;

/**
 * Gives the name of the Controller Pak cvar of a slot.
 * @param slot Controller Pak slot, zero or more.
 * @param out Receives "in_pak" and the slot plus one.
 * @param capacity Bytes of out.
 * @return COM_SEAT_OK, or COM_SEAT_ERR_RANGE for a negative slot or an out too small to hold the name.
 */
static inline int Com_PakCvarName(int slot, char *out, size_t capacity) {
    if (slot < 0 || out == NULL) {
        return COM_SEAT_ERR_RANGE;
    }
    const int written = snprintf(out, capacity, "in_pak%d", slot + 1);
    return (written > 0 && (size_t)written < capacity) ? COM_SEAT_OK : COM_SEAT_ERR_RANGE;
}

/**
 * Makes a table of count seats. Seat i holds Controller Pak slot i, no device, the scene field of view, no
 * inversion, the centre HUD and no profile.
 * @param table The table to fill.
 * @param count Seats, 1 to COM_SEAT_MAX.
 * @return COM_SEAT_OK or COM_SEAT_ERR_RANGE.
 */
int Com_SeatTableInit(Com_SeatTable *table, int count);

/** Gives a seat, or NULL when the index is outside the table. */
const Com_Seat *Com_SeatGet(const Com_SeatTable *table, int seat);

/** Binds a device to a seat. A device another seat holds is COM_SEAT_ERR_DUPLICATE. COM_SEAT_NO_DEVICE unbinds. */
int Com_SeatBindDevice(Com_SeatTable *table, int seat, int device);

/** Moves a seat to a Controller Pak slot below COM_SEAT_MAX. A slot another seat holds is COM_SEAT_ERR_DUPLICATE. */
int Com_SeatSetPakSlot(Com_SeatTable *table, int seat, int slot);

/** Sets the field of view of a seat, 0 for the scene default or 1 to 179 degrees. Safe against a concurrent reader. */
int Com_SeatSetFov(Com_SeatTable *table, int seat, int degrees);

/** Reads the field of view of a seat, 0 when the seat is outside the table. */
int Com_SeatFov(const Com_SeatTable *table, int seat);

int Com_SeatSetInvertY(Com_SeatTable *table, int seat, bool invert);
int Com_SeatSetHudLayout(Com_SeatTable *table, int seat, Com_HudLayout layout);

/** Sets the profile name of a seat. A name that does not fit with its terminator is COM_SEAT_ERR_INVALID. */
int Com_SeatSetProfile(Com_SeatTable *table, int seat, const char *name);

/** Gives the Controller Pak cvar name of a seat. */
int Com_SeatPakCvar(const Com_SeatTable *table, int seat, char *out, size_t capacity);
#endif

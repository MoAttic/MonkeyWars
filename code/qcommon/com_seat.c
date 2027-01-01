/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file com_seat.c
 * @brief The Player Seat table. See com_seat.h.
 */
#include "qcommon/com_seat.h"

#include <string.h>

#include "motech/participant.h"

static_assert(COM_SEAT_MAX == MOTECH_PARTICIPANT_MAX, "a match seats every participant MoTech tells apart");

static bool seat_in_range(const Com_SeatTable *table, int seat) {
    return table != NULL && seat >= 0 && seat < table->count;
}

int Com_SeatTableInit(Com_SeatTable *table, int count) {
    if (table == NULL || count < 1 || count > COM_SEAT_MAX) {
        return COM_SEAT_ERR_RANGE;
    }
    memset(table, 0, sizeof *table);
    table->count = count;
    for (int seat = 0; seat < count; seat++) {
        Com_Seat *entry = &table->seats[seat];
        entry->index = seat;
        entry->input_device = COM_SEAT_NO_DEVICE;
        entry->pak_slot = seat;
        entry->hud_layout = COM_HUD_LAYOUT_CENTRE;
    }
    return COM_SEAT_OK;
}

const Com_Seat *Com_SeatGet(const Com_SeatTable *table, int seat) {
    return seat_in_range(table, seat) ? &table->seats[seat] : NULL;
}

int Com_SeatBindDevice(Com_SeatTable *table, int seat, int device) {
    if (!seat_in_range(table, seat) || device < COM_SEAT_NO_DEVICE) {
        return COM_SEAT_ERR_RANGE;
    }
    if (device != COM_SEAT_NO_DEVICE) {
        for (int other = 0; other < table->count; other++) {
            if (other != seat && table->seats[other].input_device == device) {
                return COM_SEAT_ERR_DUPLICATE;
            }
        }
    }
    table->seats[seat].input_device = device;
    return COM_SEAT_OK;
}

int Com_SeatSetPakSlot(Com_SeatTable *table, int seat, int slot) {
    if (!seat_in_range(table, seat) || slot < 0 || slot >= COM_SEAT_MAX) {
        return COM_SEAT_ERR_RANGE;
    }
    for (int other = 0; other < table->count; other++) {
        if (other != seat && table->seats[other].pak_slot == slot) {
            return COM_SEAT_ERR_DUPLICATE;
        }
    }
    table->seats[seat].pak_slot = slot;
    return COM_SEAT_OK;
}

int Com_SeatSetFov(Com_SeatTable *table, int seat, int degrees) {
    if (!seat_in_range(table, seat)) {
        return COM_SEAT_ERR_RANGE;
    }
    if (degrees < 0 || degrees > 179) {
        return COM_SEAT_ERR_INVALID;
    }
    __atomic_store_n(&table->seats[seat].fov_degrees, degrees, __ATOMIC_RELAXED);
    return COM_SEAT_OK;
}

int Com_SeatFov(const Com_SeatTable *table, int seat) {
    return seat_in_range(table, seat) ? __atomic_load_n(&table->seats[seat].fov_degrees, __ATOMIC_RELAXED) : 0;
}

int Com_SeatSetInvertY(Com_SeatTable *table, int seat, bool invert) {
    if (!seat_in_range(table, seat)) {
        return COM_SEAT_ERR_RANGE;
    }
    table->seats[seat].invert_y = invert;
    return COM_SEAT_OK;
}

int Com_SeatSetHudLayout(Com_SeatTable *table, int seat, Com_HudLayout layout) {
    if (!seat_in_range(table, seat)) {
        return COM_SEAT_ERR_RANGE;
    }
    if ((int)layout < 0 || layout >= COM_HUD_LAYOUT_COUNT) {
        return COM_SEAT_ERR_INVALID;
    }
    table->seats[seat].hud_layout = layout;
    return COM_SEAT_OK;
}

int Com_SeatSetProfile(Com_SeatTable *table, int seat, const char *name) {
    if (!seat_in_range(table, seat)) {
        return COM_SEAT_ERR_RANGE;
    }
    if (name == NULL || strlen(name) >= COM_SEAT_PROFILE_BYTES) {
        return COM_SEAT_ERR_INVALID;
    }
    /* The name may be the seat's own profile, so it is moved before the rest is cleared. */
    const size_t length = strlen(name);
    char *profile = table->seats[seat].profile;
    memmove(profile, name, length + 1);
    memset(profile + length + 1, 0, COM_SEAT_PROFILE_BYTES - length - 1);
    return COM_SEAT_OK;
}

int Com_SeatPakCvar(const Com_SeatTable *table, int seat, char *out, size_t capacity) {
    if (!seat_in_range(table, seat)) {
        return COM_SEAT_ERR_RANGE;
    }
    return Com_PakCvarName(table->seats[seat].pak_slot, out, capacity);
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pickups of the game itself. Each row names the item, which is its model id too, and its sounds. All of them turn alike. */
#include "assets/pack_pickup.h"

#include <stdlib.h>

#include "motech/status.h"
#include "qcommon/com_format.h"

/** The announcement of a rare find. */
enum { DISCOVERY = 299 };

typedef struct Row {
    const char *id;
    Pack_PickupRole role;
    uint32_t item, sound, announce;
} Row;

static const Row k_rows[] = {
    {"weapon_cerebral_bore", PACK_ROLE_WEAPON, 2123, 3596, 0},
    {"weapon_pfm_mine", PACK_ROLE_WEAPON, 2124, 3596, 0},
    {"weapon_iron_claw", PACK_ROLE_WEAPON, 2125, 3596, 0},
    {"weapon_sentry_turret", PACK_ROLE_WEAPON, 2127, 3596, 0},
    {"ammo_energy", PACK_ROLE_AMMO, 3012, 3510, 0},
    {"ammo_energy_alternate", PACK_ROLE_AMMO, 3013, 3510, 0},
    {"ammo_bullets", PACK_ROLE_AMMO, 3014, 3500, 0},
    {"ammo_bullets_alternate", PACK_ROLE_AMMO, 3015, 3500, 0},
    {"ammo_explosives", PACK_ROLE_AMMO, 3016, 3520, 0},
    {"ammo_explosives_alternate", PACK_ROLE_AMMO, 3017, 3520, 0},
    {"health_2", PACK_ROLE_HEALTH, 1701, 1, 0},
    {"health_10", PACK_ROLE_HEALTH, 1702, 1, 0},
    {"health_full", PACK_ROLE_HEALTH, 1703, 1, DISCOVERY},
    {"health_ultra", PACK_ROLE_HEALTH, 1704, 1, DISCOVERY},
    {"health_10_alternate", PACK_ROLE_HEALTH, 1720, 1, 0},
    {"health_15", PACK_ROLE_HEALTH, 1721, 3560, 0},
    {"health_25", PACK_ROLE_HEALTH, 1722, 3560, 0},
    {"health_50", PACK_ROLE_HEALTH, 1723, 3570, 0},
    {"life_force_1", PACK_ROLE_POWERUP, 1705, 1, 0},
    {"life_force_10", PACK_ROLE_POWERUP, 1706, 1, 0},
    {"ammo_pack_1", PACK_ROLE_AMMO, 3033, 3580, 0},
    {"ammo_pack_2", PACK_ROLE_AMMO, 3034, 3580, 0},
    {"ammo_pack_3", PACK_ROLE_AMMO, 3035, 3580, 0},
    {"ammo_pack_4", PACK_ROLE_AMMO, 3036, 3580, 0},
    {"ammo_pack_5", PACK_ROLE_AMMO, 3037, 3580, 0},
    {"ammo_pack_6", PACK_ROLE_AMMO, 3038, 3580, 0},
    {"ammo_pack_7", PACK_ROLE_AMMO, 3039, 3580, 0},
    {"ammo_pack_8", PACK_ROLE_AMMO, 3040, 3580, 0},
    {"ammo_pack_9", PACK_ROLE_AMMO, 3041, 3580, 0},
    {"ammo_pack_10", PACK_ROLE_AMMO, 3042, 3580, 0},
    {"ammo_pack_11", PACK_ROLE_AMMO, 3043, 3580, 0},
    {"ammo_pack_12", PACK_ROLE_AMMO, 3044, 3580, 0},
    {"ammo_pack_13", PACK_ROLE_AMMO, 3045, 3580, 0},
    {"ammo_pack_14", PACK_ROLE_AMMO, 3046, 3580, 0},
    {"ammo_pack_15", PACK_ROLE_AMMO, 3047, 3580, 0},
    {"ammo_pack_16", PACK_ROLE_AMMO, 3048, 3580, 0},
    {"invincibility", PACK_ROLE_POWERUP, 1800, 1, DISCOVERY},
    {"plane_walker", PACK_ROLE_POWERUP, 1801, 1, DISCOVERY},
    {"flashlight", PACK_ROLE_POWERUP, 1802, 1, DISCOVERY},
    {"flashlight_battery", PACK_ROLE_POWERUP, 1803, 1, DISCOVERY},
    {"infrared_goggles", PACK_ROLE_POWERUP, 1807, 1, DISCOVERY},
    {"breath_of_life", PACK_ROLE_POWERUP, 4380, 1, DISCOVERY},
    {"eye_of_truth", PACK_ROLE_POWERUP, 4381, 1, DISCOVERY},
    {"leap_of_faith", PACK_ROLE_POWERUP, 4382, 1, DISCOVERY},
    {"whispers", PACK_ROLE_POWERUP, 4383, 1, DISCOVERY},
    {"heart_of_fire", PACK_ROLE_POWERUP, 4384, 1, DISCOVERY},
    {"feather_blue", PACK_ROLE_KEY, 4400, 1, DISCOVERY},
    {"feather_grey", PACK_ROLE_KEY, 4401, 1, DISCOVERY},
    {"feather_brown", PACK_ROLE_KEY, 4402, 1, DISCOVERY},
    {"feather_purple", PACK_ROLE_KEY, 4403, 1, DISCOVERY},
    {"feather_red", PACK_ROLE_KEY, 4404, 1, DISCOVERY},
    {"nuke_part", PACK_ROLE_KEY, 4500, 1, DISCOVERY},
    {"retaliation", PACK_ROLE_POWERUP, 3030, 3598, 0},
    {"flag", PACK_ROLE_FLAG, 3031, 710, 0},
    {"random_power", PACK_ROLE_POWERUP, 3032, 3530, 0},
};

/**
 * Writes the set of the game.
 * @param out Receives the set.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
int Pack_PickupsBase(Pack_PickupSet *out)
{
    constexpr size_t rows = sizeof k_rows / sizeof k_rows[0];
    Pack_PickupDef *defs = calloc(rows, sizeof *defs);
    if (!defs) {
        *out = (Pack_PickupSet){0};
        return MOTECH_ERR_NOMEM;
    }
    *out = (Pack_PickupSet){.defs = defs};
    out->count = rows;
    for (size_t i = 0; i < rows; ++i) {
        const Row *row = &k_rows[i];
        Pack_PickupDef *def = &out->defs[i];
        Com_Text(def->id, sizeof def->id, "%s", row->id);
        def->role = row->role;
        def->item = row->item;
        def->looks[PACK_PICKUP_BASE] =
            (Pack_PickupLook){.there = true,
                              .motion = {.spin = PACK_PICKUP_GAME_SPIN, .scale = 1.0f},
                              .native = {row->item, row->sound, row->announce, PACK_PICKUP_GAME_RETURN}};
    }
    return MOTECH_OK;
}

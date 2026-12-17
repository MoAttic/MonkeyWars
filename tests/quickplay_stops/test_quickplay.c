/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Quickplay's range checks stop with a name instead of clamping, and the weapon id range is named once. */
#include "PORT/QUICKPLAY.H"
#include <assert.h>
#include <string.h>

static int stops;
static const char *last_stop;

long long n64c_boot_missing(const char *symbol)
{
    ++stops;
    last_stop = symbol;
    return 0;
}

int main(void)
{
    /* Human counts 1 to 4 pass, anything else is a named stop and no match. */
    for (int humans = 1; humans <= QUICKPLAY_PLAYERS; ++humans) assert(Quickplay_HumansOrStop(humans) == humans);
    assert(stops == 0);
    assert(Quickplay_HumansOrStop(0) == 0 && stops == 1 && strstr(last_stop, "human count") != NULL);
    assert(Quickplay_HumansOrStop(7) == 0 && stops == 2);

    /* Bot counts 0 to 3 pass. */
    for (int bots = 0; bots < QUICKPLAY_PLAYERS; ++bots) assert(Quickplay_BotsOrStop(bots) == bots);
    assert(stops == 2);
    assert(Quickplay_BotsOrStop(QUICKPLAY_PLAYERS) == -1 && stops == 3);

    /* Tiers 0 to 2 pass, a tier outside is a named stop and not tier 0. */
    for (int tier = 0; tier < QUICKPLAY_DIFFICULTY_TIERS; ++tier) assert(Quickplay_TierOrStop(tier) == tier);
    assert(stops == 3);
    assert(Quickplay_TierOrStop(3) == -1 && Quickplay_TierOrStop(-1) == -1 && stops == 5);

    /* A model slot id names a weapon flag only inside the weapon id range. */
    assert(Weapon_IndexOfModelId(WEAPON_MODEL_ID_BASE - 1) == -1);
    assert(Weapon_IndexOfModelId(WEAPON_MODEL_ID_BASE) == 0);
    assert(Weapon_IndexOfModelId(WEAPON_MODEL_ID_BASE + WEAPON_COUNT - 1) == WEAPON_COUNT - 1);
    assert(Weapon_IndexOfModelId(WEAPON_MODEL_ID_BASE + WEAPON_COUNT) == -1);
    return 0;
}

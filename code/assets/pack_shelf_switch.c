/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The switches of the additive packs. The server links this and never the list of pack_shelf.c. */
#include "assets/pack_shelf.h"
#include "assets/pack_shelf_internal.h"

#include <stdio.h>

#include "assets/pack_additive.h"
#include "motech/pack_switch.h"
#include "motech/status.h"

static MoTechCvarRegistry *settings;
static Pack_ShelfChangedFn tell;
static void *tell_user;
static bool held_still; /* a match plays */
static bool following;  /* a switch goes back, which is no turn of the player */

/** Passes a turn on, as a MoTechCvarObserverFn. */
static void turned(void *user, const MoTechCvar *cvar, const char *old_value)
{
    (void)user;
    (void)cvar;
    (void)old_value;
    if (tell && !following) tell(tell_user);
}

/**
 * Registers the switch of a pack and watches it. A pack whose switch is refused is on, and stderr says why.
 * @param id The id of the pack.
 */
static void take_switch(const char *id)
{
    char name[MOTECH_PACK_SWITCH_NAME_MAX];
    int status = motech_pack_switch_register(settings, id);
    if (status == MOTECH_ERR_FORMAT) {
        (void)fprintf(stderr, "cvars: the switch of the pack %s holds no 0 or 1 and is on again\n", id);
        status = MOTECH_OK;
    }
    if (status == MOTECH_OK) status = motech_pack_switch_name(id, name, sizeof name);
    if (status == MOTECH_OK) status = motech_cvar_observe(settings, name, turned, nullptr);
    if (status != MOTECH_OK && status != MOTECH_ERR_EXISTS)
        (void)fprintf(stderr, "cvars: the pack %s has no switch: %s\n", id, motech_status_name(status));
}

/** Tells the packs which of them are on, as a Pack_AdditiveSwitchFn. */
static bool is_on(void *user, const char *id, const Pack_Additive *held)
{
    (void)user;
    take_switch(id);
    return held && held_still ? !held->off : motech_pack_switch_on(settings, id);
}

void Pack_ShelfBind(MoTechCvarRegistry *cvars, Pack_ShelfChangedFn changed, void *user)
{
    settings = cvars;
    tell = cvars ? changed : nullptr;
    tell_user = user;
    held_still = false;
    Pack_AdditiveSetSwitch(cvars ? is_on : nullptr, nullptr);
}

void Pack_ShelfLock(bool locked)
{
    held_still = locked;
}

MoTechCvarRegistry *Pack_ShelfSettings(void)
{
    return settings;
}

bool Pack_ShelfLocked(void)
{
    return held_still;
}

bool Pack_ShelfFollow(void)
{
    bool moved = false;
    following = true;
    for (size_t i = 0; settings && i < Pack_AdditiveCount(); ++i) {
        const Pack_Additive *pack = Pack_AdditiveAt(i);
        if (motech_pack_switch_on(settings, pack->id) == !pack->off) continue;
        const int status = motech_pack_switch_set(settings, pack->id, !pack->off);
        (void)fprintf(stderr, "pack: %s stays %s\n", pack->id, pack->off ? "off" : "on");
        if (status == MOTECH_OK)
            moved = true;
        else
            (void)fprintf(stderr, "pack: the switch of %s does not go back: %s\n", pack->id, motech_status_name(status));
    }
    following = false;
    return moved;
}

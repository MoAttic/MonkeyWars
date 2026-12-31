/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The list of the installed packs and mods. It is read from the packs and the settings on each call. */
#include "assets/pack_shelf.h"
#include "assets/pack_shelf_internal.h"

#include <string.h>

#include "assets/pack_additive.h"
#include "motech/pack_switch.h"
#include "motech/status.h"
#include "qcommon/pack_mods.h"

/** The setting that names the active mod. */
static const char MOD_SETTING[] = "fs_game";

/**
 * Reads the id of the active mod.
 * @return The id, empty for none.
 */
static const char *active_mod(void)
{
    const MoTechCvar *cvar = Pack_ShelfSettings() ? motech_cvar_find(Pack_ShelfSettings(), MOD_SETTING) : nullptr;
    return cvar ? cvar->string : "";
}

/**
 * Finds a mod by its place after the packs. An active mod that the list of the mods lacks comes last, so it can be turned off.
 * @param place From 0.
 * @param title Receives what the player reads.
 * @return Its id, nullptr past the last one.
 */
static const char *mod_at(size_t place, const char **title)
{
    const char *active = active_mod();
    const size_t count = Mods_Count() > 0 ? (size_t)Mods_Count() - 1 : 0; /* the first choice is the game with no mod */
    if (place < count) {
        *title = Mods_Name((int)place + 1);
        return Mods_Id((int)place + 1);
    }
    bool listed = !active[0];
    for (size_t i = 1; i <= count && !listed; ++i) listed = !strcmp(Mods_Id((int)i), active);
    *title = active;
    return place == count && !listed ? active : nullptr;
}

bool Pack_ShelfAt(size_t index, Pack_ShelfEntry *out)
{
    const Pack_Additive *pack = Pack_AdditiveAt(index);
    if (pack) {
        *out = (Pack_ShelfEntry){.title = pack->title, .on = motech_pack_switch_on(Pack_ShelfSettings(), pack->id)};
        return true;
    }
    const char *title = nullptr;
    const char *id = mod_at(index - Pack_AdditiveCount(), &title);
    if (!id) return false;
    *out = (Pack_ShelfEntry){.title = title, .on = !strcmp(id, active_mod())};
    return true;
}

int Pack_ShelfTurn(size_t index, bool on)
{
    if (Pack_ShelfLocked()) return MOTECH_ERR_UNSUPPORTED;
    const Pack_Additive *pack = Pack_AdditiveAt(index);
    if (pack) return motech_pack_switch_set(Pack_ShelfSettings(), pack->id, on);
    const char *title = nullptr;
    const char *id = mod_at(index - Pack_AdditiveCount(), &title);
    if (!id) return MOTECH_ERR_NOT_FOUND;
    /* To turn off a mod that is off leaves the active one alone. */
    if (!on && strcmp(id, active_mod()) != 0) return MOTECH_OK;
    return motech_cvar_set(Pack_ShelfSettings(), MOD_SETTING, on ? id : "");
}

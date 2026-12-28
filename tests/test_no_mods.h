/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The mods of the Cheats page for the menu tests that bind the options rows with no pack installed.
 */
#ifndef TEST_NO_MODS_H
#define TEST_NO_MODS_H

#include "motech/status.h"
#include "ui/screens/options_rows.h"

static inline int test_no_mod_count(void) { return 0; }

static inline const char *test_no_mod_title(int mod) {
    (void)mod;
    return nullptr;
}

static inline Pack_Switch test_no_mod_state(int mod, Pack_List list) {
    (void)mod;
    (void)list;
    return PACK_SWITCH_NONE;
}

static inline int test_no_mod_set(int mod, Pack_List list, bool on) {
    (void)mod;
    (void)list;
    (void)on;
    return MOTECH_ERR_UNSUPPORTED;
}

/** The value of the mods member of a binding. */
#define TEST_NO_MODS {test_no_mod_count, test_no_mod_title, test_no_mod_state, test_no_mod_set}

#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
static void binding_action_names_test(void)
{
    static const char *const move_and_look[][4] = {
        {"MOVE FORWARD", "MOVE BACK", "LOOK DOWN", "LOOK UP"},
        {"LOOK DOWN", "LOOK UP", "MOVE FORWARD", "MOVE BACK"},
        {NULL, NULL, "MOVE FORWARD", "MOVE BACK"},
    };
    static const int directions[] = {NATIVE_ACT_CUP, NATIVE_ACT_CDOWN, NATIVE_ACT_STICK_UP, NATIVE_ACT_STICK_DOWN};
    static const char *const menu_names[] = {
        "MENU UP", "MENU DOWN", "MENU LEFT", "MENU RIGHT", "MENU CONFIRM", "MENU BACK", "MENU PAUSE",
    };
    check(NATIVE_ACT_MENU_UP == 23 && NATIVE_ALL_ACT_COUNT == 30, "archive action indices stay fixed");
    for (int scheme = BIND_NORMAL; scheme <= BIND_PC; ++scheme) {
        for (size_t i = 0; i < sizeof directions / sizeof *directions; ++i) {
            const char *got = binding_action_label(scheme, directions[i]);
            check(move_and_look[scheme][i] ? (got && !strcmp(got, move_and_look[scheme][i])) : got == NULL,
                  "action names follow the player's layout");
        }
        if (scheme == BIND_PC) {
            check(!binding_action_label(scheme, NATIVE_ACT_L) && !binding_action_label(scheme, NATIVE_ACT_DUP) &&
                      !binding_action_label(scheme, NATIVE_ACT_CUP) &&
                      !binding_action_label(scheme, NATIVE_ACT_CDOWN) &&
                      !binding_action_label(scheme, NATIVE_ACT_CLEFT) &&
                      !binding_action_label(scheme, NATIVE_ACT_CRIGHT),
                  "manual crouch, legacy menu up, and Digital Look C-buttons stay hidden in Modern");
        } else {
            check(!strcmp(binding_action_label(scheme, NATIVE_ACT_L), "ITEM MENU"),
                  "legacy item menu stays available");
        }
        check(!strcmp(binding_action_label(scheme, NATIVE_ACT_DDOWN),
                      scheme == BIND_PC ? "USE ITEM" : "GAME MENU DOWN"),
              "the gameplay action has a distinct name from menu navigation");
        for (int action = NATIVE_ACT_MENU_UP; action < NATIVE_ALL_ACT_COUNT; ++action) {
            const int expected = action <= NATIVE_ACT_MENU_RIGHT ? BIND_MENU_NAV : BIND_MENU_ACTIONS;
            check(!strcmp(binding_action_label(scheme, action), menu_names[action - NATIVE_ACT_MENU_UP]) &&
                  native_binding_category(scheme, action) == expected, "menu actions have names and stay under 6 per category");
        }
        int per_cat[BIND_CATEGORY_COUNT] = {0};
        for (int action = 0; action < NATIVE_ALL_ACT_COUNT; ++action)
            if (binding_action_label(scheme, action))
                ++per_cat[native_binding_category(scheme, action)];
        for (int c = 0; c < BIND_CATEGORY_COUNT; ++c)
            check(per_cat[c] <= 6, "every binding category holds at most 6 controls");
    }
}

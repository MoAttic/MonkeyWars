/* SPDX-License-Identifier: GPL-3.0-or-later */
static void binding_action_names_test(void)
{
    static const char *const move_and_look[][4] = {
        {"MOVE FORWARD", "MOVE BACK", "LOOK DOWN", "LOOK UP"},
        {"LOOK DOWN", "LOOK UP", "MOVE FORWARD", "MOVE BACK"},
        {NULL, NULL, "MOVE FORWARD", "MOVE BACK"},
    };
    static const int directions[] = {N64C_ACT_CUP, N64C_ACT_CDOWN, N64C_ACT_STICK_UP, N64C_ACT_STICK_DOWN};
    static const char *const menu_names[] = {
        "MENU UP", "MENU DOWN", "MENU LEFT", "MENU RIGHT", "MENU CONFIRM", "MENU BACK", "MENU PAUSE",
    };
    check(N64C_ACT_MENU_UP == 23 && N64C_ALL_ACT_COUNT == 30, "archive action indices stay fixed");
    for (int scheme = BIND_NORMAL; scheme <= BIND_PC; ++scheme) {
        for (size_t i = 0; i < sizeof directions / sizeof *directions; ++i) {
            const char *got = n64c_binding_action_label(scheme, directions[i]);
            check(move_and_look[scheme][i] ? (got && !strcmp(got, move_and_look[scheme][i])) : got == NULL,
                  "action names follow the player's layout");
        }
        if (scheme == BIND_PC) {
            check(!n64c_binding_action_label(scheme, N64C_ACT_L) && !n64c_binding_action_label(scheme, N64C_ACT_DUP) &&
                      !n64c_binding_action_label(scheme, N64C_ACT_CUP) &&
                      !n64c_binding_action_label(scheme, N64C_ACT_CDOWN) &&
                      !n64c_binding_action_label(scheme, N64C_ACT_CLEFT) &&
                      !n64c_binding_action_label(scheme, N64C_ACT_CRIGHT),
                  "manual crouch, legacy menu up, and Digital Look C-buttons stay hidden in Modern");
        } else {
            check(!strcmp(n64c_binding_action_label(scheme, N64C_ACT_L), "ITEM MENU"),
                  "legacy item menu stays available");
        }
        check(!strcmp(n64c_binding_action_label(scheme, N64C_ACT_DDOWN),
                      scheme == BIND_PC ? "USE ITEM" : "GAME MENU DOWN"),
              "the gameplay action has a distinct name from menu navigation");
        for (int action = N64C_ACT_MENU_UP; action < N64C_ALL_ACT_COUNT; ++action) {
            const int expected = action <= N64C_ACT_MENU_RIGHT ? BIND_MENU_NAV : BIND_MENU_ACTIONS;
            check(!strcmp(n64c_binding_action_label(scheme, action), menu_names[action - N64C_ACT_MENU_UP]) &&
                  n64c_binding_category(scheme, action) == expected, "menu actions have names and stay under 6 per category");
        }
        int per_cat[BIND_CATEGORY_COUNT] = {0};
        for (int action = 0; action < N64C_ALL_ACT_COUNT; ++action)
            if (n64c_binding_action_label(scheme, action))
                ++per_cat[n64c_binding_category(scheme, action)];
        for (int c = 0; c < BIND_CATEGORY_COUNT; ++c)
            check(per_cat[c] <= 6, "every binding category holds at most 6 controls");
    }
}

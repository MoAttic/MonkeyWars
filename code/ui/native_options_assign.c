/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Control Options: the root with its three entries, and the page "Select Players".
 * Included twice by native_options.c to share its private archive node and row types: the first time for the rows and the
 * state, the second time (ASSIGN_RUNTIME) for what needs the page's live record.
 *
 * The page is player first. The first row is a left and right selector of PLAYER 1 to PLAYER 4. The rows
 * under it belong to the chosen player: PLUGGED IN with OFF and ON, INPUT with the connected input that plays the player
 * (or NONE), REFRESH INPUTS to rescan connected SDL3 gamepads, and Go Back.
 * The players plugged in are contiguous: PLAYER N can be chosen only while PLAYER N - 1 is plugged in
 * (native_assign_player_selectable). Player 1 is always plugged in and its PLUGGED IN cannot be turned; with
 * no physical keyboard and mouse and no gamepad its INPUT reads NONE, and the keyboard and mouse is never made up.
 * The gamepad the INPUT row shows beats the chosen player's cadence: PLAYER N rumbles and blinks its light N times
 * (native_input_focus_heartbeat), so a player can tell which pad plays them.
 * The window thread owns the assignment table (shim/native_assign.h). This page reads a copy of it and posts an edit through
 * the mailbox of binding_menu.c, then shows what the table answered, so a refusal leaves the old value on show. An edit
 * plays at once and stays in the Options session until Go Back asks APPLY CHANGES? as every page does. The value rows
 * are button rows whose value text this page writes itself, as the bindings page does, so a name is never cut by the
 * widget's 19 character list entries. */
#ifndef ASSIGN_RUNTIME

enum { ASSIGN_SELECT_ROW, ASSIGN_PLUG_ROW, ASSIGN_INPUT_ROW, ASSIGN_REFRESH_ROW, ASSIGN_BACK_ROW,
       ASSIGN_ROW_COUNT, ASSIGN_NAME = 64 };

static struct {
    AssignView view;                  /* the copy the page last read */
    int player;                           /* the player the page shows (1..4), kept for the run */
    char text[ASSIGN_ROW_COUNT][ASSIGN_NAME]; /* the value text each row shows now */
    int pending, asked_kind;              /* an edit the window thread has not answered, and what was asked */
    int alpha;                            /* the alpha of an enabled row */
    unsigned press;
    char last_focus[ASSIGNVIEW_ID];  /* pad that drove the last press so single-pad nav never bounces */
} s_assign;

static void assign_ask(int kind, const char *id, int player)
{
    In_NativeAssignAsk(kind, id, player);
    s_assign.pending = 1;
    s_assign.asked_kind = kind;
}

static void assign_refresh_activate(void)
{
    if (s_assign.pending) return;
    assign_ask(ASSIGN_ASK_REFRESH, "", 0);
}

/* The names the INPUT row always can show, which the page measures its value column by as PLUGGED IN measures OFF and
 * ON: the panel widens until KEYBOARD AND MOUSE shows whole. A gamepad's name wider than that is cut at a word end. */
static const char *const k_assign_input_names[] = {"KEYBOARD AND MOUSE", "NONE", NULL};

static const OptRow k_assign_rows[ASSIGN_ROW_COUNT] = {
    [ASSIGN_SELECT_ROW] = {.kind = ROW_ASSIGN, .caption = ""},
    [ASSIGN_PLUG_ROW] = {.kind = ROW_ASSIGN, .caption = "PLUGGED IN", .values = k_toggles},
    [ASSIGN_INPUT_ROW] = {.kind = ROW_ASSIGN, .caption = "INPUT", .values = k_assign_input_names},
    [ASSIGN_REFRESH_ROW] = {.kind = ROW_OPEN, .caption = "REFRESH INPUTS", .activate = assign_refresh_activate},
    [ASSIGN_BACK_ROW] = {.kind = ROW_BACK},
};

/* The four entries of Player Options. */
static const OptRow k_control_rows[] = {
    {.kind = ROW_OPEN, .caption = "SELECT PLAYERS", .opens = OPT_PAGE_CONTROL_ASSIGN},
    {.kind = ROW_OPEN, .caption = "PLAYER SETTINGS", .opens = OPT_PAGE_PLAYER_SETTINGS},
    {.kind = ROW_OPEN, .caption = "GAME BINDINGS", .opens = OPT_PAGE_BINDINGS},
    {.kind = ROW_OPEN, .caption = "INPUT DEVICES", .opens = OPT_PAGE_CONTROL_SETTINGS},
    {.kind = ROW_BACK},
};

#else /* ASSIGN_RUNTIME */

/* What the window thread last reported. Zero inputs stays empty; keyboard and mouse is never fabricated. */
static void assign_read(AssignView *view)
{
    In_NativeAssignNow(view);
}

static int assign_find(const AssignView *view, const char *id)
{
    for (int i = 0; i < view->count; ++i)
        if (!strcmp(view->row[i].id, id)) return i;
    return -1;
}

/* The players plugged in: Player 1 always, players 2 to 4 while an input plays them, as
 * native_assign_plugged_players counts them on the table. */
static unsigned assign_plugged(const AssignView *view)
{
    unsigned plugged = 1u;
    for (int i = 0; i < view->count; ++i)
        if (view->row[i].player >= 1 && view->row[i].player <= NATIVE_PLAYERS) plugged |= 1u << (view->row[i].player - 1);
    return plugged;
}

/* The index of the input that plays player, or -1 for NONE. */
static int assign_holder(const AssignView *view, int player)
{
    for (int i = 0; i < view->count; ++i)
        if (view->row[i].player == player) return i;
    return -1;
}

/* The player the page shows. A player that can no longer be chosen (the player below it went out) gives way to the
 * highest player below it that can. */
static int assign_current(const AssignView *view)
{
    if (s_assign.player < 1 || s_assign.player > NATIVE_PLAYERS) s_assign.player = 1;
    while (s_assign.player > 1 && !native_assign_player_selectable(assign_plugged(view), s_assign.player))
        --s_assign.player;
    return s_assign.player;
}

/* How many players can be chosen now. */
static int assign_selectable_count(const AssignView *view)
{
    int count = 0;
    for (int player = 1; player <= NATIVE_PLAYERS; ++player)
        count += native_assign_player_selectable(assign_plugged(view), player);
    return count;
}

/* A device name in capitals. It is never scaled: a name wider than the row is cut at a word end, and the number a second
 * pad of the same name carries stays. */
static void assign_name(char *out, size_t capacity, const char *name, const OptText *text)
{
    char main[ASSIGN_NAME];
    size_t length = 0;
    for (; name[length] && length + 1 < sizeof main; ++length) {
        const unsigned char c = (unsigned char)name[length];
        main[length] = c >= 32 && c < 127 ? (char)toupper(c) : '-';
    }
    main[length] = 0;
    char tail[8] = "";
    size_t digits = length;
    while (digits > 0 && main[digits - 1] >= '0' && main[digits - 1] <= '9') --digits;
    if (digits > 1 && digits < length && main[digits - 1] == ' ' && length - digits + 2 < sizeof tail) {
        snprintf(tail, sizeof tail, " %s", main + digits);
        length = digits - 1;
        main[length] = 0;
    }
    for (;;) {
        snprintf(out, capacity, "%s%s", main, tail);
        if (!text || length <= 1 ||
            Node_MeasureTextPrefix((s32)text->font, (u8 *)out, (s32)strlen(out)) + 2 <= text->node.w)
            return;
        size_t word = length;
        while (word > 1 && main[word - 1] != ' ') --word;
        length = word > 1 ? word - 1 : length - 1;
        main[length] = 0;
    }
}

/* Shows every row, links them in a ring and places them. Before the create event the rows are the
 * plain nodes (rows[] given); afterwards they are the widgets that wrap them, found by id. */
static void assign_place(OptNode *panel, OptNode *pattern, OptImage *stripes, OptElement *const *plain, OptRoot *root,
                         int back_id, int fade_id)
{
    OptElement *rows[ASSIGN_ROW_COUNT];
    OptNode *layout[ASSIGN_ROW_COUNT];
    for (int i = 0; i < ASSIGN_ROW_COUNT; ++i) {
        rows[i] = plain ? plain[i] :
            (OptElement *)Node_FindWidgetByResourceId(root, i == ASSIGN_BACK_ROW ? back_id : OPT_ROW_ID + i);
        if (plain) {
            rows[i]->node.flags |= NODE_VISIBLE;
        } else {
            Widget_SetWidgetFlag08(rows[i], 1);
            OptNode *inner = opt_child(&rows[i]->node);
            if (inner && inner->kind == KIND_ELEMENT) inner->flags |= NODE_VISIBLE;
        }
        layout[i] = &rows[i]->node;
    }
    for (int k = 0; k < ASSIGN_ROW_COUNT; ++k) {
        rows[k]->node.flags |= NODE_LINKED;
        rows[k]->links[0] = opt_node_set(&rows[(k + ASSIGN_ROW_COUNT - 1) % ASSIGN_ROW_COUNT]->node);
        rows[k]->links[1] = opt_node_set(&rows[(k + 1) % ASSIGN_ROW_COUNT]->node);
        rows[k]->links[2] = rows[k]->links[3] = opt_node_set(NULL);
    }
    options_layout_pinned_bg(panel, pattern, stripes, layout[0], layout + 1, ASSIGN_ROW_COUNT - 2,
                             layout[ASSIGN_ROW_COUNT - 1], layout[0]->h > 12 ? layout[0]->h : 12,
                             ASSIGN_ROW_COUNT - 2, fade_id);
    options_center_selector(panel, &rows[ASSIGN_SELECT_ROW]->node,
                            (OptText *)(void *)find(opt_child(&root->node), OPT_VALUE_ID + ASSIGN_SELECT_ROW));
}

/* The value text of a row, on the plain row or on the widget that wraps it. */
static OptText *assign_value(OptRoot *root, int row)
{
    return (OptText *)(void *)find(opt_child(&root->node), OPT_VALUE_ID + row);
}

/* Relink vertical navigation across only enabled rows so Up/Down skips disabled rows cleanly. */
static void assign_relink(OptLive *live, OptRoot *root)
{
    OptNode *nodes[ASSIGN_ROW_COUNT];
    OptNode *enabled[ASSIGN_ROW_COUNT];
    size_t enabled_count = 0;
    for (int i = 0; i < ASSIGN_ROW_COUNT; ++i) {
        const int id = i == ASSIGN_BACK_ROW ? live->look->back : OPT_ROW_ID + i;
        nodes[i] = find(opt_child(&root->node), id);
        if (nodes[i] && !(live->disabled_rows & (1u << i)))
            enabled[enabled_count++] = nodes[i];
    }
    if (!enabled_count) return;
    link_vertical(enabled, enabled_count);
    for (int i = 0; i < ASSIGN_ROW_COUNT; ++i) {
        if (!nodes[i] || !(live->disabled_rows & (1u << i))) continue;
        OptNode *prev = NULL, *next = NULL;
        for (int step = 1; step < ASSIGN_ROW_COUNT; ++step) {
            const int up = (i - step + ASSIGN_ROW_COUNT) % ASSIGN_ROW_COUNT;
            if (!prev && nodes[up] && !(live->disabled_rows & (1u << up))) prev = nodes[up];
            const int down = (i + step) % ASSIGN_ROW_COUNT;
            if (!next && nodes[down] && !(live->disabled_rows & (1u << down))) next = nodes[down];
        }
        OptElement *row = (OptElement *)(void *)nodes[i];
        row->links[0] = opt_node_set(prev ? prev : enabled[enabled_count - 1]);
        row->links[1] = opt_node_set(next ? next : enabled[0]);
    }
}

/* A row is enabled or dimmed. Disabled rows are skipped by vertical links and do nothing. */
static void assign_enable(OptLive *live, OptRoot *root, int row, int enabled)
{
    if (live->host) { /* the scene greys the row and its focus skips it */
        if (enabled) live->disabled_rows &= ~(1u << row);
        else live->disabled_rows |= 1u << row;
        host_disabled_sync(live);
        return;
    }
    OptNode *node = find(opt_child(&root->node), OPT_ROW_ID + row);
    if (!node) return;
    if (enabled) {
        live->disabled_rows &= ~(1u << row);
        node->flags &= (u16)~NODE_DISABLED;
        node->alpha = (u8)s_assign.alpha;
    } else {
        live->disabled_rows |= 1u << row;
        node->flags |= NODE_DISABLED;
        node->alpha = 128;
    }
    assign_relink(live, root);
}

/* Writes what the report says into the rows: the chosen player, whether it is plugged in and the input that plays it,
 * and which rows work. */
static void assign_show(OptLive *live, OptRoot *root)
{
    const AssignView *view = &s_assign.view;
    const int player = assign_current(view);
    const unsigned plugged = assign_plugged(view);
    const int plugged_in = (plugged & (1u << (player - 1))) != 0;
    const int at = assign_holder(view, player);
    const AssignRow *input = at >= 0 ? &view->row[at] : NULL;
    char text[ASSIGN_ROW_COUNT][ASSIGN_NAME] = {{0}};
    OptNode *select_row = live->host ? NULL : find(opt_child(&root->node), OPT_ROW_ID + ASSIGN_SELECT_ROW);
    snprintf(text[ASSIGN_SELECT_ROW], ASSIGN_NAME, "PLAYER %d", player);
    snprintf(text[ASSIGN_PLUG_ROW], ASSIGN_NAME, "%s", plugged_in ? "ON" : "OFF");
    if (input) assign_name(text[ASSIGN_INPUT_ROW], ASSIGN_NAME, input->name, live->host ? NULL : assign_value(root, ASSIGN_INPUT_ROW));
    else snprintf(text[ASSIGN_INPUT_ROW], ASSIGN_NAME, "NONE");
    if (select_row) options_set_selector_arrows(select_row, assign_selectable_count(view) > 1);
    for (int row = 0; row < ASSIGN_ROW_COUNT; ++row) {
        if (row != ASSIGN_SELECT_ROW && row != ASSIGN_PLUG_ROW && row != ASSIGN_INPUT_ROW) continue;
        /* the text node keeps the pointer it is given, so it points at this page's own copy */
        OptText *value = live->host ? NULL : assign_value(root, row);
        const int changed = strcmp(s_assign.text[row], text[row]) != 0;
        snprintf(s_assign.text[row], ASSIGN_NAME, "%.*s", ASSIGN_NAME - 1, text[row]);
        if (value && changed) opt_set_text(value, s_assign.text[row]);
    }
    /* Inside a match the roster is fixed. Player 1's PLUGGED IN never turns. INPUT works for a player plugged in when an
     * input is connected to give it. */
    assign_enable(live, root, ASSIGN_PLUG_ROW, !view->in_match && native_assign_player_toggleable(plugged, player));
    assign_enable(live, root, ASSIGN_INPUT_ROW, !view->in_match && plugged_in && view->count > 0);
    /* the cadence rumble and LED identification of the pad that plays the chosen player */
    In_NativeAssignPulse((live->closing || !input || !strcmp(input->id, "kbm")) ? NULL : input->id, player);
}

/* The page's build: reads the report, names the player and places the rows. The rows are the plain nodes. */
static void assign_build(OptLive *live, OptRoot *root, OptNode *panel, OptNode *pattern, OptElement *const *rows)
{
    assign_read(&s_assign.view);
    s_assign.pending = 0;
    s_assign.asked_kind = 0;
    s_assign.press = s_assign.view.press;
    snprintf(s_assign.last_focus, sizeof s_assign.last_focus, "%s", s_assign.view.focus);
    s_assign.alpha = rows[ASSIGN_SELECT_ROW]->node.alpha;
    memset(s_assign.text, 0, sizeof s_assign.text);
    live->disabled_rows = 0;
    assign_place(panel, pattern, live->stripes, rows, root, live->look->back, live->look->fade_item);
    assign_show(live, root);
}

/* An edit by left or right on a value row. The window thread answers it, and the frame after shows what the table says. */
static void assign_direction(OptLive *live, s32 event, s32 press)
{
    if (press != 1 || (event != EVENT_LEFT && event != EVENT_RIGHT) || live->closing) return;
    const int row = page_focused_id(live) - OPT_ROW_ID;
    if (row != ASSIGN_SELECT_ROW && row != ASSIGN_PLUG_ROW && row != ASSIGN_INPUT_ROW) return;
    const AssignView *view = &s_assign.view;
    const int step = event == EVENT_LEFT ? -1 : 1;
    const int player = assign_current(view);
    if (row == ASSIGN_SELECT_ROW) {
        /* the next player that can be chosen, around the ends */
        for (int n = 1; n < NATIVE_PLAYERS; ++n) {
            const int next = (player - 1 + step * n + NATIVE_PLAYERS * NATIVE_PLAYERS) % NATIVE_PLAYERS + 1;
            if (!native_assign_player_selectable(assign_plugged(view), next)) continue;
            s_assign.player = next;
            s_assign.press = view->press;
            if (view->focus[0]) snprintf(s_assign.last_focus, sizeof s_assign.last_focus, "%s", view->focus);
            MarkMenuEventHandled();
            assign_show(live, live->root);
            return;
        }
        return;
    }
    if (s_assign.pending || (live->disabled_rows & (1u << row))) return;
    MarkMenuEventHandled();
    if (row == ASSIGN_PLUG_ROW) {
        const int plugged_in = (assign_plugged(view) & (1u << (player - 1))) != 0;
        assign_ask(plugged_in ? ASSIGN_ASK_PLAYER_OFF : N64C_ASSIGN_ASK_PLAYER_ON, "", player);
        return;
    }
    /* INPUT: the next connected input, around the ends */
    if (view->count < 1) return;
    const int at = assign_holder(view, player);
    const int next = at < 0 ? (step > 0 ? 0 : view->count - 1) : (at + step + view->count) % view->count;
    if (next == at) return;
    assign_ask(N64C_ASSIGN_ASK_GIVE, view->row[next].id, player);
}

/* An edit the window thread has not answered. The page's frame hook stops while it closes, so this reads it. */
static int assign_hook_settling(void)
{
    char error[96];
    if (!s_assign.pending) return 0;
    const int answer = In_NativeAssignAnswer(error, sizeof error);
    if (answer == N64C_ASK_PENDING) return 1;
    s_assign.pending = 0;
    if (answer == N64C_ASK_REFUSED)
        fprintf(stderr, "boot-options: page assign ask %d refused: %s\n", s_assign.asked_kind, error);
    s_assign.asked_kind = 0;
    return 0;
}

/* One frame of the page: the answer to the last edit, inputs that came or went, a press on a pad. */
static void assign_frame(OptLive *live)
{
    char error[96];
    OptRoot *root = live->root;
    if (s_assign.pending) {
        const int answer = In_NativeAssignAnswer(error, sizeof error);
        if (answer == N64C_ASK_PENDING) return;
        s_assign.pending = 0;
        if (answer == N64C_ASK_REFUSED)
            fprintf(stderr, "boot-options: page assign ask %d refused: %s\n", s_assign.asked_kind, error);
        s_assign.asked_kind = 0;
    }
    assign_read(&s_assign.view);
    const AssignView *view = &s_assign.view;

    /* Only auto-focus when multiple pads are connected and a DIFFERENT pad pressed than the one driving nav. */
    if (view->press != s_assign.press) {
        s_assign.press = view->press;
        const int different_pad = view->focus[0] && strcmp(view->focus, s_assign.last_focus) != 0;
        snprintf(s_assign.last_focus, sizeof s_assign.last_focus, "%s", view->focus);
        int pad_count = 0;
        for (int i = 0; i < view->count; ++i)
            if (strcmp(view->row[i].id, "kbm") != 0) ++pad_count;
        if (pad_count > 1 && different_pad) {
            const int pressed = assign_find(view, view->focus);
            if (pressed >= 0 && view->row[pressed].player >= 1) s_assign.player = view->row[pressed].player;
        }
    }
    assign_show(live, root);
}

#endif /* ASSIGN_RUNTIME */

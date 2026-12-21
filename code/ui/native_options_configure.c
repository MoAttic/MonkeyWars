/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Control Options: the page "Configure input devices".
 * Included twice by native_options.c to share its private archive node and row types: the first time for the rows and the
 * state, the second time (CONFIGURE_RUNTIME) for what needs the page's live record.
 *
 * The top selector (SECTION_ROW) chooses PLAYER 1 through PLAYER 4 (shared with GAME BINDINGS) with arrows always visible.
 * Directly below it, CONFIGURE_DEVICE_ROW lists only the input devices assigned to that player, showing its left and right
 * arrows only when more than one device is assigned to that player.
 * When a gamepad is selected, TEST VIBRATION is the first selectable option under the two selectors, followed by gamepad
 * tuning options. When KEYBOARD AND MOUSE is selected, keyboard and mouse tuning options are shown without TEST VIBRATION.
 * All 0 to 100 percent options render as bar fill sliders with centered smaller menu font in an inverse shade. */
#ifndef CONFIGURE_RUNTIME

enum {
    CONFIGURE_DEVICE_ROW = 0,
    CONFIGURE_TEST_ROW = 1,
    CONFIGURE_SLOT_FIRST = 2,
    CONFIGURE_MAX_SLOTS = 9,
    CONFIGURE_BACK_ROW = CONFIGURE_SLOT_FIRST + CONFIGURE_MAX_SLOTS,
    CONFIGURE_ROW_COUNT = CONFIGURE_BACK_ROW + 1,
    CONFIGURE_TEXT = 64
};
enum {
    CFG_GRP_PAD,
    CFG_GRP_MOUSE,
    CFG_GRP_KEYBOARD
};
enum {
    CFG_FMT_INT,
    CFG_FMT_TENTHS,
    CFG_FMT_PERCENT,
    CFG_FMT_CHOICE
};

typedef struct {
    const char *caption;
    int group;
    size_t offset;
    int step; /* the limits are the controls store's own: configure_range */
    int fmt;
    const char *const *choices;
} ConfigureItem;

static const char *const k_configure_layout[] = {"DEFAULT", "SOUTHPAW", NULL};
static const char *const k_configure_curve[] = {"LINEAR", "PRECISE", "DYNAMIC", NULL};
static const char *const k_configure_walk[] = {"HOLD", "TOGGLE", NULL};
static const char *const k_configure_wheel_key[] = {"HOLD", "TOGGLE", "OFF", NULL};
static const char *const k_configure_value_sample[] = {"SOUTHPAW", "DYNAMIC", "TOGGLE", "100%", NULL};

static const ConfigureItem k_cfg_pad[] = {
    {"LOOK SENSITIVITY", CFG_GRP_PAD, offsetof(N64cGamepadSettings, look_sensitivity), 1, CFG_FMT_INT, NULL},
    {"INVERT LOOK", CFG_GRP_PAD, offsetof(N64cGamepadSettings, invert_y), 1, CFG_FMT_CHOICE, k_toggles},
    {"LOOK CURVE", CFG_GRP_PAD, offsetof(N64cGamepadSettings, look_curve), 1, CFG_FMT_CHOICE, k_configure_curve},
    {"MOVE DEAD ZONE", CFG_GRP_PAD, offsetof(N64cGamepadSettings, move_dead_zone), 1, CFG_FMT_PERCENT, NULL},
    {"LOOK DEAD ZONE", CFG_GRP_PAD, offsetof(N64cGamepadSettings, look_dead_zone), 1, CFG_FMT_PERCENT, NULL},
    {"STICK LAYOUT", CFG_GRP_PAD, offsetof(N64cGamepadSettings, stick_layout), 1, CFG_FMT_CHOICE, k_configure_layout},
    {"RUMBLE", CFG_GRP_PAD, offsetof(N64cGamepadSettings, vibration), 1, CFG_FMT_CHOICE, k_toggles},
    {"RUMBLE POWER", CFG_GRP_PAD, offsetof(N64cGamepadSettings, vibration_strength), 10, CFG_FMT_PERCENT, NULL},
};

static const ConfigureItem k_cfg_kbm[] = {
    {"MOUSE SENSITIVITY", CFG_GRP_MOUSE, offsetof(N64cMouseSettings, sensitivity), 1, CFG_FMT_TENTHS, NULL},
    {"INVERT Y", CFG_GRP_MOUSE, offsetof(N64cMouseSettings, invert_y), 1, CFG_FMT_CHOICE, k_toggles},
    {"RAW INPUT", CFG_GRP_MOUSE, offsetof(N64cMouseSettings, raw_input), 1, CFG_FMT_CHOICE, k_toggles},
    {"ACCELERATION", CFG_GRP_MOUSE, offsetof(N64cMouseSettings, acceleration), 1, CFG_FMT_CHOICE, k_toggles},
    {"ACCEL STRENGTH", CFG_GRP_MOUSE, offsetof(N64cMouseSettings, accel_strength), 5, CFG_FMT_PERCENT, NULL},
    {"SMOOTHING", CFG_GRP_MOUSE, offsetof(N64cMouseSettings, smoothing), 5, CFG_FMT_PERCENT, NULL},
    {"WALK MODE", CFG_GRP_KEYBOARD, offsetof(NativeKeyboardSettings, walk_mode), 1, CFG_FMT_CHOICE, k_configure_walk},
    {"WEAPON WHEEL", CFG_GRP_KEYBOARD, offsetof(NativeKeyboardSettings, wheel_key), 1, CFG_FMT_CHOICE, k_configure_wheel_key},
    {"NUMBER KEYS", CFG_GRP_KEYBOARD, offsetof(NativeKeyboardSettings, number_keys), 1, CFG_FMT_CHOICE, k_toggles},
};

enum {
    K_CFG_PAD_COUNT = (int)(sizeof k_cfg_pad / sizeof *k_cfg_pad),
    K_CFG_KBM_COUNT = (int)(sizeof k_cfg_kbm / sizeof *k_cfg_kbm)
};
_Static_assert((int)K_CFG_PAD_COUNT <= (int)CONFIGURE_MAX_SLOTS, "gamepad options fit slots");
_Static_assert((int)K_CFG_KBM_COUNT <= (int)CONFIGURE_MAX_SLOTS, "kbm options fit slots");

static void configure_test_activate(void);

static const OptRow k_configure_rows[CONFIGURE_ROW_COUNT] = {
    [CONFIGURE_DEVICE_ROW] = {.kind = ROW_ASSIGN, .caption = ""},
    [CONFIGURE_TEST_ROW] = {.kind = ROW_OPEN, .caption = "TEST VIBRATION", .activate = configure_test_activate},
    [CONFIGURE_SLOT_FIRST + 0] = {.kind = ROW_ASSIGN, .caption = "OPTION", .values = k_configure_value_sample},
    [CONFIGURE_SLOT_FIRST + 1] = {.kind = ROW_ASSIGN, .caption = "OPTION", .values = k_configure_value_sample},
    [CONFIGURE_SLOT_FIRST + 2] = {.kind = ROW_ASSIGN, .caption = "OPTION", .values = k_configure_value_sample},
    [CONFIGURE_SLOT_FIRST + 3] = {.kind = ROW_ASSIGN, .caption = "OPTION", .values = k_configure_value_sample},
    [CONFIGURE_SLOT_FIRST + 4] = {.kind = ROW_ASSIGN, .caption = "OPTION", .values = k_configure_value_sample},
    [CONFIGURE_SLOT_FIRST + 5] = {.kind = ROW_ASSIGN, .caption = "OPTION", .values = k_configure_value_sample},
    [CONFIGURE_SLOT_FIRST + 6] = {.kind = ROW_ASSIGN, .caption = "OPTION", .values = k_configure_value_sample},
    [CONFIGURE_SLOT_FIRST + 7] = {.kind = ROW_ASSIGN, .caption = "OPTION", .values = k_configure_value_sample},
    [CONFIGURE_SLOT_FIRST + 8] = {.kind = ROW_ASSIGN, .caption = "OPTION", .values = k_configure_value_sample},
    [CONFIGURE_BACK_ROW] = {.kind = ROW_BACK},
};

static struct {
    N64cControlSettings store;
    AssignRow devices[ASSIGNVIEW_ROWS];  /* devices assigned to the selected player */
    int device_count;                             /* number of devices assigned to the selected player */
    int device_index;                             /* active index in devices[], or 0 when empty */
    int player;                                   /* 0..3 matching PLAYER 1..PLAYER 4 */
    char chosen_id[ASSIGNVIEW_ID];           /* selected device id kept across refreshes */
    char pad_id[N64C_CTL_ID_MAX];                 /* selected pad id, or "" when kbm or none */
    char text[CONFIGURE_BACK_ROW][CONFIGURE_TEXT]; /* value text each row shows now */
    int pending;                                  /* 1 while waiting on settings save */
    int identify_pending;                         /* 1 while waiting on vibration test answer */
    int slide_want, slide_slot, slide_value;      /* a bar moved while a save was unanswered: the last level is the one asked */
} s_configure;

#else /* CONFIGURE_RUNTIME */

static int configure_selected_is_pad(void)
{
    if (s_configure.device_count <= 0) return 0;
    return strcmp(s_configure.devices[s_configure.device_index].id, "kbm") != 0;
}

static const ConfigureItem *configure_active_items(int *out_count)
{
    if (s_configure.device_count <= 0) {
        *out_count = 0;
        return NULL;
    }
    if (configure_selected_is_pad()) {
        *out_count = K_CFG_PAD_COUNT;
        return k_cfg_pad;
    }
    *out_count = K_CFG_KBM_COUNT;
    return k_cfg_kbm;
}

static int configure_row_visible(int row)
{
    if (row == CONFIGURE_DEVICE_ROW) return 1;
    if (row == CONFIGURE_TEST_ROW) return configure_selected_is_pad();
    int count = 0;
    configure_active_items(&count);
    const int slot = row - CONFIGURE_SLOT_FIRST;
    return slot >= 0 && slot < count;
}

/* TEST VIBRATION: rumble and light the selected gamepad. */
static void configure_test_activate(void)
{
    if (!configure_selected_is_pad() || s_configure.identify_pending) return;
    const char *id = s_configure.devices[s_configure.device_index].id;
    if (!id[0]) return;
    In_NativeAssignAsk(N64C_ASSIGN_ASK_IDENTIFY, id, 0);
    s_configure.identify_pending = 1;
}

/* Refresh the list of input devices assigned to s_configure.player.
 * Returns 1 when the device count, active device id, or pad kind changed. */
static int configure_refresh_devices(void)
{
    AssignView view;
    AssignRow next[ASSIGNVIEW_ROWS];
    int next_count = 0;
    assign_read(&view);
    for (int i = 0; i < view.count && next_count < ASSIGNVIEW_ROWS; ++i) {
        if (view.row[i].player == s_configure.player + 1)
            next[next_count++] = view.row[i];
    }
    const int old_count = s_configure.device_count;
    char old_id[ASSIGNVIEW_ID];
    snprintf(old_id, sizeof old_id, "%s", s_configure.chosen_id);

    int next_index = 0;
    if (next_count > 0 && s_configure.chosen_id[0]) {
        for (int i = 0; i < next_count; ++i) {
            if (!strcmp(next[i].id, s_configure.chosen_id)) {
                next_index = i;
                break;
            }
        }
    }
    s_configure.device_count = next_count;
    s_configure.device_index = next_index;
    if (next_count > 0) {
        memcpy(s_configure.devices, next, (size_t)next_count * sizeof next[0]);
        snprintf(s_configure.chosen_id, sizeof s_configure.chosen_id, "%.*s", ASSIGNVIEW_ID - 1,
                 next[next_index].id);
        if (strcmp(next[next_index].id, "kbm") != 0)
            snprintf(s_configure.pad_id, sizeof s_configure.pad_id, "%.*s", N64C_CTL_ID_MAX - 1, next[next_index].id);
        else
            s_configure.pad_id[0] = 0;
    } else {
        s_configure.chosen_id[0] = 0;
        s_configure.pad_id[0] = 0;
    }
    return old_count != next_count || strcmp(old_id, s_configure.chosen_id) != 0;
}

static N64cStoredPad *configure_find_pad(N64cControlSettings *store, const char *id)
{
    if (!id || !*id) return NULL;
    for (int i = 0; i < store->pad_count && i < N64C_CTL_PADS_MAX; ++i)
        if (!strncmp(store->pads[i].id, id, N64C_CTL_ID_MAX)) return &store->pads[i];
    return NULL;
}

static N64cStoredPad *configure_touch_pad(N64cControlSettings *store, const char *id)
{
    /* The store's own touch: a pad already the newest keeps its order of use, so an edit put back changes nothing. */
    if (!id || strncmp(id, "pad:", 4) != 0) return NULL;
    return N64cControls_TouchPad(store, id);
}

static int *configure_field_ptr(N64cControlSettings *store, const char *pad_id, const ConfigureItem *item, int create)
{
    if (item->group == CFG_GRP_MOUSE) return (int *)((char *)&store->mouse + item->offset);
    if (item->group == CFG_GRP_KEYBOARD) return (int *)((char *)&store->keyboard + item->offset);
    N64cGamepadSettings *pad_cfg = &store->gamepad_default;
    if (pad_id && *pad_id) {
        N64cStoredPad *pad = create ? configure_touch_pad(store, pad_id) : configure_find_pad(store, pad_id);
        if (pad) pad_cfg = &pad->settings;
    }
    return (int *)((char *)pad_cfg + item->offset);
}

static void configure_read(void)
{
    In_NativeControlSettingsNow(&s_configure.store);
    configure_refresh_devices();
}

static void configure_format(char *out, size_t capacity, const ConfigureItem *item, int value)
{
    if (item->fmt == CFG_FMT_TENTHS) {
        const int scale = N64C_RANGE_MOUSE_SENSITIVITY_SCALE;
        const int frac = value % scale;
        snprintf(out, capacity, "%d.%d", value / scale, frac < 0 ? -frac : frac);
    } else if (item->fmt == CFG_FMT_PERCENT) {
        snprintf(out, capacity, "%d%%", value);
    } else if (item->fmt == CFG_FMT_CHOICE && item->choices) {
        int count = 0;
        while (item->choices[count]) ++count;
        const int idx = value >= 0 && value < count ? value : 0;
        snprintf(out, capacity, "%s", item->choices[idx]);
    } else {
        snprintf(out, capacity, "%d", value);
    }
}

static OptText *configure_caption(OptRoot *root, int row)
{
    OptNode *node = find(opt_child(&root->node), OPT_ROW_ID + row);
    if (!node) return NULL;
    OptNode *inner = node->kind == KIND_ELEMENT ? node : opt_child(node);
    return inner ? caption_of(inner) : NULL;
}

/* The limits of an item are the controls store's (N64cControls_Range), so the row and the file never disagree. An item
 * the store has no value for is a defect of the table above: stop with its caption. */
static void configure_range(const ConfigureItem *item, int *minimum, int *maximum)
{
    const N64cControlGroup group = item->group == CFG_GRP_PAD ? N64C_CONTROL_GAMEPAD
                                   : item->group == CFG_GRP_MOUSE ? N64C_CONTROL_MOUSE : N64C_CONTROL_KEYBOARD;
    if (N64cControls_Range(group, item->offset, minimum, maximum)) return;
    fprintf(stderr, "boot-options: configure refused: the controls store has no value for %s\n", item->caption);
    abort();
}

static int configure_is_percent_bar(const ConfigureItem *item)
{
    int minimum, maximum;
    configure_range(item, &minimum, &maximum);
    return item->fmt == CFG_FMT_PERCENT && minimum == 0 && maximum == N64C_RANGE_PERCENT_MAX;
}

static int configure_measure_panel_width(const OptText *sample_cap, const OptText *sample_val, const OptText *sample_btn)
{
    int max_label = 0, max_value = 0, needed = 0;
    const ConfigureItem *sets[2] = {k_cfg_pad, k_cfg_kbm};
    const int counts[2] = {K_CFG_PAD_COUNT, K_CFG_KBM_COUNT};
    for (int set = 0; set < 2; ++set) {
        for (int i = 0; i < counts[set]; ++i) {
            const ConfigureItem *item = &sets[set][i];
            if (sample_cap) {
                const char *const one[] = {item->caption, NULL};
                const int lw = widest_label(sample_cap, one);
                if (lw > max_label) max_label = lw;
            }
            int vw = 0;
            if (configure_is_percent_bar(item)) {
                vw = OPT_SLIDER_WIDTH;
            } else if (sample_val) {
                if (item->fmt == CFG_FMT_CHOICE && item->choices) {
                    vw = widest_label(sample_val, item->choices);
                } else {
                    char sample[16];
                    int minimum, maximum;
                    configure_range(item, &minimum, &maximum);
                    configure_format(sample, sizeof sample, item, maximum);
                    const char *const one[] = {sample, NULL};
                    vw = widest_label(sample_val, one);
                }
            }
            if (vw > max_value) max_value = vw;
        }
    }
    if (max_label || max_value) needed = max_label + OPT_COLUMN_GAP + max_value + 2 * OPT_MARGIN;
    if (sample_btn) {
        const char *const one[] = {"TEST VIBRATION", NULL};
        const int bw = widest_label(sample_btn, one) + 2 * OPT_MARGIN;
        if (bw > needed) needed = bw;
    }
    return needed;
}

/* Writes the device selector and tuning rows into the live widgets, keeping every caption and value at scale_x == 1.0f.
 * The second selector hides its arrows when 0 or 1 device is assigned and shows both arrows when more than 1 is assigned.
 * Label plus value rows are justified (label left, value right); 0 to 100 percent options render as bar fill sliders
 * with the smaller menu font centered inside the bar in an inverse shade. */
/* The tab of the player the page shows: a guest page turns its widgets, a host page's scene is built again by
 * configure_show. */
static void configure_tab(OptLive *live)
{
    if (live->host) live->sections.current = s_configure.player;
    else show_section(&live->sections, s_configure.player);
}

/* A host page: the words of each row are the page's own and the scene reads them. */
static void configure_show_host(OptLive *live)
{
    char dev_name[CONFIGURE_TEXT];
    if (s_configure.device_count > 0)
        assign_name(dev_name, sizeof dev_name, s_configure.devices[s_configure.device_index].name, NULL);
    else
        snprintf(dev_name, sizeof dev_name, "NO DEVICE ASSIGNED");
    snprintf(s_configure.text[CONFIGURE_DEVICE_ROW], CONFIGURE_TEXT, "%s", dev_name);
    int count = 0;
    const ConfigureItem *items = configure_active_items(&count);
    for (int slot = 0; slot < count && slot < CONFIGURE_MAX_SLOTS; ++slot) {
        const int value = *configure_field_ptr(&s_configure.store, s_configure.pad_id, &items[slot], 0);
        configure_format(s_configure.text[CONFIGURE_SLOT_FIRST + slot], CONFIGURE_TEXT, &items[slot], value);
    }
    host_refresh(live);
}

static void configure_show(OptLive *live)
{
    if (live->host) {
        configure_show_host(live);
        return;
    }
    OptRoot *root = live->root;
    OptNode *panel = find(opt_child(&root->node), live->look->panel);
    if (!panel) abort();
    const int panel_w = panel->w;

    /* Second selector: assigned input devices for the current player. */
    OptNode *dev_row = find(opt_child(&root->node), OPT_ROW_ID + CONFIGURE_DEVICE_ROW);
    OptText *dev_val = assign_value(root, CONFIGURE_DEVICE_ROW);
    if (panel && dev_row) options_center_selector(panel, dev_row, dev_val);
    char dev_name[CONFIGURE_TEXT];
    if (s_configure.device_count > 0) {
        assign_name(dev_name, sizeof dev_name, s_configure.devices[s_configure.device_index].name, dev_val);
    } else {
        snprintf(dev_name, sizeof dev_name, "NO DEVICE ASSIGNED");
    }
    const int dev_changed = strcmp(s_configure.text[CONFIGURE_DEVICE_ROW], dev_name) != 0;
    snprintf(s_configure.text[CONFIGURE_DEVICE_ROW], CONFIGURE_TEXT, "%s", dev_name);
    if (dev_val && (dev_changed || !dev_val->text))
        opt_set_text(dev_val, s_configure.text[CONFIGURE_DEVICE_ROW]);
    if (dev_row) options_set_selector_arrows(dev_row, s_configure.device_count > 1);

    int count = 0;
    const ConfigureItem *items = configure_active_items(&count);
    int max_label = 0, max_value = 0;

    for (int s = 0; s < CONFIGURE_MAX_SLOTS; ++s) {
        const int row = CONFIGURE_SLOT_FIRST + s;
        if (s >= count) continue;
        const ConfigureItem *item = &items[s];
        const int val = *configure_field_ptr(&s_configure.store, s_configure.pad_id, item, 0);
        char text[CONFIGURE_TEXT];
        configure_format(text, sizeof text, item, val);
        OptText *caption = configure_caption(root, row);
        OptText *value = assign_value(root, row);
        const int changed = strcmp(s_configure.text[row], text) != 0;
        snprintf(s_configure.text[row], CONFIGURE_TEXT, "%s", text);
        if (configure_is_percent_bar(item)) {
            if (OPT_SLIDER_WIDTH > max_value) max_value = OPT_SLIDER_WIDTH;
        } else if (value) {
            if (changed || !value->text) opt_set_text(value, s_configure.text[row]);
            const char *const val_labels[] = {s_configure.text[row], NULL};
            const int vw = widest_label(value, val_labels);
            if (vw > max_value) max_value = vw;
        }
        if (caption) {
            opt_set_text(caption, item->caption);
            const char *const cap_labels[] = {item->caption, NULL};
            const int lw = widest_label(caption, cap_labels);
            if (lw > max_label) max_label = lw;
        }
    }
    const OptColumnLayout col = options_justify_columns(panel_w, max_label, max_value, OPT_COLUMN_GAP, OPT_MARGIN);
    const int slider_x = panel_w - OPT_MARGIN - OPT_SLIDER_WIDTH;
    for (int s = 0; s < count; ++s) {
        const int row = CONFIGURE_SLOT_FIRST + s;
        OptText *caption = configure_caption(root, row);
        OptText *value = assign_value(root, row);
        if (caption) {
            caption->node.offset_x = 0;
            caption->node.x = (s16)col.label_x;
            caption->node.w = (s16)col.label_w;
            caption->node.scale_x = 1.0f;
            caption->align &= (u8)~ALIGN_MASK;
            const char *const own[] = {items[s].caption, NULL};
            const int own_w = widest_label(caption, own);
            if (col.label_w > 0 && own_w > col.label_w) caption->node.scale_x = (float)col.label_w / (float)own_w;
        }
        const int is_bar = configure_is_percent_bar(&items[s]);
        OptNode *frame = find(opt_child(&root->node), OPT_SLIDER_FRAME_ID + row);
        OptNode *bar = find(opt_child(&root->node), OPT_SLIDER_BAR_ID + row);
        OptText *bar_text = (OptText *)(void *)find(opt_child(&root->node), OPT_SLIDER_TEXT_ID + row);
        if (value) {
            value->node.offset_x = 0;
            value->node.x = (s16)col.value_x;
            value->node.w = (s16)col.value_w;
            value->node.scale_x = 1.0f;
            value->align = (u8)((value->align & ~ALIGN_MASK) | ALIGN_RIGHT);
        }
        if (is_bar && bar) {
            const int val = *configure_field_ptr(&s_configure.store, s_configure.pad_id, &items[s], 0);
            const int clamped = val < 0 ? 0 : (val > 100 ? 100 : val);
            if (value) value->node.flags &= (u16)~NODE_VISIBLE;
            if (frame) {
                frame->offset_x = 0;
                frame->x = (s16)slider_x;
                frame->w = (s16)OPT_SLIDER_WIDTH;
                frame->flags |= NODE_VISIBLE;
                for (OptNode *edge = opt_child(frame); edge; edge = opt_next(edge)) {
                    if (edge->w > 1) edge->w = (s16)OPT_SLIDER_WIDTH;
                    if (edge->x > 0) edge->x = (s16)(OPT_SLIDER_WIDTH - 1);
                }
            }
            bar->offset_x = 0;
            bar->x = (s16)(slider_x + 2);
            bar->w = (s16)((clamped * (OPT_SLIDER_WIDTH - 4)) / 100);
            bar->flags |= NODE_VISIBLE;
            if (bar_text) {
                bar_text->node.offset_x = 0;
                bar_text->node.offset_y = 0;
                bar_text->node.x = (s16)slider_x;
                bar_text->node.w = (s16)OPT_SLIDER_WIDTH;
                bar_text->node.scale_x = 1.0f;
                bar_text->node.scale_y = 1.0f;
                bar_text->font = bar_text->focus_font = bar_text->off_font = OPT_SLIDER_FONT;
                bar_text->align = (u8)(ALIGN_CENTRE | 4);
                bar_text->node.flags |= NODE_VISIBLE | NODE_SLIDER_TEXT;
                opt_set_text(bar_text, s_configure.text[row]);
            }
        } else {
            if (frame) frame->flags &= (u16)~NODE_VISIBLE;
            if (bar) bar->flags &= (u16)~NODE_VISIBLE;
            if (bar_text) bar_text->node.flags &= (u16)~NODE_VISIBLE;
            if (value) value->node.flags |= NODE_VISIBLE;
        }
    }
}

static void configure_build(OptLive *live)
{
    s_configure.pending = 0;
    s_configure.identify_pending = 0;
    s_configure.slide_want = 0;
    s_configure.player = NativeControlOptions_SelectedPlayer();
    if (s_configure.player < 0 || s_configure.player >= NATIVE_PLAYERS) s_configure.player = 0;
    s_configure.chosen_id[0] = 0;
    memset(s_configure.text, 0, sizeof s_configure.text);
    configure_read();
    configure_tab(live);
    configure_show(live);
    In_NativeControlPulse(s_configure.player + 1);
}

static void configure_player_changed(OptLive *live, int player)
{
    s_configure.player = player;
    s_configure.chosen_id[0] = 0;
    NativeControlOptions_SetSelectedPlayer(player);
    In_NativeControlPulse(player + 1);
    configure_read();
    configure_tab(live);
    configure_show(live);
}

static int configure_next_value(const ConfigureItem *item, int now, int event)
{
    const int step = event == EVENT_RIGHT ? item->step : -item->step;
    int minimum, maximum;
    configure_range(item, &minimum, &maximum);
    if (item->fmt == CFG_FMT_CHOICE) {
        const int span = maximum - minimum + 1;
        return minimum + ((now - minimum + step + span) % span);
    }
    const int next = now + step;
    if (step > 0) return next > maximum ? minimum : next;
    return next < minimum ? minimum : next;
}

static int configure_edit(OptLive *live, int row, int event)
{
    if (row < 0 || row >= CONFIGURE_BACK_ROW || live->closing) return 0;
    if (row == CONFIGURE_DEVICE_ROW) {
        if (s_configure.device_count <= 1) return 0;
        const int step = event == EVENT_RIGHT ? 1 : -1;
        s_configure.device_index = (s_configure.device_index + step + s_configure.device_count) % s_configure.device_count;
        snprintf(s_configure.chosen_id, sizeof s_configure.chosen_id, "%s",
                 s_configure.devices[s_configure.device_index].id);
        if (strcmp(s_configure.chosen_id, "kbm") != 0)
            snprintf(s_configure.pad_id, sizeof s_configure.pad_id, "%.*s", N64C_CTL_ID_MAX - 1, s_configure.chosen_id);
        else
            s_configure.pad_id[0] = 0;
        configure_tab(live);
        configure_show(live);
        return 1;
    }
    if (row == CONFIGURE_TEST_ROW || s_configure.pending) return 0;
    int count = 0;
    const ConfigureItem *items = configure_active_items(&count);
    const int slot = row - CONFIGURE_SLOT_FIRST;
    if (slot < 0 || slot >= count) return 0;
    const ConfigureItem *item = &items[slot];
    int *field = configure_field_ptr(&s_configure.store, s_configure.pad_id, item, 1);
    const int next = configure_next_value(item, *field, event);
    if (next == *field) return 1;
    *field = next;
    In_NativeControlSettingsAsk(&s_configure.store);
    s_configure.pending = 1;
    configure_show(live);
    return 1;
}

/* A percent bar set by the pointer to an absolute level: the nearest multiple of the item's step, clamped to its range.
 * Feel kept: a keyboard or pad step past the top still wraps to the bottom (configure_next_value). N64 quirk erased:
 * the pointer never wraps, a click at 100 percent is 100 percent. A save is asked one at a time, so a bar moved while
 * one is unanswered waits and asks its latest level when the answer comes. */
static void configure_slide_apply(OptLive *live, int slot, int level)
{
    int count = 0;
    const ConfigureItem *items = configure_active_items(&count);
    if (slot < 0 || slot >= count) return;
    const ConfigureItem *item = &items[slot];
    int minimum, maximum;
    configure_range(item, &minimum, &maximum);
    if (item->step > 1) level = minimum + ((level - minimum + item->step / 2) / item->step) * item->step;
    if (level > maximum) level = maximum;
    if (level < minimum) level = minimum;
    int *field = configure_field_ptr(&s_configure.store, s_configure.pad_id, item, 1);
    if (*field == level) return;
    *field = level;
    In_NativeControlSettingsAsk(&s_configure.store);
    s_configure.pending = 1;
    configure_show(live);
}

static int configure_hook_slide(OptLive *live, int row, float x, int mode)
{
    const int slot = row - OPT_ROW_ID - CONFIGURE_SLOT_FIRST;
    int count = 0;
    const ConfigureItem *items = configure_active_items(&count);
    if (slot < 0 || slot >= count || !configure_is_percent_bar(&items[slot])) return 0;
    if (mode == SLIDE_PROBE) return 1;
    OptNode *panel = find(opt_child(&live->root->node), live->look->panel);
    if (!panel) return 0;
    const int frame_x = panel->w - OPT_MARGIN - OPT_SLIDER_WIDTH;
    if (mode == SLIDE_PRESS && (x < (float)frame_x || x >= (float)(frame_x + OPT_SLIDER_WIDTH))) return 0;
    const int level = menu_pointer_slide_level(x, (float)(frame_x + 2), (float)(OPT_SLIDER_WIDTH - 4),
                                                    N64C_RANGE_PERCENT_MAX);
    if (s_configure.pending) {
        s_configure.slide_want = 1;
        s_configure.slide_slot = slot;
        s_configure.slide_value = level;
    } else {
        configure_slide_apply(live, slot, level);
    }
    return 1;
}

/* A store edit the window thread has not saved yet. The page's frame hook stops while it closes, so this reads it. */
static int configure_hook_settling(void)
{
    char error[96];
    if (!s_configure.pending) return 0;
    const int answer = In_NativeControlSettingsAnswer(error, sizeof error);
    if (answer == N64C_ASK_PENDING) return 1;
    s_configure.pending = 0;
    if (answer == N64C_ASK_REFUSED) fprintf(stderr, "boot-options: page configure refused: %s\n", error);
    return 0;
}

static void configure_direction(OptLive *live, s32 event, s32 press)
{
    if (press != 1 || (event != EVENT_LEFT && event != EVENT_RIGHT)) return;
    const int row = page_focused_id(live) - OPT_ROW_ID;
    if (configure_edit(live, row, event)) {
        MarkMenuEventHandled();
        SoundElement_PlayFlatSound(3713);
    }
}

static void configure_frame(OptLive *live)
{
    char error[96];
    if (s_configure.identify_pending) {
        const int answer = In_NativeAssignAnswer(error, sizeof error);
        if (answer != N64C_ASK_PENDING) {
            s_configure.identify_pending = 0;
            if (answer == N64C_ASK_REFUSED)
                fprintf(stderr, "boot-options: page configure identify refused: %s\n", error);
        }
    }
    if (s_configure.pending) {
        const int answer = In_NativeControlSettingsAnswer(error, sizeof error);
        if (answer == N64C_ASK_PENDING) return;
        s_configure.pending = 0;
        if (answer == N64C_ASK_REFUSED)
            fprintf(stderr, "boot-options: page configure refused: %s\n", error);
        In_NativeControlSettingsNow(&s_configure.store);
        if (configure_refresh_devices()) configure_tab(live);
        configure_show(live);
        if (s_configure.slide_want) {
            s_configure.slide_want = 0;
            configure_slide_apply(live, s_configure.slide_slot, s_configure.slide_value);
        }
    } else if (configure_refresh_devices()) {
        configure_tab(live);
        configure_show(live);
    }
    In_NativeControlPulse(s_configure.player + 1);
}

/* What a host row of this page is now: the device selector's words, and a slot's caption, value and kind. */
static int configure_host_row(const OptPage *page, OptLive *live, int row, HostRow *out)
{
    (void)page;
    (void)live;
    if (row == CONFIGURE_DEVICE_ROW) {
        out->value = s_configure.text[row];
        return 1;
    }
    int count = 0;
    const ConfigureItem *items = configure_active_items(&count);
    const int slot = row - CONFIGURE_SLOT_FIRST;
    if (slot < 0 || slot >= count) return 0;
    out->caption = items[slot].caption;
    out->value = s_configure.text[row];
    if (configure_is_percent_bar(&items[slot])) {
        const int level = *configure_field_ptr(&s_configure.store, s_configure.pad_id, &items[slot], 0);
        out->kind = MWUI_SLIDER;
        out->level = (float)(level < 0 ? 0 : level > 100 ? 100 : level) / 100.0f;
    }
    return 1;
}

/* A bar of the page set by the pointer to a level, 0 to 100, as the guest page's pointer did. */
static void configure_host_slide(OptLive *live, int row, int level)
{
    const int slot = row - CONFIGURE_SLOT_FIRST;
    if (s_configure.pending) {
        s_configure.slide_want = 1;
        s_configure.slide_slot = slot;
        s_configure.slide_value = level;
    } else {
        configure_slide_apply(live, slot, level);
    }
}

#endif /* CONFIGURE_RUNTIME */

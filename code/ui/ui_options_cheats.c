/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Cheats page and the credits roll: host scenes over the game's own calls (PORT/CHEATS.H). The four cheats of the
 * cartridge read and write the game's settings directly, ENABLE ALL CHEATS and ENABLE ALL UNLOCKS are host settings, and
 * the words of the cartridge's rows are read once from its screen 28 as the page opens. Included twice by
 * ui_options.c: the rows before the page table, the page's own code after the live page record. */

#ifndef CHEATS_RUNTIME

enum { CHEATS_CREDITS_ROW = CHEAT_COUNT + 2, CHEATS_ROWS = CHEAT_COUNT + 4, CREDITS_ROWS = 1 };

static const char *const k_cheat_values[] = {"OFF", "ON", NULL};

static int cheat_read(int i) { return Cheat_IsOn(i); }
static int cheat_read0(const MwuiOptions *options) { (void)options; return cheat_read(0); }
static int cheat_read1(const MwuiOptions *options) { (void)options; return cheat_read(1); }
static int cheat_read2(const MwuiOptions *options) { (void)options; return cheat_read(2); }
static int cheat_read3(const MwuiOptions *options) { (void)options; return cheat_read(3); }
static void cheat_write0(MwuiOptions *options, int on) { (void)options; Cheat_Set(0, on); }
static void cheat_write1(MwuiOptions *options, int on) { (void)options; Cheat_Set(1, on); }
static void cheat_write2(MwuiOptions *options, int on) { (void)options; Cheat_Set(2, on); }
static void cheat_write3(MwuiOptions *options, int on) { (void)options; Cheat_Set(3, on); }
static int all_cheats_read(const MwuiOptions *options) { return options->enable_all_cheats != 0; }
static void all_cheats_write(MwuiOptions *options, int on) { options->enable_all_cheats = on; }
static int all_unlocks_read(const MwuiOptions *options) { return options->enable_all_unlocks != 0; }
static void all_unlocks_write(MwuiOptions *options, int on) { options->enable_all_unlocks = on; }

/* The captions of the cartridge's four cheats and its Credits row are filled when the page opens. */
static const OptRow k_cheats_rows[CHEATS_ROWS] = {
    {.kind = ROW_LIST, .caption = "", .values = k_cheat_values, .read = cheat_read0, .write = cheat_write0},
    {.kind = ROW_LIST, .caption = "", .values = k_cheat_values, .read = cheat_read1, .write = cheat_write1},
    {.kind = ROW_LIST, .caption = "", .values = k_cheat_values, .read = cheat_read2, .write = cheat_write2},
    {.kind = ROW_LIST, .caption = "", .values = k_cheat_values, .read = cheat_read3, .write = cheat_write3},
    {.kind = ROW_LIST, .caption = "ENABLE ALL CHEATS:", .values = k_cheat_values, .what = DO_ENABLE_ALL_CHEATS,
     .read = all_cheats_read, .write = all_cheats_write},
    {.kind = ROW_LIST, .caption = "ENABLE ALL UNLOCKS:", .values = k_cheat_values, .what = DO_ENABLE_ALL_UNLOCKS,
     .read = all_unlocks_read, .write = all_unlocks_write},
    {.kind = ROW_OPEN, .caption = "", .opens = OPT_PAGE_CREDITS},
    {.kind = ROW_BACK},
};
static const OptRow k_credits_rows[CREDITS_ROWS] = {{.kind = ROW_BACK}};

#else

enum { CREDITS_LINES_SHOWN = 10, CREDITS_TICKS = 36, CHEATS_TEXT = 40 };

/* The cartridge's own words for its four cheats and its Credits row, in capitals as every page shows them. */
static char s_cheat_text[CHEAT_COUNT + 1][CHEATS_TEXT];

static OptNode *opt_unwrap_element(OptNode *node)
{
    if (!node) return NULL;
    OptNode *child = opt_child(node);
    return child && child->kind == KIND_ELEMENT ? child : node;
}

/* A cheats row's caption and value text. The value is the text with the id the cart's table names for it, and the
 * caption is the row's one other text. A row with no named value is a button with its caption alone. */
static void opt_split_cheats_texts(OptNode *row, int value_id, OptText **out_cap, OptText **out_val)
{
    OptNode *inner = opt_unwrap_element(row);
    OptText *cap = NULL;
    OptText *val = NULL;
    for (OptNode *child = opt_child(inner); child; child = opt_next(child)) {
        if (child->kind != KIND_TEXT) continue;
        if (value_id > 0 && child->id == value_id) val = (OptText *)(void *)child;
        else if (!cap) cap = (OptText *)(void *)child;
    }
    *out_cap = cap;
    *out_val = val;
}

/* The page opens: the code is cleared and the words of the cartridge's screen 28 are copied, once. A cart whose screen
 * lacks a row its table names is a stop that names the cart and the row. */
static void cheats_prepare(void)
{
    const OptCart *cart = running_cart("cheats page");
    const OptCheatsIds *ids = cart->cheats;
    Cheat_Reset();
    Node_AcquireArchiveEntry(GAME_PAGE_CHEATS);
    OptRoot *root = Node_GetScreenData(GAME_PAGE_CHEATS);
    for (int i = 0; i <= CHEAT_COUNT; ++i) {
        const int id = i < CHEAT_COUNT ? ids->cheats[i].row : ids->enter;
        OptNode *row = cart_need("cheats page", cart, opt_child(&root->node), id);
        OptText *cap, *val;
        opt_split_cheats_texts(row, i < CHEAT_COUNT ? ids->cheats[i].value : 0, &cap, &val);
        /* A freshly acquired archive page has string ids and an empty text cache. */
        const u8 *text = cap && cap->string_id >= 0 ? (const u8 *)Node_GetStringByIndex(cap->string_id) : NULL;
        if (!text) {
            fprintf(stderr, "boot-options: cheats page refused: cart %s row %d has no caption\n", cart->id, id);
            abort();
        }
        size_t n = 0;
        for (; text[n] && n + 1 < sizeof s_cheat_text[i]; ++n) s_cheat_text[i][n] = (char)toupper(text[n]);
        s_cheat_text[i][n] = 0;
    }
    Node_ReleaseReferencedBuffer(GAME_PAGE_CHEATS);
}

/* The cartridge's captions take the place of the table's empty ones. */
static int cheats_host_row(const OptPage *page, OptLive *live, int row, HostRow *out)
{
    (void)page;
    (void)live;
    if (row < CHEAT_COUNT) out->caption = s_cheat_text[row];
    else if (row == CHEATS_CREDITS_ROW) out->caption = s_cheat_text[CHEAT_COUNT];
    else return 0;
    return 1;
}

/* A cheat the profile has not earned is greyed and does nothing. The buttons held on the controllers are the code. */
static void cheats_apply_locks(OptLive *live)
{
    for (int i = 0; i < CHEAT_COUNT; ++i) {
        if (Cheat_Locked(i)) live->disabled_rows |= 1u << i;
        else live->disabled_rows &= ~(1u << i);
    }
}

static int cheats_row_locked(const OptRow *row)
{
    const int i = (int)(row - k_cheats_rows);
    return i >= 0 && i < CHEAT_COUNT && Cheat_Locked(i);
}

static void cheats_frame(OptLive *live)
{
    (void)Cheat_Poll();
    cheats_apply_locks(live);
}

/* The credits roll: ten lines of the cartridge's text, one line up every few ticks until the last has shown. */
static struct {
    int top, ticks;
    char key[CREDITS_LINES_SHOWN][8];
} s_credits;

static void credits_create(const OptPage *page, OptLive *live)
{
    (void)page;
    (void)live;
    memset(&s_credits, 0, sizeof s_credits);
}

static void credits_frame(OptLive *live)
{
    (void)live;
    if (++s_credits.ticks < CREDITS_TICKS) return;
    s_credits.ticks = 0;
    if (Credits_Line(s_credits.top + CREDITS_LINES_SHOWN - 1)) ++s_credits.top;
}

static int credits_host_view(const OptPage *page, OptLive *live, MwuiNode *out, int n, int buffer)
{
    (void)buffer;
    for (int line = 0; line < CREDITS_LINES_SHOWN; ++line) {
        snprintf(s_credits.key[line], sizeof s_credits.key[line], "c.%d", line);
        out[n++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = s_credits.key[line]};
    }
    out[n++] = live->hs.rows[page->row_count - 1];
    return n;
}

static const char *credits_host_word(OptLive *live, const char *key)
{
    (void)live;
    if (strncmp(key, "c.", 2) != 0) return NULL;
    const char *text = Credits_Line(s_credits.top + atoi(key + 2));
    return text ? text : "";
}

#endif

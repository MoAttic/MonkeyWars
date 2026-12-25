/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the texture filter switch, the menu strings, the mission tree and the steel caps.
 */
#include <limits.h>
#include <math.h>
#include <string.h>

#include "test_check.h"
#include "ui/mwui_theme.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/trial_tree.h"
#include "ui/steel_caps.h"
#include "ui/tests/ui_test_pack.h"
#include "ui/ui_filter.h"

#define CHECK(cond) Test_Check((cond), #cond)
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

/* The pieces the whole tree draws: the pictures of its stages and of its links. */
enum { ALL_STAGE_PIECES = 75, ALL_LINK_PIECES = 107 };

static void filter_takes_any_int(void) {
    static const int smooth[] = {1, 2, -1, 37, 984, INT_MIN, INT_MAX};
    for (size_t i = 0; i < COUNT(smooth); i++) {
        UI_FilterSet(UI_FILTER_SHARP);
        CHECK(UI_FilterGet() == UI_FILTER_SHARP && UI_FilterLinear() == 0);
        UI_FilterSet(smooth[i]);
        CHECK(UI_FilterGet() == UI_FILTER_SMOOTH && UI_FilterLinear() == 1);
        UI_FilterSet(smooth[i]);
        CHECK(UI_FilterGet() == UI_FILTER_SMOOTH);
    }
}

static void strings_answer_only_their_ids(void) {
    static const int ids[] = {
        6,   11,  218,  354,  38,   36,   31,   40,   48,   57,   59,   60,   102, 228,
        815, 208, 220,  222,  227,  148,  151,  152,  154,  156,  149,  99,   290, 298,
        370, 340, 341,  342,  25,   24,   26,   32,   42,   45,   46,   47,   49,  51,
        53,  64,  65,   66,   101,  137,  138,  139,  140,  50,   157,  753,  759, 762,
        768, 781, 783,  784,  811,  820,  823,  827,  830,  831,  832,  833,  796, 86,
        91,  89,  724,  739,  740,  741,  744,  747,  749,  750,  756,  758,  765, 767,
        771, 772, 1001, 1002, 1003, 1004, 1005, 1006, 1007, 1008, 1009, 1010, 1011};
    for (size_t i = 0; i < COUNT(ids); i++) {
        const char *text = RomText(ids[i]);
        CHECK(text != nullptr && text[0] != '\0' && strlen(text) < 32);
        CHECK(RomText(ids[i]) == text);
        CHECK(strpbrk(text, "abcdefghijklmnopqrstuvwxyz") == nullptr);
    }
    size_t held = 0;
    for (int id = -2048; id <= 4096; id++)
        held += RomText(id) != nullptr;
    CHECK(held == COUNT(ids));
    static const int missing[] = {INT_MIN, -1, 0, 1, 7, 984, 1000, 1012, 1337, INT_MAX};
    for (size_t i = 0; i < COUNT(missing); i++)
        CHECK(RomText(missing[i]) == nullptr);
}

static TrialsCatalog filled(TrialStage stage) {
    TrialsCatalog catalog = {.fighters = 1};
    for (int i = 0; i < TRIALS_LEVEL_COUNT; i++) {
        catalog.stage[i] = stage;
        catalog.next[i] = (TrialNeighbours){-1, -1, -1, -1};
    }
    return catalog;
}

static void tree_draws_what_is_met(void) {
    MwuiNode pages[TRIAL_TREE_PAGES];
    TrialsCatalog catalog = filled(TRIAL_STAGE_FINISHED);
    TrialTree_Build(&catalog, pages);
    CHECK(pages[0].child_count == ALL_LINK_PIECES && pages[1].child_count == ALL_STAGE_PIECES);
    CHECK(pages[2].child_count == TRIALS_LEVEL_COUNT);
    for (int page = 0; page < 2; page++) {
        for (int i = 0; i < pages[page].child_count; i++) {
            const MwuiNode *node = &pages[page].children[i];
            CHECK(node->text_key != nullptr && node->alpha == TRIAL_TREE_ALPHA_FINISHED);
            CHECK(node->cells.w > 0 && node->cells.h > 0);
        }
    }
    for (int i = 0; i < pages[2].child_count; i++)
        CHECK(pages[2].children[i].id == TRIALS_ID_LEVEL_FIRST + i);

    /* a later build keeps nothing of the one before */
    catalog = filled(TRIAL_STAGE_HIDDEN);
    TrialTree_Build(&catalog, pages);
    CHECK(pages[0].child_count == 0 && pages[1].child_count == 0 && pages[2].child_count == 0);

    catalog = filled(TRIAL_STAGE_SHUT);
    TrialTree_Build(&catalog, pages);
    CHECK(pages[0].child_count == ALL_LINK_PIECES && pages[1].child_count == ALL_STAGE_PIECES);
    CHECK(pages[2].child_count == 0);
    for (int i = 0; i < pages[1].child_count; i++)
        CHECK(pages[1].children[i].id == 0 && pages[1].children[i].alpha == TRIAL_TREE_ALPHA_SHUT);

    /* one stage alone has no link to draw */
    catalog = filled(TRIAL_STAGE_HIDDEN);
    catalog.stage[TRIALS_LEVEL_COUNT - 1] = TRIAL_STAGE_PENDING;
    TrialTree_Build(&catalog, pages);
    CHECK(pages[0].child_count == 0 && pages[1].child_count > 0 && pages[2].child_count == 1);
    CHECK(pages[2].children[0].id == TRIALS_ID_LEVEL_FIRST + TRIALS_LEVEL_COUNT - 1);
}

static void tree_drops_neighbours_off_the_tree(void) {
    MwuiNode pages[TRIAL_TREE_PAGES];
    TrialsCatalog catalog = filled(TRIAL_STAGE_PENDING);
    catalog.next[0] = (TrialNeighbours){-1, TRIALS_LEVEL_COUNT, INT_MAX, INT_MIN};
    catalog.next[1] = (TrialNeighbours){0, TRIALS_LEVEL_COUNT - 1, 1, -37};
    TrialTree_Build(&catalog, pages);
    const MwuiStep *none = pages[2].children[0].step;
    CHECK(none->right == 0 && none->left == 0 && none->up == 0 && none->down == 0);
    const MwuiStep *ends = pages[2].children[1].step;
    CHECK(ends->right == TRIALS_ID_LEVEL_FIRST);
    CHECK(ends->left == TRIALS_ID_LEVEL_FIRST + TRIALS_LEVEL_COUNT - 1);
    CHECK(ends->up == TRIALS_ID_LEVEL_FIRST + 1 && ends->down == 0);
}

static void tree_keeps_each_stage_under_the_pointer(void) {
    static const struct {
        float w, h;
    } views[] = {{1337.0f, 777.0f}, {419.0f, 1999.0f}, {20000.0f, 10984.0f}};
    static MwuiBox boxes[512];
    MwuiNode pages[TRIAL_TREE_PAGES];
    TrialsCatalog catalog = filled(TRIAL_STAGE_PENDING);
    TrialTree_Build(&catalog, pages);
    const MwuiNode tree = {.kind = MWUI_PAGE, .children = pages, .child_count = TRIAL_TREE_PAGES};
    for (size_t v = 0; v < COUNT(views); v++) {
        const float across = views[v].w / 320.0f, down = views[v].h / 240.0f;
        const float scale = across < down ? across : down;
        const int count =
            mwui_layout(&tree, mwui_theme_shared(), (MwuiRect){0, 0, views[v].w, views[v].h}, scale,
                        boxes, (int)COUNT(boxes));
        CHECK(count > 0 && count <= (int)COUNT(boxes));
        int stages = 0;
        for (int i = 0; i < count; i++) {
            const MwuiBox *box = &boxes[i];
            if (!box->focusable)
                continue;
            const float x = (box->rect.x0 + box->rect.x1) * 0.5f;
            const float y = (box->rect.y0 + box->rect.y1) * 0.5f;
            CHECK(x > 0.0f && x < views[v].w && y > 0.0f && y < views[v].h);
            CHECK(mwui_hit(boxes, count, x, y) == box->node->id);
            stages++;
        }
        CHECK(stages == TRIALS_LEVEL_COUNT);
    }
}

/* A cap that is either a pack icon the pack holds or a blank cap with a short code. */
static void well_formed(int result, const SteelCap *cap) {
    if (result == 1) {
        CHECK(steel_icon_exists(cap->icon) && cap->code[0] == '\0');
    } else {
        CHECK(result == 0 && cap->icon[0] == '\0' && cap->code[0] != '\0');
        CHECK(memchr(cap->code, '\0', sizeof cap->code) != nullptr);
    }
}

static void caps_take_any_code(void) {
    static const int codes[] = {INT_MIN, -37, -1, 0, 3, 116, 232, 984, INT_MAX};
    static const InputFamily families[] = {
        INPUT_FAMILY_KBM,    INPUT_FAMILY_XBOX,    INPUT_FAMILY_SWITCH, INPUT_FAMILY_PS4,
        INPUT_FAMILY_LEGACY, INPUT_FAMILY_GENERIC, INPUT_FAMILY_COUNT};
    SteelCap cap;
    for (size_t i = 0; i < COUNT(codes); i++) {
        well_formed(steel_cap_for_key(codes[i], &cap), &cap);
        well_formed(steel_cap_for_mouse_button(codes[i], &cap), &cap);
        for (size_t f = 0; f < COUNT(families); f++) {
            well_formed(steel_cap_for_pad_button(families[f], codes[i], &cap), &cap);
            well_formed(steel_cap_for_pad_axis(families[f], codes[i], 1, &cap), &cap);
            well_formed(steel_cap_for_pad_axis(families[f], codes[i], INT_MIN, &cap), &cap);
        }
    }
    for (size_t f = 0; f < COUNT(families); f++) {
        for (int axis = 0; axis < 6; axis++)
            well_formed(steel_cap_for_pad_axis(families[f], axis, 0, &cap), &cap);
    }
    CHECK(steel_cap_for_player(0, INPUT_FAMILY_XBOX, PROMPT_CONFIRM, nullptr, &cap, nullptr) == 0);
    PromptNoun noun = PROMPT_NOUN_BUTTON;
    CHECK(steel_cap_for_player(1, INPUT_FAMILY_KBM, PROMPT_CONFIRM, nullptr, &cap, &noun) == 1);
    CHECK(noun == PROMPT_NOUN_KEY);
}

static void caps_take_any_text(void) {
    static char longest[4096];
    memset(longest, 'a', sizeof longest - 1);
    SteelCap cap;
    steel_cap_blank(longest, &cap);
    CHECK(strcmp(cap.code, "AAAAA") == 0);
    steel_cap_blank(nullptr, &cap);
    CHECK(strcmp(cap.code, "?") == 0);
    steel_cap_blank("", &cap);
    CHECK(strcmp(cap.code, "?") == 0);
    steel_cap_blank("\x01\xc3\xa9", &cap); /* a control byte and one letter of two bytes */
    CHECK(strcmp(cap.code, "??") == 0);

    CHECK(steel_cap_for_key_name(nullptr, &cap) == -1 && steel_cap_for_key_name("", &cap) == -1);
    CHECK(cap.icon[0] == '\0' && cap.code[0] == '\0');
    well_formed(steel_cap_for_key_name(longest, &cap), &cap);
    CHECK(cap.icon[0] == '\0');
    CHECK(steel_cap_for_key_name("mouse0", &cap) == 0 &&
          steel_cap_for_key_name("mouse10", &cap) == 0);

    CHECK(steel_cap_for_binding(nullptr, &cap) == -1 && steel_cap_for_binding("", &cap) == -1);
    CHECK(steel_cap_for_binding("a", nullptr) == -1);
    CHECK(steel_cap_for_binding("pad00", &cap) == 1 && strcmp(cap.icon, "xbox_a") == 0);
    CHECK(steel_cap_for_binding("pad15", &cap) == 0 && strcmp(cap.code, "MISC") == 0);
    CHECK(steel_cap_for_binding("pad24", &cap) == 1 && strcmp(cap.icon, "xbox_lt") == 0);
    CHECK(steel_cap_for_binding("pad25", &cap) == 1 && strcmp(cap.icon, "xbox_rt") == 0);
    CHECK(steel_cap_for_binding("pad26", &cap) == 0 && cap.icon[0] == '\0');
    well_formed(steel_cap_for_binding("pad", &cap), &cap);
    well_formed(steel_cap_for_binding(longest, &cap), &cap);
}

static void cap_keys_refuse_what_they_did_not_write(void) {
    static const char *const bad[] = {"",
                                      "cap",
                                      "cap/",
                                      "CAP/kb_a",
                                      "cap/=",
                                      "cap/==x",
                                      "cap/=ABCDEF",
                                      "cap/no_such_icon",
                                      "kb_a",
                                      "cap/kb_a ",
                                      "cap/abcdefghijklmnopqrstuvwx"};
    SteelCap cap;
    char key[STEEL_CAP_KEY_MAX];
    for (size_t i = 0; i < COUNT(bad); i++) {
        /* "==x" is a literal code "=x", which the reader keeps */
        const int expected = strcmp(bad[i], "cap/==x") == 0 ? 0 : -1;
        CHECK(steel_cap_from_key(bad[i], &cap) == expected);
    }
    CHECK(steel_cap_from_key(nullptr, &cap) == -1 && steel_cap_from_key("cap/kb_a", nullptr) == -1);
    CHECK(steel_cap_from_key("cap/=ABCDE", &cap) == 0 && strcmp(cap.code, "ABCDE") == 0);
    CHECK(steel_cap_key(&cap, key) == 0 && strcmp(key, "cap/=ABCDE") == 0);
    const SteelCap empty = {0};
    CHECK(steel_cap_key(&empty, key) == -1 && steel_cap_key(nullptr, key) == -1);
    CHECK(steel_cap_key(&cap, nullptr) == -1);
    MwuiNode node;
    CHECK(steel_cap_node(&empty, &node, key) == -1 && steel_cap_node(&cap, nullptr, key) == -1);
    CHECK(steel_cap_inline_trail_gap(nullptr, -3) == 0);
    CHECK(steel_cap_trail_gap_for_width(16, 0) == 2 && steel_cap_trail_gap_for_width(17, 0) == 3);
    CHECK(steel_cap_trail_gap_for_width(16, -2) == 4 && steel_cap_trail_gap_for_width(17, 5) == 3);
}

typedef struct QuadLog {
    int calls;
    MoTechRect dst;
} QuadLog;

static int log_quad(void *self, const MoTechQuad *quad) {
    QuadLog *log = self;
    log->calls++;
    log->dst = quad->dst;
    return MOTECH_OK;
}

static void cap_fits_any_rect(void) {
    static const MoTechRect rects[] = {{0.0f, 0.0f, 1337.0f, 777.0f},
                                       {-37.0f, 984.0f, 419.0f, 1999.0f},
                                       {5.0f, 5.0f, 20000.0f, 10984.0f},
                                       {0.0f, 0.0f, 0.25f, 984.0f}};
    static const MoTechRect bad[] = {{0.0f, 0.0f, -1.0f, 5.0f},    {0.0f, 0.0f, 5.0f, 0.0f},
                                     {NAN, 0.0f, 5.0f, 5.0f},      {0.0f, INFINITY, 5.0f, 5.0f},
                                     {0.0f, 0.0f, INFINITY, 5.0f}, {0.0f, 0.0f, 5.0f, NAN}};
    QuadLog log = {0};
    MoTechRendererApi api = {0};
    api.self = &log;
    api.draw_quad = log_quad;
    const MoTechColor tint = {0};
    SteelCap cap;
    CHECK(steel_cap_for_key(40, &cap) == 1);
    int w = 0, h = 0;
    steel_cap_size(&cap, &w, &h);
    CHECK(w > 0 && w <= STEEL_CAP_MAX_W && h == STEEL_CAP_H);
    for (size_t i = 0; i < COUNT(rects); i++) {
        const MoTechRect r = rects[i];
        CHECK(steel_cap_emit(&cap, &api, r, tint) == MOTECH_OK);
        const float slack = 0.01f;
        CHECK(log.dst.w > 0.0f && log.dst.w <= r.w + slack && log.dst.h <= r.h + slack);
        CHECK(fabsf(log.dst.w * (float)h - log.dst.h * (float)w) <= (float)w * slack);
        CHECK(fabsf((log.dst.x - r.x) * 2.0f + log.dst.w - r.w) <= slack);
        CHECK(fabsf((log.dst.y - r.y) * 2.0f + log.dst.h - r.h) <= slack);
    }
    for (size_t i = 0; i < COUNT(bad); i++)
        CHECK(steel_cap_emit(&cap, &api, bad[i], tint) == MOTECH_ERR_INVALID);
    CHECK(log.calls == (int)COUNT(rects));
}

int main(void) {
    filter_takes_any_int();
    strings_answer_only_their_ids();
    tree_draws_what_is_met();
    tree_drops_neighbours_off_the_tree();
    tree_keeps_each_stage_under_the_pointer();
    ui_test_pack_load();
    caps_take_any_code();
    caps_take_any_text();
    cap_keys_refuse_what_they_did_not_write();
    cap_fits_any_rect();
    SteelPack_Unload();
    return 0;
}

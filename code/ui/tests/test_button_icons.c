/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "input/in_actions.h"
#include "input/in_keymap.h"
#include "input/in_life.h"
#include "input/in_plugin.h"
#include "input/in_seat.h"
#include "input/tests/in_test_support.h"
#include "ui/button_icons.h"
#include "ui/steel_caps.h"
#include "ui_test_pack.h"
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_checks;
static int g_failures;

static void check(int cond, const char *msg) {
    ++g_checks;
    if (!cond) {
        (void)fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failures;
    }
}

static uint64_t fnv1a_bytes(const uint8_t *data, size_t len) {
    uint64_t h = 14695981039346656037ull;
    for (size_t i = 0; i < len; ++i) {
        h ^= (uint64_t)data[i];
        h *= 1099511628211ull;
    }
    return h;
}

static void test_initial_defaults_are_keyboard(void) {
    /* A seat with no pad shows the keyboard family, and a seat out of range is refused, never defaulted. */
    for (int p = 0; p < 4; ++p) {
        InputFamily family = INPUT_FAMILY_GENERIC;
        check(input_player_family(p, &family) == MOTECH_OK && family == INPUT_FAMILY_KBM,
              "an empty seat shows the keyboard family");
    }
    InputFamily menu = INPUT_FAMILY_GENERIC;
    check(input_menu_family(&menu) == MOTECH_OK && menu == INPUT_FAMILY_KBM, "the menu follows an empty seat 1 as keyboard");
    InputFamily kept = INPUT_FAMILY_XBOX;
    check(input_player_family(-1, &kept) == MOTECH_ERR_INVALID && input_player_family(7, &kept) == MOTECH_ERR_INVALID &&
              kept == INPUT_FAMILY_XBOX,
          "a seat out of range is refused and leaves the family alone");
    check(input_family_name((InputFamily)99) == nullptr, "an out-of-range family has no name");
}

static void test_family_detection(void) {
    /* The family comes from MoTech: the pad type, the east face label and its classic pad table. A name is never read. */
    static const struct { int type; unsigned vendor, product; int east_a; InputFamily want; const char *what; } pads[] = {
        {MOTECH_PAD_XBOX360, 0, 0, 0, INPUT_FAMILY_XBOX, "Xbox 360 by type"},
        {MOTECH_PAD_XBOXONE, 0, 0, 0, INPUT_FAMILY_XBOX, "Xbox One by type"},
        {MOTECH_PAD_STANDARD, 0x1234, 0x5678, 0, INPUT_FAMILY_XBOX, "a standard pad plays the Xbox names"},
        {MOTECH_PAD_NINTENDO_PRO, 0x057e, 0x2009, 1, INPUT_FAMILY_SWITCH, "Switch Pro by type"},
        {MOTECH_PAD_JOYCON_PAIR, 0, 0, 1, INPUT_FAMILY_SWITCH, "Joy-Con pair by type"},
        {MOTECH_PAD_STANDARD, 0, 0, 1, INPUT_FAMILY_SWITCH, "a standard pad with the A label on east is Nintendo"},
        {MOTECH_PAD_UNKNOWN, 0, 0, 1, INPUT_FAMILY_SWITCH, "an unknown pad with the A label on east is Nintendo"},
        {MOTECH_PAD_UNKNOWN, 0, 0, 0, INPUT_FAMILY_GENERIC, "an unknown pad without it is a generic joystick"},
        {MOTECH_PAD_PS4, 0, 0, 0, INPUT_FAMILY_PS4, "PS4 by type"},
        {MOTECH_PAD_PS5, 0, 0, 0, INPUT_FAMILY_PS4, "PS5 by type"},
        {MOTECH_PAD_PS3, 0, 0, 0, INPUT_FAMILY_PS4, "PS3 by type"},
        /* The classic table takes precedence over the type: the Nintendo Online classic pad is a Pro to SDL. */
        {MOTECH_PAD_NINTENDO_PRO, 0x057e, 0x2019, 1, INPUT_FAMILY_LEGACY, "Nintendo Online classic by ids"},
        {MOTECH_PAD_STANDARD, 0x289b, 0x0022, 0, INPUT_FAMILY_LEGACY, "Raphnet adapter, any product"},
        {MOTECH_PAD_STANDARD, 0x057e, 0x2009, 0, INPUT_FAMILY_XBOX, "the same vendor and another product is not classic"},
    };
    for (size_t i = 0; i < sizeof pads / sizeof *pads; ++i) {
        InputFamily got = INPUT_FAMILY_KBM;
        check(input_family_detect(pads[i].type, pads[i].vendor, pads[i].product, pads[i].east_a, &got) == MOTECH_OK &&
                  got == pads[i].want,
              pads[i].what);
    }
    InputFamily kept = INPUT_FAMILY_XBOX;
    check(input_family_detect(99, 0, 0, 0, &kept) == MOTECH_ERR_INVALID && kept == INPUT_FAMILY_XBOX,
          "a pad type MoTech does not know is refused");

    check(!strcmp(input_family_name(INPUT_FAMILY_KBM), "keyboard") && !strcmp(input_family_name(INPUT_FAMILY_XBOX), "xbox") &&
              !strcmp(input_family_name(INPUT_FAMILY_PS4), "playstation") &&
              !strcmp(input_family_name(INPUT_FAMILY_SWITCH), "nintendo") &&
              !strcmp(input_family_name(INPUT_FAMILY_LEGACY), "classic") &&
              !strcmp(input_family_name(INPUT_FAMILY_GENERIC), "generic"),
          "family names come from MoTech");
}

/* The labels of the eight glyphs of a family, joined: one string per glyph set. */
static void glyph_set(InputFamily family, char *out, size_t capacity) {
    out[0] = '\0';
    for (int g = 0; g < PROMPT_COUNT; ++g) {
        strncat(out, button_icon_label(family, (PromptGlyph)g), capacity - strlen(out) - 2);
        strncat(out, "|", capacity - strlen(out) - 1);
    }
}

/* Composes the cap a prompt names, centred in an icon cell, the way the asset store composes a "cap/" image. */
static void render_icon(InputFamily family, PromptGlyph glyph, uint8_t *rgba, int scale) {
    SteelCap cap;
    int w, h;
    memset(rgba, 0, (size_t)BTN_ICON_COLS * scale * BTN_ICON_ROWS * scale * 4u);
    steel_cap_for_prompt(family, glyph, &cap);
    steel_cap_size(&cap, &w, &h);
    const int ox = (BTN_ICON_COLS * scale - w * scale) / 2;
    const int oy = (BTN_ICON_ROWS * scale - h * scale) / 2;
    check(ox >= 0 && oy >= 0, "a cap fits its icon cell");
    steel_cap_render(&cap, rgba + ((size_t)oy * (size_t)(BTN_ICON_COLS * scale) + (size_t)ox) * 4u, BTN_ICON_COLS * scale,
                     scale);
}

static void test_glyph_rendering_and_distinctness(void) {
    uint8_t buf[BTN_ICON_COLS * 2 * BTN_ICON_ROWS * 2 * 4];
    uint64_t hashes[INPUT_FAMILY_COUNT][PROMPT_COUNT];

    for (int f = 0; f < INPUT_FAMILY_COUNT; ++f) {
        for (int g = 0; g < PROMPT_COUNT; ++g) {
            const int w = button_icon_width(2);
            const int h = button_icon_height(2);
            render_icon((InputFamily)f, (PromptGlyph)g, buf, 2);
            int opaque = 0;
            for (int i = 0; i < w * h; ++i) {
                if (buf[i * 4 + 3] == 255)
                    ++opaque;
            }
            check(opaque > 100, "rendered icon has visible opaque pixels");
            hashes[f][g] = fnv1a_bytes(buf, (size_t)w * (size_t)h * 4u);
            const char *lbl = button_icon_label((InputFamily)f, (PromptGlyph)g);
            check(lbl && lbl[0] != '\0', "button icon label non-empty");
        }
    }

    /* The keyboard and PlayStation caps, and every generic cap, differ from the other families. */
    const PromptGlyph key_glyphs[4] = {PROMPT_CONFIRM, PROMPT_BACK,
                                           PROMPT_OPTION, PROMPT_RESPAWN};
    for (int k = 0; k < 4; ++k) {
        const PromptGlyph g = key_glyphs[k];
        for (int a = 0; a < INPUT_FAMILY_COUNT; ++a) {
            for (int b = a + 1; b < INPUT_FAMILY_COUNT; ++b) {
                /* The pack draws the lettered A, B, L and R caps of Xbox, Switch and legacy alike; the keyboard and
                 * PlayStation caps differ from every other family. */
                if (a == INPUT_FAMILY_KBM || a == INPUT_FAMILY_PS4 || b == INPUT_FAMILY_PS4 || b == INPUT_FAMILY_GENERIC)
                    check(hashes[a][g] != hashes[b][g], "keyboard, PlayStation and generic caps differ from every family");
            }
        }
    }

    /* Action-to-glyph mapping */
    check(button_icon_glyph_for_target(IN_ACT_A) == PROMPT_CONFIRM, "A -> CONFIRM");
    check(button_icon_glyph_for_target(IN_ACT_B) == PROMPT_BACK, "B -> BACK");
    check(button_icon_glyph_for_target(IN_ACT_CUP) == PROMPT_OPTION, "C-UP -> OPTION");
    check(button_icon_glyph_for_target(IN_ACT_START) == PROMPT_START, "START -> START");
    check(button_icon_glyph_for_menu_target(IN_MENU_CONFIRM) == PROMPT_CONFIRM, "menu confirm -> CONFIRM");
    check(button_icon_glyph_for_menu_target(IN_MENU_BACK) == PROMPT_BACK, "menu back -> BACK");
}

/* Four seats on four families: each seat reads its own family and the four glyph sets are four distinct sets. */
static void test_four_seats_four_glyph_sets(void) {
    static const InputFamily ports[4] = {INPUT_FAMILY_SWITCH, INPUT_FAMILY_PS4, INPUT_FAMILY_XBOX, INPUT_FAMILY_LEGACY};
    for (int p = 0; p < 4; ++p)
        check(IN_SeatFamilySet(p, (MoTechPromptFamily)ports[p]) == MOTECH_OK, "a seat takes its family");
    char sets[4][160];
    for (int p = 0; p < 4; ++p) {
        InputFamily family = INPUT_FAMILY_KBM;
        check(input_player_family(p, &family) == MOTECH_OK && family == ports[p], "each seat keeps its own family");
        glyph_set(family, sets[p], sizeof sets[p]);
    }
    for (int a = 0; a < 4; ++a)
        for (int b = a + 1; b < 4; ++b)
            check(strcmp(sets[a], sets[b]) != 0, "two seats on two families show two different glyph sets");
    InputFamily menu = INPUT_FAMILY_KBM;
    check(input_menu_family(&menu) == MOTECH_OK && menu == INPUT_FAMILY_SWITCH, "the menu follows Player 1");
    check(IN_SeatFamilySet(1, MOTECH_PROMPT_KEYBOARD) == MOTECH_OK && input_menu_family(&menu) == MOTECH_OK &&
              menu == INPUT_FAMILY_SWITCH,
          "keyboard on Player 2 leaves the menu on the pad of Player 1");
    check(IN_SeatFamilySet(0, MOTECH_PROMPT_PLAYSTATION) == MOTECH_OK && input_menu_family(&menu) == MOTECH_OK &&
              menu == INPUT_FAMILY_PS4,
          "a new pad on Player 1 shows its own caps");
    for (int p = 0; p < 4; ++p)
        IN_SeatUnbind(p);
}

/* The prompt names the button the seat layout presses: a Nintendo pad confirms on east, and a seat that moves off the
 * native layout of its family swaps what confirm and back show. */
static void test_layout_prompts(void) {
    check(button_icon_glyph_for_layout(INPUT_FAMILY_SWITCH, MOTECH_SEAT_EAST_CONFIRM, PROMPT_CONFIRM) == PROMPT_CONFIRM,
          "a Nintendo pad on the east layout shows the confirm cap as is");
    check(button_icon_glyph_for_layout(INPUT_FAMILY_SWITCH, MOTECH_SEAT_SOUTH_CONFIRM, PROMPT_CONFIRM) == PROMPT_BACK &&
              button_icon_glyph_for_layout(INPUT_FAMILY_SWITCH, MOTECH_SEAT_SOUTH_CONFIRM, PROMPT_BACK) == PROMPT_CONFIRM,
          "a Nintendo pad on the south layout swaps confirm and back");
    check(button_icon_glyph_for_layout(INPUT_FAMILY_XBOX, MOTECH_SEAT_SOUTH_CONFIRM, PROMPT_CONFIRM) == PROMPT_CONFIRM &&
              button_icon_glyph_for_layout(INPUT_FAMILY_XBOX, MOTECH_SEAT_EAST_CONFIRM, PROMPT_CONFIRM) == PROMPT_BACK &&
              button_icon_glyph_for_layout(INPUT_FAMILY_PS4, MOTECH_SEAT_EAST_CONFIRM, PROMPT_RESPAWN) == PROMPT_BACK,
          "an Xbox or PlayStation pad on the east layout shows the east cap for confirm");
    check(button_icon_glyph_for_layout(INPUT_FAMILY_XBOX, MOTECH_SEAT_EAST_CONFIRM, PROMPT_START) == PROMPT_START &&
              button_icon_glyph_for_layout(INPUT_FAMILY_KBM, MOTECH_SEAT_EAST_CONFIRM, PROMPT_CONFIRM) == PROMPT_CONFIRM &&
              button_icon_glyph_for_layout(INPUT_FAMILY_GENERIC, MOTECH_SEAT_EAST_CONFIRM, PROMPT_CONFIRM) == PROMPT_CONFIRM,
          "other glyphs and the keyboard and generic families are left alone");
    /* The cap the Nintendo south layout draws for confirm is the south button, B, and the east layout draws A. */
    check(!strcmp(button_icon_label(INPUT_FAMILY_SWITCH,
                                    button_icon_glyph_for_layout(INPUT_FAMILY_SWITCH, MOTECH_SEAT_SOUTH_CONFIRM, PROMPT_CONFIRM)),
                  "B") &&
              !strcmp(button_icon_label(INPUT_FAMILY_SWITCH, PROMPT_CONFIRM), "A"),
          "Nintendo confirms on the east button A by default and on the south button B when the seat says so");
}

/* A cap is drawn only as an MWUI_IMAGE node: its key names the pack icon or the blank cap's code and reads back whole. */
static void test_cap_as_image_node(void) {
    SteelCap cap, back;
    MwuiNode node;
    char key[STEEL_CAP_KEY_MAX];
    int cw, ch;
    steel_cap_for_prompt(INPUT_FAMILY_KBM, PROMPT_CONFIRM, &cap);
    steel_cap_size(&cap, &cw, &ch);
    check(steel_cap_node(&cap, &node, key) == 0 && node.kind == MWUI_IMAGE && node.text_key == key &&
              node.min_w == (float)cw && node.min_h == (float)ch,
          "an icon cap is an image node of the cap's own size");
    check(!strcmp(key, "cap/kb_enter") && steel_cap_from_key(key, &back) == 0 && !strcmp(back.icon, cap.icon),
          "an icon cap key reads back to the icon");
    SteelCap blank;
    steel_cap_blank("left", &blank);
    check(steel_cap_key(&blank, key) == 0 && !strcmp(key, "cap/=LEFT") && steel_cap_from_key(key, &back) == 0 &&
              !back.icon[0] && !strcmp(back.code, "LEFT"),
          "a blank cap key carries its code behind the literal mark");
    check(steel_cap_from_key("cap/no_such_icon", &back) == -1 && steel_cap_from_key("portrait", &back) == -1 &&
              steel_cap_from_key("cap/=TOOLONG", &back) == -1,
          "a key that names no icon, no cap or too long a code is refused");
    memset(&blank, 0, sizeof blank);
    check(steel_cap_key(&blank, key) == -1 && steel_cap_node(&blank, &node, key) == -1,
          "a cap with neither icon nor code has no key");
    for (int f = 0; f < INPUT_FAMILY_COUNT; ++f) {
        check(button_icon_node((InputFamily)f, PROMPT_CONFIRM, &node, key) == 0 && node.kind == MWUI_IMAGE &&
                  steel_cap_from_key(node.text_key, &back) == 0,
              "a prompt of every family is an image node over a cap the pack holds");
    }
    uint8_t rgba[48 * 4 * 13 * 4 * 4] = {0};
    steel_cap_for_prompt(INPUT_FAMILY_KBM, PROMPT_CONFIRM, &cap);
    steel_cap_size(&cap, &cw, &ch);
    steel_cap_render(&cap, rgba, cw * 4, 4);
    int opaque = 0;
    for (int i = 0; i < cw * 4 * ch * 4; ++i)
        opaque += rgba[i * 4 + 3] != 0;
    check(opaque > cw * ch, "the cap composes into pixels at the scale the asset store uses");

    int w = 0, h = 0;
    button_icon_size(INPUT_FAMILY_KBM, PROMPT_CONFIRM, INT_MAX, &w, &h);
    check(w == cw * BTN_ICON_MAX_SCALE && h == ch * BTN_ICON_MAX_SCALE, "a huge scale is held at the largest");
    button_icon_size(INPUT_FAMILY_KBM, PROMPT_CONFIRM, INT_MIN, &w, &h);
    check(w == cw && h == ch, "a scale under one is one");
    InputFamily kept = INPUT_FAMILY_XBOX;
    check(input_family_detect(MOTECH_PAD_PS4, 0, 0, 0, nullptr) == MOTECH_ERR_INVALID &&
              input_player_family(0, nullptr) == MOTECH_ERR_INVALID && kept == INPUT_FAMILY_XBOX,
          "no destination is refused");
    check(button_icon_node(INPUT_FAMILY_XBOX, PROMPT_CONFIRM, nullptr, key) == -1 &&
              button_icon_node(INPUT_FAMILY_XBOX, PROMPT_CONFIRM, &node, nullptr) == -1,
          "a node with no destination is refused");
}

/* The prompt of one player's device: nothing without a device, else the primary bind of the glyph's menu action on that
 * device, read as a KEY for a keyboard key and a BUTTON for anything else, and the family's own cap where nothing is
 * bound. */
static void test_player_prompt_caps(void) {
    SteelCap cap, want;
    PromptNoun noun;
    check(InTest_Engine() != nullptr, "the test engine builds");
    const MoTechPluginInfo info = IN_Plugin();
    check(motech_engine_register_plugin(InTest_Engine(), &info) == MOTECH_OK, "the input plugin registers");
    const MoTechConfig *config = IN_Config();
    check(config != nullptr, "the plugin owns a config");
    check(steel_cap_for_player(0, INPUT_FAMILY_XBOX, PROMPT_CONFIRM, config, &cap, &noun) == 0,
          "a port with no device draws no prompt");
    for (int family = 0; family < INPUT_FAMILY_COUNT; ++family) {
        memset(&cap, 0, sizeof cap);
        steel_cap_for_prompt((InputFamily)family, PROMPT_CONFIRM, &want);
        check(steel_cap_for_player(1, (InputFamily)family, PROMPT_CONFIRM, NULL, &cap, &noun) == 1 &&
                  !strcmp(cap.icon, want.icon) && !strcmp(cap.code, want.code),
              "a device without binds shows the family's own button");
        check(noun == (family == INPUT_FAMILY_KBM ? PROMPT_NOUN_KEY : PROMPT_NOUN_BUTTON),
              "the family's own cap is a key on the keyboard and a button on a pad");
    }
    /* The keyboard shows one of the keys the config binds to confirm: the factory binds name enter and mouse1. */
    const char *keys[STEEL_BIND_KEYS_MAX];
    const size_t count = IN_KeymapMenuKeysFor(config, IN_MENU_CONFIRM, keys, STEEL_BIND_KEYS_MAX);
    check(count >= 2, "the factory binds give confirm a key and a mouse button");
    check(steel_cap_for_player(1, INPUT_FAMILY_KBM, PROMPT_CONFIRM, config, &cap, &noun) == 1, "a keyboard draws confirm");
    int shown = 0;
    for (size_t i = 0; i < count; ++i) {
        steel_cap_for_key_name(keys[i], &want);
        shown = shown || (!strcmp(cap.icon, want.icon) && !strcmp(cap.code, want.code) &&
                          noun == (strncmp(keys[i], "mouse", 5) ? PROMPT_NOUN_KEY : PROMPT_NOUN_BUTTON));
    }
    check(shown, "a keyboard shows a key the config binds to confirm, read as a key or a button");
    /* A key the player binds to confirm is among the keys the keyboard can show. */
    check(IN_KeymapAssignMenu(IN_Config(), "q", IN_MENU_CONFIRM) == MOTECH_OK, "q binds to confirm");
    const size_t after = IN_KeymapMenuKeysFor(config, IN_MENU_CONFIRM, keys, STEEL_BIND_KEYS_MAX);
    int has_q = 0;
    for (size_t i = 0; i < after; ++i)
        has_q = has_q || !strcmp(keys[i], "q");
    check(has_q, "the config lists q for confirm");
    /* A pad ignores the keyboard and mouse binds. */
    steel_cap_for_prompt(INPUT_FAMILY_PS4, PROMPT_CONFIRM, &want);
    check(steel_cap_for_player(1, INPUT_FAMILY_PS4, PROMPT_CONFIRM, config, &cap, &noun) == 1 &&
              !strcmp(cap.icon, want.icon) && noun == PROMPT_NOUN_BUTTON,
          "a pad ignores the keyboard and mouse binds");
    /* A glyph without a menu target keeps the family's own key. */
    steel_cap_for_prompt(INPUT_FAMILY_KBM, PROMPT_START, &want);
    check(steel_cap_for_player(1, INPUT_FAMILY_KBM, PROMPT_START, config, &cap, nullptr) == 1 &&
              !strcmp(cap.icon, want.icon),
          "a glyph with no menu target keeps its own key");
    IN_Shutdown();
    InTest_Destroy();
}

/* A prompt's label and its cap come from one row: the cap the steel caps draw is the cap that row names, with that row's
 * label as its text when the art is missing. The keyboard family shows pad inputs the way the Xbox family does. */
static void test_one_prompt_table(void) {
    for (int f = 0; f < INPUT_FAMILY_COUNT; ++f) {
        for (int g = 0; g < PROMPT_COUNT; ++g) {
            SteelCap cap;
            const char *name = button_icon_cap_name((InputFamily)f, (PromptGlyph)g);
            const char *label = button_icon_label((InputFamily)f, (PromptGlyph)g);
            check(label && label[0], "every prompt has a label");
            steel_cap_for_prompt((InputFamily)f, (PromptGlyph)g, &cap);
            if (f == INPUT_FAMILY_GENERIC) {
                /* The pack has no art for numbered buttons: a blank cap that shows MoTech's label. */
                SteelCap blank;
                steel_cap_blank(label, &blank);
                check(name == nullptr && !cap.icon[0] && !strcmp(cap.code, blank.code),
                      "a generic prompt is a blank cap of its label");
                continue;
            }
            check(name && name[0], "every prompt names a cap");
            /* The art of the row when the pack has it, else a blank cap that shows the row's label. */
            check(cap.icon[0] ? (name && !strcmp(cap.icon, name)) : (label && !strcmp(cap.code, label)),
                  "the cap drawn for a prompt is its row's cap, or its row's label when the art is missing");
            check(cap.icon[0] != 0, "the pack has the art every row names");
        }
    }
    check(!strcmp(button_icon_cap_name(INPUT_FAMILY_KBM, PROMPT_CONFIRM), "kb_enter") &&
              !strcmp(button_icon_label(INPUT_FAMILY_KBM, PROMPT_CONFIRM), "ENTER"),
          "the keyboard confirm is the Enter key in both");
    check(button_icon_cap_name((InputFamily)99, (PromptGlyph)99) == nullptr &&
              button_icon_label((InputFamily)99, PROMPT_CONFIRM) == nullptr &&
              button_icon_label(INPUT_FAMILY_XBOX, (PromptGlyph)99) == nullptr,
          "a family or glyph out of range names nothing");
    SteelCap generic;
    steel_cap_for_pad_button(INPUT_FAMILY_GENERIC, 0, &generic);
    check(!generic.icon[0] && generic.code[0], "a generic joystick button is a blank numbered cap");
    for (int button = 0; button < 21; ++button) {
        SteelCap kbm, xbox;
        steel_cap_for_pad_button(INPUT_FAMILY_KBM, button, &kbm);
        steel_cap_for_pad_button(INPUT_FAMILY_XBOX, button, &xbox);
        check(!strcmp(kbm.icon, xbox.icon) && !strcmp(kbm.code, xbox.code), "keyboard pad buttons read as Xbox");
    }
    for (int axis = 0; axis < 6; ++axis) {
        SteelCap kbm, xbox;
        steel_cap_for_pad_axis(INPUT_FAMILY_KBM, axis, 1, &kbm);
        steel_cap_for_pad_axis(INPUT_FAMILY_XBOX, axis, 1, &xbox);
        check(!strcmp(kbm.icon, xbox.icon) && !strcmp(kbm.code, xbox.code), "keyboard pad axes read as Xbox");
    }
}

int main(void) {
    ui_test_pack_load();
    test_initial_defaults_are_keyboard();
    test_one_prompt_table();
    test_cap_as_image_node();
    test_player_prompt_caps();
    test_four_seats_four_glyph_sets();
    test_layout_prompts();
    test_family_detection();
    test_glyph_rendering_and_distinctness();
    printf("button_icons: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}

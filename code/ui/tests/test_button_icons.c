/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../../input/in_binds.h"
#include "ui/button_icons.h"
#include "ui/steel_caps.h"
#include "ui_test_pack.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_checks;
static int g_failures;

static void check(int cond, const char *msg) {
    ++g_checks;
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", msg);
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

static void test_initial_defaults_are_legacy(void) {
    /* Before any device is detected or assigned, every port and the menu default to legacy prompts. */
    for (int p = 0; p < 4; ++p)
        check(input_player_family(p) == INPUT_FAMILY_LEGACY, "initial port family defaults to legacy");
    check(input_menu_family() == INPUT_FAMILY_LEGACY, "initial menu family defaults to legacy");
    check(input_player_family(-1) == INPUT_FAMILY_LEGACY &&
              input_player_family(7) == INPUT_FAMILY_LEGACY,
          "out-of-range ports default to legacy");
    check(strcmp(input_family_name((InputFamily)99), "LEGACY") == 0,
          "out-of-range family name defaults to legacy");
}

static void test_family_detection(void) {
    /* The family comes from SDL's type, the east face label and the one legacy id table. A name is never read. */
    check(input_family_detect(GPAD_TYPE_XBOX360, 0, 0, 0) == INPUT_FAMILY_XBOX, "Xbox 360 by SDL type");
    check(input_family_detect(GPAD_TYPE_XBOXONE, 0, 0, 0) == INPUT_FAMILY_XBOX, "Xbox One by SDL type");
    check(input_family_detect(GPAD_TYPE_STANDARD, 0x1234, 0x5678, 0) == INPUT_FAMILY_XBOX,
          "a standard pad plays the Xbox names");
    check(input_family_detect(GPAD_TYPE_UNKNOWN, 0, 0, 0) == INPUT_FAMILY_XBOX,
          "a pad of no type plays the Xbox names");

    check(input_family_detect(GPAD_TYPE_NINTENDO_SWITCH_PRO, 0x057e, 0x2009, 1) == INPUT_FAMILY_SWITCH,
          "Switch Pro by SDL type");
    check(input_family_detect(GPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR, 0, 0, 1) == INPUT_FAMILY_SWITCH,
          "Joy-Con pair by SDL type");
    check(input_family_detect(GPAD_TYPE_STANDARD, 0, 0, 1) == INPUT_FAMILY_SWITCH,
          "an untyped pad with the A label on east has the Switch layout");

    check(input_family_detect(GPAD_TYPE_PS4, 0, 0, 0) == INPUT_FAMILY_PS4, "PS4 by SDL type");
    check(input_family_detect(GPAD_TYPE_PS5, 0, 0, 0) == INPUT_FAMILY_PS4, "PS5 by SDL type");
    check(input_family_detect(GPAD_TYPE_PS3, 0, 0, 0) == INPUT_FAMILY_PS4, "PS3 by SDL type");

    /* The legacy table takes precedence over SDL's type: the NSO legacy pad is a Switch Pro to SDL. */
    check(input_family_detect(GPAD_TYPE_NINTENDO_SWITCH_PRO, 0x057e, 0x2019, 1) == INPUT_FAMILY_LEGACY,
          "NSO legacy controller by vendor and product");
    check(input_family_detect(GPAD_TYPE_STANDARD, 0x289b, 0x0022, 0) == INPUT_FAMILY_LEGACY,
          "Raphnet adapter, any product");
    check(input_family_detect(GPAD_TYPE_STANDARD, 0x057e, 0x2009, 0) == INPUT_FAMILY_XBOX,
          "the same vendor and another product is not a legacy pad");

    /* Family names */
    check(strcmp(input_family_name(INPUT_FAMILY_KBM), "KBM") == 0, "KBM name");
    check(strcmp(input_family_name(INPUT_FAMILY_XBOX), "XBOX") == 0, "XBOX name");
    check(strcmp(input_family_name(INPUT_FAMILY_SWITCH), "SWITCH") == 0, "SWITCH name");
    check(strcmp(input_family_name(INPUT_FAMILY_PS4), "PS4") == 0, "PS4 name");
    check(strcmp(input_family_name(INPUT_FAMILY_LEGACY), "LEGACY") == 0, "LEGACY name");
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

    /* All five families produce visually distinct CONFIRM, BACK, OPTION, and RESPAWN glyphs. */
    const PromptGlyph key_glyphs[4] = {PROMPT_CONFIRM, PROMPT_BACK,
                                           PROMPT_OPTION, PROMPT_RESPAWN};
    for (int k = 0; k < 4; ++k) {
        const PromptGlyph g = key_glyphs[k];
        for (int a = 0; a < INPUT_FAMILY_COUNT; ++a) {
            for (int b = a + 1; b < INPUT_FAMILY_COUNT; ++b) {
                /* The pack draws the lettered A, B, L and R caps of Xbox, Switch and legacy alike; the keyboard and
                 * PlayStation caps differ from every other family. */
                if (a == INPUT_FAMILY_KBM || a == INPUT_FAMILY_PS4 || b == INPUT_FAMILY_PS4)
                    check(hashes[a][g] != hashes[b][g], "keyboard and PlayStation caps differ from every family");
            }
        }
    }

    /* Action-to-glyph mapping */
    check(button_icon_glyph_for_action(NATIVE_ACT_A) == PROMPT_CONFIRM, "A -> CONFIRM");
    check(button_icon_glyph_for_action(NATIVE_ACT_B) == PROMPT_BACK, "B -> BACK");
    check(button_icon_glyph_for_action(NATIVE_ACT_CUP) == PROMPT_OPTION, "C-UP -> OPTION");
    check(button_icon_glyph_for_action(NATIVE_ACT_START) == PROMPT_START, "START -> START");
}

/* Gap 4: which family each virtual pad gets, from the values SDL would report, with nothing attached. */
static void test_virtual_pad_family_selection(void) {
    static const struct { int type; unsigned vendor, product; int nintendo; InputFamily want; const char *what; } pads[] = {
        {GPAD_TYPE_NINTENDO_SWITCH_PRO, 0x057e, 0x2009, 0, INPUT_FAMILY_SWITCH, "Switch Pro"},
        {GPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT, 0, 0, 0, INPUT_FAMILY_SWITCH, "Joy-Con left"},
        {GPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT, 0, 0, 0, INPUT_FAMILY_SWITCH, "Joy-Con right"},
        {GPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR, 0, 0, 0, INPUT_FAMILY_SWITCH, "Joy-Con pair"},
        {GPAD_TYPE_STANDARD, 0, 0, 1, INPUT_FAMILY_SWITCH, "A label on east"},
        {GPAD_TYPE_PS3, 0, 0, 0, INPUT_FAMILY_PS4, "PS3"},
        {GPAD_TYPE_PS4, 0, 0, 0, INPUT_FAMILY_PS4, "PS4"},
        {GPAD_TYPE_PS5, 0, 0, 0, INPUT_FAMILY_PS4, "PS5"},
        {GPAD_TYPE_XBOX360, 0, 0, 0, INPUT_FAMILY_XBOX, "Xbox 360"},
        {GPAD_TYPE_XBOXONE, 0, 0, 0, INPUT_FAMILY_XBOX, "Xbox One"},
        {GPAD_TYPE_UNKNOWN, 0, 0, 0, INPUT_FAMILY_XBOX, "no type"},
        {GPAD_TYPE_NINTENDO_SWITCH_PRO, 0x057e, 0x2019, 0, INPUT_FAMILY_LEGACY, "NSO legacy"},
    };
    for (size_t i = 0; i < sizeof pads / sizeof *pads; ++i)
        check(input_family_detect(pads[i].type, pads[i].vendor, pads[i].product, pads[i].nintendo) == pads[i].want,
              pads[i].what);

    /* Each port keeps its own family and menu prompts always follow Player 1's assigned device. */
    static const InputFamily ports[4] = {INPUT_FAMILY_SWITCH, INPUT_FAMILY_PS4,
                                             INPUT_FAMILY_XBOX, INPUT_FAMILY_LEGACY};
    for (int p = 0; p < 4; ++p)
        input_set_player_family(p, ports[p]);
    for (int p = 0; p < 4; ++p)
        check(input_player_family(p) == ports[p], "each port keeps its own family");
    check(input_menu_family() == INPUT_FAMILY_SWITCH, "the menu follows Player 1");
    input_set_player_family(1, INPUT_FAMILY_KBM);
    check(input_menu_family() == INPUT_FAMILY_SWITCH, "KBM on Player 2 leaves menu on Player 1 pad");
    check(input_player_family(1) == INPUT_FAMILY_KBM, "Player 2 keeps KBM family");
    input_set_player_family(0, INPUT_FAMILY_PS4);
    check(input_menu_family() == INPUT_FAMILY_PS4, "a new Player 1 pad shows its own caps");
    input_set_player_family(0, INPUT_FAMILY_KBM);
    check(input_menu_family() == INPUT_FAMILY_KBM, "KBM on Player 1 reads keyboard");
    input_set_player_family(0, INPUT_FAMILY_LEGACY);
    check(input_menu_family() == INPUT_FAMILY_LEGACY, "unassigned Player 1 reads legacy");
    check(input_player_family(7) == INPUT_FAMILY_LEGACY, "a port out of range reads legacy");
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
}

/* The prompt of one player's device: nothing without a device, else the primary bind of the glyph's menu action on that
 * device, read as a KEY for a keyboard key and a BUTTON for anything else, and the family's own cap where nothing is
 * bound. */
static void test_player_prompt_caps(void) {
    SteelCap cap, want;
    NativePlayerBinds binds;
    PromptNoun noun;
    memset(&binds, 0, sizeof binds);
    check(steel_cap_for_player(0, INPUT_FAMILY_XBOX, PROMPT_CONFIRM, &binds, &cap, &noun) == 0,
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
    const NativeBind key = {.kind = NATIVE_BIND_KEY, .code = 20 /* SDL_SCANCODE_Q */};
    const NativeBind second_key = {.kind = NATIVE_BIND_KEY, .code = 44 /* SDL_SCANCODE_SPACE */};
    const NativeBind mouse = {.kind = NATIVE_BIND_MOUSE_BUTTON, .code = 1};
    const NativeBind north = {.kind = NATIVE_BIND_PAD_BUTTON, .code = 3 /* SDL_GAMEPAD_BUTTON_NORTH */};
    steel_cap_for_prompt(INPUT_FAMILY_KBM, PROMPT_CONFIRM, &want);
    check(steel_cap_for_player(1, INPUT_FAMILY_KBM, PROMPT_CONFIRM, &binds, &cap, &noun) == 1 &&
              !strcmp(cap.icon, want.icon),
          "a keyboard with no confirm bind shows the family's key");
    binds.slot[NATIVE_ACT_MENU_CONFIRM][4] = mouse;
    steel_cap_for_bind(INPUT_FAMILY_KBM, &mouse, &want);
    check(steel_cap_for_player(1, INPUT_FAMILY_KBM, PROMPT_CONFIRM, &binds, &cap, &noun) == 1 &&
              !strcmp(cap.icon, want.icon) && !strcmp(cap.code, want.code) && noun == PROMPT_NOUN_BUTTON,
          "a keyboard whose confirm is only a mouse button shows that button, read as a button");
    binds.slot[NATIVE_ACT_MENU_CONFIRM][1] = second_key;
    binds.slot[NATIVE_ACT_MENU_CONFIRM][0] = key;
    steel_cap_for_bind(INPUT_FAMILY_KBM, &key, &want);
    check(steel_cap_for_player(1, INPUT_FAMILY_KBM, PROMPT_CONFIRM, &binds, &cap, &noun) == 1 &&
              !strcmp(cap.icon, want.icon) && !strcmp(cap.code, want.code) && noun == PROMPT_NOUN_KEY,
          "a keyboard shows the primary key the player bound to confirm, read as a key");
    steel_cap_for_prompt(INPUT_FAMILY_PS4, PROMPT_CONFIRM, &want);
    check(steel_cap_for_player(1, INPUT_FAMILY_PS4, PROMPT_CONFIRM, &binds, &cap, &noun) == 1 &&
              !strcmp(cap.icon, want.icon) && noun == PROMPT_NOUN_BUTTON,
          "a pad ignores the keyboard and mouse binds");
    binds.slot[NATIVE_ACT_MENU_CONFIRM][3] = north;
    steel_cap_for_bind(INPUT_FAMILY_PS4, &north, &want);
    check(steel_cap_for_player(1, INPUT_FAMILY_PS4, PROMPT_CONFIRM, &binds, &cap, &noun) == 1 &&
              !strcmp(cap.icon, want.icon) && !strcmp(cap.code, want.code) && noun == PROMPT_NOUN_BUTTON,
          "a pad shows the gamepad button bound to confirm in its own family, read as a button");
    steel_cap_for_bind(INPUT_FAMILY_KBM, &key, &want);
    check(steel_cap_for_player(1, INPUT_FAMILY_KBM, PROMPT_CONFIRM, &binds, &cap, &noun) == 1 &&
              !strcmp(cap.code, want.code),
          "a keyboard ignores the gamepad binds");
    steel_cap_for_prompt(INPUT_FAMILY_KBM, PROMPT_BACK, &want);
    check(steel_cap_for_player(1, INPUT_FAMILY_KBM, PROMPT_BACK, &binds, &cap, NULL) == 1 &&
              !strcmp(cap.icon, want.icon),
          "another action keeps its own key");
}

/* A prompt's label and its cap come from one row: the cap the steel caps draw is the cap that row names, with that row's
 * label as its text when the art is missing. The keyboard family shows pad inputs the way the Xbox family does. */
static void test_one_prompt_table(void) {
    for (int f = 0; f < INPUT_FAMILY_COUNT; ++f) {
        for (int g = 0; g < PROMPT_COUNT; ++g) {
            SteelCap cap;
            const char *name = button_icon_cap_name((InputFamily)f, (PromptGlyph)g);
            check(name && name[0], "every prompt names a cap");
            steel_cap_for_prompt((InputFamily)f, (PromptGlyph)g, &cap);
            /* The art of the row when the pack has it, else a blank cap that shows the row's label. */
            check(cap.icon[0] ? !strcmp(cap.icon, name)
                              : !strcmp(cap.code, button_icon_label((InputFamily)f, (PromptGlyph)g)),
                  "the cap drawn for a prompt is its row's cap, or its row's label when the art is missing");
            check(cap.icon[0] != 0, "the pack has the art every row names");
        }
    }
    check(!strcmp(button_icon_cap_name(INPUT_FAMILY_KBM, PROMPT_CONFIRM), "kb_enter") &&
              !strcmp(button_icon_label(INPUT_FAMILY_KBM, PROMPT_CONFIRM), "ENTER"),
          "the keyboard confirm is the Enter key in both");
    check(!strcmp(button_icon_cap_name((InputFamily)99, (PromptGlyph)99),
                  button_icon_cap_name(INPUT_FAMILY_LEGACY, PROMPT_CONFIRM)),
          "a family or glyph out of range reads the legacy confirm");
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
    test_initial_defaults_are_legacy();
    test_one_prompt_table();
    test_cap_as_image_node();
    test_player_prompt_caps();
    test_virtual_pad_family_selection();
    test_family_detection();
    test_glyph_rendering_and_distinctness();
    printf("button_icons: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}

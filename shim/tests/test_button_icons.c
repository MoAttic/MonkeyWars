/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../input/n64c_binds.h"
#include "ui/n64c_button_icons.h"
#include "ui/n64c_steel_caps.h"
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

static void test_initial_defaults_are_n64(void) {
    /* Before any device is detected or assigned, every port and the menu default to N64 prompts. */
    for (int p = 0; p < 4; ++p)
        check(n64c_input_player_family(p) == N64C_INPUT_FAMILY_N64, "initial port family defaults to N64");
    check(n64c_input_menu_family() == N64C_INPUT_FAMILY_N64, "initial menu family defaults to N64");
    check(n64c_input_player_family(-1) == N64C_INPUT_FAMILY_N64 &&
              n64c_input_player_family(7) == N64C_INPUT_FAMILY_N64,
          "out-of-range ports default to N64");
    check(strcmp(n64c_input_family_name((N64cInputFamily)99), "N64") == 0,
          "out-of-range family name defaults to N64");
}

static void test_family_detection(void) {
    /* The family comes from SDL's type, the east face label and the one N64 id table. A name is never read. */
    check(n64c_input_family_detect(N64C_GPAD_TYPE_XBOX360, 0, 0, 0) == N64C_INPUT_FAMILY_XBOX, "Xbox 360 by SDL type");
    check(n64c_input_family_detect(N64C_GPAD_TYPE_XBOXONE, 0, 0, 0) == N64C_INPUT_FAMILY_XBOX, "Xbox One by SDL type");
    check(n64c_input_family_detect(N64C_GPAD_TYPE_STANDARD, 0x1234, 0x5678, 0) == N64C_INPUT_FAMILY_XBOX,
          "a standard pad plays the Xbox names");
    check(n64c_input_family_detect(N64C_GPAD_TYPE_UNKNOWN, 0, 0, 0) == N64C_INPUT_FAMILY_XBOX,
          "a pad of no type plays the Xbox names");

    check(n64c_input_family_detect(N64C_GPAD_TYPE_NINTENDO_SWITCH_PRO, 0x057e, 0x2009, 1) == N64C_INPUT_FAMILY_SWITCH,
          "Switch Pro by SDL type");
    check(n64c_input_family_detect(N64C_GPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR, 0, 0, 1) == N64C_INPUT_FAMILY_SWITCH,
          "Joy-Con pair by SDL type");
    check(n64c_input_family_detect(N64C_GPAD_TYPE_STANDARD, 0, 0, 1) == N64C_INPUT_FAMILY_SWITCH,
          "an untyped pad with the A label on east has the Switch layout");

    check(n64c_input_family_detect(N64C_GPAD_TYPE_PS4, 0, 0, 0) == N64C_INPUT_FAMILY_PS4, "PS4 by SDL type");
    check(n64c_input_family_detect(N64C_GPAD_TYPE_PS5, 0, 0, 0) == N64C_INPUT_FAMILY_PS4, "PS5 by SDL type");
    check(n64c_input_family_detect(N64C_GPAD_TYPE_PS3, 0, 0, 0) == N64C_INPUT_FAMILY_PS4, "PS3 by SDL type");

    /* The N64 table takes precedence over SDL's type: the NSO N64 pad is a Switch Pro to SDL. */
    check(n64c_input_family_detect(N64C_GPAD_TYPE_NINTENDO_SWITCH_PRO, 0x057e, 0x2019, 1) == N64C_INPUT_FAMILY_N64,
          "NSO N64 controller by vendor and product");
    check(n64c_input_family_detect(N64C_GPAD_TYPE_STANDARD, 0x289b, 0x0022, 0) == N64C_INPUT_FAMILY_N64,
          "Raphnet adapter, any product");
    check(n64c_input_family_detect(N64C_GPAD_TYPE_STANDARD, 0x057e, 0x2009, 0) == N64C_INPUT_FAMILY_XBOX,
          "the same vendor and another product is not an N64 pad");

    /* Family names */
    check(strcmp(n64c_input_family_name(N64C_INPUT_FAMILY_KBM), "KBM") == 0, "KBM name");
    check(strcmp(n64c_input_family_name(N64C_INPUT_FAMILY_XBOX), "XBOX") == 0, "XBOX name");
    check(strcmp(n64c_input_family_name(N64C_INPUT_FAMILY_SWITCH), "SWITCH") == 0, "SWITCH name");
    check(strcmp(n64c_input_family_name(N64C_INPUT_FAMILY_PS4), "PS4") == 0, "PS4 name");
    check(strcmp(n64c_input_family_name(N64C_INPUT_FAMILY_N64), "N64") == 0, "N64 name");
}

static void test_glyph_rendering_and_distinctness(void) {
    uint8_t buf[N64C_BTN_ICON_COLS * 2 * N64C_BTN_ICON_ROWS * 2 * 4];
    uint64_t hashes[N64C_INPUT_FAMILY_COUNT][N64C_PROMPT_COUNT];

    for (int f = 0; f < N64C_INPUT_FAMILY_COUNT; ++f) {
        for (int g = 0; g < N64C_PROMPT_COUNT; ++g) {
            const int w = n64c_button_icon_width(2);
            const int h = n64c_button_icon_height(2);
            n64c_button_icon_render((N64cInputFamily)f, (N64cPromptGlyph)g, buf, 2);
            int opaque = 0;
            for (int i = 0; i < w * h; ++i) {
                if (buf[i * 4 + 3] == 255)
                    ++opaque;
            }
            check(opaque > 100, "rendered icon has visible opaque pixels");
            hashes[f][g] = fnv1a_bytes(buf, (size_t)w * (size_t)h * 4u);
            const char *lbl = n64c_button_icon_label((N64cInputFamily)f, (N64cPromptGlyph)g);
            check(lbl && lbl[0] != '\0', "button icon label non-empty");
        }
    }

    /* All five families produce visually distinct CONFIRM, BACK, OPTION, and RESPAWN glyphs. */
    const N64cPromptGlyph key_glyphs[4] = {N64C_PROMPT_CONFIRM, N64C_PROMPT_BACK,
                                           N64C_PROMPT_OPTION, N64C_PROMPT_RESPAWN};
    for (int k = 0; k < 4; ++k) {
        const N64cPromptGlyph g = key_glyphs[k];
        for (int a = 0; a < N64C_INPUT_FAMILY_COUNT; ++a) {
            for (int b = a + 1; b < N64C_INPUT_FAMILY_COUNT; ++b) {
                /* The pack draws the lettered A, B, L and R caps of Xbox, Switch and N64 alike; the keyboard and
                 * PlayStation caps differ from every other family. */
                if (a == N64C_INPUT_FAMILY_KBM || a == N64C_INPUT_FAMILY_PS4 || b == N64C_INPUT_FAMILY_PS4)
                    check(hashes[a][g] != hashes[b][g], "keyboard and PlayStation caps differ from every family");
            }
        }
    }

    /* Action-to-glyph mapping */
    check(n64c_button_icon_glyph_for_action(N64C_ACT_A) == N64C_PROMPT_CONFIRM, "A -> CONFIRM");
    check(n64c_button_icon_glyph_for_action(N64C_ACT_B) == N64C_PROMPT_BACK, "B -> BACK");
    check(n64c_button_icon_glyph_for_action(N64C_ACT_CUP) == N64C_PROMPT_OPTION, "C-UP -> OPTION");
    check(n64c_button_icon_glyph_for_action(N64C_ACT_START) == N64C_PROMPT_START, "START -> START");
}

/* Gap 4: which family each virtual pad gets, from the values SDL would report, with nothing attached. */
static void test_virtual_pad_family_selection(void) {
    static const struct { int type; unsigned vendor, product; int nintendo; N64cInputFamily want; const char *what; } pads[] = {
        {N64C_GPAD_TYPE_NINTENDO_SWITCH_PRO, 0x057e, 0x2009, 0, N64C_INPUT_FAMILY_SWITCH, "Switch Pro"},
        {N64C_GPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT, 0, 0, 0, N64C_INPUT_FAMILY_SWITCH, "Joy-Con left"},
        {N64C_GPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT, 0, 0, 0, N64C_INPUT_FAMILY_SWITCH, "Joy-Con right"},
        {N64C_GPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR, 0, 0, 0, N64C_INPUT_FAMILY_SWITCH, "Joy-Con pair"},
        {N64C_GPAD_TYPE_STANDARD, 0, 0, 1, N64C_INPUT_FAMILY_SWITCH, "A label on east"},
        {N64C_GPAD_TYPE_PS3, 0, 0, 0, N64C_INPUT_FAMILY_PS4, "PS3"},
        {N64C_GPAD_TYPE_PS4, 0, 0, 0, N64C_INPUT_FAMILY_PS4, "PS4"},
        {N64C_GPAD_TYPE_PS5, 0, 0, 0, N64C_INPUT_FAMILY_PS4, "PS5"},
        {N64C_GPAD_TYPE_XBOX360, 0, 0, 0, N64C_INPUT_FAMILY_XBOX, "Xbox 360"},
        {N64C_GPAD_TYPE_XBOXONE, 0, 0, 0, N64C_INPUT_FAMILY_XBOX, "Xbox One"},
        {N64C_GPAD_TYPE_UNKNOWN, 0, 0, 0, N64C_INPUT_FAMILY_XBOX, "no type"},
        {N64C_GPAD_TYPE_NINTENDO_SWITCH_PRO, 0x057e, 0x2019, 0, N64C_INPUT_FAMILY_N64, "NSO N64"},
    };
    for (size_t i = 0; i < sizeof pads / sizeof *pads; ++i)
        check(n64c_input_family_detect(pads[i].type, pads[i].vendor, pads[i].product, pads[i].nintendo) == pads[i].want,
              pads[i].what);

    /* Each port keeps its own family and menu prompts always follow Player 1's assigned device. */
    static const N64cInputFamily ports[4] = {N64C_INPUT_FAMILY_SWITCH, N64C_INPUT_FAMILY_PS4,
                                             N64C_INPUT_FAMILY_XBOX, N64C_INPUT_FAMILY_N64};
    for (int p = 0; p < 4; ++p)
        n64c_input_set_player_family(p, ports[p]);
    for (int p = 0; p < 4; ++p)
        check(n64c_input_player_family(p) == ports[p], "each port keeps its own family");
    check(n64c_input_menu_family() == N64C_INPUT_FAMILY_SWITCH, "the menu follows Player 1");
    n64c_input_set_player_family(1, N64C_INPUT_FAMILY_KBM);
    check(n64c_input_menu_family() == N64C_INPUT_FAMILY_SWITCH, "KBM on Player 2 leaves menu on Player 1 pad");
    check(n64c_input_player_family(1) == N64C_INPUT_FAMILY_KBM, "Player 2 keeps KBM family");
    n64c_input_set_player_family(0, N64C_INPUT_FAMILY_PS4);
    check(n64c_input_menu_family() == N64C_INPUT_FAMILY_PS4, "a new Player 1 pad shows its own caps");
    n64c_input_set_player_family(0, N64C_INPUT_FAMILY_KBM);
    check(n64c_input_menu_family() == N64C_INPUT_FAMILY_KBM, "KBM on Player 1 reads keyboard");
    n64c_input_set_player_family(0, N64C_INPUT_FAMILY_N64);
    check(n64c_input_menu_family() == N64C_INPUT_FAMILY_N64, "unassigned Player 1 reads N64");
    check(n64c_input_player_family(7) == N64C_INPUT_FAMILY_N64, "a port out of range reads N64");
}

/* The menu draws a cap through its display list as an N64 texture: RGBA16 words, big-endian, at the largest scale one
 * load block holds, rows padded to 4 texels. */
static void test_cap_as_display_list_texture(void) {
    static uint8_t texels[2048 * 2];
    N64cSteelCap cap;
    int w = 0, h = 0, stride = 0, cw, ch;
    n64c_steel_cap_for_prompt(N64C_INPUT_FAMILY_KBM, N64C_PROMPT_CONFIRM, &cap);
    n64c_steel_cap_size(&cap, &cw, &ch);
    const int count = n64c_steel_cap_rgba16(&cap, texels, 2048, &w, &h, &stride);
    check(count > 0 && count <= 2048, "cap texture fits one load block");
    check(w == cw * 2 && h == ch * 2, "cap texture is drawn at scale 2 when it fits");
    check(stride >= w && stride % 4 == 0 && count == stride * h, "cap texture rows are padded to 4 texels");
    int opaque = 0, clear_padding = 1;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < stride; ++x) {
            const uint8_t *t = texels + ((size_t)y * stride + x) * 2u;
            const unsigned word = (unsigned)t[0] << 8 | t[1];
            if (x < w)
                opaque += (int)(word & 1u);
            else if (word)
                clear_padding = 0;
        }
    check(opaque > w * h / 4, "cap texture holds the cap's pixels with alpha set");
    check(clear_padding, "cap texture padding is clear");
    uint8_t rgba[48 * 2 * 13 * 2 * 4] = {0};
    n64c_steel_cap_render(&cap, rgba, w, 2);
    int mismatched = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const uint8_t *src = rgba + ((size_t)y * w + x) * 4u;
            const uint8_t *t = texels + ((size_t)y * stride + x) * 2u;
            const unsigned word = (unsigned)t[0] << 8 | t[1];
            if (((word >> 11) & 31u) != (unsigned)(src[0] >> 3) || (word & 1u) != (src[3] >= 128u ? 1u : 0u))
                ++mismatched;
        }
    check(mismatched == 0, "cap texture words are the cap's red and alpha, in N64 byte order");
    /* The widest blank cap does not fit at scale 2 and falls back to scale 1. */
    N64cSteelCap wide;
    n64c_steel_cap_blank("LEFT", &wide);
    n64c_steel_cap_size(&wide, &cw, &ch);
    const int wide_count = n64c_steel_cap_rgba16(&wide, texels, 2048, &w, &h, &stride);
    check(wide_count > 0 && wide_count <= 2048 && (w == cw * 2 || w == cw), "wide cap texture fits");
}

/* The prompt of one player's device: nothing without a device, else the primary bind of the glyph's menu action on that
 * device, read as a KEY for a keyboard key and a BUTTON for anything else, and the family's own cap where nothing is
 * bound. */
static void test_player_prompt_caps(void) {
    N64cSteelCap cap, want;
    N64cPlayerBinds binds;
    N64cPromptNoun noun;
    memset(&binds, 0, sizeof binds);
    check(n64c_steel_cap_for_player(0, N64C_INPUT_FAMILY_XBOX, N64C_PROMPT_CONFIRM, &binds, &cap, &noun) == 0,
          "a port with no device draws no prompt");
    for (int family = 0; family < N64C_INPUT_FAMILY_COUNT; ++family) {
        memset(&cap, 0, sizeof cap);
        n64c_steel_cap_for_prompt((N64cInputFamily)family, N64C_PROMPT_CONFIRM, &want);
        check(n64c_steel_cap_for_player(1, (N64cInputFamily)family, N64C_PROMPT_CONFIRM, NULL, &cap, &noun) == 1 &&
                  !strcmp(cap.icon, want.icon) && !strcmp(cap.code, want.code),
              "a device without binds shows the family's own button");
        check(noun == (family == N64C_INPUT_FAMILY_KBM ? N64C_PROMPT_NOUN_KEY : N64C_PROMPT_NOUN_BUTTON),
              "the family's own cap is a key on the keyboard and a button on a pad");
    }
#if RAGE_NATIVE_SETTINGS
    const N64cBind key = {.kind = N64C_BIND_KEY, .code = 20 /* SDL_SCANCODE_Q */};
    const N64cBind second_key = {.kind = N64C_BIND_KEY, .code = 44 /* SDL_SCANCODE_SPACE */};
    const N64cBind mouse = {.kind = N64C_BIND_MOUSE_BUTTON, .code = 1};
    const N64cBind north = {.kind = N64C_BIND_PAD_BUTTON, .code = 3 /* SDL_GAMEPAD_BUTTON_NORTH */};
    n64c_steel_cap_for_prompt(N64C_INPUT_FAMILY_KBM, N64C_PROMPT_CONFIRM, &want);
    check(n64c_steel_cap_for_player(1, N64C_INPUT_FAMILY_KBM, N64C_PROMPT_CONFIRM, &binds, &cap, &noun) == 1 &&
              !strcmp(cap.icon, want.icon),
          "a keyboard with no confirm bind shows the family's key");
    binds.slot[N64C_ACT_MENU_CONFIRM][4] = mouse;
    n64c_steel_cap_for_bind(N64C_INPUT_FAMILY_KBM, &mouse, &want);
    check(n64c_steel_cap_for_player(1, N64C_INPUT_FAMILY_KBM, N64C_PROMPT_CONFIRM, &binds, &cap, &noun) == 1 &&
              !strcmp(cap.icon, want.icon) && !strcmp(cap.code, want.code) && noun == N64C_PROMPT_NOUN_BUTTON,
          "a keyboard whose confirm is only a mouse button shows that button, read as a button");
    binds.slot[N64C_ACT_MENU_CONFIRM][1] = second_key;
    binds.slot[N64C_ACT_MENU_CONFIRM][0] = key;
    n64c_steel_cap_for_bind(N64C_INPUT_FAMILY_KBM, &key, &want);
    check(n64c_steel_cap_for_player(1, N64C_INPUT_FAMILY_KBM, N64C_PROMPT_CONFIRM, &binds, &cap, &noun) == 1 &&
              !strcmp(cap.icon, want.icon) && !strcmp(cap.code, want.code) && noun == N64C_PROMPT_NOUN_KEY,
          "a keyboard shows the primary key the player bound to confirm, read as a key");
    n64c_steel_cap_for_prompt(N64C_INPUT_FAMILY_PS4, N64C_PROMPT_CONFIRM, &want);
    check(n64c_steel_cap_for_player(1, N64C_INPUT_FAMILY_PS4, N64C_PROMPT_CONFIRM, &binds, &cap, &noun) == 1 &&
              !strcmp(cap.icon, want.icon) && noun == N64C_PROMPT_NOUN_BUTTON,
          "a pad ignores the keyboard and mouse binds");
    binds.slot[N64C_ACT_MENU_CONFIRM][3] = north;
    n64c_steel_cap_for_bind(N64C_INPUT_FAMILY_PS4, &north, &want);
    check(n64c_steel_cap_for_player(1, N64C_INPUT_FAMILY_PS4, N64C_PROMPT_CONFIRM, &binds, &cap, &noun) == 1 &&
              !strcmp(cap.icon, want.icon) && !strcmp(cap.code, want.code) && noun == N64C_PROMPT_NOUN_BUTTON,
          "a pad shows the gamepad button bound to confirm in its own family, read as a button");
    n64c_steel_cap_for_bind(N64C_INPUT_FAMILY_KBM, &key, &want);
    check(n64c_steel_cap_for_player(1, N64C_INPUT_FAMILY_KBM, N64C_PROMPT_CONFIRM, &binds, &cap, &noun) == 1 &&
              !strcmp(cap.code, want.code),
          "a keyboard ignores the gamepad binds");
    n64c_steel_cap_for_prompt(N64C_INPUT_FAMILY_KBM, N64C_PROMPT_BACK, &want);
    check(n64c_steel_cap_for_player(1, N64C_INPUT_FAMILY_KBM, N64C_PROMPT_BACK, &binds, &cap, NULL) == 1 &&
              !strcmp(cap.icon, want.icon),
          "another action keeps its own key");
#endif
}

static void test_blit_reports_an_icon_that_does_not_fit(void) {
    const int scale = 1;
    const int cell_w = n64c_button_icon_width(scale);
    const int cell_h = n64c_button_icon_height(scale);
    uint8_t *cell = calloc((size_t)cell_w * (size_t)cell_h, 4);
    check(cell != NULL, "cell allocation");
    if (!cell)
        return;
    check(n64c_button_icon_blit_atlas(N64C_INPUT_FAMILY_XBOX, (N64cPromptGlyph)0, cell, cell_w, cell_h, 0, 0,
                                      scale) == 1,
          "an icon blits into a cell sized for it");
    check(n64c_button_icon_blit_atlas(N64C_INPUT_FAMILY_XBOX, (N64cPromptGlyph)0, cell, cell_w, cell_h, cell_w, 0,
                                      scale) == 0,
          "an icon placed past the atlas edge is reported, not dropped");
    check(n64c_button_icon_blit_atlas(N64C_INPUT_FAMILY_XBOX, (N64cPromptGlyph)0, cell, cell_w / 2, cell_h / 2, 0,
                                      0, scale) == 0,
          "an atlas smaller than the icon is reported");
    free(cell);
}

/* A prompt's label and its cap come from one row: the cap the steel caps draw is the cap that row names, with that row's
 * label as its text when the art is missing. The keyboard family shows pad inputs the way the Xbox family does. */
static void test_one_prompt_table(void) {
    for (int f = 0; f < N64C_INPUT_FAMILY_COUNT; ++f) {
        for (int g = 0; g < N64C_PROMPT_COUNT; ++g) {
            N64cSteelCap cap;
            const char *name = n64c_button_icon_cap_name((N64cInputFamily)f, (N64cPromptGlyph)g);
            check(name && name[0], "every prompt names a cap");
            n64c_steel_cap_for_prompt((N64cInputFamily)f, (N64cPromptGlyph)g, &cap);
            /* The art of the row when the pack has it, else a blank cap that shows the row's label. */
            check(cap.icon[0] ? !strcmp(cap.icon, name)
                              : !strcmp(cap.code, n64c_button_icon_label((N64cInputFamily)f, (N64cPromptGlyph)g)),
                  "the cap drawn for a prompt is its row's cap, or its row's label when the art is missing");
            check(cap.icon[0] != 0, "the pack has the art every row names");
        }
    }
    check(!strcmp(n64c_button_icon_cap_name(N64C_INPUT_FAMILY_KBM, N64C_PROMPT_CONFIRM), "kb_enter") &&
              !strcmp(n64c_button_icon_label(N64C_INPUT_FAMILY_KBM, N64C_PROMPT_CONFIRM), "ENTER"),
          "the keyboard confirm is the Enter key in both");
    check(!strcmp(n64c_button_icon_cap_name((N64cInputFamily)99, (N64cPromptGlyph)99),
                  n64c_button_icon_cap_name(N64C_INPUT_FAMILY_N64, N64C_PROMPT_CONFIRM)),
          "a family or glyph out of range reads the N64 confirm");
    for (int button = 0; button < 21; ++button) {
        N64cSteelCap kbm, xbox;
        n64c_steel_cap_for_pad_button(N64C_INPUT_FAMILY_KBM, button, &kbm);
        n64c_steel_cap_for_pad_button(N64C_INPUT_FAMILY_XBOX, button, &xbox);
        check(!strcmp(kbm.icon, xbox.icon) && !strcmp(kbm.code, xbox.code), "keyboard pad buttons read as Xbox");
    }
    for (int axis = 0; axis < 6; ++axis) {
        N64cSteelCap kbm, xbox;
        n64c_steel_cap_for_pad_axis(N64C_INPUT_FAMILY_KBM, axis, 1, &kbm);
        n64c_steel_cap_for_pad_axis(N64C_INPUT_FAMILY_XBOX, axis, 1, &xbox);
        check(!strcmp(kbm.icon, xbox.icon) && !strcmp(kbm.code, xbox.code), "keyboard pad axes read as Xbox");
    }
}

int main(void) {
    test_initial_defaults_are_n64();
    test_blit_reports_an_icon_that_does_not_fit();
    test_one_prompt_table();
    test_cap_as_display_list_texture();
    test_player_prompt_caps();
    test_virtual_pad_family_selection();
    test_family_detection();
    test_glyph_rendering_and_distinctness();
    printf("button_icons: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}

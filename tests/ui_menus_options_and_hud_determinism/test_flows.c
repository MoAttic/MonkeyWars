/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Screen flow determinism: the options pages driven through the screen registry, key binding
 * capture, cancel, unbind and reset on the real input plugin, the name entry queue and the
 * Controller Pak name page with its limits, and the prompt marks, caps and confirm lines. */
#include <SDL3/SDL_scancode.h>
#include <stdio.h>
#include <stdlib.h>

#include "../test_text.h"
#include "PORT/MENU_SEAM.H"
#include "fixture.h"
#include "in_keymap.h"
#include "in_life.h"
#include "in_plugin.h"
#include "in_sdl.h"
#include "in_test_support.h"
#include "in_tune.h"
#include "motech/cvar.h"
#include "sys/sys_cvars.h"
#include "test_audio_table.h"
#include "ui/binding_menu.h"
#include "ui/button_icons.h"
#include "ui/name_entry.h"
#include "ui/prompt_line.h"
#include "ui/prompt_marks.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/pak_pages.h"
#include "ui/steel_caps.h"
#include "ui/ui_screen.h"

enum { FLOW_STEPS = 24 };

static uint32_t next_random(uint32_t *seed) {
    *seed = *seed * 1664525u + 1013904223u;
    return *seed >> 8U;
}

static int s_cheats[4];
static Hash s_actions;

static int cheat_is_on(int index) {
    return s_cheats[index];
}

static void cheat_set(int index, int on) {
    s_cheats[index] = on;
}

static int cheat_is_locked(int index) {
    return index == 2;
}

static void outputs(OptOutputs *out) {
    out->monitor_count = 2;
    out->display_w = 2560;
    out->display_h = 1440;
    Test_Text(out->monitor[0], sizeof out->monitor[0], "FIRST");
    Test_Text(out->monitor[1], sizeof out->monitor[1], "A MONITOR WITH A VERY LONG NAME");
}

static const char *credits_line(int index) {
    static const char *const lines[] = {"ONE", "", "TWO", "THREE"};
    return index < 4 ? lines[index] : nullptr;
}

/** The options rows stand in for the game: every action turns its row, opens its page or leaves. */
int G_MenuAction(int owner, const MwuiAction *action) {
    hash_int(&s_actions, owner);
    hash_int(&s_actions, (int)action->kind);
    hash_int(&s_actions, action->id);
    hash_int(&s_actions, action->delta);
    const OptPage *page = Options_PageFind(owner);
    if (!page)
        return MOTECH_OK;
    if (action->kind == MWUI_ACT_BACK) {
        hash_int(&s_actions, UI_ScreenClose(owner));
        return MOTECH_OK;
    }
    if (action->id == OPT_TAB_ID) {
        hash_int(&s_actions, Options_TabAdjust(page, action->delta < 0 ? -1 : 1));
    } else if (action->id >= 1 && action->id <= page->count) {
        const OptRow *row = &page->rows[action->id - 1];
        if (row->kind == OPT_ROW_LINK)
            hash_int(&s_actions, UI_ScreenOpen(row->target));
        else if (row->kind == OPT_ROW_BACK)
            hash_int(&s_actions, UI_ScreenClose(owner));
        else
            hash_int(&s_actions, Options_RowAdjust(row, action->delta < 0 ? -1 : 1));
    }
    const int status = UI_ScreenRefresh(owner);
    hash_int(&s_actions, status == MOTECH_ERR_NOT_FOUND ? MOTECH_OK : status);
    return MOTECH_OK;
}

void G_MenuOpened(int owner) {
    hash_int(&s_actions, owner);
}

void G_MenuClosed(int owner) {
    hash_int(&s_actions, -owner);
}

static void hash_page(Hash *h, int owner) {
    const OptPage *page = Options_PageFind(owner);
    if (!page)
        return;
    int focus = UI_SceneFocus(UI_LAYER_MENU);
    det_dirty_stack();
    const MwuiNode *tree = Options_PageBuild(page, &focus);
    Test_Check(tree != nullptr, "an options page builds");
    hash_tree(h, tree);
    hash_int(h, focus);
    for (int i = 0; i < page->count; ++i) {
        char text[OPT_VALUE_BYTES];
        DET_POISON(text);
        const int status = Options_RowValue(&page->rows[i], text, sizeof text);
        hash_int(h, status);
        if (status == MOTECH_OK)
            hash_str(h, text);
        hash_f32(h, Options_RowLevel(&page->rows[i]));
        hash_int(h, Options_RowIndex(&page->rows[i]));
    }
}

static void hash_rows(Hash *h) {
    UI_SceneRow rows[UI_SCENE_MAX_BOXES];
    DET_POISON(rows);
    const int n = UI_SceneRows(UI_LAYER_MENU, rows, UI_SCENE_MAX_BOXES);
    hash_int(h, n);
    for (int i = 0; i < n; ++i) {
        hash_int(h, rows[i].id);
        hash_int(h, rows[i].focusable);
        hash_f32(h, rows[i].x0);
        hash_f32(h, rows[i].y0);
        hash_f32(h, rows[i].x1);
        hash_f32(h, rows[i].y1);
    }
}

/** Stands in for the reset of the binds and the input tuning. */
static bool controls_reset(void) { return true; }

static void options_run(Det *det, const void *arg) {
    uint32_t seed = *(const uint32_t *)arg;
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    Test_Check(cvars && Sys_CvarsRegister(cvars) == MOTECH_OK, "the cvar table registers");
    s_test_devices[0] = "Headset";
    s_test_device_count = 1;
    Test_Check(test_audio_table_open(cvars) == MOTECH_OK, "the audio options table opens");
    static int config_stand_in;
    static OptBinding binding;
    binding = (OptBinding){.cvars = cvars,
                           .config = (MoTechConfig *)&config_stand_in,
                           .cheat_is_on = cheat_is_on,
                           .cheat_set = cheat_set,
                           .cheat_is_locked = cheat_is_locked,
                           .outputs = outputs,
                           .credits_line = credits_line,
                           .audio = test_audio_table,
                           .controls_reset = controls_reset};
    Test_Check(Options_Bind(&binding) == MOTECH_OK, "the rows bind");
    UI_ScreensOptions();

    s_actions = hash_start();
    Hash flow = hash_start();
    for (int p = 0; p < Options_PageCount(); ++p) {
        const int owner = Options_PageAt(p)->owner;
        UI_ScreenReset();
        UI_SceneClearAll();
        Test_Check(UI_ScreenOpen(owner) == MOTECH_OK, "an options page opens");
        for (int tick = 0; tick < MWUI_OPEN_TICKS; ++tick)
            UI_SceneTick(nullptr);
        hash_rows(&flow);
        hash_page(&flow, owner);
        for (int i = 0; i < FLOW_STEPS; ++i) {
            /* Accept and the directions, back one time in sixteen so the stream stays on its pages.
             */
            const uint32_t roll = next_random(&seed) % 16;
            const MwuiInput input =
                roll == 15 ? MWUI_IN_BACK : (MwuiInput)(roll % (MWUI_IN_ACCEPT + 1));
            det_dirty_stack();
            hash_int(&flow, UI_ScreenInput(input, 0, 0.0f, 0.0f));
            int events = 0;
            UI_SceneTick(&events);
            hash_int(&flow, events);
            const int top = UI_ScreenTop(UI_LAYER_MENU);
            if (top < 0) {
                Test_Check(UI_ScreenOpen(owner) == MOTECH_OK, "a page left opens again");
                continue;
            }
            hash_int(&flow, top);
            hash_int(&flow, UI_SceneFocus(UI_LAYER_MENU));
            hash_rows(&flow);
            hash_page(&flow, top);
        }
    }
    /* The credits roll moves one line at a time. */
    Options_CreditsReset();
    for (int i = 0; i < OPT_CREDITS_TICKS * 3; ++i) {
        Options_CreditsTick();
        if (i % OPT_CREDITS_TICKS == 0)
            hash_page(&flow, OPT_PAGE_CREDITS);
    }
    UI_ScreenReset();
    UI_SceneClearAll();
    test_audio_table_close();
    motech_cvar_registry_destroy(cvars);
    det_add(det, flow);
    det_add(det, s_actions);
}

static void press(int scancode, bool down) {
    InTest_Key(scancode, down);
    (void)InTest_Frame();
}

static void hash_config(Hash *h) {
    size_t size = 0;
    const uint8_t *file = InTest_File("config.cfg", &size);
    Test_Check(file && size > 0, "config.cfg is saved");
    hash_bytes(h, file, size);
}

static void hash_prompts(Hash *h) {
    char line[PROMPT_LINE_BYTES];
    DET_POISON(line);
    int status = prompt_press_confirm(line, sizeof line);
    Test_Check(status == MOTECH_OK || status == MOTECH_ERR_NOT_FOUND, "the confirm line reads");
    hash_int(h, status);
    hash_str(h, line);
    DET_POISON(line);
    status = prompt_strap("OPTIONS", line, sizeof line);
    Test_Check(status == MOTECH_OK, "the strap line reads");
    hash_str(h, line);
}

static void hash_keys(Hash *h) {
    for (int target = 0; IN_TargetName(target); ++target) {
        const char *keys[8];
        DET_POISON(keys);
        const size_t n = UI_BindingKeys(0, target, keys, 8);
        hash_u64(h, n);
        for (size_t i = 0; i < n; ++i) {
            char label[UI_BINDING_LABEL];
            DET_POISON(label);
            UI_BindingLabel(keys[i], label, sizeof label);
            hash_str(h, keys[i]);
            hash_str(h, label);
            MwuiNode node;
            DET_POISON(node);
            Test_Check(UI_BindingCapNode(keys[i], &node), "a bound key has a cap node");
            hash_tree(h, &node);
        }
    }
}

static void binding_run(Det *det, const void *arg) {
    const int scancode = *(const int *)arg;
    ui_test_pack_load();
    Test_Check(InTest_Engine() != nullptr, "the engine starts");
    const MoTechPluginInfo info = IN_Plugin();
    Test_Check(motech_engine_register_plugin(InTest_Engine(), &info) == MOTECH_OK,
               "the input plugin registers");
    (void)InTest_Frame();
    Test_Check(UI_BindingReset(), "the factory binds apply");
    Hash h = hash_start();
    hash_config(&h);
    hash_prompts(&h);

    Test_Check(UI_BindingCapture(0, IN_ACT_Z, nullptr) &&
                   !UI_BindingCapture(0, IN_ACT_A, nullptr) && UI_BindingPoll() == 0,
               "one capture runs at a time and waits");
    press(scancode, true);
    Test_Check(UI_BindingPoll() == 1, "a key ends the capture");
    press(scancode, false);
    hash_config(&h);

    Test_Check(UI_BindingCapture(1, IN_ACT_B, nullptr), "a capture starts");
    press(SDL_SCANCODE_ESCAPE, true);
    hash_int(&h, UI_BindingPoll());
    press(SDL_SCANCODE_ESCAPE, false);
    Test_Check(UI_BindingCaptureMenu(IN_MENU_BACK, nullptr), "a menu capture starts");
    UI_BindingCancel();
    hash_int(&h, UI_BindingPoll());
    hash_config(&h);

    Test_Check(UI_BindingCaptureMenu(IN_MENU_CONFIRM, "return"), "a replacing capture starts");
    press(SDL_SCANCODE_F, true);
    hash_int(&h, UI_BindingPoll());
    press(SDL_SCANCODE_F, false);
    hash_config(&h);
    hash_prompts(&h);
    hash_keys(&h);

    hash_int(&h, UI_BindingUnbind("f"));
    hash_int(&h, UI_BindingUnbind("no such key"));
    hash_str(&h, UI_BindingError());
    hash_config(&h);
    hash_prompts(&h);
    for (int row = -1; row < 16; ++row) {
        const int before = UI_BindingTuneGet(0, row);
        hash_int(&h, before);
        hash_int(&h, UI_BindingTuneSet(0, row, before + 1));
        hash_int(&h, UI_BindingTuneSet(0, row, (int)(1U << 30U)));
        hash_str(&h, UI_BindingError());
        hash_int(&h, UI_BindingTuneGet(0, row));
    }
    Test_Check(UI_BindingReset(), "the factory binds return");
    hash_config(&h);
    hash_keys(&h);
    IN_Shutdown();
    InTest_Destroy();
    det_add(det, h);
}

static int offer_text(const char *text) {
    int taken = 0;
    for (; *text; ++text)
        taken += name_entry_offer(NAME_KEY_CHAR, *text);
    return taken;
}

static void queue_run(Det *det, const void *arg) {
    uint32_t seed = *(const uint32_t *)arg;
    Hash h = hash_start();
    name_entry_reset();
    Test_Check(!name_entry_screen_up() && !name_entry_offer(NAME_KEY_CHAR, 'a'),
               "no screen takes no key");
    name_entry_set_active(1u);
    name_entry_tick(0);
    int taken = 0;
    for (int i = 0; i < 64; ++i)
        taken += name_entry_offer(NAME_KEY_CHAR, 'a' + i % 26);
    Test_Check(taken == 31, "the queue holds 31 keys and refuses the rest");
    for (int i = 0; i < taken; ++i) {
        NameKey key;
        DET_POISON(key);
        Test_Check(name_entry_take(0, &key) == 1 && key.ch == 'A' + i % 26,
                   "keys come back in order, upper case");
        hash_int(&h, key.kind);
        hash_int(&h, key.ch);
    }
    Test_Check(!name_entry_offer(NAME_KEY_CHAR, '!') && !name_entry_offer(99, 'a'),
               "a bad key is refused");
    for (int i = 0; i < 2000; ++i) {
        NameKey key;
        DET_POISON(key);
        const uint32_t op = next_random(&seed) % 8;
        const int value = (int)(next_random(&seed) % 128);
        if (op == 0) {
            name_entry_set_active((uint32_t)value & 31u);
        } else if (op == 1) {
            name_entry_tick(value % 6 - 1);
        } else if (op < 5) {
            hash_int(&h, name_entry_offer((int)(next_random(&seed) % 5), value));
        } else {
            const int got = name_entry_take(value % 5, &key);
            hash_int(&h, got);
            if (got) {
                hash_int(&h, key.kind);
                hash_int(&h, key.ch);
            }
        }
        hash_int(&h, name_entry_screen_up());
    }
    name_entry_reset();
    det_add(det, h);
}

static void hash_pak(Hash *h) {
    const PakState *s = Pak_State();
    int focus = 0;
    det_dirty_stack();
    const MwuiNode *tree = Pak_PageBuild(nullptr, &focus);
    Test_Check(tree != nullptr, "a pak page builds");
    hash_tree(h, tree);
    hash_int(h, focus);
    hash_int(h, (int)s->page);
    hash_int(h, s->cursor);
    hash_str(h, s->name);
    hash_str(h, s->message);
    static const char *const keys[] = {"pak.name", "pak.title.name", "pak.line.0", "pak.char.0",
                                       "pak.char.7"};
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; ++i)
        hash_str(h, Pak_PageText(nullptr, keys[i]));
}

static void keys_applied(Hash *h) {
    det_dirty_stack();
    hash_int(h, Pak_Keys());
    hash_pak(h);
}

static void pak_name_run(Det *det, const void *arg) {
    const char *typed = arg;
    Hash h = hash_start();
    s_actions = hash_start();
    ui_test_pack_load();
    UI_ScreensPak();
    Pak_Begin();
    Test_Check(UI_ScreenOpen(PAK_OWNER_PAGES) == MOTECH_OK, "the pak pages open");
    PakState *s = Pak_State();
    s->page = PAK_PAGE_NAME;
    memset(s->name, ' ', PAK_NAME_CHARS);
    s->name[PAK_NAME_CHARS] = '\0';
    name_entry_reset();
    name_entry_tick(0);
    keys_applied(&h);

    Test_Check(offer_text(typed) == (int)strlen(typed), "the typed keys are taken");
    keys_applied(&h);
    Test_Check(strlen(s->name) == PAK_NAME_CHARS && s->cursor == PAK_NAME_CHARS - 1,
               "a name holds eight characters and the cursor stops on the last");
    Test_Check(name_entry_offer(UI_NAME_KEY_BACKSPACE, 0), "backspace is taken");
    keys_applied(&h);
    Test_Check(s->cursor == PAK_NAME_CHARS - 1 && s->name[s->cursor] == ' ' &&
                   s->name[s->cursor - 1] != ' ',
               "backspace takes the last letter alone");
    for (int i = 0; i < 12; ++i)
        Test_Check(name_entry_offer(UI_NAME_KEY_BACKSPACE, 0), "backspace is taken");
    keys_applied(&h);
    Test_Check(s->cursor == 0 && s->name[0] == ' ', "the cursor stops at the first character");

    memset(s->name, ' ', PAK_NAME_CHARS);
    hash_int(&h, Pak_Act(PAK_ID_NAME_KEY + PAK_NAME_KEYS - 1, 0));
    Test_Check(s->name[0] == '9' && s->cursor == 1, "the last key types a nine and goes on");
    hash_int(&h, Pak_Act(PAK_ID_NAME_ERASE, 0));
    Test_Check(s->name[0] == ' ' && s->cursor == 0, "backspace takes it back");
    for (int i = 0; i < PAK_NAME_CHARS; ++i)
        hash_int(&h, Pak_Act(PAK_ID_NAME_SPACE, 0));
    Test_Check(s->cursor == PAK_NAME_CHARS - 1, "spaces stop at the last place");
    hash_pak(&h);

    Test_Check(name_entry_offer(NAME_KEY_CONFIRM, 0), "enter is taken");
    keys_applied(&h);
    Test_Check(s->page == PAK_PAGE_RESULT, "a blank name is refused with a result page");
    hash_int(&h, Pak_Act(PAK_ID_OK, 0));
    Test_Check(s->page == PAK_PAGE_NAME, "OK returns to the name");
    hash_int(&h, Pak_Act(PAK_ID_NAME_ERASE, 0));
    keys_applied(&h);
    Test_Check(name_entry_offer(UI_NAME_KEY_CANCEL, 0), "escape is taken");
    keys_applied(&h);
    Test_Check(s->page != PAK_PAGE_NAME, "escape leaves the name entry");
    keys_applied(&h);
    Test_Check(!name_entry_offer(NAME_KEY_CHAR, 'a'), "a page left takes no key");

    UI_ScreenReset();
    UI_SceneClearAll();
    det_add(det, h);
    det_add(det, s_actions);
}

static void marks_run(Det *det, const void *arg) {
    (void)arg;
    Hash marks = hash_start();
    int found = 0;
    for (const PromptMarkSet *set = prompt_mark_sets; set->cart; ++set) {
        hash_str(&marks, set->cart);
        for (int language = 0; language < 4; ++language) {
            for (int id = 0; id < 1000; ++id) {
                PromptMark mark;
                DET_POISON(mark);
                if (!prompt_mark_find(prompt_mark_sets, set->cart, language, id, &mark))
                    continue;
                ++found;
                hash_int(&marks, mark.language);
                hash_int(&marks, mark.string);
                hash_int(&marks, mark.glyph);
                hash_int(&marks, mark.from);
                hash_int(&marks, mark.to);
                hash_int(&marks, mark.word_from);
                hash_int(&marks, mark.word_to);
                hash_str(&marks, mark.key_word);
            }
        }
    }
    Test_Check(found > 20 && !prompt_mark_find(prompt_mark_sets, "no cart", 0, 28, nullptr),
               "only known marks");
    det_add(det, marks);

    ui_test_pack_load();
    Hash glyphs = hash_start();
    for (int family = 0; family < INPUT_FAMILY_COUNT; ++family) {
        for (int glyph = 0; glyph < PROMPT_COUNT; ++glyph) {
            MwuiNode node;
            DET_POISON(node);
            char key[STEEL_CAP_KEY_MAX];
            DET_POISON(key);
            const int status =
                button_icon_node((InputFamily)family, (PromptGlyph)glyph, &node, key);
            hash_int(&glyphs, status);
            if (status == 0)
                hash_tree(&glyphs, &node);
            hash_str(&glyphs, button_icon_label((InputFamily)family, (PromptGlyph)glyph));
            int w = 0, h = 0;
            button_icon_size((InputFamily)family, (PromptGlyph)glyph, 3, &w, &h);
            hash_int(&glyphs, w);
            hash_int(&glyphs, h);
        }
    }
    det_add(det, glyphs);
}

static const uint32_t k_seeds[] = {11u, 12u};
static const int k_scancodes[] = {SDL_SCANCODE_G, SDL_SCANCODE_H};

static const DetCase k_options_cases[] = {{options_run, &k_seeds[0]}, {options_run, &k_seeds[1]}};
static const DetCase k_binding_cases[] = {{binding_run, &k_scancodes[0]},
                                          {binding_run, &k_scancodes[1]}};
static const DetCase k_names_cases[] = {
    {queue_run, &k_seeds[0]},     {queue_run, &k_seeds[1]}, {pak_name_run, "abcdefghij"},
    {pak_name_run, "zyxwvutsrq"}, {marks_run, nullptr},
};

/** The two inputs of a scenario give digests that differ. */
static void check_two(const Det *runs) {
    const uint64_t seen[2] = {runs[0].value[0], runs[1].value[0]};
    det_check_distinct(seen, 2, "distinct inputs give distinct digests");
}

static void check_names(const Det *runs) {
    check_two(&runs[0]);
    check_two(&runs[2]);
}

int main(int argc, char **argv) {
    static const DetPart parts[] = {
        {"options", k_options_cases, 2, check_two},
        {"binding", k_binding_cases, 2, check_two},
        {"names", k_names_cases, sizeof k_names_cases / sizeof k_names_cases[0], check_names},
    };
    return det_main(argc, argv, parts, sizeof parts / sizeof parts[0]);
}

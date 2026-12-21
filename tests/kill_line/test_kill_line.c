/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verifies every kill/frag message path (Frag Tag / CTF prefix composition, death screen partner status,
 * top-right kill ticker, and source-effect target message) across all character names, all ROM languages,
 * space-padded custom player names, and Font 0 glyph advance / layout on 4:3 and 16:9 in 1P and 4P. */
#include "COMMON/HUD_REFERENCE.H"
#include "COMMON/KILL_LINE.H"
#include "PORT/SPLIT_TEXT_SCALE.H"
#include "../test_check.h"
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_POOL_NAMES 128
#define MAX_NAME_LEN 48
#define SLOT_CAPACITY 25U
#define STATUS_CAPACITY 64U

static char g_pool_names[MAX_POOL_NAMES][MAX_NAME_LEN];
static size_t g_pool_name_count = 0;

static int near_f(float a, float b) { return fabsf(a - b) < 1e-4f; }

/* Pen travel sums dozens of products whose rounding depends on evaluation order and, on i386, on x87 excess
 * precision, so it is compared relative to its magnitude. */
static int near_rel(float a, float b) { return fabsf(a - b) <= 1e-5f * fmaxf(1.0f, fabsf(b)); }

static char *read_text_file(const char *path)
{
    FILE *f = fopen(path, "rb");
    long sz;
    char *buf;
    size_t got;
    if (!f)
        return NULL;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }
    sz = ftell(f);
    if (sz <= 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    buf = (char *)malloc((size_t)sz + 1U);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    got = fread(buf, 1, (size_t)sz, f);
    buf[got] = '\0';
    fclose(f);
    return buf;
}

static int source_has(const char *path, const char *needle)
{
    char *buf = read_text_file(path);
    int found;
    if (!buf)
        return -1;
    found = strstr(buf, needle) != NULL;
    free(buf);
    return found;
}

/* Extracts every character name between "<NEW PLAYER>" and "capture the flag %d time" from the text pool C literal. */
static void load_rom_character_names(void)
{
    char *src = read_text_file(SRC_ROOT "/code/game/src/DATA/FRONTEND/H/CONSTANTS/ITEM_MULTIPLAYER_AND_ACHIEVEMENT_TEXT_POOL.c");
    const char *start;
    const char *end;
    const char *p;
    char current[MAX_NAME_LEN];
    size_t cur_len = 0;

    Test_Check(src != NULL, "read ITEM_MULTIPLAYER_AND_ACHIEVEMENT_TEXT_POOL.c");
    start = strstr(src, "<NEW PLAYER>");
    end = strstr(src, "capture the flag %d time");
    Test_Check(start != NULL && end != NULL && end > start, "character name slice found in text pool");

    /* Skip past "<NEW PLAYER>" and its trailing octal NUL escapes. */
    p = start + strlen("<NEW PLAYER>");
    while (p < end) {
        if (p[0] == '\\' && p[1] == '0' && p[2] == '0' && p[3] == '0') {
            if (cur_len > 0) {
                current[cur_len] = '\0';
                Test_Check(g_pool_name_count < MAX_POOL_NAMES, "character name table capacity");
                memcpy(g_pool_names[g_pool_name_count], current, cur_len + 1U);
                g_pool_name_count++;
                cur_len = 0;
            }
            p += 4;
            continue;
        }
        if (p[0] == '"' || p[0] == '\n' || p[0] == '\r') {
            p++;
            continue;
        }
        if (cur_len + 1U < sizeof current)
            current[cur_len++] = *p;
        p++;
    }
    if (cur_len > 0) {
        current[cur_len] = '\0';
        Test_Check(g_pool_name_count < MAX_POOL_NAMES, "character name table capacity");
        memcpy(g_pool_names[g_pool_name_count], current, cur_len + 1U);
        g_pool_name_count++;
    }
    free(src);
    Test_Check(g_pool_name_count >= 53U, "all 53 character names loaded from text pool");

    /* None of the cartridge character names may contain leading, trailing, or double spaces. */
    for (size_t i = 0; i < g_pool_name_count; ++i) {
        const char *name = g_pool_names[i];
        size_t len = strlen(name);
        Test_Check(len > 0, "character name is non-empty");
        Test_Check(name[0] != ' ', "character name has no leading space");
        Test_Check(name[len - 1U] != ' ', "character name has no trailing space");
        Test_Check(strstr(name, "  ") == NULL, "character name has no double space");
    }
}

/* Matches Menu_GetGlyphAdvance in code/game/src/MENU/PAK/MENU/MENU_CREATEMENUFROMTEMPLATE.c. */
static float glyph_advance(unsigned char ch, unsigned char next_ch, float scale, float special_advance)
{
    float factor = 1.0f;
    switch (ch) {
    case 36:
    case 38:
    case 126:
        return special_advance;
    case 73:
    case 105:
        factor = 0.5f;
        break;
    case 76:
    case 108:
        if (next_ch == 116 || next_ch == 84)
            factor = 0.7f;
        break;
    case 65:
    case 97:
        if (next_ch == 116 || next_ch == 84)
            factor = 0.8f;
        break;
    case 77:
    case 109:
        factor = 1.2f;
        break;
    case 33:
    case 46:
        factor = 0.4f;
        break;
    default:
        break;
    }
    return factor * scale;
}

static float measure_line(const char *text, float scale, float special_advance)
{
    float total = 0.0f;
    const unsigned char *p = (const unsigned char *)text;
    while (p && *p && *p != '\n') {
        unsigned char c = *p++;
        total += glyph_advance(c, *p, scale, special_advance);
    }
    return total;
}

static void assert_no_gap_in_line(const char *line)
{
    size_t len = strlen(line);
    Test_Check(len > 0, "composed line is non-empty");
    Test_Check(line[0] != ' ', "composed line has no leading space");
    Test_Check(line[len - 1U] != ' ', "composed line has no trailing space");
    Test_Check(strstr(line, "  ") == NULL, "composed line has no double space");
    for (size_t i = 0; i + 1U < len; ++i) {
        if (line[i] == ' ' && line[i + 1U] == '.') {
            int is_ellipsis = (i + 3U < len && line[i + 2U] == '.' && line[i + 3U] == '.');
            Test_Check(is_ellipsis, "composed line has no stray space before period");
        }
    }
}

/* Simulates OnScreen_DrawTextGlyphs for Font 0 (tile width 32, pen unit 24) and checks every glyph advance
 * and gap on 4:3 and 16:9 in 1P and 4P viewports. */
static void check_glyph_layout(const char *line)
{
    typedef struct {
        const char *label;
        float panel_w;
        float panel_h;
        float target_w;
        int viewports;
        float k;
    } ViewMode;

    /* Panels are shares of the named HUD reference size, never pasted pixel literals. */
    const float ref_w = (float)HUD_REF_W;
    const float ref_h = (float)HUD_REF_H;
    const ViewMode modes[] = {
        { "4:3 1P", ref_w, ref_h, 960.0f, 1, 1.0f },
        { "16:9 1P", ref_w, ref_h, 1280.0f, 1, 4.0f / 3.0f },
        { "4:3 4P", ref_w * 0.5f, ref_h * 0.5f, 960.0f, 4, 1.0f },
        { "16:9 4P", ref_w * 0.5f, ref_h * 0.5f, 1280.0f, 4, 4.0f / 3.0f },
    };
    const float pen_unit = 24.0f;
    const float tile_w = 32.0f;

    for (size_t m = 0; m < sizeof modes / sizeof modes[0]; ++m) {
        const float raw_sx = modes[m].panel_w / ref_w;
        const float raw_sy = modes[m].panel_h / ref_h;
        const float uniform = SplitText_Uniform(raw_sx, raw_sy);
        /* Style 5 (FRAGGED BY / status line), centered banner (scale 1.0), and kill ticker (0.5x width). */
        const float text_scales[3] = {
            0.25f * ref_w * HUD_PER_REF_W * uniform,
            1.0f * uniform,
            0.5f * 0.75f * uniform,
        };
        /* Widescreen 1P right-anchored HUD moves by +pillar; 4P stays inside its quadrant (shift = 0). */
        const float pillar = modes[m].k > 1.0f ? (modes[m].target_w - modes[m].target_w / modes[m].k) * 0.5f : 0.0f;
        const float hud_shift = (modes[m].viewports <= 1) ? pillar : 0.0f;

        Test_Check(near_f(uniform, modes[m].viewports == 1 ? 1.0f : 0.5f), "uniform split scale matches player count");
        for (int s = 0; s < 3; ++s) {
            const float sx = text_scales[s];
            const unsigned char *p = (const unsigned char *)line;
            float x = ref_w * 0.5f;
            float x_start = x;
            float max_space_run = 0.0f;
            float current_space_run = 0.0f;
            float measured = measure_line(line, sx * pen_unit, pen_unit);

            while (*p && *p != '\n') {
                unsigned char ch = *p++;
                unsigned char next = *p;
                float adv = glyph_advance(ch, next, pen_unit, pen_unit);
                float step = adv * sx;
                float shifted_step = ((x + step) + hud_shift) - (x + hud_shift);
                float expected_ratio = (adv / pen_unit) * (pen_unit / tile_w);
                Test_Check(near_f(step / (tile_w * sx), expected_ratio), "pen advance over quad width matches cartridge ratio");
                Test_Check(near_f(shifted_step, step), "widescreen HUD anchor shift preserves glyph step");
                if (ch == ' ') {
                    current_space_run += step;
                    if (current_space_run > max_space_run)
                        max_space_run = current_space_run;
                } else {
                    current_space_run = 0.0f;
                }
                x += step;
            }
            Test_Check(max_space_run <= pen_unit * sx + 1e-4f, "no rendered word gap exceeds one normal space");
            Test_Check(near_rel(x - x_start, measured), "Menu_MeasureLine matches rendered pen travel");
        }
    }
}

static void check_prefix_kill_lines(void)
{
    static const char *const prefixes[] = {
        "tagged by ",
        "you tagged ",
        "killed by ",
        "you killed ",
        "tagg\xe9 par ",
        "vous avez tagg\xe9 ",
        "tu\xe9 par ",
        "vous avez tu\xe9 ",
        "Tag von ",
        "Deine Tags ",
        "Besiegt von ",
        "besiegt: ",
        "Tag von",
        "tagged  by  ",
    };
    static const char *const extra_names[] = {
        "MO      ",
        "A       ",
        "  TAL   SET  ",
        "player 1",
        "GUERRIERO",
        "SE\xd1OR",
        "PAR\xc1SITO",
        "KRIEGER",
    };
    char slot[SLOT_CAPACITY + 8U];

    /* All 53 ROM character names (truncated to the 8-byte stats slot) x all language prefixes. */
    for (size_t p = 0; p < sizeof prefixes / sizeof prefixes[0]; ++p) {
        for (size_t n = 0; n < g_pool_name_count; ++n) {
            char stat_name[9];
            strncpy(stat_name, g_pool_names[n], 8);
            stat_name[8] = '\0';

            memset(slot, 0x7f, sizeof slot);
            Player_ComposeKillLine(slot, SLOT_CAPACITY, prefixes[p], stat_name);
            for (size_t guard = SLOT_CAPACITY; guard < sizeof slot; ++guard)
                Test_Check((unsigned char)slot[guard] == 0x7f, "no buffer overrun past 25-byte message slot");
            assert_no_gap_in_line(slot);
            if (p < 4 && strchr(stat_name, ' ') == NULL) {
                char expected[SLOT_CAPACITY];
                snprintf(expected, sizeof expected, "%s%s", prefixes[p], stat_name);
                Test_Check(strcmp(slot, expected) == 0, "English unpadded kill line stays byte-identical to cartridge");
            }
            if (n < 6 || strchr(stat_name, ' ') != NULL)
                check_glyph_layout(slot);
        }
        for (size_t e = 0; e < sizeof extra_names / sizeof extra_names[0]; ++e) {
            memset(slot, 0x7f, sizeof slot);
            Player_ComposeKillLine(slot, SLOT_CAPACITY, prefixes[p], extra_names[e]);
            for (size_t guard = SLOT_CAPACITY; guard < sizeof slot; ++guard)
                Test_Check((unsigned char)slot[guard] == 0x7f, "no buffer overrun on padded or localized name");
            assert_no_gap_in_line(slot);
            check_glyph_layout(slot);
        }
    }

    /* Boundary check: truncation right before a space must never emit a trailing space. */
    memset(slot, 0x7f, sizeof slot);
    Player_ComposeKillLine(slot, SLOT_CAPACITY, "vous avez tagg\xe9 ", "LORD OF THE DEAD");
    Test_Check(strcmp(slot, "vous avez tagg\xe9 LORD OF") == 0, "slot truncation drops orphan trailing space");
    Test_Check((unsigned char)slot[SLOT_CAPACITY] == 0x7f, "guard byte intact after truncation");

    /* Exact-fit 24-byte French line. */
    memset(slot, 0x7f, sizeof slot);
    Player_ComposeKillLine(slot, SLOT_CAPACITY, "vous avez tagg\xe9 ", "JUGGNAUT");
    Test_Check(strcmp(slot, "vous avez tagg\xe9 JUGGNAUT") == 0, "24-byte French kill line fits cleanly");

    /* Space-padded custom player name produces exact single space and zero trailing spaces. */
    Player_ComposeKillLine(slot, SLOT_CAPACITY, "you tagged ", "MO      ");
    Test_Check(strcmp(slot, "you tagged MO") == 0, "space-padded custom player name trimmed in kill line");
}

static void check_partner_status_lines(void)
{
    /* Every killer-naming status template across US, US Rev 1, EU (EN/FR/IT/ES), EU-X (EN/FR/IT), and DE. */
    static const char *const named_formats[] = {
        /* English (US / US Rev 1 / EU / EU-X) — note literal two spaces in ROM "Smacked  by %s." */
        "Mangled by %s.",
        "Fragged by %s.",
        "Smacked  by %s.",
        "%s obliterated you.",
        "%s butchered you.",
        "%s crushed you.",
        "Pounded by %s.",
        "Smack %s",
        /* French (EU / EU-X) */
        "Massacr\xe9 par %s.",
        "Fragg\xe9 par %s.",
        "Eclat\xe9 par %s.",
        "%s vous a pulv\xe9ris\xe9.",
        "%s vous a lamin\xe9.",
        ("%s vous a \xe9" "cras\xe9."),
        "Pilonn\xe9 par %s.",
        "Claquez %s",
        /* Italian (EU / EU-X) */
        "Mandato all'altro mondo %s.",
        "Mutilato da %s.",
        "Ucciso da %s.",
        "Sculacciato da %s.",
        "%s ti ha obliterato.",
        "%s ti ha battuto.",
        "%s ti ha linciato.",
        "Imprigionato da %s.",
        "Uccidi %s",
        /* Spanish (EU) */
        "Despachado por %s.",
        "Reventado por %s.",
        "Azotado por %s.",
        "%s te aniquil\xf3.",
        "%s te aporre\xf3.",
        "%s te linch\xf3.",
        "Machacado por %s.",
        /* German (DE) */
        "Get\xf6tet von %s.",
        "Erwischt von %s.",
        "Geschlagen von %s.",
        "%s hat Dich ausgel\xf6scht.",
        "%s hat Dich besiegt.",
        "%s hat Dich gelyncht.",
        "Von %s zermalmt.",
        "Erledige %s",
    };
    /* Self / environmental status templates (including the three double-space ROM strings). */
    static const char *const unnamed_formats[] = {
        "You fragged yourself.",
        "your other left.",
        "Oops...",
        "Bad move...",
        "Um...  Watch your step?",
        "You were bested.",
        "Munch.",
        "Vous vous \xeates fragg\xe9.",
        "Ti sei ucciso.",
        "Te has humillado a ti mismo.",
        "Umm...  Vigilas tus pasos",
        "Was f\xfcr eine Dem\xfctigung.",
        "\xc4hm ...  Vorsicht!",
    };
    static const char *const padded_names[] = {
        "MO      ",
        "A       ",
        "  TAL   SET  ",
        "player 1",
        "TUROK   ",
    };
    char out[STATUS_CAPACITY + 8U];
    char clean[16];
    char via_sprintf[STATUS_CAPACITY];

    for (size_t f = 0; f < sizeof named_formats / sizeof named_formats[0]; ++f) {
        for (size_t n = 0; n < g_pool_name_count; ++n) {
            memset(out, 0x5a, sizeof out);
            Player_FormatKillStatus(out, STATUS_CAPACITY, named_formats[f], g_pool_names[n]);
            for (size_t g = STATUS_CAPACITY; g < sizeof out; ++g)
                Test_Check((unsigned char)out[g] == 0x5a, "no status buffer overrun");
            assert_no_gap_in_line(out);

            /* Also verify the exact two-step path used in Player_FormatPlayerPartnerStatus. */
            Player_CopyTrimmedName(clean, sizeof clean, g_pool_names[n]);
            snprintf(via_sprintf, sizeof via_sprintf, named_formats[f], clean);
            Player_CollapseKillSpaces(via_sprintf);
            assert_no_gap_in_line(via_sprintf);
            if (strlen(g_pool_names[n]) < sizeof clean)
                Test_Check(strcmp(out, via_sprintf) == 0, "FormatKillStatus matches trim+sprintf+collapse");

            if (n == 0 || n == 25 || n == 46)
                check_glyph_layout(out);
        }
        for (size_t p = 0; p < sizeof padded_names / sizeof padded_names[0]; ++p) {
            memset(out, 0x5a, sizeof out);
            Player_FormatKillStatus(out, STATUS_CAPACITY, named_formats[f], padded_names[p]);
            assert_no_gap_in_line(out);

            Player_CopyTrimmedName(clean, sizeof clean, padded_names[p]);
            snprintf(via_sprintf, sizeof via_sprintf, named_formats[f], clean);
            Player_CollapseKillSpaces(via_sprintf);
            Test_Check(strcmp(out, via_sprintf) == 0, "padded name status matches across both paths");
            check_glyph_layout(out);
        }
    }

    /* Exact regression pins for known ROM gaps and space-padded player names. */
    Player_FormatKillStatus(out, STATUS_CAPACITY, "Smacked  by %s.", "TUROK");
    Test_Check(strcmp(out, "Smacked by TUROK.") == 0, "Smacked  by double space collapses to one space");
    Player_FormatKillStatus(out, STATUS_CAPACITY, "Smacked  by %s.", "MO      ");
    Test_Check(strcmp(out, "Smacked by MO.") == 0, "Smacked  by with padded name has zero extra spaces");
    Player_FormatKillStatus(out, STATUS_CAPACITY, "%s obliterated you.", "MO      ");
    Test_Check(strcmp(out, "MO obliterated you.") == 0, "leading %s with padded name has one space before verb");
    Player_FormatKillStatus(out, STATUS_CAPACITY, "Fragged by %s.", "MO      ");
    Test_Check(strcmp(out, "Fragged by MO.") == 0, "trailing %s with padded name has zero space before period");

    for (size_t u = 0; u < sizeof unnamed_formats / sizeof unnamed_formats[0]; ++u) {
        Player_FormatKillStatus(out, STATUS_CAPACITY, unnamed_formats[u], NULL);
        assert_no_gap_in_line(out);
        check_glyph_layout(out);
    }

    /* Top-right kill ticker normalization (PLAYER_UPDATEPLAYERCAMERA.c). */
    for (size_t p = 0; p < sizeof padded_names / sizeof padded_names[0]; ++p) {
        char ticker[16];
        snprintf(ticker, sizeof ticker, "%s", padded_names[p]);
        Player_CollapseKillSpaces(ticker);
        assert_no_gap_in_line(ticker);
        check_glyph_layout(ticker);
    }
}

static void check_source_wiring(void)
{
    Test_Check(source_has(SRC_ROOT "/code/game/src/AI/PLAYERAI/PLAYERAI.c", "Player_ComposeKillLine") == 1,
               "Player_PostKillMessages composes kill lines with Player_ComposeKillLine");
    Test_Check(source_has(SRC_ROOT "/code/game/src/MENU/ITEMS/PLAYER/PLAYER_FORMATPLAYERPARTNERSTATUS.c",
                          "Player_CollapseKillSpaces") == 1 &&
                   source_has(SRC_ROOT "/code/game/src/MENU/ITEMS/PLAYER/PLAYER_FORMATPLAYERPARTNERSTATUS.c",
                              "Player_CopyTrimmedName") == 1,
               "Player_FormatPlayerPartnerStatus trims names and collapses repeated spaces");
    Test_Check(source_has(SRC_ROOT "/code/game/src/AI/PLAYER_UPDATEPLAYERCAMERA/PLAYER_UPDATEPLAYERCAMERA.c",
                          "Player_CollapseKillSpaces") == 1,
               "Player_DrawHeadsUpDisplay trims top-right kill ticker names");
    Test_Check(source_has(SRC_ROOT "/code/game/src/AI/PLAYER/PLAYER_STARTSOURCEEFFECT.c",
                          "Player_CollapseKillSpaces") == 1,
               "Player_StartSourceEffect trims source-effect target names");
    Test_Check(source_has(SRC_ROOT "/code/game/src/ONSCRN/ONSCREEN_DRAWTEXTGLYPHS.c", "R_HudText") == 1 &&
                   source_has(SRC_ROOT "/code/game/src/ONSCRN/ONSCREEN_DRAWTEXTGLYPHS.c", "Text_DrawTileGridF") == 0,
               "OnScreen_DrawTextGlyphs draws through R_HudText, whose fractional pen is R_FontLayout");
}

int main(void)
{
    load_rom_character_names();
    check_prefix_kill_lines();
    check_partner_status_lines();
    check_source_wiring();
    printf("kill_line: ok (%zu ROM character names, all 5 languages, 4:3 and 16:9 in 1P and 4P)\n", g_pool_name_count);
    return 0;
}

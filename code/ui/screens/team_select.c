/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The TEAMS page: one row for each fighter of the next match, with the look and the number of its team.
 *
 * The archive has no picture in the colour of a team, so they are painted here. The registry of the screens is locked while a
 * page builds, so the game side holds the pictures of a page before it opens or refreshes it.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "team_select.h"

#include "match_ids.h"
#include "motech/status.h"
#include "ui/portrait_key.h"
#include "ui/prompt_line.h"
#include "ui/screens/console_page.h"
#include "ui/screens/rom_text.h"
#include "ui/ui_screen.h"

/**
 * Writes words into a buffer that has room for all of them. Words that do not fit are a defect of this file and stop the game.
 * @param out Receives the words.
 * @param capacity The bytes of the buffer.
 * @param format printf style text.
 */
__attribute__((format(printf, 3, 4))) static void put_words(char *out, size_t capacity, const char *format, ...) {
    va_list args;
    va_start(args, format);
    const int length = vsnprintf(out, capacity, format, args);
    va_end(args);
    if (length < 0 || (size_t)length >= capacity) {
        (void)fprintf(stderr, "teams: %d bytes of words do not fit %zu\n", length, capacity);
        abort();
    }
}

/* ---- the look of a team ------------------------------------------------------------------------------------------- */

enum { TEAM_FIRST = 12, TEAM_RINGS = 6, TEAM_SLOTS = 48, TEAM_PATTERNS = 4 };

/** The colours of the first teams, 0xRRGGBB. */
static const uint32_t k_team_first[TEAM_FIRST] = {0xEB3C1E, 0x3C82FF, 0xD2FF5A, 0xFFA5D2, 0xA55AA5, 0x5AD24B,
                                                  0x969696, 0x96FFFF, 0x5A875A, 0xFFD2B4, 0xC396FF, 0xF000E1};

/** Six rings of hues, 0xRRGGBB, each of one lightness, so two teams of near hue still differ in lightness. */
static const uint32_t k_team_ring[TEAM_RINGS][TEAM_SLOTS] = {
    {0xFF9BBA, 0xFF9DB0, 0xFE9FA6, 0xFFA09C, 0xFFA192, 0xFEA387, 0xFFA47A, 0xFEA56D, 0xFFA659, 0xFEA83D, 0xFCAB05, 0xF1B205,
     0xE6B70B, 0xDBBD08, 0xCFC20C, 0xC0C80C, 0xAFCE0C, 0x9CD336, 0x86D74F, 0x6CDB65, 0x4BDE79, 0x07E18C, 0x02DFA2, 0x04DDB3,
     0x0CDBC1, 0x0FDACD, 0x06D8D9, 0x02D7E4, 0x04D5EE, 0x0ED3F9, 0x42CFFE, 0x61CBFF, 0x76C7FF, 0x85C4FF, 0x91C1FF, 0x9BBEFF,
     0xA4BBFF, 0xAEB8FE, 0xB6B4FE, 0xC0B1FF, 0xC9ACFF, 0xD4A7FF, 0xE19FFF, 0xF294FF, 0xFF8DF6, 0xFF92E3, 0xFF96D3, 0xFF99C6},
    {0xDA4881, 0xDD4771, 0xE04761, 0xE1494F, 0xE14C3A, 0xDF501F, 0xD85A04, 0xCD6501, 0xC36D05, 0xBB7302, 0xB37903, 0xAB7D07,
     0xA48203, 0x9C8600, 0x928A07, 0x888E07, 0x7C9205, 0x6B9704, 0x519C03, 0x2BA027, 0x03A14A, 0x029F62, 0x029E72, 0x0A9D7F,
     0x039C89, 0x009B92, 0x0C9999, 0x0B98A1, 0x0897A9, 0x0796B2, 0x0994BA, 0x0792C5, 0x008FD2, 0x048BE2, 0x2085F3, 0x457FF5,
     0x5C79F6, 0x6E74F4, 0x7E6FF0, 0x8C69EB, 0x9964E4, 0xA560DC, 0xAF5BD2, 0xB957C7, 0xC253BB, 0xC94FAE, 0xD04CA0, 0xD54991},
    {0xFF76A6, 0xFE7998, 0xFF7C8A, 0xFF7E7C, 0xFF806D, 0xFF815C, 0xFF8346, 0xFF8523, 0xF78C08, 0xED9405, 0xE39A01, 0xD9A002,
     0xCFA508, 0xC5AA05, 0xBAAF06, 0xADB402, 0x9EB909, 0x89BF13, 0x73C439, 0x58C751, 0x30CA66, 0x05CA7E, 0x0DC992, 0x07C7A1,
     0x02C6AE, 0x09C4B9, 0x03C3C3, 0x12C1CD, 0x00C0D7, 0x05BEE1, 0x02BCED, 0x0EB9F9, 0x3CB5FE, 0x5AB1FE, 0x6DADFF, 0x7DAAFE,
     0x8AA6FE, 0x97A2FE, 0xA29DFE, 0xAE98FE, 0xBB91FF, 0xC889FF, 0xD681FB, 0xE17DEF, 0xEA79E2, 0xF376D4, 0xFA73C6, 0xFF72B6},
    {0xFFC5D5, 0xFEC7D0, 0xFFC7CA, 0xFEC8C5, 0xFEC9C0, 0xFECABA, 0xFFCAB3, 0xFFCBAC, 0xFFCCA4, 0xFFCD99, 0xFECE8C, 0xFED077,
     0xFFD24C, 0xF8D70E, 0xEBDD06, 0xDAE326, 0xC8E940, 0xB5EE56, 0x9FF26B, 0x87F67F, 0x6AF992, 0x46FCA5, 0x0CFDB9, 0x14FACC,
     0x13F9DB, 0x11F7E9, 0x02F6F6, 0x3FF2FF, 0x78EBFF, 0x90E7FF, 0x9FE3FE, 0xA9E0FE, 0xB2DEFE, 0xB9DCFE, 0xBEDAFE, 0xC3D8FF,
     0xC8D6FF, 0xCED5FE, 0xD3D3FE, 0xD8D0FF, 0xDECEFE, 0xE5CBFE, 0xEDC7FE, 0xF7C2FF, 0xFEBFF8, 0xFEC2EC, 0xFFC3E4, 0xFEC5DC},
    {0xEF5C93, 0xF35B83, 0xF55C72, 0xF65D60, 0xF6604D, 0xF56436, 0xF26914, 0xE77307, 0xDD7C07, 0xD38308, 0xCA8907, 0xC28E00,
     0xB99305, 0xB09802, 0xA69C01, 0x9AA105, 0x8CA507, 0x79AB02, 0x60B01D, 0x42B43D, 0x07B655, 0x03B570, 0x07B382, 0x09B290,
     0x0BB09B, 0x04AFA5, 0x00AEAE, 0x0EACB7, 0x0DABC0, 0x0EA9C9, 0x06A8D3, 0x0AA5DF, 0x0AA2ED, 0x0D9EFF, 0x4699FE, 0x5E94FF,
     0x718FFF, 0x818AFF, 0x9084FF, 0x9E7DFE, 0xAC77F9, 0xB873F0, 0xC36EE6, 0xCD6ADB, 0xD666CE, 0xDE62C1, 0xE560B2, 0xEB5DA3},
    {0xCE3C77, 0xD13B67, 0xD33B57, 0xD43D44, 0xD4402F, 0xD3440D, 0xC85303, 0xBD5D04, 0xB56504, 0xAD6A03, 0xA56F05, 0x9E7402,
     0x977806, 0x907B03, 0x877F00, 0x7E8300, 0x728703, 0x628B00, 0x4A9002, 0x1A9517, 0x049544, 0x00935A, 0x059269, 0x059175,
     0x01907E, 0x0C8F86, 0x0B8D8E, 0x0A8C95, 0x078B9C, 0x058AA4, 0x0489AD, 0x0087B7, 0x0084C2, 0x0680D1, 0x0C79E7, 0x3A74E9,
     0x526EE9, 0x6569E8, 0x7564E4, 0x825EDF, 0x8F59D8, 0x9A55D0, 0xA450C6, 0xAE4CBC, 0xB648B0, 0xBD44A3, 0xC44095, 0xC93E86}
};

/** The hue of team 12, and the golden angle, both as parts of a turn of 2 to the 32. */
static constexpr uint32_t k_team_offset = 0x36000000u, k_team_step = 0x9E3779B9u;

TeamLook Team_Look(uint32_t team) {
    TeamLook look = {.outline = {12, 10, 10}, .pattern = (uint8_t)(team / TEAM_FIRST % TEAM_PATTERNS)};
    uint32_t from, to, part = 0;
    if (team < TEAM_FIRST) {
        from = to = k_team_first[team];
    } else {
        const uint32_t k = team - TEAM_FIRST;
        const uint64_t at = (uint64_t)(k_team_offset + k * k_team_step) * TEAM_SLOTS;
        const uint32_t slot = (uint32_t)(at >> 32u);
        const uint32_t *ring = k_team_ring[k % TEAM_RINGS];
        from = ring[slot];
        to = ring[(slot + 1u) % TEAM_SLOTS];
        part = (uint32_t)(at >> 16u) & 0xFFFFu;
    }
    for (uint32_t c = 0; c < 3; c++) {
        const uint32_t shift = 16u - 8u * c;
        const uint32_t a = from >> shift & 0xFFu, b = to >> shift & 0xFFu;
        look.fill[c] = (uint8_t)((a * (65536u - part) + b * part + 32768u) >> 16u);
    }
    return look;
}

/* ---- the pictures ------------------------------------------------------------------------------------------------- */

/** A picture of a team, at two texels a pixel of 1080: its swatch in the dark edge, then a strip of the plain colour, which
 * starts past two dark columns so neither runs into the other. */
enum { ART_SIDE = 120, ART_EDGE = 6, ART_PLAIN = ART_SIDE + 2, ART_W = 128, ART_BYTES = ART_W * ART_SIDE * 4, ART_KEY = 24 };
/** The pattern: the step and the width of a stripe, the side of a check, and the step and the radius of a dot. */
enum { STRIPE_STEP = 24, STRIPE_W = 8, CHECK_SIDE = 27, DOT_STEP = 27, DOT_R = 7 };
/** The first teams stay, since the match options name them again when a page over them closes. Of the others one page names at
 * most eight, and the page before it is still drawn while it changes, so with one place more one is always free. */
enum { ART_FIXED = TEAM_SELECT_OPTION_SWATCHES, ART_KEPT = ART_FIXED + 2 * TEAM_SELECT_ROWS + 1 };

/** One painted team. */
typedef struct TeamArt {
    bool painted;
    uint32_t team;
    uint32_t page; /* the last page that named it */
    uint8_t pixels[ART_BYTES];
} TeamArt;

static TeamArt s_art[ART_KEPT];
static uint32_t s_page = 1; /* the number of the page whose pictures are held */

/** Tells whether a texel of a swatch lies in the dark part of its pattern. x and y count from the corner of the fill. */
static bool pattern_dark(int pattern, int x, int y) {
    const int dx = x % DOT_STEP - DOT_STEP / 2, dy = y % DOT_STEP - DOT_STEP / 2;
    switch (pattern) {
    case 1:
        return (x + y) % STRIPE_STEP < STRIPE_W;
    case 2:
        return (x / CHECK_SIDE + y / CHECK_SIDE) % 2 == 1;
    case 3:
        return dx * dx + dy * dy <= DOT_R * DOT_R;
    default:
        return false;
    }
}

/** Paints the picture of a team. */
static void paint(uint8_t pixels[ART_BYTES], uint32_t team) {
    const TeamLook look = Team_Look(team);
    uint8_t *out = pixels;
    for (int y = 0; y < ART_SIDE; y++) {
        for (int x = 0; x < ART_W; x++, out += 4) {
            const bool plain = x >= ART_PLAIN;
            const bool edge = !plain && (x < ART_EDGE || x >= ART_SIDE - ART_EDGE || y < ART_EDGE || y >= ART_SIDE - ART_EDGE);
            const bool dark = !plain && !edge && pattern_dark(look.pattern, x - ART_EDGE, y - ART_EDGE);
            for (int c = 0; c < 3; c++) {
                if (edge)
                    out[c] = look.outline[c];
                else
                    out[c] = dark ? (uint8_t)((look.fill[c] * 2 + look.outline[c] * 3) / 5) : look.fill[c];
            }
            out[3] = 255;
        }
    }
}

/** Writes the picture key of a team. */
static void art_key(uint32_t team, char out[ART_KEY]) {
    put_words(out, ART_KEY, "team/%u", team);
}

/** Finds the place for the picture of a team: the one that has it, else a free one, else the one unused for the longest. */
static TeamArt *art_place(uint32_t team) {
    if (team < ART_FIXED) {
        return &s_art[team];
    }
    TeamArt *oldest = &s_art[ART_FIXED];
    for (int i = ART_FIXED; i < ART_KEPT; i++) {
        if (s_art[i].painted && s_art[i].team == team) {
            return &s_art[i];
        }
        if (oldest->painted && (!s_art[i].painted || s_art[i].page < oldest->page)) {
            oldest = &s_art[i];
        }
    }
    return oldest;
}

/**
 * Holds the picture of a team in the assets of the menus.
 * @param team The team.
 * @return MOTECH_OK or the refusal of the assets.
 */
static int hold_art(uint32_t team) {
    char key[ART_KEY];
    TeamArt *art = art_place(team);
    if (!art->painted || art->team != team) {
        if (art->painted) {
            art_key(art->team, key);
            const int status = UI_ScreenImageRemove(key);
            if (status != MOTECH_OK && status != MOTECH_ERR_NOT_FOUND) { /* a reload of the assets drops it before */
                return status;
            }
        }
        paint(art->pixels, team);
        art->painted = true;
        art->team = team;
    }
    art->page = s_page;
    art_key(team, key);
    const int status = UI_ScreenImageAdd(key, &(const MoTechImage){ART_W, ART_SIDE, art->pixels});
    return status == MOTECH_ERR_EXISTS ? MOTECH_OK : status;
}

/** The scroll marks: gold triangles, which the archive has pointing left and right alone. */
enum { MARK_W = 48, MARK_H = 24 };
static const char *const k_mark_keys[2] = {"team/up", "team/down"};

/** Paints both scroll marks and holds them in the assets. */
static int hold_marks(void) {
    static uint8_t pixels[2][MARK_W * MARK_H * 4];
    static const uint8_t gold[3] = {0xEE, 0x9C, 0x00};
    for (int mark = 0; mark < 2; mark++) {
        uint8_t *out = pixels[mark];
        for (int y = 0; y < MARK_H; y++) {
            const int wide = mark == 0 ? y + 1 : MARK_H - y; /* half the ink of the row */
            for (int x = 0; x < MARK_W; x++, out += 4) {
                memcpy(out, gold, sizeof gold);
                out[3] = x >= MARK_W / 2 - wide && x < MARK_W / 2 + wide ? 255 : 0;
            }
        }
        const int status = UI_ScreenImageAdd(k_mark_keys[mark], &(const MoTechImage){MARK_W, MARK_H, pixels[mark]});
        if (status != MOTECH_OK && status != MOTECH_ERR_EXISTS) {
            return status;
        }
    }
    return MOTECH_OK;
}

int TeamSelect_HoldPage(const TeamSelectView *view) {
    int status = hold_marks();
    s_page++;
    for (uint32_t at = 0; at < TEAM_SELECT_ROWS && view->first + at < view->fighters && status == MOTECH_OK; at++) {
        status = hold_art(view->row[at].team);
    }
    return status;
}

int TeamSelect_HoldOptions(uint32_t teams) {
    int status = MOTECH_OK;
    s_page++;
    for (uint32_t team = 0; team < TEAM_SELECT_OPTION_SWATCHES && team < teams && status == MOTECH_OK; team++) {
        status = hold_art(team);
    }
    return status;
}

/* ---- the page ----------------------------------------------------------------------------------------------------- */

/* The page is drawn for 1920 by 1080, where a cell is 1080 / 222 pixels and the grid of 284 cells stands in the middle. */
#define PX(length) ((float)(length) * MWUI_PAGE_ROWS / 1080.0f)
#define PX_X(x) (PX((x) - 960) + MWUI_PAGE_COLUMNS / 2.0f)

/** The box of words: ten cells high around a middle, as the thin font takes everywhere. */
enum { WORDS_H = 10 };
#define WORDS_Y(middle) (PX(middle) - WORDS_H / 2.0f)

/** The rows, in pixels: the top of the first, the step between two, and the middle of a row below its top. */
enum { ROW_TOP = 128, ROW_PITCH = 92, ROW_MIDDLE = 37 };
/** The most nodes of a row, and of the page: the rows, two scroll marks and the rows behind them. */
enum { ROW_NODES = 9, PAGE_NODES = TEAM_SELECT_ROWS * ROW_NODES + 4 };

static TeamSelectView s_view;
static MwuiNode s_nodes[PAGE_NODES];
static int s_count;

static void add(MwuiNode node) {
    s_nodes[s_count++] = node;
}

static MwuiNode picture(const char *key, MwuiCells cells) {
    return (MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .cells = cells};
}

/** The swatch of a team, or its plain colour. */
static MwuiNode team_picture(const char *key, bool plain, MwuiCells cells) {
    MwuiNode node = picture(key, cells);
    node.part = plain ? (MwuiCells){ART_PLAIN + 1, 1, ART_W - ART_PLAIN - 2, ART_SIDE - 2} : (MwuiCells){0, 0, ART_SIDE, ART_SIDE};
    return node;
}

/** Words of a row, which light up with it. */
static MwuiNode row_words(int id, const char *literal, int x, int middle, float w) {
    return (MwuiNode){.kind = MWUI_LABEL, .id = id, .text_key = literal, .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_GOLD,
                      .align = MWUI_ALIGN_LEFT, .cells = {PX_X(x), WORDS_Y(middle), w, WORDS_H}};
}

/** The rows the cursor goes to from a place: the one before and the one after it, 0 at an end of the list. */
static MwuiStep steps_of(uint32_t place) {
    const int id = TEAM_SELECT_ID_ROW + (int)place;
    const int up = place > 0 ? id - 1 : 0;
    return (MwuiStep){.up = up, .down = place + 1 < s_view.fighters ? id + 1 : 0};
}

/**
 * Adds the row of one fighter: its portrait in the colour of its team, its name, and the swatch and number of the team.
 * @param at The place on the page.
 */
static void add_row(uint32_t at) {
    static char arts[TEAM_SELECT_ROWS][ART_KEY], portraits[TEAM_SELECT_ROWS][16];
    static char names[TEAM_SELECT_ROWS][24], teams[TEAM_SELECT_ROWS][24];
    static MwuiStep steps[TEAM_SELECT_ROWS];
    const TeamSelectRow *row = &s_view.row[at];
    const uint32_t place = s_view.first + at;
    const int id = TEAM_SELECT_ID_ROW + (int)place;
    const int top = ROW_TOP + ROW_PITCH * (int)at, middle = top + ROW_MIDDLE;

    art_key(row->team, arts[at]);
    UI_PortraitKey(row->portrait, portraits[at]);
    /* A key that starts with the literal mark is drawn as it is. */
    put_words(names[at], sizeof names[at], "=%s %u", row->bot ? "BOT" : "PLAYER", row->number);
    put_words(teams[at], sizeof teams[at], "=TEAM %u", row->team + 1u);
    steps[at] = steps_of(place);

    add((MwuiNode){.kind = MWUI_FILL, .cells = {PX_X(717), PX(top - 3), PX(80), PX(80)}}); /* the dark edge */
    add(team_picture(arts[at], true, (MwuiCells){PX_X(720), PX(top), PX(74), PX(74)}));
    add(picture(portraits[at], (MwuiCells){PX_X(726), PX(top + 6), PX(62), PX(62)}));
    add(row_words(id, names[at], 830, middle, 84));
    add(team_picture(arts[at], false, (MwuiCells){PX_X(1290), PX(middle - 30), PX(60), PX(60)}));
    add(row_words(id, teams[at], 1375, middle, 42));
    add((MwuiNode){.kind = MWUI_CHOICE, .id = id, .bare = 1, .say = MWUI_SAY_PRESS, .step = &steps[at],
                   .cells = {PX_X(700), PX(top - 6), PX(920), PX(ROW_PITCH - 6)}});
    if (place == s_view.cursor) {
        MwuiNode left = picture(UI_ART_ARROW_LEFT, (MwuiCells){PX_X(1256), PX(middle - 16), PX(17), PX(32)});
        left.turns_back = id;
        add(left);
        add(picture(UI_ART_ARROW_RIGHT, (MwuiCells){PX_X(1576), PX(middle - 16), PX(17), PX(32)}));
    }
}

/**
 * Adds a scroll mark and the row behind it. The row is as large as the mark, so the cursor steps on past the last fighter on
 * show and a pointer on the mark scrolls.
 * @param mark 0 for up, 1 for down.
 * @param place The fighter behind it.
 */
static void add_mark(int mark, uint32_t place) {
    static MwuiStep steps[2];
    const MwuiCells cells = {PX_X(1146), PX(mark == 0 ? 100 : 872), PX(24), PX(12)};
    steps[mark] = steps_of(place);
    add(picture(k_mark_keys[mark], cells));
    add((MwuiNode){.kind = MWUI_CHOICE, .id = TEAM_SELECT_ID_ROW + (int)place, .bare = 1, .say = MWUI_SAY_PRESS,
                   .step = &steps[mark], .cells = cells});
}

/** The words of the notice, on the page and over START GAME. */
#define NOTICE_WORDS "=ONE TEAM HOLDS EVERYONE"
#define NOTICE(middle)                                                                                                  \
    {.kind = MWUI_LABEL, .text_key = NOTICE_WORDS, .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_WHITE, .refusal = 1, \
     .align = MWUI_ALIGN_CENTRE, .cells = {PX_X(1158) - 85, WORDS_Y(middle), 170, WORDS_H}}

/** One line of the upper bay. */
#define BAY_LINE(words, y) PAGE_WORDS(words, UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, 18, y, 66, 10)

static const MwuiNode k_left[] = {
    PAGE_SETUP_LEFT("teams.strap"), PAGE_STRAP_KEYCAP,
    BAY_LINE("teams.move", 36),
    BAY_LINE("teams.sides", 45),
    BAY_LINE("=TO CHOOSE", 55),
    BAY_LINE("=A TEAM", 64),
    {.kind = MWUI_BUTTON, .id = TEAM_SELECT_ID_DEAL, .bare = 1, .strap = 1, .cells = {17, 104, 60, 14}},
};
static const MwuiNode k_console[] = {PAGE_SETUP_CONSOLE(k_left)};
static const MwuiNode k_words[] = {
    PAGE_WORDS("=TEAMS", UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_CENTRE, 62, WORDS_Y(60), 160, WORDS_H),
    /* Where Arena Select names the arena. */
    PAGE_WORDS("teams.mode", UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_LEFT, 107, 203, 160, 10),
    NOTICE(920), /* last, so a page without it takes one node less */
};
const MwuiNode TEAM_SELECT_OPTION_NOTICE = NOTICE(809);

/* The lower bay: the arena of the match, or the empty glass of a Gauntlet and of a pack arena without a plan. */
static const MwuiNode k_bay_arena[] = {PAGE_ARENA_BAY(TEAM_SELECT_ID_ARENA)};
static const MwuiNode k_bay_empty[] = {PAGE_GAUNTLET_BAY};
static const MwuiNode k_bay_glass[] = {PAGE_BAY_GLASS(18, 128, 66, 79)};

/** Picks the lower bay, the same one the match options show. */
static MwuiNode bay_page(void) {
    static MwuiNode plan[sizeof k_bay_glass / sizeof k_bay_glass[0] + 1];
    const MatchState *match = Match_StateGet();
    if (match->category == MATCH_CATEGORY_PACK && match->plan[0] != '\0') {
        memcpy(plan, k_bay_glass, sizeof k_bay_glass);
        plan[sizeof k_bay_glass / sizeof k_bay_glass[0]] =
            (MwuiNode){.kind = MWUI_IMAGE, .text_key = match->plan, .fit = MWUI_FIT_CONTAIN, .cells = {18, 128, 66, 79}};
        return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(plan)};
    }
    if (match->category == MATCH_CATEGORY_PACK || match->selection == 0) {
        return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(k_bay_empty)};
    }
    return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(k_bay_arena)};
}

/** Tells whether the page can show a view: teams are on, and the cursor is among the rows on show. */
static bool view_valid(const TeamSelectView *view) {
    return view->teams >= 2 && view->cursor < view->fighters && view->first <= view->cursor &&
           view->cursor - view->first < TEAM_SELECT_ROWS;
}

/**
 * Builds the page.
 * @param state Unused.
 * @param focus_id Receives the row under the cursor.
 * @return The root, or nullptr for a view the page cannot show.
 */
static const MwuiNode *build_teams(void *state, int *focus_id) {
    static MwuiNode pages[4];
    static MwuiNode root;
    (void)state;

    G_TeamSelectSnapshot(&s_view);
    if (!view_valid(&s_view)) {
        (void)fprintf(stderr, "teams: fighter %u of %u from %u in %u teams\n", s_view.cursor, s_view.fighters, s_view.first,
                      s_view.teams);
        return nullptr;
    }
    s_count = 0;
    const uint32_t past = s_view.fighters - s_view.first;
    const uint32_t shown = past < TEAM_SELECT_ROWS ? past : TEAM_SELECT_ROWS;
    for (uint32_t at = 0; at < shown; at++) {
        add_row(at);
    }
    if (s_view.first > 0) {
        add_mark(0, s_view.first - 1);
    }
    if (past > shown) {
        add_mark(1, s_view.first + shown);
    }
    *focus_id = TEAM_SELECT_ID_ROW + (int)s_view.cursor;
    const int words = (int)(sizeof k_words / sizeof k_words[0]);
    pages[0] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_console)};
    pages[1] = bay_page();
    pages[2] = (MwuiNode){.kind = MWUI_PAGE, .children = s_nodes, .child_count = s_count};
    pages[3] = (MwuiNode){.kind = MWUI_PAGE, .children = k_words, .child_count = s_view.one_holds_all ? words : words - 1};
    root = (MwuiNode)PAGE_SETUP_ROOT(MWUI_CHILDREN(pages));
    return &root;
}

/** Answers the words that are no literal: the strap, how to turn a team and the name of the mode. */
static const char *teams_text(void *state, const char *key) {
    static char move[PROMPT_LINE_BYTES], sides[PROMPT_LINE_BYTES];
    (void)state;
    if (!key) {
        return nullptr;
    }
    if (strcmp(key, "teams.strap") == 0) {
        return RomText(ROM_TEXT_OPTIONS);
    }
    if (strcmp(key, PAGE_STRAP_CAP_KEY) == 0) {
        return PageStrapCap();
    }
    if (strcmp(key, "teams.move") == 0) {
        return prompt_turn(0, move, sizeof move) == MOTECH_OK ? move : nullptr;
    }
    if (strcmp(key, "teams.sides") == 0) {
        return prompt_turn(1, sides, sizeof sides) == MOTECH_OK ? sides : nullptr;
    }
    return strcmp(key, "teams.mode") == 0 && memchr(s_view.mode, '\0', sizeof s_view.mode) ? s_view.mode : nullptr;
}

/* ---- the parts of the match options ------------------------------------------------------------------------------- */

int TeamSelect_OptionSwatches(MwuiNode out[TEAM_SELECT_OPTION_SWATCHES], uint32_t teams) {
    static char arts[TEAM_SELECT_OPTION_SWATCHES][ART_KEY];
    const int count = teams < TEAM_SELECT_OPTION_SWATCHES ? (int)teams : TEAM_SELECT_OPTION_SWATCHES;
    for (int i = 0; i < count; i++) {
        art_key((uint32_t)i, arts[i]);
        /* In the middle of the limit row at y 88, which is 12 cells high. */
        out[i] = team_picture(arts[i], false, (MwuiCells){PX_X(1366 + 44 * i), 94 - PX(20), PX(40), PX(40)});
    }
    return count;
}

const char *TeamSelect_OptionValue(uint32_t teams) {
    static char value[12];
    put_words(value, sizeof value, "%u", teams);
    return teams == 0 ? "OFF" : value;
}

void UI_ScreensTeams(void) {
    const int status = UI_ScreenRegister(&(const UI_ScreenDef){.owner = TEAM_SELECT_OWNER, .type = &UI_SCREEN_CONSOLE,
                                                               .backdrop = UI_BACKDROP_BLACK, .layer = UI_LAYER_MENU,
                                                               .name = "Teams", .build = build_teams, .text = teams_text});
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "teams screen refused with status %d\n", status);
        abort();
    }
}

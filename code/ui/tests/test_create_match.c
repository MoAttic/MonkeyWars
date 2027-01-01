/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_create_match.c
 * @brief The four Create Match pages with everything on them: each opens, solves and draws every picture and word at every
 *        size, no line is refused as too wide, the 3D has its room and the cursor reaches every row.
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_menu_steps.h"
#include "../../../tests/test_check.h"
#include "../../../tests/test_matrix.h"
#include "../../../tests/test_text.h"
#include "input/in_actions.h"
#include "input/in_keymap.h"
#include "input/in_life.h"
#include "input/in_plugin.h"
#include "input/tests/in_test_support.h"
#include "motech/engine.h"
#include "motech/gamemode.h"
#include "ui_test_pack.h"
#include "../archive_art.h"
#include "../screens/console_frame.h"
#include "../screens/console_page.h"
#include "../screens/glass_panel.h"
#include "../screens/select_rack.h"
#include "../portrait_key.h"
#include "../preview_bay.h"
#include "../bay_motion.h"
#include "../grid_shift.h"
#include "../screens/match_ids.h"
#include "../screens/pause_ids.h"
#include "../screens/seat_colours.h"
#include "../screens/select_state.h"
#include "../screens/steel_tile.h"
#include "../glass_shade.h"
#include "../ui_scene.h"
#include "../ui_shade.h"
#include "../ui_screen.h"
#include "../weapon_icon.h"

/** The archive has 201 pictures. The fixture font is wider than any letter of the cartridge fonts: 9 pixels less 2 of spacing. */
enum { RECORDS = 201, PICTURE = 8, GLYPH_W = 9, GLYPH_CELL = 12, FONT_LINE = 10, FONT_BANKS = 7, MAX_IDS = 512, MAX_FILLS = 2048,
       MAX_SQUARES = 8192 };
enum { PANEL_PICTURES = 8 }; /* the pictures of the glass panel */
enum { CAST = 60 };       /* a cast no window holds whole */
enum { PORTRAITS = CAST }; /* and its portraits */

/** What the last draw of a page asked of the renderer. */
static struct {
    int quads, glyphs;
    int picture[RECORDS]; /* the quads that drew each archive picture */
    int part[RECORDS];    /* the alpha of the last of them */
    int opaque[RECORDS];  /* those drawn at full alpha */
    int most[RECORDS];    /* the strongest alpha of any of them */
    float area[RECORDS];  /* the pixels all of them cover */
    bool alphas[RECORDS][256]; /* the alphas any of them was drawn at */
    MwuiRect span[RECORDS]; /* the box around every quad of each archive picture, less the borders of the weapon tiles */
    MwuiRect rock;          /* the box around every quad of the rock */
    MwuiRect icon[PORTRAITS]; /* the box of the portrait of each pack character */
    struct {
        MwuiRect at;
        int number, alpha;
    } tile;                   /* the last grey tile, the number of its quad and its alpha */
    int tiles, icons;         /* how many tiles and how many portraits of pack characters were drawn */
    int icon_alpha;           /* the alpha of the last of these portraits */
    bool backed[PORTRAITS];   /* the portrait came right after a tile with its own box and alpha */
    MwuiRect veil[2];         /* the box around every quad of the left and the right veil */
    MwuiRect tab[4];          /* the boxes of the two tabs of the ring and of their lights */
    bool narrow;              /* a tab is a narrow one */
    int tab_at[4], steel_at;  /* the numbers of the quads that drew them, and of the first one of a console */
    struct {
        MwuiRect at;
        uint32_t rgb;
        int alpha;
    } fill[MAX_FILLS]; /* the solid quads, in draw order */
    int fills;
    int panel[PANEL_PICTURES]; /* the quads of each picture of the glass panel, in the order of its keys */
    struct {
        MwuiRect at;
        float from, across; /* the columns of the picture it shows */
        int alpha;
    } square[MAX_SQUARES]; /* the quads of the empty squares of character select, in draw order */
    int squares;
    /* the numbers of the first quads of the question mark, a cursor, an empty square and a pack portrait, 0 for none */
    int random_at, cursor_at, square_at, portrait_at;
    int randoms; /* the quads of the question mark */
    MoTechViewport viewport; /* what the renderer clips to, empty for the whole target */
    MwuiRect words;          /* the box around every letter whose middle lies in s_words_in */
    int letters;             /* how many they are */
    int white;               /* how many of them are drawn white and whole */
    int warm;                /* the quads of the warm steel of a strap */
    int banked;              /* how many of them come from another bank than the first */
} s_drawn;
static MwuiRect s_words_in;

/** Tells whether two boxes agree to some pixels. */
static bool same_box(MwuiRect a, MwuiRect b, float tolerance) {
    return fabsf(a.x0 - b.x0) <= tolerance && fabsf(a.y0 - b.y0) <= tolerance && fabsf(a.x1 - b.x1) <= tolerance &&
           fabsf(a.y1 - b.y1) <= tolerance;
}

static const uint8_t *s_rock; /* the pixels of the rock the backdrop draws */
static const uint8_t *s_veil[2]; /* the pixels of the two veils */
static const uint8_t *s_tile; /* the pixels of the tile behind the portrait of a pack character */
static const uint8_t *s_tab[8]; /* the pixels of the two tabs and of their lights, then those of the narrow ones */
static const uint8_t *s_square; /* the pixels of an empty square of character select */
static const uint8_t *s_panel[PANEL_PICTURES]; /* the pixels of the pictures of the glass panel */
static uint8_t s_pictures[RECORDS][PICTURE * PICTURE * 4];
static uint8_t s_icons[PORTRAITS][PICTURE * PICTURE * 4];
static uint8_t s_warm[PICTURE * PICTURE * 4]; /* the pixels of the warm steel of both straps */
static int s_flat;                            /* the flat bars and lights of a row in the last draw */
static const uint8_t *s_flat_px[2];           /* the pixels of their two skins */
static uint8_t s_font[(UI_FONT_COLUMNS * GLYPH_CELL) * (UI_FONT_ROWS * GLYPH_CELL) * 4];
static const UI_Font *s_menu_font; /* the font of the assets, over copies of s_font */
static UI_SelectState s_game;
static MwuiAction s_action;

/* ---- the game behind the pages ----------------------------------------------------------------------------------- */

/** The seat each player chooses for, as the game answers it. */
static int s_drives[UI_SELECT_PLAYERS] = {0, 1, 2, 3, 4, 5, 6, 7};

void G_SelectSnapshot(int owner, UI_SelectState *state) {
    (void)owner;
    const UI_SelectRing ring = state->ring; /* the page's own */
    *state = s_game;
    state->ring = ring;
    for (int i = 0; i < UI_SELECT_PLAYERS; i++)
        state->drives[i] = s_drives[i];
    for (int i = 0; i < UI_SELECT_SEATS; i++)
        state->seat[i].number = i + 1;
    if (state->second_is_bot) {
        state->drives[0] = state->seat[0].choosing ? 0 : 1;
        state->drives[1] = SELECT_NOBODY;
    }
}

/** Sets the match to Blood Lust with the arenas of the cartridge. */
static void set_match(void) {
    *Match_StateGet() = (MatchState){.count = {1, 3}, .mode = {.type = 2, .title = "mode_blood_lust", .goal = "mode_blood_lust"}, .mode_count = 7,
                                     .entry = MATCH_ENTRY_ARENA, .arenas = 36, .arena = "GRIM RETREAT"};
}

const char *G_MatchArenaName(int place) {
    (void)place;
    return "PROVING GROUNDS"; /* the longest name of a level */
}

int Setup_Prepare(void) {
    return MOTECH_OK;
}

int G_MenuAction(int owner, const MwuiAction *action) {
    (void)owner;
    s_action = *action;
    return MOTECH_OK;
}

void G_MenuOpened(int owner) {
    (void)owner;
}

void G_MenuClosed(int owner) {
    (void)owner;
}

/* ---- the renderer ------------------------------------------------------------------------------------------------ */

static int r_begin(void *self, uint32_t w, uint32_t h) {
    (void)self, (void)w, (void)h;
    return MOTECH_OK;
}
static int r_clear(void *self, MoTechColor color) {
    (void)self, (void)color;
    return MOTECH_OK;
}
static int r_viewport(void *self, MoTechViewport viewport) {
    (void)self;
    s_drawn.viewport = viewport;
    return MOTECH_OK;
}
static int r_camera(void *self, const MoTechCamera *camera) {
    (void)self, (void)camera;
    return MOTECH_OK;
}
/** Grows a box around a quad. A box with no area takes the quad's. */
static void cover(MwuiRect *box, const MoTechQuad *quad) {
    const MwuiRect at = {quad->dst.x, quad->dst.y, quad->dst.x + quad->dst.w, quad->dst.y + quad->dst.h};
    if (box->x1 <= box->x0) {
        *box = at;
        return;
    }
    *box = (MwuiRect){fminf(box->x0, at.x0), fminf(box->y0, at.y0), fmaxf(box->x1, at.x1), fmaxf(box->y1, at.y1)};
}

/** Keeps a quad of an empty square. */
static void keep_square(const MoTechQuad *quad) {
    Test_Check(s_drawn.squares < MAX_SQUARES, "the recorder holds every square");
    const int i = s_drawn.squares++;
    cover(&s_drawn.square[i].at, quad);
    s_drawn.square[i].from = quad->src.x;
    s_drawn.square[i].across = quad->src.w;
    s_drawn.square[i].alpha = quad->color.a;
}

/** Keeps a letter that stands in the box the test looks at. */
static void keep_letter(const MoTechQuad *quad) {
    const float x = quad->dst.x + 0.5f * quad->dst.w, y = quad->dst.y + 0.5f * quad->dst.h;
    const bool across = x >= s_words_in.x0 && x < s_words_in.x1, down = y >= s_words_in.y0 && y < s_words_in.y1;
    if (across && down) {
        cover(&s_drawn.words, quad);
        s_drawn.letters++;
        s_drawn.banked += quad->image != s_menu_font->banks[0];
        s_drawn.white += quad->color.r == 255 && quad->color.g == 255 && quad->color.b == 255 && quad->color.a == 255;
    }
}

/** Keeps a grey tile, and the portrait that has to stand on it. */
static void keep_portrait(const MoTechQuad *quad) {
    const MwuiRect at = {quad->dst.x, quad->dst.y, quad->dst.x + quad->dst.w, quad->dst.y + quad->dst.h};
    if (quad->image->rgba == s_tile) {
        s_drawn.tile.at = at;
        s_drawn.tile.number = s_drawn.quads;
        s_drawn.tile.alpha = quad->color.a;
        s_drawn.tiles++;
    }
    const uintptr_t icon = (uintptr_t)quad->image->rgba - (uintptr_t)s_icons;
    if (icon >= sizeof s_icons)
        return;
    const size_t i = icon / sizeof s_icons[0];
    s_drawn.portrait_at = s_drawn.portrait_at == 0 ? s_drawn.quads : s_drawn.portrait_at;
    const bool next = s_drawn.tile.number == s_drawn.quads - 1, alike = s_drawn.tile.alpha == quad->color.a;
    s_drawn.backed[i] = next && alike && same_box(s_drawn.tile.at, at, 0.0f);
    s_drawn.icon_alpha = quad->color.a;
    s_drawn.icons++;
    cover(&s_drawn.icon[i], quad);
}

/** Tells whether a quad of the left console is a part of the border of a weapon tile, which is cut from the same picture. */
static bool is_tile_border(const MoTechQuad *quad) {
    static const SteelTile tile = {.cells = {0.0f, 0.0f, 30.0f, 12.0f}};
    MwuiNode nodes[STEEL_TILE_NODES];
    const int count = SteelTile_Build(&tile, nodes);
    for (int i = count - STEEL_BORDER_NODES; i < count; i++) {
        const MwuiCells part = nodes[i].part;
        if (quad->src.x == part.x && quad->src.y == part.y && quad->src.w == part.w && quad->src.h == part.h)
            return true;
    }
    return false;
}

static int r_quad(void *self, const MoTechQuad *quad) {
    (void)self;
    /* A letter of a line a few pixels long can round to no width. */
    const bool glyph = ui_test_is_bank(quad->image, s_menu_font);
    Test_Check(isfinite(quad->dst.x) && isfinite(quad->dst.y) && isfinite(quad->dst.w) && isfinite(quad->dst.h),
               "every quad has a place");
    Test_Check(glyph ? quad->dst.w >= 0.0f && quad->dst.h >= 0.0f : quad->dst.w > 0.0f && quad->dst.h > 0.0f,
               "every picture and fill has a size");
    s_drawn.quads++;
    if (!quad->image) {
        if (s_drawn.fills < MAX_FILLS) {
            MwuiRect at = {quad->dst.x, quad->dst.y, quad->dst.x + quad->dst.w, quad->dst.y + quad->dst.h};
            const MoTechViewport clip = s_drawn.viewport;
            if (clip.width > 0 && clip.height > 0)
                at = (MwuiRect){fmaxf(at.x0, (float)clip.x), fmaxf(at.y0, (float)clip.y),
                                fminf(at.x1, (float)(clip.x + clip.width)), fminf(at.y1, (float)(clip.y + clip.height))};
            s_drawn.fill[s_drawn.fills].at = at;
            s_drawn.fill[s_drawn.fills].alpha = quad->color.a;
            s_drawn.fill[s_drawn.fills++].rgb =
                (uint32_t)quad->color.r << 16U | (uint32_t)quad->color.g << 8U | (uint32_t)quad->color.b;
        }
        return MOTECH_OK;
    }
    s_drawn.glyphs += glyph;
    s_drawn.warm += quad->image->rgba == s_warm;
    s_flat += quad->image->rgba == s_flat_px[0] || quad->image->rgba == s_flat_px[1];
    if (glyph)
        keep_letter(quad);
    if (quad->image->rgba == s_rock)
        cover(&s_drawn.rock, quad);
    if (quad->image->rgba == s_square)
        keep_square(quad);
    s_drawn.square_at = quad->image->rgba == s_square && s_drawn.square_at == 0 ? s_drawn.quads : s_drawn.square_at;
    for (int side = 0; side < 2; side++) {
        if (quad->image->rgba == s_veil[side])
            cover(&s_drawn.veil[side], quad);
    }
    for (int i = 0; i < PANEL_PICTURES; i++)
        s_drawn.panel[i] += quad->image->rgba == s_panel[i];
    for (int i = 0; i < 8; i++) {
        if (quad->image->rgba == s_tab[i]) {
            cover(&s_drawn.tab[i % 4], quad);
            s_drawn.tab_at[i % 4] = s_drawn.quads;
            s_drawn.narrow = i >= 4;
        }
    }
    /* The record of a picture follows from where its pixels lie, so a frame of many quads is not searched. */
    const uintptr_t at = (uintptr_t)quad->image->rgba - (uintptr_t)s_pictures;
    if (at < sizeof s_pictures) {
        const size_t i = at / sizeof s_pictures[0];
        s_drawn.picture[i]++;
        if (i == (size_t)strtol(UI_ART_PORTRAIT_RANDOM, nullptr, 10)) {
            s_drawn.random_at = s_drawn.random_at == 0 ? s_drawn.quads : s_drawn.random_at;
            s_drawn.randoms++;
        }
        if (i == (size_t)strtol(UI_ART_INK_CURSOR, nullptr, 10))
            s_drawn.cursor_at = s_drawn.cursor_at == 0 ? s_drawn.quads : s_drawn.cursor_at;
        const bool steel = i == (size_t)strtol(UI_ART_CONSOLE_LEFT, nullptr, 10) || i == (size_t)strtol(UI_ART_CONSOLE_RIGHT, nullptr, 10);
        s_drawn.steel_at = steel && s_drawn.steel_at == 0 ? s_drawn.quads : s_drawn.steel_at;
        s_drawn.part[i] = quad->color.a;
        s_drawn.opaque[i] += quad->color.a == 255;
        s_drawn.most[i] = quad->color.a > s_drawn.most[i] ? quad->color.a : s_drawn.most[i];
        s_drawn.area[i] += quad->dst.w * quad->dst.h;
        s_drawn.alphas[i][quad->color.a] = true;
        if (i != (size_t)strtol(UI_ART_CONSOLE_LEFT, nullptr, 10) || !is_tile_border(quad))
            cover(&s_drawn.span[i], quad);
    }
    keep_portrait(quad);
    return MOTECH_OK;
}
static int r_slice(void *self, const MoTech9Slice *slice) {
    (void)self;
    for (int i = 0; i < PANEL_PICTURES; i++)
        s_drawn.panel[i] += slice->image->rgba == s_panel[i];
    s_flat += slice->image->rgba == s_flat_px[0] || slice->image->rgba == s_flat_px[1];
    return MOTECH_OK;
}
static int r_mesh(void *self, const MoTechMesh *mesh) {
    (void)self, (void)mesh;
    return MOTECH_OK;
}
static int r_end(void *self) {
    (void)self;
    return MOTECH_OK;
}
static int r_read(void *self, uint8_t *out, size_t capacity, uint32_t *w, uint32_t *h) {
    (void)self, (void)out, (void)capacity, (void)w, (void)h;
    return MOTECH_OK;
}

static const MoTechRendererApi k_api = {&s_drawn, r_begin, r_clear, r_viewport, r_camera, r_quad,
                                        r_slice,  r_mesh,  r_end,   r_read,     r_end};

/** The records that stand for the plain left console and, after it, the plain right one. */
enum { PLAIN_LEFT = 148 };

/**
 * Builds assets that hold every archive picture under the key the importer gives it.
 * @return The assets.
 */
static UI_Assets *fixture_assets(void) {
    static uint8_t art_px[2][16 * 16 * 4];
    static MoTechImage skins[MWUI_SKIN_COUNT];
    static MoTechImage atlas = {UI_FONT_COLUMNS * GLYPH_CELL, UI_FONT_ROWS * GLYPH_CELL, s_font};
    static MoTechImage pictures[RECORDS];
    const MoTechImage *banks[FONT_BANKS];
    const MoTechImage art[UI_ART_COUNT] = {{16, 16, art_px[0]}, {16, 16, art_px[1]}};
    UI_FontMetrics metrics;
    UI_Assets *assets = nullptr;

    memset(s_font, 255, sizeof s_font);
    memset(art_px, 120, sizeof art_px);
    ui_test_metrics_fill(&metrics, GLYPH_W, FONT_LINE);
    metrics.letter_spacing = -2;
    metrics.bank_count = FONT_BANKS;
    for (int i = 0; i < FONT_BANKS; i++)
        banks[i] = &atlas;
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; i++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(mwui_theme_shared(), (MwuiSkin)i);
        uint8_t *pixels = calloc((size_t)spec->width * (size_t)spec->height, 4);
        Test_Check(pixels != nullptr, "skin pixels");
        skins[i] = (MoTechImage){(uint32_t)spec->width, (uint32_t)spec->height, pixels};
    }
    Test_Check(UI_AssetsBorrow(skins, banks, &metrics, art, &assets) == MOTECH_OK, "the assets wrap the fixture");
    s_rock = UI_AssetsRock(assets)->rgba;
    s_tile = UI_AssetsImage(assets, UI_SHADE_PORTRAIT)->rgba;
    s_veil[0] = UI_AssetsImage(assets, UI_SHADE_VEIL_LEFT)->rgba;
    s_veil[1] = UI_AssetsImage(assets, UI_SHADE_VEIL_RIGHT)->rgba;
    static const char *const tabs[] = {UI_SHADE_TAB_LEFT,            UI_SHADE_TAB_RIGHT,           UI_SHADE_TAB_LIT_LEFT,
                                       UI_SHADE_TAB_LIT_RIGHT,       UI_SHADE_TAB_NARROW_LEFT,     UI_SHADE_TAB_NARROW_RIGHT,
                                       UI_SHADE_TAB_NARROW_LIT_LEFT, UI_SHADE_TAB_NARROW_LIT_RIGHT};
    for (int i = 0; i < 8; i++)
        s_tab[i] = UI_AssetsImage(assets, tabs[i])->rgba;
    static const char *const panels[PANEL_PICTURES] = GLASS_SHADE_KEYS;
    for (int i = 0; i < PANEL_PICTURES; i++)
        s_panel[i] = UI_AssetsImage(assets, panels[i])->rgba;
    for (int i = 0; i < RECORDS; i++) {
        char key[8];
        Test_Text(key, sizeof key, "%04d", i);
        memset(s_pictures[i], 200, sizeof s_pictures[i]);
        pictures[i] = (MoTechImage){PICTURE, PICTURE, s_pictures[i]};
        Test_Check(UI_AssetsAddImage(assets, key, &pictures[i]) == MOTECH_OK, "one set holds the whole archive");
    }
    /* The plain consoles count as two records no page draws. */
    Test_Check(UI_AssetsAddImage(assets, UI_ART_CONSOLE_PLAIN_LEFT, &pictures[PLAIN_LEFT]) == MOTECH_OK &&
                   UI_AssetsAddImage(assets, UI_ART_CONSOLE_PLAIN_RIGHT, &pictures[PLAIN_LEFT + 1]) == MOTECH_OK,
               "and the consoles with no strap");
    static MoTechImage warm;
    warm = (MoTechImage){PICTURE, PICTURE, s_warm};
    Test_Check(UI_AssetsAddImage(assets, "warm/0003", &warm) == MOTECH_OK && UI_AssetsAddImage(assets, "warm/0002", &warm) == MOTECH_OK,
               "and the warm steel of their straps");
    s_flat_px[0] = UI_AssetsSkin(assets, MWUI_SKIN_FOCUS_BAR)->rgba;
    s_flat_px[1] = UI_AssetsSkin(assets, MWUI_SKIN_BUTTON_FOCUS)->rgba;
    /* The inks of the select pages are the shapes of pictures, so each counts as the picture it is cut from. */
    static const int inks[] = {47, 95, 96, 97, 98, 99, 178};
    for (size_t i = 0; i < sizeof inks / sizeof inks[0]; i++) {
        char key[16];
        Test_Text(key, sizeof key, "ink/ui/%04d", inks[i]);
        Test_Check(UI_AssetsAddImage(assets, key, &pictures[inks[i]]) == MOTECH_OK, "and the inks of the select pages");
    }
    /* The archive has no record of the Warhammer, so one that no page draws stands for it. */
    static const struct {
        int badge, record;
    } weapons[] = {{152, 152}, {154, 154}, {169, 169}, {171, 171}, {179, 179}, {WEAPON_ICON_WARHAMMER, 150}};
    for (size_t i = 0; i < sizeof weapons / sizeof weapons[0]; i++) {
        char key[WEAPON_ICON_KEY];
        Test_Check(WeaponIcon_Key(weapons[i].badge, key) && UI_AssetsAddImage(assets, key, &pictures[weapons[i].record]) == MOTECH_OK,
                   "and the engraved weapons");
    }
    s_square = s_pictures[strtol(UI_ART_CELL, nullptr, 10)];
    static MoTechImage icons[PORTRAITS];
    for (int i = 0; i < PORTRAITS; i++) {
        char key[16];
        UI_PortraitKey(PACK_PORTRAIT_FIRST + PACK_CHARACTER_FIRST + i, key);
        memset(s_icons[i], 180, sizeof s_icons[i]);
        icons[i] = (MoTechImage){PICTURE, PICTURE, s_icons[i]};
        Test_Check(UI_AssetsAddImage(assets, key, &icons[i]) == MOTECH_OK, "and the portraits of the cast");
    }
    s_menu_font = UI_AssetsFont(assets);
    return assets;
}

/* ---- the pages --------------------------------------------------------------------------------------------------- */

/** Opens a page and runs its opening to the end. */
static void open_page(int owner) {
    UI_ScreenReset();
    UI_SceneClearAll();
    UI_SelectStateGet()->ring = (UI_SelectRing){0}; /* a new visit, as PLAYERCOUNT.c starts one */
    Test_Check(UI_ScreenOpen(owner) == MOTECH_OK, "the page opens");
    for (int i = 0; i < 2 * STEPS_IN + STEPS_LATE; i++) /* until the late pictures are whole */
        UI_SceneStep(MENU_STEP, nullptr);
    for (int i = 0; i < 2 * STEPS_BAY_IN; i++) /* until the bays stand */
        Test_Check(UI_SelectStep(MENU_STEP) == MOTECH_OK, "the bays move");
}

/**
 * Draws the open page at every size of the matrix and at the smallest and oddest ones, then once at 1920 by 1080, which the
 * checks that follow read.
 * @param assets The assets.
 * @param what The page and its state.
 */
static void draw_everywhere(const UI_Assets *assets, const char *what) {
    static const float odd[][2] = {{1, 1}, {32, 9}, {96, 96}, {1024, 768}, {3440, 1440}, {1080, 1920}, {1920, 1080}};
    int refused = 0;
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT + sizeof odd / sizeof odd[0]; i++) {
        const bool table = i < TEST_MATRIX_SIZE_COUNT;
        const float w = table ? (float)test_matrix_sizes[i].width : odd[i - TEST_MATRIX_SIZE_COUNT][0];
        const float h = table ? (float)test_matrix_sizes[i].height : odd[i - TEST_MATRIX_SIZE_COUNT][1];
        memset(&s_drawn, 0, sizeof s_drawn);
        const int status = UI_SceneEmit(assets, &k_api, w, h);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "%s at %gx%g: %s\n", what, (double)w, (double)h, motech_status_name(status));
            refused++;
        }
    }
    Test_Check(refused == 0, "no frame of a Create Match page is refused");
    Test_Check(s_drawn.glyphs > 0, "the page draws its words");
}

/** Finds a row of the open page by its id, the one the cursor can stand on before a label of the same row. */
static bool row_among(const UI_SceneRow *rows, int count, int id, UI_SceneRow *out) {
    bool found = false;
    for (int i = 0; i < count; i++) {
        if (rows[i].id == id && (!found || rows[i].focusable)) {
            *out = rows[i];
            found = true;
        }
    }
    return found;
}

/** Finds a row of the open page as it stands now, see row_among. */
static bool row_of(int id, UI_SceneRow *out) {
    UI_SceneRow rows[MAX_IDS];
    return row_among(rows, UI_SceneRows(UI_LAYER_MENU, rows, MAX_IDS), id, out);
}

/** The number of the archive picture a key names. */
static long picture_of(const char *key) {
    char *end = nullptr;
    const long picture = strtol(key, &end, 10);
    Test_Check(end != key && *end == '\0' && picture >= 0 && picture < RECORDS, "the key names an archive picture");
    return picture;
}

/** Tells whether a picture was drawn in the last draw. */
static bool shows(const char *key) {
    return s_drawn.picture[picture_of(key)] > 0;
}

/** Checks that the scanlines are drawn and that every one of them is blended in half over the glass under it. */
static void check_scanlines(void) {
    const long scanline = strtol(UI_ART_SCANLINE, nullptr, 10);
    Test_Check(shows(UI_ART_SCANLINE) && s_drawn.opaque[scanline] == 0 && s_drawn.most[scanline] == 128,
               "the scanlines of the glass and of every free bay are blended in half");
}

/** Checks that a 3D box lies in the scene where the game is told to draw, for a page last drawn at w by h. */
static void check_view_at(int id, float w, float h) {
    UI_SceneRow row;
    MwuiRect rect;
    Test_Check(row_of(id, &row) && row.kind == MWUI_VIEWPORT, "the page leaves room for the 3D");
    Test_Check(UI_SelectViewportRect(id, w, h, &rect) == MOTECH_OK && fabsf(row.x0 * w - rect.x0) < 0.5f &&
                   fabsf(row.y0 * h - rect.y0) < 0.5f && fabsf(row.x1 * w - rect.x1) < 0.5f && fabsf(row.y1 * h - rect.y1) < 0.5f,
               "the game draws its 3D where the page leaves the room");
}

/** The same for a page that draw_everywhere left at 1920 by 1080. */
static void check_view(int id) {
    check_view_at(id, 1920.0f, 1080.0f);
}

/**
 * Walks the cursor from every row in every direction and checks that it reaches all of them.
 * @param first The row the walk starts from.
 */
static void check_reach(int first) {
    UI_SceneRow rows[MAX_IDS];
    const int count = UI_SceneRows(UI_LAYER_MENU, rows, MAX_IDS);
    int queue[MAX_IDS], length = 0, total = 0;
    MwuiBox boxes[MAX_IDS];
    static MwuiNode nodes[MAX_IDS];
    for (int i = 0; i < count; i++) {
        if (!rows[i].focusable)
            continue;
        nodes[total] = (MwuiNode){.kind = MWUI_BUTTON, .id = rows[i].id};
        boxes[total] = (MwuiBox){.node = &nodes[total], .focusable = 1,
                                 .rect = {rows[i].x0 * 1920.0f, rows[i].y0 * 1080.0f, rows[i].x1 * 1920.0f, rows[i].y1 * 1080.0f}};
        total++;
    }
    queue[length++] = first;
    for (int at = 0; at < length; at++) {
        for (int dir = MWUI_DIR_UP; dir <= MWUI_DIR_RIGHT; dir++) {
            const int next = mwui_focus_step(boxes, total, queue[at], (MwuiDir)dir);
            bool known = false;
            for (int i = 0; i < length; i++)
                known = known || queue[i] == next;
            if (!known)
                queue[length++] = next;
        }
    }
    if (length != total)
        (void)fprintf(stderr, "the cursor reaches %d of %d rows\n", length, total);
    Test_Check(length == total, "the four directions reach every row of the page");
}

/** Each seat moves its own cursor from where the game keeps it, in any order, and a confirmed one can still go back. */
static void check_seat_cursors(void) {
    /* The characters in the four corners of the grid's first column pair, and what lies below each. */
    static const int cells[SELECT_CORNERS] = {9, 10, 2, 0};
    static const int below[SELECT_CORNERS] = {UI_SELECT_ID_CHARACTER_CELL + 10, UI_SELECT_ID_CHARACTER_CELL + 1,
                                                 UI_SELECT_ID_CHARACTER_CELL, UI_SELECT_ID_CHARACTER_RANDOM};
    for (int i = 0; i < SELECT_CORNERS; i++)
        s_game.seat[i] = (UI_SelectSeat){.seated = true, .choosing = i != 2, .cell = cells[i], .costumes = 1};
    open_page(UI_SELECT_OWNER_CHARACTER);
    for (int i = SELECT_CORNERS - 1; i >= 0; i--) {
        Test_Check(UI_ScreenInput(MWUI_IN_DOWN, i, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_FOCUS && s_action.seat == i &&
                       s_action.id == below[i],
                   "each seat steps from its own character");
        Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, i, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_ACTIVATE && s_action.seat == i &&
                       s_action.id == UI_SELECT_ID_CHARACTER_CELL + cells[i],
                   "accept names the character the seat stands on");
        Test_Check(UI_ScreenInput(MWUI_IN_BACK, i, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_BACK && s_action.seat == i,
                   "back names its seat");
    }
}

/** The seats have the four side bays in pairs: seats 1 and 2 side by side at the top, seats 3 and 4 below them. */
static void check_paired_bays(void) {
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; s++) {
        const float w = (float)test_matrix_sizes[s].width, h = (float)test_matrix_sizes[s].height;
        static const int views[] = {UI_SELECT_ID_CHARACTER_VIEW, UI_SELECT_ID_EQUIP_VIEW};
        for (size_t v = 0; v < sizeof views / sizeof views[0]; v++) {
            MwuiRect bay[SELECT_CORNERS];
            for (int i = 0; i < SELECT_CORNERS; i++)
                Test_Check(UI_SelectViewportRect(views[v] + i, w, h, &bay[i]) == MOTECH_OK, "every seat has a bay");
            for (int pair = 0; pair < SELECT_CORNERS; pair += 2) {
                const MwuiRect *left = &bay[pair], *right = &bay[pair + 1];
                Test_Check(left->x1 < w * 0.5f && right->x0 > w * 0.5f, "a pair stands on both sides of the glass");
                Test_Check(left->y0 == right->y0 && left->y1 == right->y1, "a pair stands side by side");
            }
            Test_Check(bay[0].x0 == bay[2].x0 && bay[1].x0 == bay[3].x0 && bay[0].y1 < bay[2].y0, "the second pair stands under the first");
        }
    }
    for (int players = 1; players <= SELECT_CORNERS; players++) {
        memset(&s_game, 0, sizeof s_game);
        for (int i = 0; i < players; i++)
            s_game.seat[i] = (UI_SelectSeat){.seated = true, .choosing = true, .cell = i, .costumes = 1};
        open_page(UI_SELECT_OWNER_CHARACTER);
        for (int i = 0; i < SELECT_CORNERS; i++) {
            UI_SceneRow row;
            Test_Check(row_of(UI_SELECT_ID_CHARACTER_VIEW + i, &row) == (i < players), "the players fill the bays in seat order");
        }
    }
}

/** The side of the window some cells of a select page stay with. */
typedef enum Side { SIDE_LEFT, SIDE_MIDDLE, SIDE_RIGHT } Side;

/**
 * Works out where some cells of a select page lie: square cells as large as the window allows, the page wider by whole pairs
 * of 34 cell columns, and in the middle of the window.
 * @param cells The cells on the grid of 284 by 222.
 * @param side The side they stay with.
 * @param w Window width.
 * @param h Window height.
 * @return The box, not rounded.
 */
static MwuiRect square_of(MwuiCells cells, Side side, float w, float h) {
    const float cell = fminf(w / 284.0f, h / 222.0f);
    const float columns = fminf(w / cell, 306.0f + 68.0f * 20.0f);
    const float wider = columns - 284.0f;
    const float x = (w - columns * cell) * 0.5f + (cells.x + (side == SIDE_LEFT ? 0.0f : side == SIDE_RIGHT ? wider : wider * 0.5f)) * cell;
    const float y = (h - 222.0f * cell) * 0.5f + cells.y * cell;
    return (MwuiRect){x, y, x + cells.w * cell, y + cells.h * cell};
}

/** The cells the racks of weapon select stand further in than at 4:3, which its two consoles share. */
static float racks_in(float w, float h) {
    const float columns = w / fminf(w / 284.0f, h / 222.0f);
    return fminf(floorf(fmaxf(columns - 296.0f, 0.0f) / 2.0f), 34.0f);
}

/**
 * At every size the bay of a seat, which is the scissor of its portrait, is whole pixels on the target, covers the rack beside
 * it from the edge of its console, and the portrait fitted into it keeps the shape the camera draws. The bay of the
 * mission tree widens with the window.
 */
static void check_bay_crop(void) {
    static const MwuiCells panels[SELECT_CORNERS] = {{18, 15, 34, 79}, {232, 15, 35, 79}, {18, 128, 34, 79}, {232, 128, 35, 79}};
    static const MwuiCells racks[SELECT_CORNERS] = {{52, 13, 33, 82}, {199, 13, 33, 82},{52, 126, 33, 81}, {199, 126, 33, 81}};
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; s++) {
        const float w = (float)test_matrix_sizes[s].width, h = (float)test_matrix_sizes[s].height;
        for (int i = 0; i < SELECT_CORNERS; i++) {
            MwuiRect bay;
            Test_Check(UI_SelectViewportRect(UI_SELECT_ID_CHARACTER_VIEW + i, w, h, &bay) == MOTECH_OK, "every seat has a bay");
            Test_Check(bay.x0 >= 0.0f && bay.y0 >= 0.0f && bay.x1 <= w && bay.y1 <= h && bay.x0 == floorf(bay.x0) &&
                           bay.y0 == floorf(bay.y0) && bay.x1 == floorf(bay.x1) && bay.y1 == floorf(bay.y1),
                       "a bay is whole pixels on the target");
            const Side side = i % 2 ? SIDE_RIGHT : SIDE_LEFT;
            const MwuiRect rack = square_of(racks[i], side, w, h);
            MwuiCells wide = panels[i];
            wide.w = panels[i].w * (float)BAY_WIDTH_WIDE / 100.0f;
            wide.x -= i % 2 ? wide.w - panels[i].w : 0.0f;
            Test_Check(bay.x0 <= rack.x0 + 0.51f && bay.x1 >= rack.x1 - 0.51f, "a bay covers its rack");
            Test_Check(same_box(bay, square_of(wide, side, w, h), 0.51f), "a bay grows from the edge of its console");
            MwuiRect tree;
            MwuiCells beside = panels[i];
            beside.w += i % 2 ? 0.0f : (float)bay_extra_columns(w, h, &k_console_widen, 1, BAY_EXTRA_MOST);
            const MwuiRect held = mwui_square_box((MwuiRect){0.0f, 0.0f, w, h}, &k_console_widen, beside, MWUI_HOLD_LEFT);
            Test_Check(UI_SelectViewportRect(UI_SELECT_ID_TREE_VIEW + i, w, h, &tree) == MOTECH_OK && same_box(tree, held, 0.51f),
                       "a bay of the mission tree keeps its shape with the left console");
            const MwuiRect panel = {wide.x, wide.y, wide.x + wide.w, wide.y + wide.h};
            PreviewBay shown;
            Test_Check(PreviewBay_Open((MoTechViewportSize){(uint32_t)w, (uint32_t)h}, bay, panel, &shown) == MOTECH_OK &&
                           PreviewBay_Show(&shown, &(PreviewSubject){.aside = 0.0f}) == MOTECH_OK &&
                           fabsf(shown.fit.scale_x * w / (shown.fit.scale_y * h) - PREVIEW_PICTURE) < 1e-3f,
                       "a bay does not stretch its portrait");
        }
        MwuiRect picture;
        Test_Check(UI_SelectItemPicture(w, h, &picture) == MOTECH_OK &&
                       fabsf((picture.x1 - picture.x0) * 3.0f - (picture.y1 - picture.y0) * 4.0f) <= 4.0f &&
                       fabsf(picture.x0 + picture.x1 - w) <= 1.1f && fabsf(picture.y0 + picture.y1 - h) <= 1.1f,
                   "the picture of the items is 4:3 in the middle of the window");
    }
}

/**
 * The plates of the items page cover every rack down to its foot. A row of a rack picture under the last plate shows as a dark
 * line along the bottom of the covered rack.
 * @param assets The assets.
 */
static void check_bag_racks(const UI_Assets *assets) {
    static const char *const racks[SELECT_CORNERS] = {UI_ART_RACK_LEFT_UPPER, UI_ART_RACK_RIGHT_UPPER, UI_ART_RACK_LEFT_LOWER,
                                                         UI_ART_RACK_RIGHT_LOWER};
    static const char *const plates[SELECT_CORNERS][6] = {UI_ART_PLATES_LEFT_UPPER, UI_ART_PLATES_RIGHT_UPPER,
                                                          UI_ART_PLATES_LEFT_LOWER, UI_ART_PLATES_RIGHT_LOWER};
    static const float windows[][2] = {{640.0f, 480.0f}, {1440.0f, 1080.0f}, {1920.0f, 1080.0f}};
    s_game = (UI_SelectState){0};
    open_page(UI_SELECT_OWNER_BAG);
    for (size_t i = 0; i < sizeof windows / sizeof windows[0]; i++) {
        memset(&s_drawn, 0, sizeof s_drawn);
        Test_Check(UI_SceneEmit(assets, &k_api, windows[i][0], windows[i][1]) == MOTECH_OK, "the items page draws");
        for (int corner = 0; corner < SELECT_CORNERS; corner++) {
            Test_Check(shows(racks[corner]) && shows(plates[corner][5]), "a rack and its last plate are drawn");
            Test_Check(s_drawn.span[picture_of(racks[corner])].y1 <= s_drawn.span[picture_of(plates[corner][5])].y1 + 0.5f,
                       "no row of a rack shows under its plates");
        }
    }
}

/** The colour of the plate behind what is chosen for a fighter. */
enum { CHOICE_PLATE = 0x08080A };
/** The plate and the rim of the badges of the players. */
enum { BADGE_PLATE = 0x23272E, BADGE_RIM = 0x8A919C };
/** The record of the frame every cursor of character select is drawn from. */
static const char k_cursor[] = "0047";

/** Finds the colour of the player of a seat. */
static uint32_t colour_of(int seat) {
    return Seat_Colour((uint32_t)(seat % SELECT_CORNERS));
}

/** Counts the fills of a colour that start in a box, and gives the first of them. */
static int fills_in(MwuiRect box, uint32_t rgb, MwuiRect *first) {
    int found = 0;
    for (int i = 0; i < s_drawn.fills; i++) {
        const MwuiRect at = s_drawn.fill[i].at;
        if (s_drawn.fill[i].rgb != rgb || at.x0 < box.x0 || at.x0 >= box.x1 || at.y0 < box.y0 || at.y0 >= box.y1)
            continue;
        if (found++ == 0)
            *first = at;
    }
    return found;
}

/**
 * Every seated player of one to four wears a dark plate in a rim with a bar of its colour along the edge of the bay it is
 * docked to, on both select pages at 4:3 and 16:9, and a free seat wears none.
 */
static void check_player_badges(const UI_Assets *assets) {
    static const int owners[] = {UI_SELECT_OWNER_CHARACTER, UI_SELECT_OWNER_EQUIPMENT};
    static const float windows[][2] = {{640.0f, 480.0f}, {1440.0f, 1080.0f}, {1280.0f, 720.0f}, {1920.0f, 1080.0f}};
    for (int players = 1; players <= SELECT_CORNERS; players++) {
        s_game = (UI_SelectState){0};
        for (int i = 0; i < players; i++) {
            s_game.seat[i] = (UI_SelectSeat){.seated = true, .choosing = true, .costumes = 1};
            s_game.loadout[i] = (UI_SelectLoadout){.seated = true, .choosing = true, .badge = {WEAPON_ICON_WARHAMMER, 169, 171, 179, 154, 152}};
        }
        for (size_t o = 0; o < sizeof owners / sizeof owners[0]; o++) {
            open_page(owners[o]);
            for (size_t w = 0; w < sizeof windows / sizeof windows[0]; w++) {
                const float wide = windows[w][0], high = windows[w][1], cell = high / 222.0f;
                memset(&s_drawn, 0, sizeof s_drawn);
                Test_Check(UI_SceneEmit(assets, &k_api, wide, high) == MOTECH_OK && s_drawn.fills < MAX_FILLS, "the page draws");
                for (int i = 0; i < SELECT_CORNERS; i++) {
                    MwuiRect bay, rim = {0}, plate = {0}, bar = {0};
                    const int view = o == 0 ? UI_SELECT_ID_CHARACTER_VIEW : UI_SELECT_ID_EQUIP_VIEW;
                    Test_Check(UI_SelectViewportRect(view + i, wide, high, &bay) == MOTECH_OK, "every seat has a bay");
                    const int worn = i < players;
                    Test_Check(fills_in(bay, BADGE_RIM, &rim) == worn && fills_in(bay, BADGE_PLATE, &plate) == worn &&
                                   fills_in(bay, colour_of(i), &bar) == worn,
                               "a seated player has one badge and a free seat none");
                    if (!worn)
                        continue;
                    const float in = i % 2 ? rim.x0 - bay.x0 : bay.x1 - rim.x1;
                    Test_Check(fabsf(in) < 1.1f && fabsf(rim.y0 - bay.y0) < 1.1f, "the badge is docked in the top corner beside the grid");
                    Test_Check(fabsf(rim.x1 - rim.x0 - 10.0f * cell) < 1.1f && fabsf(rim.y1 - rim.y0 - 10.0f * cell) < 1.1f,
                               "and is square");
                    Test_Check(plate.x0 > rim.x0 && plate.y0 > rim.y0 && plate.x1 < rim.x1 && plate.y1 < rim.y1,
                               "the plate lies inside the badge");
                    Test_Check(bar.x1 > bar.x0 && bar.x1 - bar.x0 < 0.3f * (plate.x1 - plate.x0) && bar.y0 == rim.y0 && bar.y1 == rim.y1 &&
                                   (i % 2 ? bar.x0 == rim.x0 : bar.x1 == rim.x1),
                               "the bar is thin and lies on the edge of the bay with no rim between");
                }
            }
        }
    }
    s_game = (UI_SelectState){0};
    open_page(UI_SELECT_OWNER_CHARACTER);
}

/**
 * Checks that a select page its doors bring in has bays as wide as they stay, from the first picture of the doors to the last one after
 * they have shut, whatever menu had the bays before.
 * @param assets The assets.
 * @param before The menu that had them.
 * @param owner The page the doors bring in.
 * @param view The 3D box of its first bay.
 */
static void check_doors_bring_bays(const UI_Assets *assets, int before, int owner, int view) {
    open_page(before);
    UI_ScreenReset();
    UI_SceneClearAll(); /* the page of other consoles between the two is gone */
    MwuiRect first, now;
    Test_Check(UI_ScreenOpen(owner) == MOTECH_OK && UI_SelectViewportRect(view, 1440.0f, 1080.0f, &first) == MOTECH_OK, "the page opens by its doors");
    for (int i = 0; i < 2 * STEPS_IN + STEPS_LATE + 2 * STEPS_BAY_IN; i++) {
        UI_SceneStep(MENU_STEP, nullptr);
        memset(&s_drawn, 0, sizeof s_drawn);
        Test_Check(UI_SelectStep(MENU_STEP) == MOTECH_OK && UI_SceneEmit(assets, &k_api, 1440.0f, 1080.0f) == MOTECH_OK, "the page draws at every step");
        Test_Check(UI_SelectViewportRect(view, 1440.0f, 1080.0f, &now) == MOTECH_OK && same_box(first, now, 0.0f), "its bays never change on the way");
    }
    open_page(owner);
    Test_Check(UI_SelectViewportRect(view, 1440.0f, 1080.0f, &now) == MOTECH_OK && same_box(first, now, 0.0f), "and are the ones it stays with");
}

/**
 * Checks that doors that part on a page whose bays still slide bring it back with its bays at rest.
 * @param assets The assets.
 */
static void check_doors_end_slide(const UI_Assets *assets) {
    open_page(UI_SELECT_OWNER_EQUIPMENT);
    MwuiRect half, now, whole;
    Test_Check(UI_ScreenOpen(UI_SELECT_OWNER_CHARACTER) == MOTECH_OK && UI_SelectStep(MENU_STEP) == MOTECH_OK &&
                   UI_SelectViewportRect(UI_SELECT_ID_CHARACTER_VIEW, 1440.0f, 1080.0f, &half) == MOTECH_OK,
               "the bays are on their way");
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenOpen(UI_SELECT_OWNER_CHARACTER) == MOTECH_OK && UI_SelectViewportRect(UI_SELECT_ID_CHARACTER_VIEW, 1440.0f, 1080.0f, &now) == MOTECH_OK,
               "the page comes back by its doors");
    open_page(UI_SELECT_OWNER_CHARACTER);
    memset(&s_drawn, 0, sizeof s_drawn);
    Test_Check(UI_SelectViewportRect(UI_SELECT_ID_CHARACTER_VIEW, 1440.0f, 1080.0f, &whole) == MOTECH_OK && same_box(now, whole, 0.0f) &&
                   half.x1 < whole.x1 && UI_SceneEmit(assets, &k_api, 1440.0f, 1080.0f) == MOTECH_OK,
               "with its bays whole");
}

/**
 * The bays of character select stand twice as wide as those of the trials. They grow over their racks from the edge they stand
 * at, the steel is cut around them, and the player's badge stands in the corner of each bay on the side of the grid. The change
 * is a slide from the menu before.
 */
static void check_wide_bays(const UI_Assets *assets) {
    s_game = (UI_SelectState){0};
    for (int i = 0; i < SELECT_CORNERS; i++) {
        s_game.seat[i].seated = true;
        s_game.seat[i].costumes = 1;
    }
    open_page(UI_SELECT_OWNER_CHARACTER);
    draw_everywhere(assets, "character select with a bay of its own width");
    const float cell = 1080.0f / 222.0f;
    float bays = 0.0f;
    for (int i = 0; i < SELECT_CORNERS; i++) {
        MwuiRect bay, tree;
        Test_Check(UI_SelectViewportRect(UI_SELECT_ID_CHARACTER_VIEW + i, 1920.0f, 1080.0f, &bay) == MOTECH_OK &&
                       UI_SelectViewportRect(UI_SELECT_ID_TREE_VIEW + i, 1440.0f, 1080.0f, &tree) == MOTECH_OK,
                   "both pages have their bays"); /* the one of the tree at 4:3, where it is the cartridge's */
        Test_Check(bay.y0 == tree.y0 && bay.y1 == tree.y1, "a bay is as tall as it was");
        Test_Check(fabsf((bay.x1 - bay.x0) / (tree.x1 - tree.x0) - (float)BAY_WIDTH_WIDE / 100.0f) < 0.02f,
                   "and is as wide as asked");
        bays += i % 2 ? 0.0f : (bay.x1 - bay.x0) * (bay.y1 - bay.y0);
        MwuiRect badge = {0};
        Test_Check(fills_in(bay, BADGE_RIM, &badge) == 1, "a wide bay has its badge");
        const float in = i % 2 ? badge.x0 - bay.x0 : bay.x1 - badge.x1;
        Test_Check(fabsf(in) < 1.1f && fabsf(badge.y0 - bay.y0) < 1.1f, "the badge is docked in the top corner beside the grid");
        Test_Check(fabsf(badge.x1 - badge.x0 - 10.0f * cell) < 1.1f && fabsf(badge.y1 - badge.y0 - 10.0f * cell) < 1.1f,
                   "and is square");
    }
    const float steel = s_drawn.area[picture_of(UI_ART_CONSOLE_LEFT)], whole = 100.0f * 217.0f * cell * cell;
    Test_Check(fabsf(steel - (whole - bays)) < 0.01f * whole, "the steel is cut around a wider bay and nowhere else");
    Test_Check(s_drawn.picture[picture_of(UI_ART_RACK_LEFT_UPPER)] == 0, "which has no rack beside it");

    /* From weapon select to character select no door moves: the bays slide open in place, and the badge goes with them. */
    for (int i = 0; i < SELECT_CORNERS; i++) {
        s_game.seat[i].costumes = 3;
        s_game.loadout[i] = (UI_SelectLoadout){.seated = true, .choosing = true, .badge = {WEAPON_ICON_WARHAMMER, 169, 171, 179, 154, 152}};
    }
    open_page(UI_SELECT_OWNER_EQUIPMENT);
    MwuiRect before, now;
    Test_Check(UI_SelectViewportRect(UI_SELECT_ID_EQUIP_VIEW, 1440.0f, 1080.0f, &before) == MOTECH_OK, "weapon select has its bays");
    Test_Check(UI_ScreenOpen(UI_SELECT_OWNER_CHARACTER) == MOTECH_OK && UI_SceneSettled(UI_LAYER_MENU) &&
                   UI_SelectViewportRect(UI_SELECT_ID_CHARACTER_VIEW, 1440.0f, 1080.0f, &now) == MOTECH_OK &&
                   now.x1 - now.x0 == before.x1 - before.x0,
               "the slide starts at the bays of the page before");
    memset(&s_drawn, 0, sizeof s_drawn);
    Test_Check(UI_SceneEmit(assets, &k_api, 1440.0f, 1080.0f) == MOTECH_OK && shows("0070") && shows("0072"),
               "the rack in view at 4:3 is covered");
    Test_Check(!shows("0160") && !shows("0157") && !shows("0158") && !shows("0159"), "and no rack counts the skins a second way");
    int slid = 0;
    for (int i = 0; i < 2 * STEPS_BAY_IN; i++) {
        const float width = now.x1 - now.x0;
        Test_Check(UI_SelectStep(MENU_STEP) == MOTECH_OK && UI_SelectViewportRect(UI_SELECT_ID_CHARACTER_VIEW, 1440.0f, 1080.0f, &now) == MOTECH_OK &&
                       now.x1 - now.x0 >= width,
                   "a bay only opens");
        slid += now.x1 - now.x0 > width;
        memset(&s_drawn, 0, sizeof s_drawn);
        Test_Check(UI_SceneEmit(assets, &k_api, 1440.0f, 1080.0f) == MOTECH_OK, "the page draws while it slides");
        MwuiRect badge = {0};
        Test_Check(fills_in(now, BADGE_RIM, &badge) == 1, "the sliding bay has its badge");
        Test_Check(badge.x1 <= now.x1 + 1.1f && badge.x1 > now.x1 - 2.0f * 1080.0f / 222.0f, "the badge rides with the pillar");
        const MwuiRect rack = s_drawn.span[picture_of(UI_ART_RACK_LEFT_UPPER)], cover = s_drawn.span[picture_of("0080")];
        Test_Check(shows(UI_ART_RACK_LEFT_UPPER) == shows("0080") && fabsf(rack.x0 - cover.x0) <= 1.0f && fabsf(rack.x1 - cover.x1) <= 1.0f,
                   "what is left of a rack is covered to the last step");
    }
    Test_Check(slid >= 4 && fabsf((now.x1 - now.x0) / (before.x1 - before.x0) - 2.0f) < 0.02f, "it is a slide and ends twice as wide");
    check_doors_bring_bays(assets, UI_SELECT_OWNER_EQUIPMENT, UI_SELECT_OWNER_CHARACTER, UI_SELECT_ID_CHARACTER_VIEW);
    check_doors_bring_bays(assets, UI_SELECT_OWNER_CHARACTER, UI_SELECT_OWNER_EQUIPMENT, UI_SELECT_ID_EQUIP_VIEW);
    check_doors_end_slide(assets);
    s_game = (UI_SelectState){0};
    open_page(UI_SELECT_OWNER_CHARACTER);
}

/** The window shapes the bays of the select pages are checked in, and the cells those of weapon select gain in each. */
static const struct {
    float w, h, extra;
} k_shapes[] = {{1080, 1920, 0}, {1280, 1024, 0}, {1440, 1080, 0}, {1620, 1080, 18}, {1920, 1200, 29}, {1920, 1080, 34}, {2520, 1080, 34}};
enum { SHAPES = sizeof k_shapes / sizeof k_shapes[0] };

/**
 * Checks the two consoles of weapon select in the last drawn window, from the edges of the window inward: the bays, the racks
 * against them and the glass past both.
 * @param shape The shape of the window.
 */
static void check_rack_shape(int shape) {
    static const char *const racks[SELECT_CORNERS] = {UI_ART_RACK_LEFT_UPPER, UI_ART_RACK_RIGHT_UPPER, UI_ART_RACK_LEFT_LOWER,
                                                         UI_ART_RACK_RIGHT_LOWER};
    const float w = k_shapes[shape].w, h = k_shapes[shape].h, extra = k_shapes[shape].extra;
    const float cell = fminf(w / 284.0f, h / 222.0f);
    Test_Check(racks_in(w, h) == extra, "the consoles share what the window has past 4:3");
    for (int i = 0; i < SELECT_CORNERS; i++) {
        const bool right = i % 2 != 0;
        const MwuiRect rack = s_drawn.span[picture_of(racks[i])];
        MwuiRect bay, item;
        check_view_at(UI_SELECT_ID_EQUIP_VIEW + i, w, h);
        Test_Check(UI_SelectViewportRect(UI_SELECT_ID_EQUIP_VIEW + i, w, h, &bay) == MOTECH_OK &&
                       UI_SelectViewportRect(UI_SELECT_ID_EQUIP_ITEM_VIEW + i, w, h, &item) == MOTECH_OK,
                   "every seat has its bay and its item");
        Test_Check(fabsf(bay.x1 - bay.x0 - ((right ? 35.0f : 34.0f) + extra) * cell) <= 1.0f, "a bay is as wide as the window has room for");
        const float gap = right ? bay.x0 - rack.x1 : rack.x0 - bay.x1;
        Test_Check(fabsf(gap) <= 0.01f && fabsf(rack.x1 - rack.x0 - 33.0f * cell) <= 1.0f, "its rack stands whole against it");
        Test_Check(right ? s_drawn.rock.x1 < rack.x0 : s_drawn.rock.x0 > rack.x1, "the glass ends short of the rack");
        Test_Check(item.x0 >= s_drawn.rock.x0 && item.x1 <= s_drawn.rock.x1, "and the item turns on the glass");
        /* The first player has the turn, so the first rack alone has rows. */
        for (int slot = 0; i == 0 && slot < UI_SELECT_EQUIP_ROWS; slot++) {
            UI_SceneRow row;
            Test_Check(row_of(UI_SelectEquipRow(i, slot), &row) && fabsf(row.x0 * w - rack.x0) <= 1.0f && fabsf(row.x1 * w - rack.x1) <= 1.0f,
                       "the slots lie on the rack");
        }
    }
}

/**
 * Weapon select and character select in every shape of window, one after the other with no rebuild between them: the bays of
 * weapon select have the cartridge's width up to 4:3 and grow with the window past it, and those of character select are twice
 * the cartridge's in every one. In a wide window a bay stands still from one page to the other and its rack slides from under it.
 * @param assets The assets.
 */
static void check_shapes(const UI_Assets *assets) {
    s_game = (UI_SelectState){0};
    for (int i = 0; i < SELECT_CORNERS; i++) {
        s_game.seat[i] = (UI_SelectSeat){.seated = true, .costumes = 1};
        /* the first rack alone has a 169, so what is drawn of it is on that rack */
        s_game.loadout[i] = (UI_SelectLoadout){.seated = true, .choosing = true, .badge = {WEAPON_ICON_WARHAMMER, i == 0 ? 169 : 171, 171, 179, 154, 152}};
    }
    for (int page = 0; page < 2; page++) {
        open_page(page == 0 ? UI_SELECT_OWNER_EQUIPMENT : UI_SELECT_OWNER_CHARACTER);
        for (int s = 0; s < 2 * SHAPES; s++) {
            const int shape = s < SHAPES ? s : 2 * SHAPES - 1 - s; /* up through the shapes and back down */
            const float w = k_shapes[shape].w, h = k_shapes[shape].h;
            memset(&s_drawn, 0, sizeof s_drawn);
            Test_Check(UI_SceneEmit(assets, &k_api, w, h) == MOTECH_OK, "the page draws in the new window");
            if (page == 0) {
                check_rack_shape(shape);
                continue;
            }
            for (int i = 0; i < SELECT_CORNERS; i++) {
                MwuiRect bay;
                check_view_at(UI_SELECT_ID_CHARACTER_VIEW + i, w, h);
                Test_Check(UI_SelectViewportRect(UI_SELECT_ID_CHARACTER_VIEW + i, w, h, &bay) == MOTECH_OK &&
                               fabsf(bay.x1 - bay.x0 - (i % 2 ? 70.0f : 68.0f) * fminf(w / 284.0f, h / 222.0f)) <= 1.0f,
                           "a bay of character select is twice as wide in every window");
            }
            Test_Check(!shows(UI_ART_RACK_LEFT_UPPER) && !shows(UI_ART_RACK_RIGHT_LOWER), "and covers its rack");
        }
    }
    /* From character select, which is open, to weapon select at 16:9. */
    MwuiRect stood, now;
    Test_Check(UI_SelectViewportRect(UI_SELECT_ID_CHARACTER_VIEW, 1920.0f, 1080.0f, &stood) == MOTECH_OK &&
                   UI_ScreenClose(UI_SELECT_OWNER_CHARACTER) == MOTECH_OK && UI_ScreenOpen(UI_SELECT_OWNER_EQUIPMENT) == MOTECH_OK,
               "weapon select follows");
    float shown = 0.0f;
    int slid = 0;
    for (int i = 0; i < 2 * STEPS_BAY_IN; i++) {
        memset(&s_drawn, 0, sizeof s_drawn);
        Test_Check(UI_SelectStep(MENU_STEP) == MOTECH_OK && UI_SceneEmit(assets, &k_api, 1920.0f, 1080.0f) == MOTECH_OK &&
                       UI_SelectViewportRect(UI_SELECT_ID_EQUIP_VIEW, 1920.0f, 1080.0f, &now) == MOTECH_OK,
                   "the page draws while the rack slides");
        check_view_at(UI_SELECT_ID_EQUIP_VIEW, 1920.0f, 1080.0f);
        /* the width in percent is a whole number of cells, so half a cell is the most it is off on the way */
        Test_Check(fabsf(now.x1 - stood.x1) <= 0.5f * 1080.0f / 222.0f + 1.0f && now.x0 == stood.x0, "the bay stands still");
        if (!shows(UI_ART_RACK_LEFT_UPPER))
            continue;
        const MwuiRect rack = s_drawn.span[picture_of(UI_ART_RACK_LEFT_UPPER)];
        Test_Check(fabsf(rack.x0 - now.x1) <= 1.0f && rack.x1 - rack.x0 >= shown - 1.0f, "and the rack comes out from under it");
        slid += rack.x1 - rack.x0 > shown;
        shown = rack.x1 - rack.x0;
        const MwuiRect icon = s_drawn.span[picture_of("0169")]; /* a square picture, which ends 11 cells short of the inner edge */
        const bool out = shows("0169");
        Test_Check(!out || (icon.x0 >= rack.x0 - 1.0f && icon.x1 <= rack.x1 + 1.0f), "with its weapons, cut where the bay still lies over them");
        Test_Check(out || shown < 12.0f * 1080.0f / 222.0f, "and none that comes on later");
    }
    Test_Check(slid >= 3 && fabsf(shown - 33.0f * 1080.0f / 222.0f) <= 1.0f, "until all of it shows");
    check_rack_shape(SHAPES - 2);
    s_game = (UI_SelectState){0};
    open_page(UI_SELECT_OWNER_CHARACTER);
}

/** Checks that a picture was drawn over exactly some cells of a select page, to the pixel. */
static void check_spans(const char *key, MwuiCells cells, Side side, float w, float h) {
    Test_Check(same_box(s_drawn.span[picture_of(key)], square_of(cells, side, w, h), 1.0f),
               "a picture of a select page keeps its shape at its side");
}

/** The alpha of a square of the grid itself. */
enum { GRID_LIGHT = 80 };

/**
 * Finds the square that starts at a place in the row of squares under the middle of the page.
 * @param x The place in pixels.
 * @param y A pixel row inside that row of squares.
 * @return The square, or -1 for a gap.
 */
static int square_from(float x, float y) {
    for (int i = 0; i < s_drawn.squares; i++) {
        const MwuiRect at = s_drawn.square[i].at;
        if (fabsf(at.x0 - x) <= 0.01f && at.y0 <= y && at.y1 > y)
            return i;
    }
    return -1;
}

/**
 * Walks a row of squares from one edge of the glass to the other. Each square starts where the one before it ends. A whole
 * one is as wide as a square and shows its whole picture, and the one at an edge shows the same share of the picture as of
 * its width, on its inner side. Every one is drawn with the light of the grid, which only a veil takes down.
 * @param w Window width.
 * @param h Window height.
 */
static void check_columns(float w, float h) {
    const MwuiRect glass_left = square_of((MwuiCells){90, 0, 0, 0}, SIDE_LEFT, w, h);
    const MwuiRect glass_right = square_of((MwuiCells){195, 0, 0, 0}, SIDE_RIGHT, w, h);
    const MwuiRect home = square_of((MwuiCells){91, 127, 34, 34}, SIDE_MIDDLE, w, h);
    const float side = home.x1 - home.x0, end = floorf(glass_right.x0 + 0.5f);
    float x = floorf(glass_left.x0 + 0.5f);
    int walked = 0;
    while (x < end) {
        const int i = square_from(x, home.y0);
        Test_Check(i >= 0, "no bare glass lies between two columns or between the last one and the steel");
        const MwuiRect at = s_drawn.square[i].at;
        const int column = (int)floorf(((at.x0 + at.x1) * 0.5f - home.x0) / side);
        const float from = s_drawn.square[i].from, across = s_drawn.square[i].across;
        Test_Check(s_drawn.square[i].alpha == GRID_LIGHT, "every column is drawn with the light of the grid");
        Test_Check(fabsf(across / (float)PICTURE - (at.x1 - at.x0) / side) <= 2.0f / side, "a cut square keeps its shape");
        const float inner = column < 0 ? (float)PICTURE - from - across : from;
        Test_Check(fabsf(inner) <= 1e-3f, "and is cut on the side of the steel");
        Test_Check(at.x1 > x, "the walk goes on");
        x = at.x1;
        walked++;
    }
    Test_Check(x == end && walked >= 3, "the squares end with the glass, behind the steel");
}

/**
 * The squares of character select at one size: they run from one edge of the glass to the other, behind consoles 100 by 217
 * cells large.
 * @param w Window width.
 * @param h Window height.
 */
static void check_squares(float w, float h) {
    const MwuiRect grid = s_drawn.span[picture_of(UI_ART_CELL)];
    const MwuiRect glass_left = square_of((MwuiCells){90, 8, 0, 204}, SIDE_LEFT, w, h);
    const MwuiRect glass_right = square_of((MwuiCells){195, 8, 0, 204}, SIDE_RIGHT, w, h);
    const MwuiRect left = s_drawn.span[picture_of(UI_ART_CONSOLE_LEFT)], right = s_drawn.span[picture_of(UI_ART_CONSOLE_RIGHT)];
    Test_Check(same_box(grid, (MwuiRect){glass_left.x0, glass_left.y0, glass_right.x0, glass_left.y1}, 1.0f),
               "the squares cover the glass from edge to edge");
    check_columns(w, h);
    Test_Check(fabsf((left.x1 - left.x0) * 217.0f - (left.y1 - left.y0) * 100.0f) <= 317.0f &&
                   fabsf((right.x1 - right.x0) * 217.0f - (right.y1 - right.y0) * 100.0f) <= 317.0f,
               "both consoles stay 100 by 217");
    Test_Check(grid.x0 < left.x1 && grid.x1 > right.x0, "the squares run on behind both consoles");
}

/**
 * A veil covers each side from the console inward and stops at the last column that keeps its light. A window with no room
 * past that column draws none.
 * @param clear The columns beside each side of the grid that keep their light.
 * @param w Window width.
 * @param h Window height.
 */
static void check_veils(int clear, float w, float h) {
    static const float edges[2] = {91.0f, 193.0f};
    for (int side = 0; side < 2; side++) {
        const float out = 34.0f * (float)clear * (side == 0 ? -1.0f : 1.0f);
        const MwuiRect middle = square_of((MwuiCells){edges[side] + out, 8, 0, 204}, SIDE_MIDDLE, w, h);
        const MwuiRect outer = square_of((MwuiCells){edges[side], 8, 0, 204}, side == 0 ? SIDE_LEFT : SIDE_RIGHT, w, h);
        const MwuiRect want = side == 0 ? (MwuiRect){outer.x0, outer.y0, middle.x0, outer.y1}
                                        : (MwuiRect){middle.x0, middle.y0, outer.x0, middle.y1};
        const bool room = want.x1 - want.x0 >= 1.0f;
        Test_Check(room ? same_box(s_drawn.veil[side], want, 1.0f) : s_drawn.veil[side].x1 <= s_drawn.veil[side].x0,
                   "a veil runs from its console to the first column that keeps its light and no further");
    }
}

/**
 * Character select and weapon select with every seat taken on wide, odd and tall windows: the rock shows in the pane between
 * the consoles and nowhere else, the consoles keep their shape at its two sides without meeting, what stands between them
 * stays clear of the racks and no row leaves the window.
 * @param assets The assets.
 */
static void check_widescreen(const UI_Assets *assets) {
    static const float sizes[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}, {1920, 1080}, {1920, 810}, {640, 480}, {3840, 1080},
                                      {3344, 2074}, {1920, 1200}};
    static const int owners[] = {UI_SELECT_OWNER_CHARACTER, UI_SELECT_OWNER_EQUIPMENT};
    memset(&s_game, 0, sizeof s_game);
    for (int i = 0; i < UI_SELECT_ROSTER; i++)
        s_game.open[i] = true;
    for (int i = 0; i < SELECT_CORNERS; i++) {
        s_game.seat[i] = (UI_SelectSeat){.seated = true, .choosing = true, .cell = 4 * i, .costumes = 3};
        s_game.loadout[i] = (UI_SelectLoadout){.seated = true, .choosing = true, .badge = {WEAPON_ICON_WARHAMMER, 169, 171, 179, 154, 152}};
    }
    for (size_t p = 0; p < sizeof owners / sizeof owners[0]; p++) {
        open_page(owners[p]);
        for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
            const float w = sizes[s][0], h = sizes[s][1];
            const float extra = owners[p] == UI_SELECT_OWNER_EQUIPMENT ? racks_in(w, h) : 0.0f;
            memset(&s_drawn, 0, sizeof s_drawn);
            Test_Check(UI_SceneEmit(assets, &k_api, w, h) == MOTECH_OK, "the page draws");
            const MwuiRect pane_left = square_of((MwuiCells){90 + extra, 8, 0, 204}, SIDE_LEFT, w, h);
            const MwuiRect pane_right = square_of((MwuiCells){195 - extra, 8, 0, 204}, SIDE_RIGHT, w, h);
            Test_Check(same_box(s_drawn.rock, (MwuiRect){pane_left.x0, pane_left.y0, pane_right.x0, pane_right.y1}, 1.0f),
                       "the rock shows between the consoles alone");
            check_spans(UI_ART_CONSOLE_LEFT, (MwuiCells){2, 2, 100 + extra, 217}, SIDE_LEFT, w, h);
            check_spans(UI_ART_CONSOLE_RIGHT, (MwuiCells){182 - extra, 2, 100 + extra, 217}, SIDE_RIGHT, w, h);
            Test_Check(s_drawn.span[picture_of(UI_ART_CONSOLE_LEFT)].x1 < s_drawn.span[picture_of(UI_ART_CONSOLE_RIGHT)].x0,
                       "the consoles do not meet");
            /* The picture of a console starts two cells in from the edge of its page, so more than that is an unused bar. */
            const float edge = 2.0f * fminf(w / 284.0f, h / 222.0f) + 1.0f;
            Test_Check(s_drawn.span[picture_of(UI_ART_CONSOLE_LEFT)].x0 <= edge &&
                           s_drawn.span[picture_of(UI_ART_CONSOLE_RIGHT)].x1 >= w - edge,
                       "the consoles stand at the two edges of the window");
            /* the racks end at cell 85 on the left and start at cell 199 on the right */
            const float inner_left = square_of((MwuiCells){85 + extra, 0, 0, 0}, SIDE_LEFT, w, h).x0;
            const float inner_right = square_of((MwuiCells){199 - extra, 0, 0, 0}, SIDE_RIGHT, w, h).x0;
            if (owners[p] == UI_SELECT_OWNER_CHARACTER) {
                const MwuiRect grid = s_drawn.span[picture_of(UI_ART_CELL)];
                Test_Check(grid.x0 > inner_left && grid.x1 < inner_right, "the portrait grid stands between the racks");
                check_squares(w, h);
                check_veils(0, w, h);
            } else {
                for (int i = 0; i < SELECT_CORNERS; i++) {
                    MwuiRect item;
                    Test_Check(UI_SelectViewportRect(UI_SELECT_ID_EQUIP_ITEM_VIEW + i, w, h, &item) == MOTECH_OK &&
                                   item.x0 > inner_left && item.x1 < inner_right,
                               "the item turns between the racks");
                }
            }
            UI_SceneRow rows[MAX_IDS];
            const int count = UI_SceneRows(UI_LAYER_MENU, rows, MAX_IDS);
            Test_Check(count > 0, "the page lists its rows");
            for (int i = 0; i < count; i++)
                Test_Check(rows[i].x0 >= 0.0f && rows[i].y0 >= 0.0f && rows[i].x1 <= 1.0f && rows[i].y1 <= 1.0f,
                           "no row is clipped off the window");
        }
    }
}

/** Sends an event of the pointer at a point given as fractions of a full HD window and gives the action the page answers. */
static MwuiAction point_with(MoTechPointerEventKind kind, float fx, float fy) {
    static uint64_t serial = 1000;
    const MoTechPointerButton button = kind == MOTECH_POINTER_BACK ? MOTECH_POINTER_SECONDARY : MOTECH_POINTER_PRIMARY;
    const MoTechPointerEvent event = {.serial = ++serial, .kind = kind, .button = button, .point = {fx * 1920.0f, fy * 1080.0f}};
    s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
    Test_Check(UI_ScreenPointer(&event, 1920.0f, 1080.0f) == MOTECH_OK, "the pointer is taken");
    return s_action;
}

/** Presses the primary button, which turns a choice at once. */
static MwuiAction press_at(float fx, float fy) {
    return point_with(MOTECH_POINTER_PRESS, fx, fy);
}

/** The name of the fighter stands on its plate with nothing to press, since the grid chooses it. */
static void check_name_plate(MwuiRect bay) {
    UI_SceneRow row;
    MwuiRect plate = {0};
    Test_Check(fills_in(bay, CHOICE_PLATE, &plate) == 1 && fabsf(plate.x0 - bay.x0) < 1.1f && fabsf(plate.x1 - bay.x1) < 1.1f &&
                   plate.y0 > 0.5f * (bay.y0 + bay.y1) && plate.y1 <= bay.y1 + 1.1f,
               "the name has a plate along the foot of the window");
    Test_Check(!row_of(UI_SELECT_ID_CHARACTER_ROW, &row) && !row_of(UI_SELECT_ID_CHARACTER_TAKE, &row), "with no arrow and nothing to press");
}

/** The character page: steel consoles, the unlocked portraits, a cursor and badges for each seat and glass on a free one. */
static void check_characters(const UI_Assets *assets) {
    memset(&s_game, 0, sizeof s_game);
    s_game.open[0] = s_game.open[1] = s_game.open[5] = s_game.open[7] = true;
    s_game.seat[0] = (UI_SelectSeat){.seated = true, .choosing = true, .cell = 0, .costume = 1, .costumes = 3};
    open_page(UI_SELECT_OWNER_CHARACTER);
    draw_everywhere(assets, "character select with one player");
    Test_Check(shows(UI_ART_CONSOLE_LEFT) && shows(UI_ART_CONSOLE_RIGHT) && shows(UI_ART_GLASS_LEFT) && shows(UI_ART_GLASS_RIGHT),
               "the steel bays stand on both sides of the glass");
    /* At 1920 by 1080 the squares cover the glass, which is 105 cells and all the room the window has beside the menu grid
     * wide and 204 cells high. The squares at its ends are drawn in bands, so their pixels are counted and not their quads. */
    const long square = picture_of(UI_ART_CELL);
    const float cell = 1080.0f / 222.0f, glass = (105.0f + 1920.0f / cell - 284.0f) * 204.0f;
    Test_Check(fabsf(s_drawn.area[square] / (cell * cell) - glass) < 0.01f * glass, "the squares cover the glass once");
    Test_Check(s_drawn.most[square] == 80, "no square is stronger than those of the grid");
    Test_Check(s_drawn.alphas[square][3], "the squares clear with the glass at its ends");
    Test_Check(!shows("0100") && !shows("0101"), "no strap draws the cartridge's C-up medallion");
    Test_Check(shows("0035") && shows("0022") && shows("0032") && shows("0027") && shows(UI_ART_PORTRAIT_RANDOM) && !shows("0021"),
               "the unlocked characters and the question mark have their portraits and a locked one has none");
    Test_Check(s_drawn.picture[picture_of(k_cursor)] == 1, "each seated player has a cursor");
    MwuiRect wide_bay, mark = {0};
    Test_Check(UI_SelectViewportRect(UI_SELECT_ID_CHARACTER_VIEW, 1920.0f, 1080.0f, &wide_bay) == MOTECH_OK &&
                   fills_in(wide_bay, colour_of(0), &mark) == 1 && !shows("0160") && !shows("0161"),
               "the bar of the player stands in the bay, which covers the rack");
    check_name_plate(wide_bay);
    check_view(UI_SELECT_ID_CHARACTER_VIEW);
    UI_SceneRow row;
    Test_Check(!row_of(UI_SELECT_ID_CHARACTER_VIEW + 1, &row), "a free seat has glass and no 3D");
    check_scanlines();
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == UI_SELECT_ID_CHARACTER_CELL, "the cursor starts on the player's character");
    check_reach(UI_SELECT_ID_CHARACTER_CELL);
    Test_Check(UI_ScreenInput(MWUI_IN_DOWN, 0, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_FOCUS &&
                   s_action.id == UI_SELECT_ID_CHARACTER_RANDOM && s_action.seat == 0,
               "down from the first character is the question mark");
    s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
    Test_Check(UI_ScreenInput(MWUI_IN_OPTIONS, 0, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_ACTIVATE &&
                   s_action.id == UI_SELECT_ID_CATEGORY && s_action.seat == 0,
               "the options input turns the category with the straps off");
    s_game.cursor[0] = UI_SELECT_ID_CHARACTER_RANDOM; /* as the game keeps it */
    Test_Check(UI_ScreenRefresh(UI_SELECT_OWNER_CHARACTER) == MOTECH_OK &&
                   UI_SceneFocus(UI_LAYER_MENU) == UI_SELECT_ID_CHARACTER_RANDOM,
               "a refresh leaves the cursor on the question mark");
    s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
    Test_Check(UI_ScreenInput(MWUI_IN_DOWN, 1, 0.0f, 0.0f) == MOTECH_OK && UI_ScreenInput(MWUI_IN_BACK, 3, 0.0f, 0.0f) == MOTECH_OK &&
                   s_action.kind == MWUI_ACT_NONE,
               "a pad with no seat does nothing");
    s_game.cursor[0] = UI_SELECT_ID_NONE;

    for (int i = 0; i < UI_SELECT_ROSTER; i++)
        s_game.open[i] = true;
    for (int i = 0; i < SELECT_CORNERS; i++)
        s_game.seat[i] = (UI_SelectSeat){.seated = true, .choosing = true, .cell = 4 * i, .costumes = 3};
    open_page(UI_SELECT_OWNER_CHARACTER);
    draw_everywhere(assets, "character select with four players and every character");
    for (int i = 0; i < SELECT_CORNERS; i++) {
        Test_Check(s_drawn.picture[picture_of(k_cursor)] == SELECT_CORNERS, "four players have four cursors");
        check_view(UI_SELECT_ID_CHARACTER_VIEW + i);
    }
    check_reach(UI_SELECT_ID_CHARACTER_CELL);
    check_seat_cursors();
}

/** The pictures of the glass panel in the order of their keys. */
enum { PANEL_LINE = 0, PANEL_LINE_SMALL, PANEL_BAR, PANEL_BAR_LIT, PANEL_LEFT, PANEL_RIGHT, PANEL_LIT_LEFT, PANEL_LIT_RIGHT };
/** The gold of an outline, which no option of the page may have. */
enum { OUTLINE = 0xEE9C00 };

/** Draws the page at full HD and forgets the draw before. */
static void draw_page(const UI_Assets *assets) {
    memset(&s_drawn, 0, sizeof s_drawn);
    Test_Check(UI_SceneEmit(assets, &k_api, 1920.0f, 1080.0f) == MOTECH_OK, "the page draws");
}

/** Counts the solid quads of black at an alpha that lie on the middle of a box. */
static int darks_on(MwuiRect box, int alpha) {
    const float x = 0.5f * (box.x0 + box.x1), y = 0.5f * (box.y0 + box.y1);
    int found = 0;
    for (int i = 0; i < s_drawn.fills; i++) {
        const MwuiRect at = s_drawn.fill[i].at;
        const bool on = x >= at.x0 && x < at.x1 && y >= at.y0 && y < at.y1;
        found += on && s_drawn.fill[i].rgb == 0 && s_drawn.fill[i].alpha == alpha;
    }
    return found;
}

/** Moves the panels by a time in ticks of the test. */
static void step_panels(int steps) {
    for (int i = 0; i < steps; i++)
        Test_Check(UI_SelectStep(MENU_STEP) == MOTECH_OK, "the panel moves");
}

/** The steps a panel takes for each of its motions, and one more. */
enum { STEPS_PANEL = 5 };

/** One player who chooses for a bot in the corner under the grid while the others are ready. */
static void seat_ready_and_one(int one, SelectStep step) {
    memset(&s_game, 0, sizeof s_game);
    for (int i = 0; i < UI_SELECT_ROSTER; i++)
        s_game.open[i] = true;
    for (int i = 0; i < SELECT_CORNERS; i++)
        s_game.seat[i] = (UI_SelectSeat){.seated = true, .choosing = i == one, .step = i == one ? step : SELECT_STEP_DONE, .cell = i, .costumes = 3,
                                         .leveled = i > 0, .level = 1, .name = "TUROK"};
    s_game.teams = 4;
    s_drives[0] = one;
}

/** The panel opens over the page once a character is taken, darkens the ready bays and the grid with it, takes no press on its way and
 * gives the light back as it folds. The 3D of a dark bay stays on the page all the time. */
static void check_panel_way(const UI_Assets *assets) {
    enum { BOT = 3 };
    const MwuiRect grid = {900.0f, 800.0f, 1020.0f, 860.0f};
    MwuiRect bay[SELECT_CORNERS];
    UI_SceneRow row;
    seat_ready_and_one(BOT, SELECT_STEP_FIGHTER);
    open_page(UI_SELECT_OWNER_CHARACTER);
    draw_page(assets);
    for (int i = 0; i < SELECT_CORNERS; i++) {
        Test_Check(UI_SelectViewportRect(UI_SELECT_ID_CHARACTER_VIEW + i, 1920.0f, 1080.0f, &bay[i]) == MOTECH_OK, "every seat has a bay");
        Test_Check(darks_on(bay[i], WAITING_DIM) == 0, "with no panel every bay has its light");
    }
    Test_Check(s_drawn.panel[PANEL_LINE] == 0 && s_drawn.panel[PANEL_LINE_SMALL] == 0, "no panel stands over the choice of the character");

    s_game.seat[BOT].step = SELECT_STEP_SKIN;
    Test_Check(UI_ScreenRefresh(UI_SELECT_OWNER_CHARACTER) == MOTECH_OK, "the character is taken");
    for (int i = 0; i < STEPS_PANEL; i++) {
        s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
        Test_Check(UI_ScreenInput(MWUI_IN_RIGHT, 0, 0.0f, 0.0f) == MOTECH_OK && UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.0f, 0.0f) == MOTECH_OK &&
                       s_action.kind == MWUI_ACT_NONE,
                   "a panel on its way takes no press");
        step_panels(1);
        draw_page(assets);
        for (int seat = 0; seat < SELECT_CORNERS; seat++)
            Test_Check(row_of(UI_SELECT_ID_CHARACTER_VIEW + seat, &row), "every fighter keeps its 3D");
    }
    Test_Check(s_drawn.panel[PANEL_LINE] == 1 && s_drawn.panel[PANEL_BAR] == 1 && s_drawn.panel[PANEL_LEFT] == 1 && s_drawn.panel[PANEL_RIGHT] == 1,
               "it stands with its line, its bar and two arrows");
    for (int seat = 0; seat < SELECT_CORNERS; seat++)
        Test_Check(darks_on(bay[seat], WAITING_DIM) == (seat != BOT), "black at the alpha of weapon select lies over the ready bays alone");
    Test_Check(darks_on(grid, WAITING_DIM) == 1, "and over the grid");
    Test_Check(UI_ScreenInput(MWUI_IN_RIGHT, 0, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_ADJUST, "a panel that stands turns");

    s_game.seat[BOT].step = SELECT_STEP_TEAM;
    Test_Check(UI_ScreenRefresh(UI_SELECT_OWNER_CHARACTER) == MOTECH_OK, "the skin is taken");
    step_panels(2);
    draw_page(assets);
    Test_Check(s_drawn.panel[PANEL_LINE] == 1 && darks_on(grid, WAITING_DIM) == 1, "the next row comes on glass that stands, in the same dark");
    step_panels(STEPS_PANEL);

    s_game.seat[BOT].step = SELECT_STEP_FIGHTER;
    Test_Check(UI_ScreenRefresh(UI_SELECT_OWNER_CHARACTER) == MOTECH_OK, "back closes it");
    step_panels(1);
    draw_page(assets);
    Test_Check(s_drawn.panel[PANEL_LINE] == 1 && darks_on(bay[0], WAITING_DIM) == 0, "the panel folds while the light comes back");
    step_panels(STEPS_PANEL);
    draw_page(assets);
    Test_Check(s_drawn.panel[PANEL_LINE] == 0 && darks_on(grid, WAITING_DIM) == 0, "and is gone");
    draw_everywhere(assets, "character select after a panel");
    s_drives[0] = 0;
    memset(&s_game, 0, sizeof s_game);
}

/** Two who choose at once have a panel each in their own bay over a grid that keeps its light. The pointer is held by the panel of its
 * player, and a press outside closes that one alone while the others go on. */
static void check_panels_apart(const UI_Assets *assets) {
    const MwuiRect grid = {900.0f, 800.0f, 1020.0f, 860.0f};
    MwuiRect bay[SELECT_CORNERS];
    seat_ready_and_one(0, SELECT_STEP_SKIN);
    s_game.seat[1].choosing = true;
    s_game.seat[1].step = SELECT_STEP_TEAM;
    s_game.seat[2].choosing = true;
    s_game.seat[2].step = SELECT_STEP_FIGHTER;
    open_page(UI_SELECT_OWNER_CHARACTER);
    draw_everywhere(assets, "character select with two panels");
    for (int i = 0; i < SELECT_CORNERS; i++)
        Test_Check(UI_SelectViewportRect(UI_SELECT_ID_CHARACTER_VIEW + i, 1920.0f, 1080.0f, &bay[i]) == MOTECH_OK, "every seat has a bay");
    Test_Check(s_drawn.panel[PANEL_LINE] == 0 && s_drawn.panel[PANEL_LINE_SMALL] == 2, "each has its own small panel");
    Test_Check(darks_on(bay[3], WAITING_DIM) == 1 && darks_on(bay[0], WAITING_DIM) == 0 && darks_on(bay[1], WAITING_DIM) == 0 &&
                   darks_on(bay[2], WAITING_DIM) == 0 && darks_on(grid, WAITING_DIM) == 0,
               "the one who is ready is dark, and the grid is light for the one who still chooses there");
    UI_SceneRow cell;
    Test_Check(row_of(UI_SELECT_ID_CHARACTER_CELL + 4, &cell), "a portrait stands beside them");
    const float x = 0.5f * (cell.x0 + cell.x1), y = 0.5f * (cell.y0 + cell.y1);
    Test_Check(point_with(MOTECH_POINTER_MOVE, x, y).kind == MWUI_ACT_NONE, "the pointer takes no portrait past the panel of its player");
    const MwuiAction left = press_at(x, y);
    Test_Check(left.kind == MWUI_ACT_BACK && left.seat == 0, "a press there closes that panel");
    Test_Check(point_with(MOTECH_POINTER_RELEASE, x, y).kind == MWUI_ACT_NONE, "and picks nothing as it is let go");
    Test_Check(UI_ScreenInput(MWUI_IN_RIGHT, 2, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_FOCUS && s_action.seat == 2,
               "the pad of another player walks the grid meanwhile");
    Test_Check(UI_ScreenInput(MWUI_IN_RIGHT, 1, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_ADJUST && s_action.id == UI_SELECT_ID_CHARACTER_ROW + 1,
               "and that of a third turns its own panel");
    s_drives[0] = 0;
    memset(&s_game, 0, sizeof s_game);
}

/** Which places of the fake cast did not load. */
static bool s_hidden[CAST];

static bool hidden_at(int place) {
    return s_hidden[place];
}

/** Moves seat 0 to a square as the game does: a focus on a square chooses its character. */
static void take(int id) {
    s_game.cursor[0] = UI_SELECT_ID_NONE;
    if (id >= UI_SELECT_ID_PACK_CELL)
        s_game.seat[0].cell = UI_SELECT_ROSTER + id - UI_SELECT_ID_PACK_CELL;
    else if (id >= UI_SELECT_ID_CHARACTER_CELL && id < UI_SELECT_ID_CHARACTER_CELL + UI_SELECT_ROSTER)
        s_game.seat[0].cell = id - UI_SELECT_ID_CHARACTER_CELL;
    else
        s_game.cursor[0] = id;
    Test_Check(UI_ScreenRefresh(UI_SELECT_OWNER_CHARACTER) == MOTECH_OK, "the page follows the cursor");
}

/** Tells whether a row has an area on the screen. */
static bool on_screen(int id) {
    UI_SceneRow row;
    return row_of(id, &row) && row.focusable && row.x1 > row.x0 && row.x0 >= 0.0f && row.x1 <= 1.0f;
}

/**
 * Walks seat 0 once around a row of the ring.
 * @param start The id the walk starts from and comes back to.
 * @param way MWUI_IN_LEFT or MWUI_IN_RIGHT.
 * @param seen Set for every id the walk stands on.
 * @return The squares of the row.
 */
static int walk_row(int start, MwuiInput way, bool seen[MAX_IDS]) {
    int at = start, count = 0;
    take(start);
    do {
        s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
        Test_Check(UI_ScreenInput(way, 0, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_FOCUS, "a row leads on");
        at = s_action.id;
        Test_Check(at >= 0 && at < MAX_IDS, "to a square");
        take(at);
        Test_Check(on_screen(at), "the ring turns until the square under the cursor is on the screen");
        seen[at] = true;
        count++;
    } while (at != start && count < MAX_IDS);
    Test_Check(at == start, "and the last square leads back to the first");
    return count;
}

/** Sets the game to a whole roster and a cast, with four seats, the first on the first character. */
static void cast_game(int packs) {
    memset(&s_game, 0, sizeof s_game);
    memset(s_hidden, 0, sizeof s_hidden);
    for (int i = 0; i < UI_SELECT_ROSTER; i++)
        s_game.open[i] = true;
    s_game.packs = packs;
    s_game.pack_hidden = hidden_at;
    s_game.named = -1;
    for (int i = 0; i < SELECT_CORNERS; i++)
        s_game.seat[i] = (UI_SelectSeat){.seated = true, .choosing = true, .cell = 9, .costumes = 1};
}

/** Every portrait of a pack character of the last draw stands on a grey tile of its own, and nobody else has one. */
static void check_tiles(int least) {
    Test_Check(s_drawn.icons >= least && s_drawn.tiles == s_drawn.icons, "there is one tile for each portrait of a pack character");
    for (int i = 0; i < PORTRAITS; i++) {
        const bool drawn = s_drawn.icon[i].x1 > s_drawn.icon[i].x0;
        Test_Check(!drawn || s_drawn.backed[i], "it lies right under its portrait, as large and as faded");
    }
}

/** The fills of one colour in the last draw. */
static int fills_of(uint32_t rgb) {
    int count = 0;
    for (int i = 0; i < s_drawn.fills; i++)
        count += s_drawn.fill[i].rgb == rgb;
    return count;
}

/** Draws the page at a size and gives the ring the tick that fits it to the window. */
static void show_at(const UI_Assets *assets, float w, float h) {
    Test_Check(UI_SceneEmit(assets, &k_api, w, h) == MOTECH_OK && UI_SelectStep(MENU_STEP) == MOTECH_OK, "the ring fits the window");
    memset(&s_drawn, 0, sizeof s_drawn);
    Test_Check(UI_SceneEmit(assets, &k_api, w, h) == MOTECH_OK, "the page draws");
}

/** Turns the open ring by a column and tells how often the shift cue was heard, the only sound of a turn. */
static int shift_cues(void) {
    UI_SceneStep(MENU_STEP, nullptr);
    (void)UI_SceneTakeSounds();
    UI_SelectStateGet()->ring.turn += 1;
    Test_Check(UI_ScreenRefresh(UI_SELECT_OWNER_CHARACTER) == MOTECH_OK, "the ring turns");
    UI_SceneStep(MENU_STEP, nullptr); /* a step hands what was raised to the mixer */
    const MenuSounds sounds = UI_SceneTakeSounds();
    int cues = 0;
    for (int i = 0; i < sounds.count; i++) {
        Test_Check(sounds.sound[i] != MENU_SOUND_FIGHTER, "a turn moves no cursor");
        cues += sounds.sound[i] == MENU_SOUND_TURN;
    }
    return cues;
}

/** Steps the open page until its ring stands. */
static void settle_ring(void) {
    for (int i = 0; i < 2 * STEPS_BAY_IN; i++)
        Test_Check(UI_SelectStep(MENU_STEP) == MOTECH_OK, "the ring settles");
}

/**
 * A shift of the ring of character select is heard, and one that follows at once is not.
 * @param assets The assets.
 */
static void check_shift_sound(const UI_Assets *assets) {
    cast_game(CAST);
    open_page(UI_SELECT_OWNER_CHARACTER);
    show_at(assets, 1920.0f, 1080.0f);
    settle_ring(); /* the fit to the window may have shifted it */
    Test_Check(shift_cues() == 1, "a shift is heard");
    Test_Check(shift_cues() == 0, "one that follows at once is not");
    settle_ring();
    Test_Check(shift_cues() == 1, "a later one is");
    memset(&s_game, 0, sizeof s_game);
}

/** Tells whether a square starts within a pixel of a place in a row of squares. */
static bool square_near(float x, float y) {
    for (int i = 0; i < s_drawn.squares; i++) {
        const MwuiRect at = s_drawn.square[i].at;
        if (fabsf(at.x0 - x) <= 1.01f && at.y0 <= y && at.y1 > y)
            return true;
    }
    return false;
}

/** The pack portraits seen on their way across the question mark. */
static int s_crossed;

/**
 * Checks that the question mark stands in its place, drawn once and before everything that slides and the steel, so all of that
 * lies in front of it.
 * @param w Window width.
 * @param h Window height.
 */
static void check_random_behind(float w, float h) {
    const MwuiCells cells = {91 + 34 * SELECT_RANDOM_COLUMN + 2, 8 + 34 * SELECT_RANDOM_ROW + 2, 30, 30};
    Test_Check(s_drawn.randoms == 1 && same_box(s_drawn.span[picture_of(UI_ART_PORTRAIT_RANDOM)], square_of(cells, SIDE_MIDDLE, w, h), 1.01f),
               "the question mark stands still");
    Test_Check(s_drawn.random_at < s_drawn.square_at, "the squares and their borders are drawn over the question mark");
    Test_Check(s_drawn.random_at < s_drawn.portrait_at, "and so are the fighters");
    Test_Check(s_drawn.random_at < s_drawn.steel_at, "and the steel");
}

/**
 * Checks one frame of a slide: the squares cover the glass from edge to edge, and each whole portrait stands in the middle of one.
 * @param w Window width.
 * @param h Window height.
 * @return Whether the squares stand off their places at rest.
 */
static bool check_slide_frame(float w, float h) {
    const MwuiRect home = square_of((MwuiCells){91, 127, 34, 34}, SIDE_MIDDLE, w, h);
    const float cell = (home.x1 - home.x0) / 34.0f, end = floorf(square_of((MwuiCells){195, 0, 0, 0}, SIDE_RIGHT, w, h).x0 + 0.5f);
    const float start = floorf(square_of((MwuiCells){90, 0, 0, 0}, SIDE_LEFT, w, h).x0 + 0.5f);
    for (float x = start; x < end;) {
        const int i = square_from(x, home.y0);
        Test_Check(i >= 0 && s_drawn.square[i].at.x1 > x && s_drawn.square[i].at.x1 <= end, "no bare glass shows during a slide");
        x = s_drawn.square[i].at.x1;
    }
    check_random_behind(w, h);
    const MwuiRect middle = square_of((MwuiCells){91 + 34 * SELECT_RANDOM_COLUMN, 8 + 34 * SELECT_RANDOM_ROW, 34, 34}, SIDE_MIDDLE, w, h);
    int whole = 0;
    for (int i = 0; i < CAST; i++) {
        const MwuiRect at = s_drawn.icon[i];
        const float x = at.x0 - 2.0f * cell, y = 0.5f * (at.y0 + at.y1);
        Test_Check(at.x1 - at.x0 <= 30.0f * cell + 1.01f, "a fighter is one picture, also on its way past the question mark");
        if (fabsf(at.x1 - at.x0 - 30.0f * cell) > 1.01f || x < start)
            continue;
        /* past the question mark a portrait crosses two squares while its own crosses one */
        if (y > middle.y0 && y < middle.y1 && fabsf(x - middle.x0) < 34.0f * cell - 1.01f) {
            s_crossed++;
            continue;
        }
        whole++;
        Test_Check(square_near(x, y), "the square of a portrait moves with it");
    }
    Test_Check(whole >= SELECT_RING_ROWS, "whole portraits are on the glass during a slide");
    return !square_near(home.x0, home.y0);
}

/**
 * The squares of the grid slide with the portraits, by one column and by several, either way, and come to rest at their places.
 * @param assets The assets.
 */
static void check_grid_slides(const UI_Assets *assets) {
    static const float sizes[][2] = {{1024.0f, 768.0f}, {1920.0f, 1080.0f}, {2560.0f, 1080.0f}};
    static const int turns[] = {1, -1, 3}; /* from a part of the ring that holds pack characters alone */
    const int frames = (int)lround(GRID_SHIFT_SECONDS / MENU_STEP);
    cast_game(CAST);
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
        const float w = sizes[s][0], h = sizes[s][1];
        open_page(UI_SELECT_OWNER_CHARACTER);
        show_at(assets, w, h);
        UI_SelectStateGet()->ring.turn = 6;
        Test_Check(UI_ScreenRefresh(UI_SELECT_OWNER_CHARACTER) == MOTECH_OK, "the ring turns");
        settle_ring();
        for (size_t t = 0; t < sizeof turns / sizeof turns[0]; t++) {
            UI_SelectStateGet()->ring.turn += turns[t];
            Test_Check(UI_ScreenRefresh(UI_SELECT_OWNER_CHARACTER) == MOTECH_OK, "the ring turns");
            int off = 0;
            s_crossed = 0;
            for (int frame = 0; frame < frames; frame++) {
                memset(&s_drawn, 0, sizeof s_drawn);
                Test_Check(UI_SceneEmit(assets, &k_api, w, h) == MOTECH_OK, "a frame of the slide draws");
                off += check_slide_frame(w, h);
                Test_Check(UI_SelectStep(MENU_STEP) == MOTECH_OK, "the ring slides on");
            }
            Test_Check(off >= 3, "the squares leave their places on the way");
            Test_Check(s_crossed > 0, "a fighter crosses the question mark in front of it");
            settle_ring();
            show_at(assets, w, h);
            Test_Check(!check_slide_frame(w, h), "and stand at them again");
            check_squares(w, h);
        }
    }
    memset(&s_game, 0, sizeof s_game);
}

/**
 * The cursor on the question mark stands behind the grid with it.
 * @param assets The assets.
 */
static void check_random_cursor(const UI_Assets *assets) {
    cast_game(CAST);
    s_game.cursor[0] = UI_SELECT_ID_CHARACTER_RANDOM;
    open_page(UI_SELECT_OWNER_CHARACTER);
    show_at(assets, 1920.0f, 1080.0f);
    settle_ring();
    show_at(assets, 1920.0f, 1080.0f);
    check_random_behind(1920.0f, 1080.0f);
    Test_Check(s_drawn.cursor_at > s_drawn.random_at && s_drawn.cursor_at < s_drawn.square_at, "its cursor is drawn under the squares");
    memset(&s_game, 0, sizeof s_game);
}

/**
 * Nothing but the title stands under the grid of a ring that turns: no fill and nothing that takes a press.
 * @param assets The assets, with a cast on show that no window holds whole.
 */
static void check_under_grid(const UI_Assets *assets) {
    static const float sizes[][2] = {{1024.0f, 768.0f}, {1920.0f, 1080.0f}, {2560.0f, 1080.0f}};
    Test_Text(s_game.named_title, sizeof s_game.named_title, "SCOUT");
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
        const float w = sizes[s][0], h = sizes[s][1];
        const MwuiRect strip = square_of((MwuiCells){91, 212, 102, 10}, SIDE_MIDDLE, w, h);
        s_words_in = strip;
        s_game.named = -1;
        open_page(UI_SELECT_OWNER_CHARACTER);
        show_at(assets, w, h);
        Test_Check(s_drawn.words.x1 <= s_drawn.words.x0, "no prompt stands where the title goes");
        s_game.named = 0;
        Test_Check(UI_ScreenRefresh(UI_SELECT_OWNER_CHARACTER) == MOTECH_OK, "a cursor names a character");
        show_at(assets, w, h);
        Test_Check(s_drawn.tab_at[0] > 0 && s_drawn.tab_at[1] > 0, "the ring turns");
        Test_Check(s_drawn.words.x1 > s_drawn.words.x0, "the title stands under the grid");
        for (int i = 0; i < s_drawn.fills; i++) {
            const MwuiRect at = s_drawn.fill[i].at;
            /* the band of the prompts runs the whole width of the window behind the title */
            const bool band = at.x0 <= 0.0f && at.x1 >= w;
            const bool apart = at.x1 <= strip.x0 || at.x0 >= strip.x1 || at.y1 <= strip.y0 + 1.0f;
            Test_Check(band || apart, "no square is drawn under the grid");
        }
        UI_SceneRow rows[MAX_IDS];
        const int count = UI_SceneRows(UI_LAYER_MENU, rows, MAX_IDS);
        for (int i = 0; i < count; i++) {
            const float x = 0.5f * (rows[i].x0 + rows[i].x1) * w, y = 0.5f * (rows[i].y0 + rows[i].y1) * h;
            Test_Check(!rows[i].focusable || x < strip.x0 || x > strip.x1 || y < strip.y0, "nothing under the grid takes a press");
        }
    }
    s_words_in = (MwuiRect){0};
    s_game.named = -1;
}

/**
 * The tabs of a ring stand under the steel at both sides of the window at every shape of it, and one lights up under the pointer.
 * @param assets The assets, with a cast on show that no window holds whole.
 */
static void check_tabs(const UI_Assets *assets) {
    static const float sizes[][2] = {{1024.0f, 768.0f}, {1920.0f, 1080.0f}, {2560.0f, 1080.0f}};
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
        const float w = sizes[s][0], h = sizes[s][1];
        show_at(assets, w, h);
        const MwuiRect left = s_drawn.tab[0], right = s_drawn.tab[1];
        Test_Check(left.x1 > left.x0 && fabsf(left.x0 - (w - right.x1)) <= 1.0f && fabsf(left.x1 - (w - right.x0)) <= 1.0f,
                   "a tab stands at each side");
        Test_Check(s_drawn.tab_at[0] < s_drawn.steel_at && s_drawn.tab_at[1] < s_drawn.steel_at, "and the steel is drawn over both");
        Test_Check(s_drawn.tab[2].x1 <= s_drawn.tab[2].x0 && s_drawn.tab[3].x1 <= s_drawn.tab[3].x0, "neither is lit");
        UI_SceneRow next;
        Test_Check(row_of(UI_SELECT_ID_RING_NEXT, &next), "the right one takes a press");
        const int focus = UI_SceneFocus(UI_LAYER_MENU);
        const MoTechPointerEvent over = {.serial = (uint32_t)s + 1, .kind = MOTECH_POINTER_MOVE,
                                         .point = {0.5f * (next.x0 + next.x1) * w, 0.5f * (next.y0 + next.y1) * h}};
        Test_Check(UI_ScreenPointer(&over, w, h) == MOTECH_OK, "the pointer moves onto it");
        memset(&s_drawn, 0, sizeof s_drawn);
        Test_Check(UI_SceneEmit(assets, &k_api, w, h) == MOTECH_OK && s_drawn.tab[3].x1 > s_drawn.tab[3].x0 &&
                       s_drawn.tab[2].x1 <= s_drawn.tab[2].x0,
                   "it alone lights up");
        Test_Check(UI_SceneFocus(UI_LAYER_MENU) == focus, "and the cursor of the player stays");
        open_page(UI_SELECT_OWNER_CHARACTER);
    }
}

/** Tells whether an id is the button of a square that holds a character. */
static bool is_portrait(int id) {
    const bool roster = id >= UI_SELECT_ID_CHARACTER_CELL && id < UI_SELECT_ID_CHARACTER_CELL + UI_SELECT_ROSTER;
    return roster || id == UI_SELECT_ID_CHARACTER_RANDOM || (id >= UI_SELECT_ID_PACK_CELL && id < UI_SELECT_ID_PACK_CELL + CAST);
}

/**
 * Presses and releases the pointer on a point.
 * @param x The point in pixels.
 * @param y The point in pixels.
 * @param w The width of the window.
 * @param h The height of the window.
 * @return The id of the action it gave.
 */
static int click_at(float x, float y, float w, float h) {
    static uint32_t serial = 100;
    const MoTechPointerEvent press = {.serial = ++serial, .kind = MOTECH_POINTER_PRESS, .button = MOTECH_POINTER_PRIMARY, .point = {x, y}};
    const MoTechPointerEvent release = {.serial = ++serial, .kind = MOTECH_POINTER_RELEASE, .button = MOTECH_POINTER_PRIMARY, .point = {x, y}};
    s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
    Test_Check(UI_ScreenPointer(&press, w, h) == MOTECH_OK && UI_ScreenPointer(&release, w, h) == MOTECH_OK, "a click is taken");
    return s_action.kind != MWUI_ACT_NONE ? s_action.id : UI_SELECT_ID_NONE;
}

/**
 * No tab, no shadow of one and no button of one lies on a whole portrait at any shape of window, and a click on the edge of a portrait
 * beside a tab gives that portrait. The tabs are the narrow ones only where there is no room for the others.
 * @param assets The assets, with a cast on show that no window holds whole.
 */
static void check_tabs_clear(const UI_Assets *assets) {
    static const struct {
        float w, h;
        bool narrow, pressed; /* the tabs are the narrow ones, and something of them takes a press */
    } sizes[] = {{1440.0f, 1080.0f, true, true},   {1024.0f, 768.0f, true, true},   {640.0f, 480.0f, true, true},
                 {1056.0f, 768.0f, true, true},    {1280.0f, 1024.0f, true, false}, {1920.0f, 1200.0f, false, true},
                 {1920.0f, 1080.0f, false, true},  {2560.0f, 1080.0f, false, true}};
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
        const float w = sizes[s].w, h = sizes[s].h;
        open_page(UI_SELECT_OWNER_CHARACTER);
        show_at(assets, w, h);
        Test_Check(s_drawn.tab_at[0] > 0 && s_drawn.tab_at[1] > 0 && s_drawn.narrow == sizes[s].narrow, "the tabs fit the window");
        UI_SceneRow tab[2] = {0}, at, first = {.x0 = 2.0f}, last = {.x1 = -1.0f};
        const bool rows = row_of(UI_SELECT_ID_RING_PREV, &tab[0]) && row_of(UI_SELECT_ID_RING_NEXT, &tab[1]);
        const bool pressed = rows && tab[0].x1 > tab[0].x0 && tab[1].x1 > tab[1].x0;
        Test_Check(pressed == sizes[s].pressed, "a tab that is seen takes a press");
        int first_id = 0, last_id = 0, portraits = 0;
        /* The middle of a tab lies between two rows of portraits, so the clicks go a quarter of its picture lower. */
        const float middle = (0.25f * s_drawn.tab[0].y0 + 0.75f * s_drawn.tab[0].y1) / h;
        for (int id = 0; id < MAX_IDS; id++) {
            if (!is_portrait(id) || !on_screen(id) || !row_of(id, &at))
                continue;
            portraits++;
            Test_Check(s_drawn.tab[0].x1 <= at.x0 * w + 0.01f && s_drawn.tab[1].x0 >= at.x1 * w - 0.01f, "no tab lies on a whole portrait");
            Test_Check(!pressed || (tab[0].x1 * w <= at.x0 * w + 0.01f && tab[1].x0 * w >= at.x1 * w - 0.01f), "and none takes its click");
            if (at.y0 > middle || at.y1 < middle)
                continue;
            if (at.x0 < first.x0)
                first = at, first_id = id;
            if (at.x1 > last.x1)
                last = at, last_id = id;
        }
        Test_Check(portraits >= SELECT_RING_HOME * SELECT_RING_ROWS && first_id != 0 && last_id != 0, "the window shows its whole columns");
        if (pressed) {
            Test_Check(click_at(0.5f * (tab[0].x0 + tab[0].x1) * w, middle * h, w, h) == UI_SELECT_ID_RING_PREV, "the left tab turns back");
            Test_Check(click_at(0.5f * (tab[1].x0 + tab[1].x1) * w, middle * h, w, h) == UI_SELECT_ID_RING_NEXT, "the right tab turns on");
            Test_Check(click_at(first.x0 * w + 0.5f, middle * h, w, h) == first_id, "the first pixel of a portrait gives it");
            Test_Check(click_at(last.x1 * w - 0.5f, middle * h, w, h) == last_id, "and so does the last one of the other side");
        }
    }
    open_page(UI_SELECT_OWNER_CHARACTER);
}

/**
 * A ring the window holds shows nothing that turns it. One past the window has its tabs, a pin stuck to an edge for
 * each seat past it, and takes a swipe. Every seated bay names its character in both.
 * @param assets The assets.
 */
static void check_ring_chrome(const UI_Assets *assets) {
    cast_game(0);
    for (int i = 0; i < SELECT_CORNERS; i++)
        Test_Text(s_game.seat[i].name, sizeof s_game.seat[i].name, "ADON");
    open_page(UI_SELECT_OWNER_CHARACTER);
    show_at(assets, 1024.0f, 768.0f);
    Test_Check(s_drawn.tab_at[0] == 0 && s_drawn.tab_at[1] == 0, "a roster that fits has no tabs");
    Test_Check(fills_of(CHOICE_PLATE) == SELECT_CORNERS, "and every seated bay names its character");

    s_game.seat[3] = (UI_SelectSeat){0};
    Test_Text(s_game.seat[0].name, sizeof s_game.seat[0].name, "LORD OF THE DEAD");
    Test_Text(s_game.seat[1].name, sizeof s_game.seat[1].name, "ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLM");
    Test_Check(UI_ScreenRefresh(UI_SELECT_OWNER_CHARACTER) == MOTECH_OK, "the names refresh");
    show_at(assets, 1024.0f, 768.0f);
    Test_Check(fills_of(CHOICE_PLATE) == SELECT_CORNERS - 1, "a free seat has none and a long name still draws");

    /* 13 columns at 4:3: the window holds the grid alone. */
    cast_game(CAST);
    for (int i = 0; i < SELECT_CORNERS; i++) {
        s_game.seat[i].cell = UI_SELECT_ROSTER;
        Test_Text(s_game.seat[i].name, sizeof s_game.seat[i].name, "SCOUT");
    }
    open_page(UI_SELECT_OWNER_CHARACTER);
    show_at(assets, 1024.0f, 768.0f);
    Test_Check(s_drawn.tab_at[0] > 0 && s_drawn.tab_at[1] > 0, "a ring has two tabs");
    Test_Check(fills_of(CHOICE_PLATE) == SELECT_CORNERS, "a ring keeps every name");

    int before[SELECT_CORNERS];
    for (int i = 0; i < SELECT_CORNERS; i++)
        before[i] = fills_of(colour_of(i));
    UI_SelectStateGet()->ring.turn = 7;
    Test_Check(UI_ScreenRefresh(UI_SELECT_OWNER_CHARACTER) == MOTECH_OK, "the ring turns");
    show_at(assets, 1024.0f, 768.0f);
    float left = 0.0f, top[SELECT_CORNERS] = {0};
    for (int i = 0; i < SELECT_CORNERS; i++) {
        Test_Check(fills_of(colour_of(i)) == before[i] + 1, "each seat past the window has a pin");
        MwuiRect pin = {0};
        for (int f = 0; f < s_drawn.fills; f++)
            if (s_drawn.fill[f].rgb == colour_of(i))
                pin = s_drawn.fill[f].at; /* the pins are drawn over the badges */
        if (i == 0)
            left = pin.x0;
        top[i] = pin.y0;
        Test_Check(pin.x0 == left && (i == 0 || top[i] > top[i - 1]), "the pins of one square stack on one edge");
        Test_Check(pin.y1 - pin.y0 >= 768.0f * 7.0f / MWUI_PAGE_ROWS, "a pin is large enough to read on a television");
    }

    cast_game(CAST);
    check_under_grid(assets);
    open_page(UI_SELECT_OWNER_CHARACTER);
    check_tabs(assets);
    check_tabs_clear(assets);

    /* A swipe over a portrait turns the ring and chooses nothing. */
    show_at(assets, 1024.0f, 768.0f);
    UI_SceneRow cell;
    Test_Check(row_of(UI_SELECT_ID_CHARACTER_CELL + 9, &cell), "the first portrait has a box");
    const float x = (cell.x0 + cell.x1) * 512.0f, y = (cell.y0 + cell.y1) * 384.0f, wide = (cell.x1 - cell.x0) * 1024.0f;
    const MoTechPointerEvent press = {.serial = 1, .kind = MOTECH_POINTER_PRESS, .button = MOTECH_POINTER_PRIMARY, .point = {x, y}};
    const MoTechPointerEvent release = {.serial = 2, .kind = MOTECH_POINTER_RELEASE, .button = MOTECH_POINTER_PRIMARY,
                                        .point = {x + 1.5f * wide, y}};
    Test_Check(UI_ScreenPointer(&press, 1024.0f, 768.0f) == MOTECH_OK, "the press is taken");
    s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
    Test_Check(UI_ScreenPointer(&release, 1024.0f, 768.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_ADJUST &&
                   s_action.id == UI_SELECT_ID_CHARACTER_CELL + 9 && s_action.delta == 1,
               "a swipe to the right over a portrait is a turn back");
    memset(&s_game, 0, sizeof s_game);
}

/**
 * With pack characters the grid is a ring of columns: at every shape of window left and right reach each character and come
 * back around, the character under a cursor is on the screen, and a seat past the window has a pin.
 * @param assets The assets.
 */
static void check_cast(const UI_Assets *assets) {
    /* 4:3, 16:9, 21:9 and upright, with the columns each has room for beside each side of the grid. */
    static const struct {
        float w, h;
        int sides;
    } sizes[] = {{1024, 768, 0}, {1920, 1080, 1}, {3440, 1440, 3}, {1080, 1920, 0}};
    static const int counts[] = {1, 13, CAST};
    static const int first_column[SELECT_RING_ROWS] = {9, 10, 1, 15, 8, 12}; /* the roster rows of the grid's left column */
    for (size_t c = 0; c < sizeof counts / sizeof counts[0]; c++) {
        const int packs = counts[c];
        for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
            const float w = sizes[s].w, h = sizes[s].h;
            cast_game(packs);
            open_page(UI_SELECT_OWNER_CHARACTER);
            show_at(assets, w, h);
            const bool turns = SelectRing_Columns(packs) > SELECT_RING_HOME + 2 * sizes[s].sides;
            UI_SceneRow row;
            Test_Check(row_of(UI_SELECT_ID_RING_PREV, &row) == turns && row_of(UI_SELECT_ID_RING_NEXT, &row) == turns,
                       "a ring has arrows, a roster that fits has none");
            for (int i = 0; i < packs; i++) {
                const MwuiRect at = s_drawn.icon[i];
                /* Past the window stands the next column, cut at the steel. */
                Test_Check(!on_screen(UI_SELECT_ID_PACK_CELL + i) || (at.x1 > at.x0 && fabsf((at.x1 - at.x0) - (at.y1 - at.y0)) <= 1.0f && at.x0 >= 0.0f && at.x1 <= w),
                           "a portrait on the screen is whole and square");
                Test_Check(turns || at.x1 > at.x0, "a roster that fits shows every character");
            }
            check_view_at(UI_SELECT_ID_CHARACTER_VIEW, w, h);

            bool right[MAX_IDS] = {0}, left[MAX_IDS] = {0};
            int squares = 0;
            for (int r = 0; r < SELECT_RING_ROWS; r++) {
                const int start = UI_SELECT_ID_CHARACTER_CELL + first_column[r];
                squares += walk_row(start, MWUI_IN_RIGHT, right);
                (void)walk_row(start, MWUI_IN_LEFT, left);
            }
            int reached = right[UI_SELECT_ID_CHARACTER_RANDOM];
            for (int i = 0; i < UI_SELECT_ROSTER; i++)
                reached += right[UI_SELECT_ID_CHARACTER_CELL + i];
            for (int i = 0; i < packs; i++)
                reached += right[UI_SELECT_ID_PACK_CELL + i];
            Test_Check(squares == UI_SELECT_ROSTER + 1 + packs && reached == squares, "right reaches every character once");
            Test_Check(memcmp(right, left, sizeof right) == 0, "and so does left");
        }
    }

    /* A turned ring keeps each cursor's row: a pin in the seat's colour stands for one past the window. */
    cast_game(CAST);
    s_game.seat[0].cell = UI_SELECT_ROSTER;
    open_page(UI_SELECT_OWNER_CHARACTER);
    show_at(assets, 1920.0f, 1080.0f);
    Test_Check(on_screen(UI_SELECT_ID_PACK_CELL) && shows(k_cursor), "the ring opens on the first player's character");
    UI_SelectStateGet()->ring.turn = 7;
    Test_Check(UI_ScreenRefresh(UI_SELECT_OWNER_CHARACTER) == MOTECH_OK, "the ring turns");
    const int badges = fills_of(colour_of(1));
    memset(&s_drawn, 0, sizeof s_drawn);
    Test_Check(UI_SceneEmit(assets, &k_api, 1920.0f, 1080.0f) == MOTECH_OK, "a turned ring draws");
    Test_Check(!on_screen(UI_SELECT_ID_PACK_CELL) && !shows(k_cursor), "the characters left the window");
    Test_Check(fills_of(colour_of(1)) == badges + 1, "the second seat has a pin beside its badge");
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == UI_SELECT_ID_PACK_CELL, "the cursor stays on its character past the window");
    s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
    Test_Check(UI_ScreenInput(MWUI_IN_RIGHT, 0, 0.0f, 0.0f) == MOTECH_OK && s_action.id == UI_SELECT_ID_PACK_CELL + 6,
               "and steps on from there");
    take(s_action.id);
    Test_Check(on_screen(UI_SELECT_ID_PACK_CELL + 6), "which turns the ring back to it");

    /* The wheel over a portrait turns: it names the portrait and the sign of the wheel. */
    UI_SceneRow cell;
    Test_Check(row_of(UI_SELECT_ID_PACK_CELL + 6, &cell), "the portrait has a box");
    const MoTechPointerEvent wheel = {.serial = 1, .kind = MOTECH_POINTER_WHEEL, .button = MOTECH_POINTER_PRIMARY, .wheel = -1,
                                      .point = {(cell.x0 + cell.x1) * 960.0f, (cell.y0 + cell.y1) * 540.0f}};
    s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
    Test_Check(UI_ScreenPointer(&wheel, 1920.0f, 1080.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_ADJUST &&
                   s_action.id == UI_SELECT_ID_PACK_CELL + 6 && s_action.delta == -1,
               "a wheel over a portrait is a turn");

    /* The title of the chosen pack character stands under the grid. */
    memset(&s_drawn, 0, sizeof s_drawn);
    Test_Check(UI_SceneEmit(assets, &k_api, 1920.0f, 1080.0f) == MOTECH_OK, "the page draws");
    const int untitled = s_drawn.glyphs;
    s_game.named = 0;
    Test_Text(s_game.named_title, sizeof s_game.named_title, "SCOUT");
    Test_Check(UI_ScreenRefresh(UI_SELECT_OWNER_CHARACTER) == MOTECH_OK, "the title refreshes");
    memset(&s_drawn, 0, sizeof s_drawn);
    Test_Check(UI_SceneEmit(assets, &k_api, 1920.0f, 1080.0f) == MOTECH_OK && s_drawn.glyphs > untitled, "and draws");

    /* A hidden character has no square, and the ones after it close up. */
    cast_game(13);
    s_hidden[1] = true;
    open_page(UI_SELECT_OWNER_CHARACTER);
    draw_everywhere(assets, "character select with a hidden character");
    UI_SceneRow gone;
    Test_Check(!row_of(UI_SELECT_ID_PACK_CELL + 1, &gone) && s_drawn.icon[1].x1 <= s_drawn.icon[1].x0,
               "a hidden character has no square");
    bool seen[MAX_IDS] = {0};
    (void)walk_row(UI_SELECT_ID_CHARACTER_CELL + 10, MWUI_IN_RIGHT, seen);
    Test_Check(!seen[UI_SELECT_ID_PACK_CELL + 1] && seen[UI_SELECT_ID_PACK_CELL + 2] && seen[UI_SELECT_ID_PACK_CELL + 8],
               "the second row has the characters after it");

    /* A bay that waits for its fighter has the glass of a free seat and no 3D box. */
    s_game.waiting[0] = true;
    open_page(UI_SELECT_OWNER_CHARACTER);
    draw_everywhere(assets, "character select with a bay that waits");
    Test_Check(!row_of(UI_SELECT_ID_CHARACTER_VIEW, &gone), "a bay that waits is glass");
    memset(&s_game, 0, sizeof s_game);
}

/**
 * With pack characters on show every column of squares has the light of the grid at every shape of window, also the empty ones,
 * and the veil lies past the last whole column alone, clear of every portrait. The consoles stay at the edges of the window. A
 * cast that stands in the grid itself or has no character on show follows the same rule by what is on show.
 * @param assets The assets.
 */
static void check_cast_light(const UI_Assets *assets) {
    /* 4:3, 16:10, 16:9, 21:9 and 32:9, with the whole columns each has room for beside each side of the grid. */
    static const struct {
        float w, h;
        int sides;
    } sizes[] = {{1440, 1080, 0}, {1920, 1200, 0}, {2560, 1600, 0}, {1920, 1080, 1}, {3840, 2160, 1}, {2560, 1080, 3}, {3840, 1080, 7}};
    static const int counts[] = {1, 13, CAST};
    for (size_t c = 0; c < sizeof counts / sizeof counts[0]; c++) {
        for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
            const float w = sizes[s].w, h = sizes[s].h;
            cast_game(counts[c]);
            open_page(UI_SELECT_OWNER_CHARACTER);
            show_at(assets, w, h);
            check_squares(w, h);
            check_tiles(sizes[s].sides > 0 ? 1 : 0);
            check_veils(sizes[s].sides, w, h);
            check_spans(UI_ART_CONSOLE_LEFT, (MwuiCells){2, 2, 100, 217}, SIDE_LEFT, w, h);
            check_spans(UI_ART_CONSOLE_RIGHT, (MwuiCells){182, 2, 100, 217}, SIDE_RIGHT, w, h);
            for (int i = 0; i < counts[c]; i++) {
                const MwuiRect at = s_drawn.icon[i], left = s_drawn.veil[0], right = s_drawn.veil[1];
                if (on_screen(UI_SELECT_ID_PACK_CELL + i))
                    Test_Check((left.x1 <= left.x0 || at.x0 >= left.x1) && (right.x1 <= right.x0 || at.x1 <= right.x0),
                               "no veil touches the square of a pack character");
            }
        }
    }
    /* One that fills the square of a locked character is on show, and one that did not load is not. */
    cast_game(1);
    s_game.open[10] = false;
    open_page(UI_SELECT_OWNER_CHARACTER);
    show_at(assets, 1920.0f, 1080.0f);
    check_squares(1920.0f, 1080.0f);
    check_veils(1, 1920.0f, 1080.0f);
    cast_game(1);
    s_hidden[0] = true;
    open_page(UI_SELECT_OWNER_CHARACTER);
    show_at(assets, 1920.0f, 1080.0f);
    check_squares(1920.0f, 1080.0f);
    check_veils(0, 1920.0f, 1080.0f);
    memset(&s_game, 0, sizeof s_game);
    memset(s_hidden, 0, sizeof s_hidden);
}

/** The box of a row of the page, in pixels at 1920 by 1080. */
static MwuiRect box_of(int id) {
    UI_SceneRow row;
    Test_Check(row_of(id, &row), "the character has a square");
    return (MwuiRect){row.x0 * 1920.0f, row.y0 * 1080.0f, row.x1 * 1920.0f, row.y1 * 1080.0f};
}

/** Sets the game to a category as its snapshot has it: whom the category has not is shut out, and four seats stand on one it has. */
static void category_game(SelectCategory category, int packs) {
    enum { RAPTOR = 15, MITES = 16 };
    const bool cast = category == SELECT_CATEGORY_ALL || category == SELECT_CATEGORY_MODS;
    cast_game(packs);
    s_game.category = category;
    s_game.category_straps = true;
    for (int i = 0; i < UI_SELECT_ROSTER; i++)
        s_game.open[i] = category == SELECT_CATEGORY_MELEE_ONLY ? i == RAPTOR || i == MITES : category != SELECT_CATEGORY_MODS;
    for (int i = 0; i < packs; i++)
        s_hidden[i] = !cast;
    for (int i = 0; i < SELECT_CORNERS; i++)
        s_game.seat[i].cell = category == SELECT_CATEGORY_MODS ? UI_SELECT_ROSTER : RAPTOR;
}

/** Walks seat 0 from a square in all four directions until it finds no more, and counts the squares it stood on. */
static int reach_from(int start) {
    static const MwuiInput ways[] = {MWUI_IN_LEFT, MWUI_IN_RIGHT, MWUI_IN_UP, MWUI_IN_DOWN};
    int queue[MAX_IDS] = {start}, length = 1;
    for (int at = 0; at < length; at++) {
        for (size_t way = 0; way < sizeof ways / sizeof ways[0]; way++) {
            take(queue[at]);
            Test_Check(on_screen(queue[at]), "the square under the cursor is on the screen");
            s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
            Test_Check(UI_ScreenInput(ways[way], 0, 0.0f, 0.0f) == MOTECH_OK, "the page takes a direction");
            bool known = s_action.kind != MWUI_ACT_FOCUS;
            for (int i = 0; i < length; i++)
                known = known || queue[i] == s_action.id;
            if (!known)
                queue[length++] = s_action.id;
        }
    }
    return length;
}

/** With the straps off no letter and no keycap stands on the steel of either console, a click on it does nothing, and the options input of
 * every seat still turns the category. */
static void check_plain_steel(const UI_Assets *assets) {
    static const MwuiCells steel[2] = {{0, 100, 81, 22}, {203, 100, 81, 22}};
    category_game(SELECT_CATEGORY_ALL, 13);
    s_game.category_straps = false;
    open_page(UI_SELECT_OWNER_CHARACTER);
    for (int side = 0; side < 2; side++) {
        const MwuiRect at = square_of(steel[side], side == 0 ? SIDE_LEFT : SIDE_RIGHT, 1920.0f, 1080.0f);
        s_words_in = at;
        show_at(assets, 1920.0f, 1080.0f);
        Test_Check(s_drawn.letters == 0, "no letter stands on the steel");
        const MwuiRect socket = square_of(side == 0 ? (MwuiCells)PAGE_SOCKET_LEFT : (MwuiCells)PAGE_SOCKET_RIGHT, side == 0 ? SIDE_LEFT : SIDE_RIGHT,
                                          1920.0f, 1080.0f);
        const MwuiRect plain = s_drawn.span[PLAIN_LEFT + side];
        Test_Check(s_drawn.picture[PLAIN_LEFT + side] == 1 && plain.x0 < socket.x0 && plain.x1 > socket.x1 && plain.y0 < socket.y0 && plain.y1 > socket.y1,
                   "which lies over all of the socket");
        Test_Check(click_at(0.5f * (at.x0 + at.x1), 0.5f * (at.y0 + at.y1), 1920.0f, 1080.0f) == UI_SELECT_ID_NONE, "and it is no button");
    }
    s_words_in = (MwuiRect){0};
    for (int seat = 0; seat < SELECT_CORNERS; seat++) {
        s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
        Test_Check(UI_ScreenInput(MWUI_IN_OPTIONS, seat, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_ACTIVATE &&
                       s_action.id == UI_SELECT_ID_CATEGORY && s_action.seat == seat,
                   "the options input of every seat turns the category with the straps off");
    }
}

/** The words of the category stand whole on both straps in every shape of window: no letter is cut, and none runs into the socket. */
static void check_strap_words(const UI_Assets *assets, int letters) {
    static const float sizes[][2] = {{640, 480}, {1440, 1080}, {1680, 1050}, {3440, 1440}, {1080, 1920}, {1920, 1080}};
    static const MwuiCells rooms[2] = {{16, 104, 44, 16}, {224, 104, 44, 16}};
    static const MwuiCells looks[2] = {{0, 100, 64, 22}, {220, 100, 64, 22}};
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
        const float w = sizes[s][0], h = sizes[s][1], cell = fminf(w / 284.0f, h / 222.0f);
        for (int side = 0; side < 2; side++) {
            const Side at = side == 0 ? SIDE_LEFT : SIDE_RIGHT;
            const MwuiRect room = square_of(rooms[side], at, w, h);
            s_words_in = square_of(looks[side], at, w, h);
            show_at(assets, w, h);
            const MwuiRect words = s_drawn.words;
            Test_Check(s_drawn.letters == letters, "every letter of the category is drawn");
            Test_Check(words.x0 >= room.x0 - 1.5f && words.x1 <= room.x1 + 1.5f && words.y0 >= room.y0 - 1.5f && words.y1 <= room.y1 + 1.5f,
                       "and stands on the strap, clear of the socket");
            Test_Check(side == 0 ? words.x1 >= room.x1 - 1.5f * cell : words.x0 <= room.x0 + 1.5f * cell, "beside the keycap");
        }
    }
    s_words_in = (MwuiRect){0};
}

/** Any seat presses the strap by the options input and the pointer by a click on either side, and no cursor moves. */
static void check_strap_presses(void) {
    const int focus = UI_SceneFocus(UI_LAYER_MENU);
    for (int seat = 0; seat < SELECT_CORNERS; seat++) {
        s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
        Test_Check(UI_ScreenInput(MWUI_IN_OPTIONS, seat, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_ACTIVATE &&
                       s_action.id == UI_SELECT_ID_CATEGORY && s_action.seat == seat,
                   "the options input of every seat turns the category");
    }
    for (int side = 0; side < 2; side++) {
        const MwuiRect strap = box_of(UI_SELECT_ID_CATEGORY + side);
        Test_Check(click_at(0.5f * (strap.x0 + strap.x1), 0.5f * (strap.y0 + strap.y1), 1920.0f, 1080.0f) == UI_SELECT_ID_CATEGORY + side &&
                       s_action.kind == MWUI_ACT_ACTIVATE,
                   "a click on the strap turns it too");
    }
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == focus, "and the cursor stays on its fighter");
}

/** The straps of character select and of weapon select have their button in the same place. */
static void check_strap_place(void) {
    MwuiRect strap[2];
    category_game(SELECT_CATEGORY_ALL, 1);
    open_page(UI_SELECT_OWNER_CHARACTER);
    for (int side = 0; side < 2; side++)
        strap[side] = box_of(UI_SELECT_ID_CATEGORY + side);
    memset(&s_game, 0, sizeof s_game);
    s_game.loadout[0] = (UI_SelectLoadout){.seated = true, .choosing = true, .item = "ITEM"};
    open_page(UI_SELECT_OWNER_EQUIPMENT);
    for (int side = 0; side < 2; side++)
        Test_Check(same_box(strap[side], box_of(UI_SELECT_ID_EQUIP_DEFAULT + side), 0.5f), "where DEFAULT stands");
}

/**
 * The strap names the category on show and turns it, the grid holds the fighters of the category alone, and every one of them and the
 * question mark can be reached by the directions. A fighter who is ready and whose portrait is gone still goes back.
 * @param assets The assets.
 */
static void check_categories(const UI_Assets *assets) {
    static const struct {
        SelectCategory category;
        int packs, letters, squares;
    } pages[] = {{SELECT_CATEGORY_ALL, 13, 3, 31},       {SELECT_CATEGORY_RAGE_WARS, 13, 8, 18}, {SELECT_CATEGORY_MELEE_ONLY, 13, 9, 3},
                 {SELECT_CATEGORY_MODS, 1, 4, 2},        {SELECT_CATEGORY_MODS, 2, 4, 3},        {SELECT_CATEGORY_MODS, 3, 4, 4},
                 {SELECT_CATEGORY_MODS, 13, 4, 14},      {SELECT_CATEGORY_MODS, CAST, 4, CAST + 1}};
    check_plain_steel(assets);
    for (size_t i = 0; i < sizeof pages / sizeof pages[0]; i++) {
        category_game(pages[i].category, pages[i].packs);
        open_page(UI_SELECT_OWNER_CHARACTER);
        draw_everywhere(assets, SelectCategory_Label(pages[i].category));
        check_strap_words(assets, pages[i].letters);
        check_strap_presses();
        const int start = pages[i].category == SELECT_CATEGORY_MODS ? UI_SELECT_ID_PACK_CELL : UI_SELECT_ID_CHARACTER_CELL + 15;
        Test_Check(reach_from(start) == pages[i].squares, "the directions reach each fighter of the category and the question mark");
        take(UI_SELECT_ID_CHARACTER_RANDOM);
        Test_Check(on_screen(UI_SELECT_ID_CHARACTER_RANDOM), "which every category has");
    }
    check_strap_place();

    category_game(SELECT_CATEGORY_MODS, 13);
    s_game.seat[0] = (UI_SelectSeat){.seated = true, .cell = 0, .costumes = 1};
    open_page(UI_SELECT_OWNER_CHARACTER);
    show_at(assets, 1920.0f, 1080.0f);
    UI_SceneRow row;
    Test_Check(!row_of(UI_SELECT_ID_CHARACTER_CELL, &row) && s_drawn.picture[picture_of(k_cursor)] == SELECT_CORNERS - 1,
               "a fighter who is ready has no portrait and no cursor in a category without it");
    s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == UI_SELECT_ID_CHARACTER_RANDOM && UI_ScreenInput(MWUI_IN_BACK, 0, 0.0f, 0.0f) == MOTECH_OK &&
                   s_action.kind == MWUI_ACT_BACK && s_action.seat == 0,
               "and its player still goes back");
    memset(&s_game, 0, sizeof s_game);
    memset(s_hidden, 0, sizeof s_hidden);
}

/**
 * Pack characters stand in the squares of the locked characters. An unlock gives the character its own square back, moves the
 * pack character on and keeps the cursor on it, also where that turns the ring.
 * @param assets The assets.
 */
static void check_unlock_square(const UI_Assets *assets) {
    enum { LOCKED = 10, FILLERS = 13 };
    cast_game(0);
    open_page(UI_SELECT_OWNER_CHARACTER);
    show_at(assets, 1920.0f, 1080.0f);
    const MwuiRect own = box_of(UI_SELECT_ID_CHARACTER_CELL + LOCKED);

    cast_game(1);
    s_game.open[LOCKED] = false;
    s_game.seat[0].cell = UI_SELECT_ROSTER;
    open_page(UI_SELECT_OWNER_CHARACTER);
    show_at(assets, 1920.0f, 1080.0f);
    UI_SceneRow row;
    Test_Check(!row_of(UI_SELECT_ID_CHARACTER_CELL + LOCKED, &row) && same_box(box_of(UI_SELECT_ID_PACK_CELL), own, 1.0f),
               "the pack character fills the square of the locked one");
    Test_Check(s_drawn.icon[0].x1 > s_drawn.icon[0].x0, "with its portrait");
    s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
    Test_Check(UI_ScreenInput(MWUI_IN_UP, 0, 0.0f, 0.0f) == MOTECH_OK && s_action.id == UI_SELECT_ID_CHARACTER_CELL + 9,
               "and the cursor steps from it to its neighbour in the grid");

    s_game.open[LOCKED] = true;
    Test_Check(UI_ScreenRefresh(UI_SELECT_OWNER_CHARACTER) == MOTECH_OK, "the unlock is shown");
    show_at(assets, 1920.0f, 1080.0f);
    Test_Check(same_box(box_of(UI_SELECT_ID_CHARACTER_CELL + LOCKED), own, 1.0f), "the unlocked character has its own square");
    Test_Check(on_screen(UI_SELECT_ID_PACK_CELL) && !same_box(box_of(UI_SELECT_ID_PACK_CELL), own, 1.0f), "the pack character moved on");

    cast_game(FILLERS);
    s_game.open[LOCKED] = false;
    s_game.seat[0].cell = UI_SELECT_ROSTER;
    open_page(UI_SELECT_OWNER_CHARACTER);
    show_at(assets, 1024.0f, 768.0f);
    Test_Check(on_screen(UI_SELECT_ID_PACK_CELL), "the cursor stands in the grid");
    s_game.open[LOCKED] = true;
    Test_Check(UI_ScreenRefresh(UI_SELECT_OWNER_CHARACTER) == MOTECH_OK, "the unlock is shown");
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == UI_SELECT_ID_PACK_CELL && on_screen(UI_SELECT_ID_PACK_CELL),
               "the ring turns to the column its character moved to");
    memset(&s_game, 0, sizeof s_game);
}

/** The box of a row of the page in a window, in pixels. */
static MwuiRect square_at(int id, float w, float h) {
    UI_SceneRow row;
    Test_Check(row_of(id, &row) && on_screen(id), "the character has a square on the screen");
    return (MwuiRect){row.x0 * w, row.y0 * h, row.x1 * w, row.y1 * h};
}

/**
 * The starters stand around the question mark in every shape of window: Turok above, the Mantid
 * Drone left, Adon right and the Elite Guard below. Every other character has its own square once
 * it is open, the Mantid Mites right of and two below the question mark.
 * @param assets The assets.
 */
static void check_starter_squares(const UI_Assets *assets) {
    enum { TUROK = 0, DRONE = 1, ADON = 5, GUARD = 7, MITES = 16 };
    static const struct {
        int character, column, row; /* from the question mark */
    } places[] = {{TUROK, 0, -1}, {DRONE, -1, 0}, {ADON, 1, 0}, {GUARD, 0, 1}, {MITES, 1, 2}};
    enum { PLACES = sizeof places / sizeof places[0], STARTERS = PLACES - 1 };
    static const float sizes[][2] = {
        {1440, 1080}, {1920, 1080}, {2400, 1080}}; /* 4:3, 16:9 and 20:9 */
    for (int every = 0; every < 2; every++) {
        const int count = every ? PLACES : STARTERS;
        cast_game(0);
        for (int i = 0; i < UI_SELECT_ROSTER; i++) {
            s_game.open[i] = every || i == TUROK || i == DRONE || i == ADON || i == GUARD;
        }
        for (int i = 0; i < SELECT_CORNERS; i++) {
            s_game.seat[i].cell = TUROK;
        }
        open_page(UI_SELECT_OWNER_CHARACTER);
        for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
            const float w = sizes[s][0], h = sizes[s][1], step = h / 222.0f * 34.0f;
            show_at(assets, w, h);
            Test_Check(on_screen(UI_SELECT_ID_CHARACTER_CELL + MITES) == (every != 0),
                       "the Mantid Mites are earned");
            const MwuiRect middle = square_at(UI_SELECT_ID_CHARACTER_RANDOM, w, h);
            for (int i = 0; i < count; i++) {
                const float x = step * (float)places[i].column, y = step * (float)places[i].row;
                const MwuiRect want = {middle.x0 + x, middle.y0 + y, middle.x1 + x, middle.y1 + y};
                Test_Check(
                    same_box(square_at(UI_SELECT_ID_CHARACTER_CELL + places[i].character, w, h),
                             want, 1.0f),
                    "the character stands in its own square");
            }
            Test_Check(shows("0035") && shows("0022") && shows("0032") && shows("0027") &&
                           shows("0036") == (every != 0),
                       "with its portrait");
        }
    }
    memset(&s_game, 0, sizeof s_game);
}

/** The first six of the cast are shut out. */
static bool shut_first(int place) {
    return place < SELECT_RING_ROWS;
}

/**
 * A fighter that a Trial shuts out stands faded in its square and takes no cursor, and a line says why. While a bot plays
 * Player 2 the first player moves its cursor after the own choice, and a second controller moves nothing.
 * @param assets The assets.
 */
static void check_trial_seats(const UI_Assets *assets) {
    cast_game(13);
    s_game.pack_shut = shut_first;
    open_page(UI_SELECT_OWNER_CHARACTER);
    draw_everywhere(assets, "character select with shut fighters");
    UI_SceneRow row;
    Test_Check(s_drawn.icon[0].x1 > s_drawn.icon[0].x0 && !row_of(UI_SELECT_ID_PACK_CELL, &row), "a shut fighter is seen and is no row");
    check_tiles(1);
    Test_Check(s_drawn.icon_alpha > 0 && s_drawn.icon_alpha < 128 && s_drawn.tile.alpha == s_drawn.icon_alpha, "and fades with its tile");
    bool seen[MAX_IDS] = {0};
    (void)walk_row(UI_SELECT_ID_CHARACTER_CELL + 9, MWUI_IN_RIGHT, seen);
    Test_Check(!seen[UI_SELECT_ID_PACK_CELL] && seen[UI_SELECT_ID_PACK_CELL + 6], "the cursor steps over it");

    cast_game(0);
    s_game.second_is_bot = true;
    s_game.seat[2].seated = s_game.seat[3].seated = false;
    for (int own = 1; own >= 0; own--) {
        s_game.seat[0].choosing = own != 0;
        open_page(UI_SELECT_OWNER_CHARACTER);
        draw_everywhere(assets, "character select with a bot");
        s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
        Test_Check(UI_ScreenInput(MWUI_IN_RIGHT, 1, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_NONE,
                   "a second controller moves nothing");
        Test_Check(UI_ScreenInput(MWUI_IN_RIGHT, 0, 0.0f, 0.0f) == MOTECH_OK && s_action.seat == 1 - own,
                   "the first player chooses, then chooses for the bot");
        Test_Check(UI_ScreenInput(MWUI_IN_BACK, 0, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_BACK &&
                       s_action.seat == 1 - own,
                   "and goes back from the same seat");
        s_game.loadout[0] = (UI_SelectLoadout){.seated = true, .choosing = own != 0, .item = "ITEM"};
        s_game.loadout[1] = (UI_SelectLoadout){.seated = true, .choosing = true, .item = "ITEM"};
        open_page(UI_SELECT_OWNER_EQUIPMENT);
        for (int pad = 0; pad < UI_SELECT_PLAYERS; pad++) {
            s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
            Test_Check(UI_ScreenInput(MWUI_IN_DOWN, pad, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_FOCUS &&
                           s_action.seat == 1 - own && s_action.id == UI_SelectEquipRow(1 - own, 1),
                       "the racks take the same turns, and every pad turns them for the one person");
        }
    }
    memset(&s_game, 0, sizeof s_game);
}

/**
 * Checks that the seat whose turn it is walks its own rack, that the ones who confirmed only go back and that the ones who wait do
 * nothing.
 * @param turn The seat whose turn it is.
 * @param column The slot every cursor stands on.
 */
static void check_racks(int turn, int column) {
    /* The inputs below are only recorded and leave the page as it is, so one read of its rows serves them all. */
    UI_SceneRow rows[MAX_IDS];
    const int count = UI_SceneRows(UI_LAYER_MENU, rows, MAX_IDS);
    for (int seat = 0; seat < SELECT_CORNERS; seat++) {
        UI_SceneRow row;
        for (int slot = 0; slot < UI_SELECT_EQUIP_ROWS; slot++)
            Test_Check(row_among(rows, count, UI_SelectEquipRow(seat, slot), &row) == (seat == turn),
                       "the player whose turn it is has a row for each slot");
        static const MwuiInput steps[] = {MWUI_IN_UP, MWUI_IN_DOWN};
        for (int i = 0; i < 2 && seat == turn; i++) {
            const int next = column + (i == 0 ? -1 : 1);
            s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
            Test_Check(UI_ScreenInput(steps[i], seat, 0.0f, 0.0f) == MOTECH_OK, "the rack takes the input");
            if (next < 0 || next >= UI_SELECT_EQUIP_ROWS)
                Test_Check(s_action.kind == MWUI_ACT_NONE, "the ends of a rack lead to no other rack");
            else
                Test_Check(s_action.kind == MWUI_ACT_FOCUS && s_action.seat == seat && s_action.id == UI_SelectEquipRow(seat, next),
                           "a cursor steps along its own rack");
        }
        s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
        Test_Check(UI_ScreenInput(MWUI_IN_BACK, seat, 0.0f, 0.0f) == MOTECH_OK, "the page reads back");
        Test_Check(seat > turn ? s_action.kind == MWUI_ACT_NONE : s_action.kind == MWUI_ACT_BACK && s_action.seat == seat,
                   "back works for the turn and for a seat that confirmed, not for one that waits");
    }
}

/**
 * The wire of one seat that chooses, at one size: it leaves the rack of its console, bends within the straight piece of the
 * cartridge from that rack at every width, and its slope ends at the anchor dot in the middle.
 * @param seat The only seat that chooses.
 * @param w Window width.
 * @param h Window height.
 */
static void check_wire(int seat, float w, float h) {
    static const char *const slopes[] = {"0017", "0018", "0019", "0037", "0038", "0039", "0040", "0049", "0050", "0051", "0052",
                                         "0064", "0065", "0066", "0068", "0076", "0089", "0186"};
    /* The longest straight piece of a bent wire is 23 cells, and a slope ends within 2 cells of the middle column 142. */
    const float cell = fminf(w / 284.0f, h / 222.0f);
    const bool right = seat % 2 != 0;
    const float extra = racks_in(w, h);
    const float rack = right ? square_of((MwuiCells){199 - extra, 0, 0, 0}, SIDE_RIGHT, w, h).x0
                             : square_of((MwuiCells){85 + extra, 0, 0, 0}, SIDE_LEFT, w, h).x0;
    const float middle = square_of((MwuiCells){142, 0, 0, 0}, SIDE_MIDDLE, w, h).x0;
    const MwuiRect straight = s_drawn.span[picture_of(UI_ART_WIRE)];
    const float leaves = right ? straight.x1 : straight.x0;
    Test_Check(right ? fabsf(leaves - rack) <= 2.0f * cell + 1.0f : fabsf(leaves - rack) <= 1.0f, "a wire leaves its rack");

    int bent = 0;
    for (size_t i = 0; i < sizeof slopes / sizeof slopes[0]; i++) {
        if (!shows(slopes[i]))
            continue;
        const MwuiRect slope = s_drawn.span[picture_of(slopes[i])];
        const float elbow = right ? slope.x1 : slope.x0, end = right ? slope.x0 : slope.x1;
        bent++;
        Test_Check(fabsf(elbow - rack) <= 25.0f * cell + 1.0f, "a wire bends beside its rack");
        Test_Check(fabsf(end - middle) <= 2.0f * cell + 1.0f, "the slope of a wire ends at the dot in the middle");
        Test_Check(straight.x1 - straight.x0 <= 23.0f * cell + 1.0f && straight.x0 <= slope.x1 + 1.0f &&
                       slope.x0 <= straight.x1 + 1.0f,
                   "the two pieces of a bent wire meet at the elbow");
    }
    if (bent == 0)
        Test_Check(fabsf((right ? straight.x0 : straight.x1) - middle) <= 4.0f * cell + 1.0f,
                   "a straight wire reaches the dot in the middle");
}

/** Every seat and column of weapon select on 4:3, wide, very wide and tall windows, which the columns of a seat share out. */
static void check_wires(const UI_Assets *assets) {
    static const float sizes[][2] = {{640, 480}, {1337, 777}, {1920, 1080}, {3440, 1440}, {3840, 1080}, {1080, 1920}, {419, 1999}};
    for (int seat = 0; seat < SELECT_CORNERS; seat++) {
        for (int column = 0; column < UI_SELECT_EQUIP_COLUMNS; column++) {
            memset(&s_game, 0, sizeof s_game);
            for (int i = 0; i < SELECT_CORNERS; i++)
                s_game.loadout[i] = (UI_SelectLoadout){.seated = true, .choosing = i == seat, .column = column,
                                                       .badge = {WEAPON_ICON_WARHAMMER, 169, 171, 179, 154, 152}};
            open_page(UI_SELECT_OWNER_EQUIPMENT);
            for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
                if ((s + (size_t)(seat + column)) % 3 != 0)
                    continue;
                const float w = sizes[s][0], h = sizes[s][1];
                memset(&s_drawn, 0, sizeof s_drawn);
                Test_Check(UI_SceneEmit(assets, &k_api, w, h) == MOTECH_OK, "the page draws");
                Test_Check(s_drawn.picture[picture_of(UI_ART_DOT)] == SELECT_CORNERS,
                           "every seat has its anchor dot, the one that chooses too");
                check_wire(seat, w, h);
            }
        }
    }
}

/** Eight people on the loadout page choose one after another, and 5 takes the rack of 1 over on the own turn. */
static void check_shared_racks(const UI_Assets *assets) {
    memset(&s_game, 0, sizeof s_game);
    for (int i = 0; i < UI_SELECT_PLAYERS; i++)
        s_game.loadout[i] = (UI_SelectLoadout){.seated = true, .choosing = true, .column = i / SELECT_CORNERS, .badge = {WEAPON_ICON_WARHAMMER, 169, 171, 179, 154, 152}};
    for (int done = 0; done <= SELECT_CORNERS; done++) {
        if (done > 0)
            s_game.loadout[done - 1].choosing = false;
        open_page(UI_SELECT_OWNER_EQUIPMENT);
        /* the eight people change no size of the page, so the first turn answers for every one */
        if (done == 0)
            draw_everywhere(assets, "weapon select with eight people");
        else
            draw_page(assets);
        Test_Check(UI_SelectTurn(&s_game) == done && UI_SelectRackPlayer(&s_game, 0) == (done == SELECT_CORNERS ? done : 0),
                   "the turn goes on one seat at a time");
        s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
        Test_Check(UI_ScreenInput(MWUI_IN_DOWN, done, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_FOCUS && s_action.seat == done &&
                       s_action.id == UI_SelectEquipRow(done % SELECT_CORNERS, s_game.loadout[done].column + 1),
                   "the player whose turn it is walks the rack of the corner");
        for (int waits = done + 1; waits < UI_SELECT_PLAYERS; waits++) {
            s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
            Test_Check(UI_ScreenInput(MWUI_IN_DOWN, waits, 0.0f, 0.0f) == MOTECH_OK &&
                           UI_ScreenInput(MWUI_IN_BACK, waits, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_NONE,
                       "and the ones who wait move nothing");
        }
    }
}

/** The model of the item under the cursor is a choice of its player: a press goes on, a secondary press goes back, and neither the
 * pointer over it nor a pad moves the cursor onto it. */
static void check_item_turn(int column) {
    UI_SceneRow row;
    const int slot = UI_SelectEquipRow(0, column);
    Test_Check(row_of(UI_SELECT_ID_EQUIP_ITEM_TURN, &row) && row.kind == MWUI_CHOICE, "the model takes a press");
    const float x = 0.5f * (row.x0 + row.x1), y = 0.5f * (row.y0 + row.y1);
    Test_Check(point_with(MOTECH_POINTER_MOVE, x, y).kind == MWUI_ACT_NONE && UI_SceneFocus(UI_LAYER_MENU) == slot,
               "the pointer over it moves no cursor");
    static const struct {
        MoTechPointerEventKind kind; /* the right button comes as the way back */
        int delta;
    } presses[] = {{MOTECH_POINTER_PRESS, 1}, {MOTECH_POINTER_BACK, -1}};
    for (size_t i = 0; i < sizeof presses / sizeof presses[0]; i++) {
        const MwuiAction turned = point_with(presses[i].kind, x, y);
        Test_Check(turned.kind == MWUI_ACT_ADJUST && turned.id == UI_SELECT_ID_EQUIP_ITEM_TURN && turned.delta == presses[i].delta && turned.seat == 0,
                   "a left click turns to the next item and a right click back");
        s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
        Test_Check(UI_ScreenInput(MWUI_IN_DOWN, 0, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_FOCUS && s_action.id == slot + 1,
                   "a pad goes on from the slot as before the click");
        Test_Check(UI_ScreenRefresh(UI_SELECT_OWNER_EQUIPMENT) == MOTECH_OK && UI_SceneFocus(UI_LAYER_MENU) == slot, "and the cursor stays on its slot");
    }
}

/** The options input presses DEFAULT for the player whose turn it is, and for nobody else. */
static void check_default(void) {
    memset(&s_game, 0, sizeof s_game);
    for (int i = 0; i < 2; i++)
        s_game.loadout[i] = (UI_SelectLoadout){.seated = true, .choosing = true, .badge = {WEAPON_ICON_WARHAMMER, 169, 171, 179, 154, 152}};
    for (int turn = 0; turn < 2; turn++) {
        s_game.loadout[0].choosing = turn == 0;
        open_page(UI_SELECT_OWNER_EQUIPMENT);
        UI_SceneRow row;
        for (int side = 0; side < 2; side++)
            Test_Check(row_of(UI_SELECT_ID_EQUIP_DEFAULT + side, &row) && row.kind == MWUI_BUTTON, "each strap has its button");
        s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
        Test_Check(UI_ScreenInput(MWUI_IN_OPTIONS, 1 - turn, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_NONE,
                   "a player without the turn presses nothing");
        Test_Check(UI_ScreenInput(MWUI_IN_OPTIONS, turn, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_ACTIVATE &&
                       s_action.id == UI_SELECT_ID_EQUIP_DEFAULT && s_action.seat == turn,
                   "the player whose turn it is presses DEFAULT");
    }
    memset(&s_game, 0, sizeof s_game);
}

/** The loadout page: the badge, the name and the wire of the item under the cursor in every seat and column. */
static void check_loadouts(const UI_Assets *assets) {
    /* The longest name of the loadout tables. */
    static const char longest[] = "CHEST BURSTER";
    memset(&s_game, 0, sizeof s_game);
    for (int turn = 0; turn < SELECT_CORNERS; turn++) {
        for (int column = 0; column <= UI_SELECT_EQUIP_COLUMNS; column++) {
            for (int i = 0; i < SELECT_CORNERS; i++) {
                s_game.loadout[i] = (UI_SelectLoadout){.seated = true, .choosing = i >= turn, .column = column,
                                                       .badge = {WEAPON_ICON_WARHAMMER, 169, 171, 179, 154, 152}};
                if (column < UI_SELECT_EQUIP_COLUMNS)
                    Test_Text(s_game.loadout[i].item, sizeof s_game.loadout[i].item, "%s", longest);
            }
            open_page(UI_SELECT_OWNER_EQUIPMENT);
            /* every size once on an item and once on OK: the other states draw the same tree */
            if (turn == 0 && (column == 0 || column == UI_SELECT_EQUIP_COLUMNS))
                draw_everywhere(assets, "weapon select");
            else
                draw_page(assets);
            const bool ok = column == UI_SELECT_EQUIP_COLUMNS;
            Test_Check(UI_SceneFocus(UI_LAYER_MENU) == UI_SelectEquipRow(0, column), "the pointer shares the cursor of the first player");
            Test_Check(shows("0169") && shows("0171") && shows("0179") && shows("0154") && shows("0152") && shows("0150") && shows(UI_ART_OK),
                       "every item has its badge, the melee weapon too");
            Test_Check(shows(UI_ART_WIRE) == !ok, "a wire leads to the item under the cursor");
            UI_SceneRow listed[MAX_IDS]; /* a view leaves the page as it is, so one read serves the four */
            const int count = UI_SceneRows(UI_LAYER_MENU, listed, MAX_IDS);
            for (int i = 0; i < SELECT_CORNERS; i++) {
                UI_SceneRow row;
                check_view(UI_SELECT_ID_EQUIP_VIEW + i);
                Test_Check(row_among(listed, count, UI_SELECT_ID_EQUIP_ITEM_VIEW + i, &row) == (!ok && i == turn),
                           "one 3D item turns, that of the player whose turn it is");
            }
            if (!ok && turn == 0)
                check_item_turn(column);
            check_racks(turn, column);
        }
    }
    memset(&s_game, 0, sizeof s_game);
    s_game.loadout[0] = (UI_SelectLoadout){.seated = true, .choosing = true, .fixed = true, .column = UI_SELECT_EQUIP_COLUMNS,
                                           .item = "RAPTOR CLAW"};
    open_page(UI_SELECT_OWNER_EQUIPMENT);
    draw_everywhere(assets, "weapon select with a fixed loadout");
    Test_Check(shows(UI_ART_OK) && UI_SceneFocus(UI_LAYER_MENU) == UI_SelectEquipRow(0, UI_SELECT_EQUIP_COLUMNS),
               "a fixed loadout offers OK alone");
    UI_SceneRow row;
    Test_Check(row_of(UI_SELECT_ID_EQUIP_ITEM_VIEW, &row) && !row_of(UI_SELECT_ID_EQUIP_ITEM_TURN, &row) && !shows(UI_ART_WIRE),
               "its weapon turns with no wire and nothing to choose");
    check_default();
    check_scanlines();
}

/** The setup pages before the fighters: the mode between its arrows, and the arenas in one console with a mark on the one chosen. */
static void check_arenas(const UI_Assets *assets) {
    set_match();
    open_page(MATCH_SCREEN_MODE);
    draw_everywhere(assets, "mode select");
    Test_Check(shows(UI_ART_CONSOLE_LEFT) && shows(UI_ART_CONSOLE_BAR) && !shows(UI_ART_CONSOLE_RIGHT) && shows(UI_ART_ARROW_LEFT),
               "one console and the narrow bar frame the mode");
    check_reach(MATCH_ROW_MODE);
    open_page(MATCH_SCREEN_MAPS);
    draw_everywhere(assets, "map select");
    Test_Check(shows(UI_ART_LINK_RING) && shows(UI_ART_LINK_BAR) && shows(UI_ART_LINK_UPRIGHT), "the arenas are rings between bars and uprights");
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA, "the cursor stands on the chosen arena");
}

/** The arrows of the mode and of its teams are at least twice as bright with the cursor on their row as without it, all through their pulse. */
static void check_mode_arrows(const UI_Assets *assets) {
    enum { PULSE_STEPS = 120 };
    static const char *const keys[2] = {UI_ART_ARROW_LEFT, UI_ART_ARROW_RIGHT};
    set_match();
    Match_StateGet()->mode.fixed = true; /* the mode alone has arrows */
    open_page(MATCH_SCREEN_MODE);
    Test_Check(UI_ScreenInput(MWUI_IN_DOWN, 0, 0.0f, 0.0f) == MOTECH_OK && UI_SceneFocus(UI_LAYER_MENU) == MATCH_ROW_CONTINUE, "down is CONTINUE");
    show_at(assets, 1920.0f, 1080.0f);
    int idle[2];
    for (int i = 0; i < 2; i++) {
        Test_Check(shows(keys[i]), "the mode stands between two arrows");
        idle[i] = s_drawn.part[picture_of(keys[i])];
    }
    Test_Check(UI_ScreenInput(MWUI_IN_UP, 0, 0.0f, 0.0f) == MOTECH_OK && UI_SceneFocus(UI_LAYER_MENU) == MATCH_ROW_MODE, "and up the mode");
    for (int step = 0; step < PULSE_STEPS; step++) {
        UI_SceneStep(MENU_STEP, nullptr);
        Test_Check(UI_SceneEmit(assets, &k_api, 1920.0f, 1080.0f) == MOTECH_OK, "the page draws");
        for (int i = 0; i < 2; i++)
            Test_Check(s_drawn.part[picture_of(keys[i])] > idle[i], "an arrow lights up with the cursor");
    }
    set_match();
}

/** CONTINUE has the flat bar of a row in a menu and gold words under the cursor, GO BACK the same in its turn, and the strap warms up. Neither
 * has a bar with round ends. */
static void check_actions(const UI_Assets *assets) {
    enum { BAR_LIT = 3 }; /* its place among the keys of the panel */
    static const struct {
        MwuiInput way;
        int row, bars, warm;
    } steps[] = {{MWUI_IN_DOWN, MATCH_ROW_CONTINUE, 1, 0}, {MWUI_IN_DOWN, MATCH_ROW_BACK, 1, 0}, {MWUI_IN_UP, MATCH_ROW_CONTINUE, 1, 0},
                 {MWUI_IN_LEFT, MATCH_ROW_STRAP, 0, 1}};
    set_match();
    Match_StateGet()->mode.fixed = true;
    open_page(MATCH_SCREEN_MODE);
    for (size_t i = 0; i < sizeof steps / sizeof steps[0]; i++) {
        UI_SceneRow row;
        Test_Check(UI_ScreenInput(steps[i].way, 0, 0.0f, 0.0f) == MOTECH_OK && UI_SceneFocus(UI_LAYER_MENU) == steps[i].row, "the way off the page");
        show_at(assets, 1920.0f, 1080.0f);
        Test_Check(row_of(steps[i].row, &row), "the row is listed");
        s_words_in = (MwuiRect){row.x0 * 1920.0f, row.y0 * 1080.0f, row.x1 * 1920.0f, row.y1 * 1080.0f};
        s_flat = 0;
        show_at(assets, 1920.0f, 1080.0f);
        Test_Check((s_flat > 0) == (steps[i].bars != 0) && s_drawn.warm == steps[i].warm, "the flat bar of the theme, or the warm steel of the strap");
        Test_Check(s_drawn.panel[BAR_LIT] == 0, "and no bar with round ends");
        Test_Check(s_drawn.letters > 0 && (steps[i].bars == 0 || s_drawn.white == 0), "with gold words on the bar, which pulse and never turn white");
    }
    s_words_in = (MwuiRect){0};
    set_match();
}

/** Checks that the options page has these rows in their order, each one the cursor takes, and no other setting. */
static void check_option_rows(const int *rows, int count) {
    static const int all[] = {MATCH_ROW_MODE, MATCH_ROW_LIMIT + MATCH_LIMIT_FRAG, MATCH_ROW_LIMIT + MATCH_LIMIT_TIME,
                              MATCH_ROW_LIMIT + MATCH_LIMIT_TAG, MATCH_ROW_LIMIT + MATCH_LIMIT_FLAG, MATCH_ROW_KILL_FRIEND,
                              MATCH_ROW_START, MATCH_ROW_BACK};
    UI_SceneRow row;
    float last = -1.0f;
    for (int i = 0; i < count; i++) {
        Test_Check(row_of(rows[i], &row) && row.focusable && row.y0 >= last, "the rows of the mode stand in their order");
        last = row.y1 - 0.002f;
    }
    int shown = 0;
    for (size_t i = 0; i < sizeof all / sizeof all[0]; i++)
        shown += row_of(all[i], &row);
    Test_Check(shown == count, "and the page has no other");
}

/** The options of each mode of the cartridge: its own limit, the time, kill friend where teams play, START GAME and GO BACK. */
static void check_options(const UI_Assets *assets) {
    enum { FRAG = MATCH_ROW_LIMIT + MATCH_LIMIT_FRAG, TIME = MATCH_ROW_LIMIT + MATCH_LIMIT_TIME,
           TAG = MATCH_ROW_LIMIT + MATCH_LIMIT_TAG, FLAG = MATCH_ROW_LIMIT + MATCH_LIMIT_FLAG };
    static const struct {
        MatchOptions options;
        int row[5], rows;
    } modes[MATCH_MODELS] = {
        {{.limit_off = {0, 0, 1, 1}, .mode = "mode_blood_lust", .model = 0, .friend_off = true}, {FRAG, TIME, MATCH_ROW_START, MATCH_ROW_BACK}, 4},
        {{.limit_off = {0, 0, 1, 1}, .mode = "mode_team_blood_lust", .model = 1},
         {FRAG, TIME, MATCH_ROW_KILL_FRIEND, MATCH_ROW_START, MATCH_ROW_BACK}, 5},
        {{.limit_off = {1, 0, 0, 1}, .mode = "mode_frag_tag", .model = 2, .friend_off = true}, {TIME, TAG, MATCH_ROW_START, MATCH_ROW_BACK}, 4},
        {{.limit_off = {1, 0, 1, 0}, .mode = "mode_capture_the_flag", .model = 3},
         {TIME, FLAG, MATCH_ROW_KILL_FRIEND, MATCH_ROW_START, MATCH_ROW_BACK}, 5}};
    MatchState *match = Match_StateGet();
    UI_SceneRow start, back, row;
    match->entry = MATCH_ENTRY_ARENA;
    Test_Text(match->arena, sizeof match->arena, "GRIM RETREAT");
    for (int mode = 0; mode < MATCH_MODELS; mode++) {
        match->options = modes[mode].options;
        for (int i = 0; i < MATCH_LIMIT_COUNT; i++)
            match->options.limit[i] = MATCH_LIMIT_MAX;
        open_page(MATCH_SCREEN_OPTIONS);
        draw_everywhere(assets, "match options");
        check_option_rows(modes[mode].row, modes[mode].rows);
        Test_Check(UI_SceneFocus(UI_LAYER_MENU) == MATCH_ROW_START, "the page opens on START GAME");
        check_reach(MATCH_ROW_START);
        Test_Check(row_of(MATCH_ROW_START, &row) && row_of(MATCH_ROW_BACK, &back), "the two buttons are there");
        if (mode == 0)
            start = row;
        Test_Check(start.y0 == row.y0, "and stand still from mode to mode");
    }
    match->options = modes[0].options;
    open_page(MATCH_SCREEN_OPTIONS);
    Test_Check(UI_ScreenInput(MWUI_IN_UP, 0, 0.0f, 0.0f) == MOTECH_OK && s_action.id == TIME &&
                   UI_ScreenInput(MWUI_IN_LEFT, 0, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_ADJUST && s_action.delta == -1,
               "left turns the row under the cursor");
}

/** The options of a mode past the four of the cartridge, alone and in teams: with its rules. */
static void check_mode_options(const UI_Assets *assets) {
    MatchOptions *options = &Match_StateGet()->options;
    for (int teamed = 0; teamed < 2; teamed++) {
        *options = (MatchOptions){.limit = {20, 570}, .limit_off = {0, 0, 1, 1}, .bots = 3, .mode = "mode_blood_lust", .model = -1,
                                  .rule = {"mode_rule_frags", "mode_rule_match_time"},
                                  .rule_kind = {MOTECH_GAME_RULE_ROUNDS, MOTECH_GAME_RULE_SECONDS}, .friend_off = teamed == 0,
                                  .teamed = teamed == 1};
        open_page(MATCH_SCREEN_OPTIONS);
        draw_everywhere(assets, "match options of a mode");
        const int rows[] = {MATCH_ROW_LIMIT, MATCH_ROW_LIMIT + 1, MATCH_ROW_KILL_FRIEND, MATCH_ROW_START, MATCH_ROW_BACK};
        const int without[] = {MATCH_ROW_LIMIT, MATCH_ROW_LIMIT + 1, MATCH_ROW_START, MATCH_ROW_BACK};
        check_option_rows(teamed ? rows : without, teamed ? 5 : 4);
        check_reach(MATCH_ROW_START);
    }
    *options = (MatchOptions){0};
}

static int s_notice;

void G_PauseSnapshot(PauseView *view) {
    memset(view, 0, sizeof *view);
    view->notice = s_notice;
    memcpy(view->place, "PROVING GROUNDS", sizeof "PROVING GROUNDS");
}

/** Tells whether any fill of the last frame lies over a point. */
static bool filled_at(float x, float y) {
    for (int i = 0; i < s_drawn.fills; i++) {
        const MwuiRect at = s_drawn.fill[i].at;
        if (x >= at.x0 && x < at.x1 && y >= at.y0 && y < at.y1)
            return true;
    }
    return false;
}

/** The upper bay of the notice is glass with no fighter. */
static void check_notice_glass(void) {
    MwuiRect drawn;
    Test_Check(UI_SelectViewportRect(UI_SELECT_ID_TREE_VIEW, 1920.0f, 1080.0f, &drawn) == MOTECH_OK, "the bay has its box");
    Test_Check(filled_at(0.5f * (drawn.x0 + drawn.x1), 0.5f * (drawn.y0 + drawn.y1)) && !shows(UI_ART_RACK_LEFT_UPPER), "the upper bay of the notice is glass");
}

/** The match start notice over the options: the steel console, the arena in its bay and the lines, with no page showing through. */
static void check_notice(const UI_Assets *assets) {
    UI_SceneRow rows[MAX_IDS];
    /* The bay of an arena that loads has the three parts of the empty bay, which are not there once it stands. */
    s_notice = PAUSE_NOTICE_ARENA;
    open_page(MATCH_SCREEN_OPTIONS);
    Test_Check(UI_ScreenOpen(PAUSE_SCREEN_START) == MOTECH_OK, "the notice opens over the options");
    for (int i = 0; i < 2 * STEPS_IN; i++)
        UI_SceneStep(MENU_STEP, nullptr);
    const long scan = strtol(UI_ART_SCANLINE, nullptr, 10);
    draw_everywhere(assets, "the notice with its arena");
    const int glyphs = s_drawn.glyphs, scans = s_drawn.picture[scan];
    UI_SceneArenaWaits(true);
    draw_everywhere(assets, "the notice while its arena loads");
    Test_Check(s_drawn.glyphs == glyphs + 4 && s_drawn.picture[scan] > scans,
               "the glass and the four dots of the empty bay stand in the window until the arena has a picture");
    UI_SceneArenaWaits(false);
    for (int i = 0; i < STEPS_ARENA; i++) {
        draw_everywhere(assets, "the notice as its arena comes in");
        Test_Check(s_drawn.glyphs == glyphs && s_drawn.picture[scan] > scans, "the dots go at once and the glass clears over the arena");
        UI_SceneStep(MENU_STEP, nullptr);
    }
    UI_SceneStep(MENU_STEP, nullptr);
    draw_everywhere(assets, "the notice with its arena again");
    Test_Check(s_drawn.glyphs == glyphs && s_drawn.picture[scan] == scans, "then no glass is left");
    for (s_notice = PAUSE_NOTICE_ARENA; s_notice <= PAUSE_NOTICE_GAUNTLET; s_notice++) {
        open_page(MATCH_SCREEN_OPTIONS);
        Test_Check(UI_ScreenOpen(PAUSE_SCREEN_START) == MOTECH_OK, "the notice opens over the options");
        for (int i = 0; i < 2 * STEPS_IN; i++)
            UI_SceneStep(MENU_STEP, nullptr);
        draw_everywhere(assets, "the match start notice");
        check_notice_glass();
        const bool arena = s_notice != PAUSE_NOTICE_GAUNTLET;
        Test_Check(s_drawn.rock.x0 > 0.0f && s_drawn.rock.y0 > 0.0f, "black stands round the console and the rock behind its glass");
        Test_Check(shows(UI_ART_CONSOLE_LEFT) && shows(UI_ART_CONSOLE_BAR) && shows(UI_ART_GLASS_LEFT) && shows(UI_ART_GLASS_RIGHT),
                   "the notice stands in the steel frame");
        /* The notice takes the page's place in its frame, so one console is drawn. */
        /* The steel around the bays is drawn in parts, which make one picture. */
        Test_Check(s_drawn.picture[picture_of(UI_ART_CONSOLE_LEFT)] == CONSOLE_STEEL_STILL_NODES,
                   "the page it replaced is not drawn");
        const int count = UI_SceneRows(UI_LAYER_MENU, rows, MAX_IDS);
        int views = 0, presses = 0;
        for (int i = 0; i < count; i++) {
            presses += rows[i].id == PAUSE_ROW_NOTICE_START && rows[i].focusable;
            if (rows[i].id != PAUSE_VIEW_NOTICE_ARENA)
                continue;
            const MwuiRect bay = mwui_square_box((MwuiRect){0.0f, 0.0f, 1920.0f, 1080.0f}, &k_console_widen,
                                                 (MwuiCells){18, 128, 66, 79}, MWUI_HOLD_LEFT);
            Test_Check(rows[i].kind == MWUI_VIEWPORT && fabsf(rows[i].x0 * 1920.0f - bay.x0) < 0.5f && fabsf(rows[i].y1 * 1080.0f - bay.y1) < 0.5f,
                       "the arena stands in the lower bay");
            views++;
        }
        Test_Check(views == arena && presses == 1, "an arena has its view, a Gauntlet has none, and the prompt takes the press");
        Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, 1, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_ACTIVATE &&
                       s_action.id == PAUSE_ROW_NOTICE_START && s_action.seat == 1,
                   "any pad accepts the notice");
        Test_Check(UI_ScreenClose(PAUSE_SCREEN_START) == MOTECH_OK, "the notice closes");
    }
}

/** Weapon select takes the place of character select between the same racks, so the doors never part, and back again. */
static void check_rack_swap(void) {
    static const int owners[] = {UI_SELECT_OWNER_CHARACTER, UI_SELECT_OWNER_EQUIPMENT, UI_SELECT_OWNER_CHARACTER};
    open_page(owners[0]);
    for (size_t i = 1; i < sizeof owners / sizeof owners[0]; i++) {
        Test_Check(UI_ScreenClose(owners[i - 1]) == MOTECH_OK && UI_ScreenOpen(owners[i]) == MOTECH_OK &&
                       UI_SceneSettled(UI_LAYER_MENU),
                   "one select page stands in place of the other at once");
    }
}

/** Checks that a picture of the open page kept the shape of its cells on their side, to the pixel. */
static void check_held(const char *key, MwuiCells cells, MwuiHold hold, float w, float h) {
    const MwuiRect want = mwui_square_box((MwuiRect){0.0f, 0.0f, w, h}, &k_console_widen, cells, hold);
    Test_Check(same_box(s_drawn.span[picture_of(key)], want, 1.0f), "a picture of a console page keeps its shape at its side");
    Test_Check(fabsf((want.x1 - want.x0) * cells.h - (want.y1 - want.y0) * cells.w) <= cells.w + cells.h,
               "no picture of a console page stretches");
}

/** Draws the open page at 4:3, 16:9, 20:9 and 21:9 and checks that it reaches both edges of the window and its steel stretches in none. */
static void check_steel(const UI_Assets *assets) {
    static const float sizes[][2] = {{1440, 1080}, {1920, 1080}, {2400, 1080}, {2560, 1080}};
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
        const float w = sizes[s][0], h = sizes[s][1];
        memset(&s_drawn, 0, sizeof s_drawn);
        Test_Check(UI_SceneEmit(assets, &k_api, w, h) == MOTECH_OK, "the console page draws");
        check_held(UI_ART_CONSOLE_LEFT, (MwuiCells){2, 2, 100, 217}, MWUI_HOLD_LEFT, w, h);
        check_held(UI_ART_CONSOLE_BAR, (MwuiCells){264, 5, 26, 209}, MWUI_HOLD_RIGHT, w, h);
        const MwuiRect glass = mwui_square_box((MwuiRect){0.0f, 0.0f, w, h}, &k_console_widen, (MwuiCells){90, 18, 187, 184},
                                               MWUI_HOLD_SPAN);
        Test_Check(same_box(s_drawn.rock, glass, 1.0f), "the rock shows in the glass alone");
        const float cell = h / (float)MWUI_PAGE_ROWS;
        Test_Check(s_drawn.span[picture_of(UI_ART_CONSOLE_LEFT)].x0 <= 2.0f * cell + 1.0f && s_drawn.span[picture_of(UI_ART_CONSOLE_BAR)].x1 >= w - 1.0f,
                   "no bar of black stands beside a console page");
    }
}

/** Gives the middle of a box in shares of the window. */
static MoTechPointerPoint middle_of_box(MwuiRect at) {
    return (MoTechPointerPoint){0.5f * (at.x0 + at.x1), 0.5f * (at.y0 + at.y1)};
}

/** Draws the page with the pointer where it is and checks which lights of the panel show, and that nothing has an outline. */
static void check_lights(const UI_Assets *assets, int bar, int left, int right) {
    const MwuiRect all = {0.0f, 0.0f, 1920.0f, 1080.0f};
    MwuiRect found;
    draw_page(assets);
    Test_Check(s_drawn.panel[PANEL_BAR_LIT] == bar && s_drawn.panel[PANEL_LIT_LEFT] == left && s_drawn.panel[PANEL_LIT_RIGHT] == right,
               "the part under the pointer alone has its light");
    Test_Check(fills_in(all, OUTLINE, &found) == 0, "and no option has a line round it");
}

/**
 * Checks the panel of what is chosen for a bot: left and right turn it, a press on it or on the fighter takes it, a press on an arrow turns
 * it and a secondary press turns it back on both arrows too. A press anywhere else goes back. The bar is yellow under the pointer
 * and an arrow glows.
 */
static void check_choice(const UI_Assets *assets, int bot, bool large) {
    static const SelectStep steps[] = {SELECT_STEP_SKIN, SELECT_STEP_TEAM, SELECT_STEP_LEVEL};
    const int choice = UI_SELECT_ID_CHARACTER_ROW + bot, take_row = UI_SELECT_ID_CHARACTER_TAKE + bot;
    UI_SceneRow row, fighter;
    MwuiRect bay;
    const int hand = s_drives[0];
    s_drives[0] = bot;
    for (size_t i = 0; i < sizeof steps / sizeof steps[0]; i++) {
        s_game.seat[bot].step = steps[i];
        open_page(UI_SELECT_OWNER_CHARACTER);
        Test_Check(row_of(choice, &row) && row.picks && UI_SceneFocus(UI_LAYER_MENU) == choice, "the cursor stands on the one panel");
        Test_Check(row_of(take_row, &fighter) == large && UI_SelectViewportRect(UI_SELECT_ID_CHARACTER_VIEW + bot, 1920.0f, 1080.0f, &bay) == MOTECH_OK,
                   "and its fighter takes a press of its own beside the large one");
        const MoTechPointerPoint middle = middle_of_box((MwuiRect){row.x0, row.y0, row.x1, row.y1});
        Test_Check(large ? fabsf(middle.x - 0.5f) < 0.002f : fabsf(middle.x * 1920.0f - 0.5f * (bay.x0 + bay.x1)) < 2.0f,
                   "it stands in the middle of the screen, or in the bay");
        const MoTechPointerPoint ends[2] = {middle_of_box(row.back), middle_of_box(row.on)};
        Test_Check(ends[0].x < middle.x && ends[1].x > middle.x && fabsf(ends[0].y - ends[1].y) < 1e-4f, "it has an arrow at each end");
        draw_page(assets);
        Test_Check(s_drawn.panel[large ? PANEL_LINE : PANEL_LINE_SMALL] == 1 && s_drawn.panel[PANEL_LEFT] == 1 && s_drawn.panel[PANEL_RIGHT] == 1,
                   "one panel draws");
        for (int way = 0; way < 2; way++) {
            const int by = way == 0 ? -1 : 1;
            Test_Check(UI_ScreenInput(way == 0 ? MWUI_IN_LEFT : MWUI_IN_RIGHT, 0, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_ADJUST &&
                           s_action.id == choice && s_action.delta == by && s_action.seat == bot,
                       "a pad turns it");
            const MwuiAction turned = press_at(ends[way].x, ends[way].y);
            (void)point_with(MOTECH_POINTER_RELEASE, ends[way].x, ends[way].y);
            Test_Check(turned.kind == MWUI_ACT_ADJUST && turned.id == choice && turned.delta == by, "and so does the pointer on an arrow");
            check_lights(assets, 0, way == 0, way == 1);
            const MwuiAction back = point_with(MOTECH_POINTER_BACK, ends[way].x, ends[way].y);
            Test_Check(back.kind == MWUI_ACT_ADJUST && back.id == choice && back.delta == -1, "a secondary press turns it back on either arrow");
        }
        const float level = ends[0].y;
        const MwuiAction back = point_with(MOTECH_POINTER_BACK, middle.x, level);
        Test_Check(back.kind == MWUI_ACT_ADJUST && back.id == choice && back.delta == -1, "between them it turns it back");
        check_lights(assets, 1, 0, 0);
        const MwuiAction taken = press_at(middle.x, level);
        (void)point_with(MOTECH_POINTER_RELEASE, middle.x, level);
        Test_Check(taken.kind == MWUI_ACT_ACTIVATE && taken.id == choice, "the pointer takes it in the middle");
        const float across = 0.5f * (bay.x0 + bay.x1) / 1920.0f, high = (bay.y0 + 0.25f * (bay.y1 - bay.y0)) / 1080.0f;
        const MwuiAction first = press_at(across, high), let_go = point_with(MOTECH_POINTER_RELEASE, across, high);
        const MwuiAction on_fighter = large ? let_go : first;
        Test_Check(on_fighter.kind == MWUI_ACT_ACTIVATE && on_fighter.id == (large ? take_row : choice), "and on the fighter");
        Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_ACTIVATE && s_action.id == choice, "accept takes it");
        /* a corner of the window, then the lowest portrait of the grid */
        static const float outside[][2] = {{0.01f, 0.01f}, {0.5f, 0.9f}};
        for (size_t at = 0; at < sizeof outside / sizeof outside[0]; at++) {
            const float x = outside[at][0], y = outside[at][1];
            Test_Check(point_with(MOTECH_POINTER_MOVE, x, y).kind == MWUI_ACT_NONE, "outside it the pointer takes nothing");
            check_lights(assets, 0, 0, 0);
            Test_Check(press_at(x, y).kind == MWUI_ACT_BACK && point_with(MOTECH_POINTER_RELEASE, x, y).kind == MWUI_ACT_NONE, "a press there goes back, once");
            Test_Check(point_with(MOTECH_POINTER_BACK, x, y).kind == MWUI_ACT_BACK, "and so does a secondary one");
        }
        Test_Check(UI_ScreenInput(MWUI_IN_BACK, 0, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_BACK && s_action.seat == bot, "as back does");
    }
    s_drives[0] = hand;
}

/** The one who is chosen for has its corner alone, its window gives way to the next one while it flashes, and two who are ready end side by
 * side in halves with their numbers and nothing else. */
static void check_corners(const UI_Assets *assets) {
    MwuiRect whole[SELECT_CORNERS], bay[UI_SELECT_SEATS], found;
    UI_SceneRow row;
    memset(&s_game, 0, sizeof s_game);
    for (int i = 0; i < UI_SELECT_ROSTER; i++)
        s_game.open[i] = true;
    for (int i = 0; i < SELECT_CORNERS; i++)
        s_game.seat[i] = (UI_SelectSeat){.seated = true, .choosing = true, .cell = i, .costumes = 1, .name = "TUROK"};
    open_page(UI_SELECT_OWNER_CHARACTER);
    for (int i = 0; i < SELECT_CORNERS; i++)
        Test_Check(UI_SelectViewportRect(UI_SELECT_ID_CHARACTER_VIEW + i, 1920.0f, 1080.0f, &whole[i]) == MOTECH_OK, "a player has the whole bay");

    /* Two players who are ready and the bots that share their corners, one of them chosen now. */
    for (int i = 0; i < UI_SELECT_SEATS; i++)
        s_game.seat[i] = (UI_SelectSeat){.seated = true, .choosing = i == 5 || i == 6, .idle = i == 6, .cell = i, .costumes = 2,
                                         .step = i == 5 ? SELECT_STEP_LEVEL : SELECT_STEP_DONE,
                                         .leveled = i >= 2, .level = 1, .name = "TUROK", .number = i + 1};
    s_game.teams = 4;
    open_page(UI_SELECT_OWNER_CHARACTER);
    draw_everywhere(assets, "character select with eight fighters");
    for (int i = 0; i < UI_SELECT_SEATS; i++)
        Test_Check(UI_SelectViewportRect(UI_SELECT_ID_CHARACTER_VIEW + i, 1920.0f, 1080.0f, &bay[i]) == MOTECH_OK, "every seat has a box");
    Test_Check(row_of(UI_SELECT_ID_CHARACTER_VIEW, &row) && row_of(UI_SELECT_ID_CHARACTER_VIEW + 4, &row) &&
                   bay[0].x0 == whole[0].x0 && bay[4].x1 == whole[0].x1 && bay[0].x1 < bay[4].x0 &&
                   fabsf((bay[0].x1 - bay[0].x0) - (bay[4].x1 - bay[4].x0)) <= 1.0f,
               "two who are ready stand side by side in halves of their corner");
    Test_Check(!row_of(UI_SELECT_ID_CHARACTER_VIEW + 1, &row) && row_of(UI_SELECT_ID_CHARACTER_VIEW + 5, &row) &&
                   same_box(bay[5], whole[1], 0.01f),
               "a bot that is chosen has the whole corner");
    Test_Check(row_of(UI_SELECT_ID_CHARACTER_VIEW + 2, &row) && !row_of(UI_SELECT_ID_CHARACTER_VIEW + 6, &row),
               "and one nobody chooses for yet waits");
    static const int ready[] = {0, 4, 2, 3, 7};
    for (size_t i = 0; i < sizeof ready / sizeof ready[0]; i++) {
        const MwuiRect *at = &bay[ready[i]];
        Test_Check(fills_in(*at, BADGE_PLATE, &s_words_in) == 1 && fills_in(*at, CHOICE_PLATE, &found) == 1 && !row_of(UI_SELECT_ID_CHARACTER_ROW + ready[i], &row),
                   "a fighter who is ready has its number and a plate that turns nothing");
        /* The bold font has one bank, and the font of the fixture stands in for it. The thin digits are in a later bank. */
        memset(&s_drawn, 0, sizeof s_drawn);
        Test_Check(UI_SceneEmit(assets, &k_api, 1920.0f, 1080.0f) == MOTECH_OK, "the badges draw");
        Test_Check(s_drawn.words.x1 > s_drawn.words.x0 && s_drawn.banked == 0 && s_drawn.words.x0 >= s_words_in.x0 && s_drawn.words.x1 <= s_words_in.x1 &&
                       s_drawn.words.y0 >= s_words_in.y0 && s_drawn.words.y1 <= s_words_in.y1,
                   "its number is in the bold font and stands inside the badge");
        s_words_in = (MwuiRect){at->x0, 0.5f * (at->y0 + at->y1), at->x1, at->y1};
        memset(&s_drawn, 0, sizeof s_drawn);
        Test_Check(UI_SceneEmit(assets, &k_api, 1920.0f, 1080.0f) == MOTECH_OK && !(s_drawn.words.x1 > s_drawn.words.x0) &&
                       fills_in(s_words_in, Team_Look(0).rgb, &found) == 1,
                   "with the sign of its team alone, and no word");
    }
    s_words_in = (MwuiRect){0};
    check_choice(assets, 5, true);
    s_game.seat[6].idle = false; /* somebody else is chosen for, so the panel stands in the bay */
    check_choice(assets, 5, false);
    s_game.seat[6].idle = true;
    s_game.seat[5].step = SELECT_STEP_LEVEL;

    /* The bot is locked in: the two windows tween to halves for as long as the flash lasts. */
    s_drives[0] = 5;
    open_page(UI_SELECT_OWNER_CHARACTER);
    Test_Check(UI_SelectStep(MENU_STEP) == MOTECH_OK, "the page stands");
    s_game.seat[5].choosing = false;
    s_game.seat[5].step = SELECT_STEP_DONE;
    Test_Check(UI_ScreenRefresh(UI_SELECT_OWNER_CHARACTER) == MOTECH_OK, "the bot is ready");
    float wide = whole[1].x1 - whole[1].x0;
    int moves = 0;
    for (int i = 0; i < 40; i++) {
        MwuiRect first, second;
        Test_Check(UI_SelectStep(MENU_STEP) == MOTECH_OK && UI_SelectViewportRect(UI_SELECT_ID_CHARACTER_VIEW + 5, 1920.0f, 1080.0f, &second) == MOTECH_OK &&
                       UI_SelectViewportRect(UI_SELECT_ID_CHARACTER_VIEW + 1, 1920.0f, 1080.0f, &first) == MOTECH_OK,
                   "the windows move");
        Test_Check(second.x1 - second.x0 <= wide && first.x1 <= second.x0 + 1.0f, "the window of the bot shrinks and the two never overlap");
        moves += second.x1 - second.x0 < wide;
        wide = second.x1 - second.x0;
        memset(&s_drawn, 0, sizeof s_drawn);
        Test_Check(UI_SceneEmit(assets, &k_api, 1920.0f, 1080.0f) == MOTECH_OK, "the page draws on the way");
    }
    Test_Check(moves >= 8, "it is a tween");
    /* The strip between the two takes a cell and a box ends on whole pixels. */
    Test_Check(fabsf(wide - 0.5f * (whole[1].x1 - whole[1].x0)) <= 0.5f * SELECT_HALF_GAP * 1080.0f / 222.0f + 2.0f, "and ends at a half");

    /* The input of a player moves the bot it chooses for, and that of one with nobody left moves nothing. */
    s_game.seat[5].choosing = true;
    s_game.seat[5].step = SELECT_STEP_FIGHTER;
    s_drives[1] = SELECT_NOBODY;
    open_page(UI_SELECT_OWNER_CHARACTER);
    Test_Check(UI_ScreenInput(MWUI_IN_RIGHT, 0, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_FOCUS && s_action.seat == 5,
               "a player chooses for the bot");
    s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
    Test_Check(UI_ScreenInput(MWUI_IN_RIGHT, 1, 0.0f, 0.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_NONE, "and a free hand for none");
    s_drives[0] = 0;
    s_drives[1] = 1;
    memset(&s_game, 0, sizeof s_game);
}

/** Draws the page and gives the box of the portrait of a seat. */
static MwuiRect portrait_at(const UI_Assets *assets, int seat) {
    MwuiRect box = {0};
    memset(&s_drawn, 0, sizeof s_drawn);
    Test_Check(UI_SceneEmit(assets, &k_api, 1920.0f, 1080.0f) == MOTECH_OK, "the page draws");
    Test_Check(UI_SelectViewportRect(UI_SELECT_ID_CHARACTER_VIEW + seat, 1920.0f, 1080.0f, &box) == MOTECH_OK, "the seat has a box");
    return box;
}

/** The bay of a bot is empty until its turn and whole from then on: while its fighter, its level, its skin and its team are chosen. */
static void check_bot_turn(const UI_Assets *assets) {
    enum { TEAMS = 4 };
    UI_SceneRow row;
    MwuiRect found;
    for (int bot = 1; bot < SELECT_CORNERS; bot++) {
        memset(&s_game, 0, sizeof s_game);
        s_game.teams = TEAMS;
        for (int i = 0; i < UI_SELECT_ROSTER; i++)
            s_game.open[i] = true;
        for (int i = 0; i < SELECT_CORNERS; i++)
            s_game.seat[i] = (UI_SelectSeat){.seated = true, .choosing = i > 0, .idle = i > 0, .cell = i, .costumes = 2, .leveled = i > 0,
                                             .level = 1, .name = "TUROK"};
        s_drives[0] = 0;
        open_page(UI_SELECT_OWNER_CHARACTER);
        const MwuiRect whole = portrait_at(assets, bot);
        Test_Check(!row_of(UI_SELECT_ID_CHARACTER_VIEW + bot, &row) && fills_in(whole, BADGE_RIM, &found) == 0 && fills_in(whole, CHOICE_PLATE, &found) == 0,
                   "a bot whose turn has not come has an empty bay with no badge");

        s_game.seat[bot].idle = false;
        s_drives[0] = bot;
        for (int step = SELECT_STEP_FIGHTER; step <= SELECT_STEP_DONE; step++) {
            const bool chooses = step != SELECT_STEP_DONE;
            s_game.seat[bot].step = (SelectStep)step;
            s_game.seat[bot].choosing = chooses;
            Test_Check(UI_ScreenRefresh(UI_SELECT_OWNER_CHARACTER) == MOTECH_OK, "the next step comes");
            Test_Check(same_box(portrait_at(assets, bot), whole, 0.01f) && row_of(UI_SELECT_ID_CHARACTER_VIEW + bot, &row),
                       "its fighter has the whole bay in every step");
            Test_Check(fills_in(whole, CHOICE_PLATE, &found) == 1, "one plate shows at a time, and the last one stays");
            const bool turns = chooses && step != SELECT_STEP_FIGHTER;
            Test_Check(row_of(UI_SELECT_ID_CHARACTER_ROW + bot, &row) == turns && row_of(UI_SELECT_ID_CHARACTER_TAKE + bot, &row) == turns,
                       "which takes the cursor off the grid past the first step");
        }
    }
    s_drives[0] = 0;
    memset(&s_game, 0, sizeof s_game);
}

/** The team row shows the sign of the team that is chosen now and no other one. */
static void check_team_step(const UI_Assets *assets) {
    enum { TEAMS = 4, MANY = 6 };
    const MwuiRect middle = {690.0f, 440.0f, 1232.0f, 632.0f};
    MwuiRect found;
    for (int team = 0; team < MANY; team++) {
        const int teams = team < TEAMS ? TEAMS : MANY;
        seat_ready_and_one(0, SELECT_STEP_TEAM);
        s_game.teams = teams;
        s_game.seat[0].team = team;
        open_page(UI_SELECT_OWNER_CHARACTER);
        draw_page(assets);
        for (int other = 0; other < teams; other++)
            Test_Check(fills_in(middle, Team_Look((uint32_t)other).rgb, &found) == (other == team), "the panel shows its own team alone");
    }
    draw_everywhere(assets, "character select with teams");
    s_drives[0] = 0;
    memset(&s_game, 0, sizeof s_game);
}

/** Clicks every notice far from its prompt: the corners, the middle and the bar beside a wide window. */
static void check_notice_click(void) {
    /* The window width, then the point. */
    static const float at[][3] = {{1920.0f, 1.0f, 1.0f},       {1920.0f, 1919.0f, 1.0f},  {1920.0f, 1.0f, 1079.0f},
                                  {1920.0f, 1919.0f, 1079.0f}, {1920.0f, 960.0f, 540.0f}, {2560.0f, 5.0f, 540.0f}};
    uint64_t serial = 0;
    for (s_notice = PAUSE_NOTICE_ARENA; s_notice <= PAUSE_NOTICE_GAUNTLET; s_notice++) {
        open_page(MATCH_SCREEN_OPTIONS);
        Test_Check(UI_ScreenOpen(PAUSE_SCREEN_START) == MOTECH_OK, "the notice opens over the options");
        for (int i = 0; i < 2 * STEPS_IN; i++)
            UI_SceneStep(MENU_STEP, nullptr);
        for (size_t i = 0; i < sizeof at / sizeof at[0]; i++) {
            MoTechPointerEvent event = {.serial = ++serial, .kind = MOTECH_POINTER_PRESS, .point = {at[i][1], at[i][2]}};
            s_action = (MwuiAction){.kind = MWUI_ACT_NONE};
            Test_Check(UI_ScreenPointer(&event, at[i][0], 1080.0f) == MOTECH_OK, "the press is taken");
            event.serial = ++serial;
            event.kind = MOTECH_POINTER_RELEASE;
            Test_Check(UI_ScreenPointer(&event, at[i][0], 1080.0f) == MOTECH_OK && s_action.kind == MWUI_ACT_ACTIVATE &&
                           s_action.id == PAUSE_ROW_NOTICE_START,
                       "a click anywhere on the notice continues");
        }
        Test_Check(UI_ScreenClose(PAUSE_SCREEN_START) == MOTECH_OK, "the notice closes");
    }
    s_notice = PAUSE_NOTICE_ARENA;
}

/** Draws the page at full HD and gives where its two arrows stand. */
static void arrows_of(const UI_Assets *assets, MwuiRect *left, MwuiRect *right) {
    memset(&s_drawn, 0, sizeof s_drawn);
    Test_Check(UI_SceneEmit(assets, &k_api, 1920.0f, 1080.0f) == MOTECH_OK, "the page draws");
    Test_Check(shows(UI_ART_ARROW_LEFT) && shows(UI_ART_ARROW_RIGHT), "with its arrows");
    *left = s_drawn.span[picture_of(UI_ART_ARROW_LEFT)];
    *right = s_drawn.span[picture_of(UI_ART_ARROW_RIGHT)];
}

/** Presses a row on its left arrow, on its value and on its right arrow: back, on and on. */
static void check_presses(int id, MwuiRect left, MwuiRect right) {
    const float y = (left.y0 + left.y1) * 0.5f / 1080.0f;
    const float at[] = {left.x0 - 8.0f, (left.x0 + left.x1) * 0.5f, left.x1 + 8.0f, (left.x0 + right.x1) * 0.5f, (right.x0 + right.x1) * 0.5f};
    for (size_t i = 0; i < sizeof at / sizeof at[0]; i++) {
        const MwuiAction action = press_at(at[i] / 1920.0f, y);
        (void)point_with(MOTECH_POINTER_RELEASE, at[i] / 1920.0f, y);
        Test_Check(action.kind == MWUI_ACT_ADJUST && action.id == id, "a press on a selector turns it");
        Test_Check(action.delta == (i < 3 ? -1 : 1),
                   "on and near the left arrow a press turns back, on the value and the right arrow it turns on");
    }
}

/** The arrows of the mode of a match stand still under its shortest and its longest title and turn it both ways. */
static void check_page_arrows(const UI_Assets *assets) {
    static const char *const titles[] = {"mode_frag_tag", "mode_capture_the_flag"};
    MwuiRect left[2], right[2];
    set_match();
    Match_StateGet()->mode.fixed = true; /* the mode alone has arrows */
    for (int i = 0; i < 2; i++) {
        Match_StateGet()->mode.title = titles[i];
        open_page(MATCH_SCREEN_MODE);
        arrows_of(assets, &left[i], &right[i]);
        Test_Check(same_box(left[i], left[0], 0.01f) && same_box(right[i], right[0], 0.01f), "no title moves the arrows");
        check_presses(MATCH_ROW_MODE, left[i], right[i]);
    }
    set_match();
}

/** The pages of the two screens this test adds: a tab row, and a pause panel. */
static MwuiNode k_tab_rows[] = {{.kind = MWUI_TABS, .id = 1, .text_key = "=CONTROLLER 1"}};
static const MwuiNode k_tab_root = {.kind = MWUI_PANEL, .min_w = 200.0f, MWUI_CHILDREN(k_tab_rows)};
enum { TAB_SCREEN = 900, PAUSE_PANEL_SCREEN = 901 };

static const MwuiNode *build_tab(void *state, int *focus_id) {
    (void)state;
    *focus_id = 1;
    return &k_tab_root;
}

static const char *no_text(void *state, const char *key) {
    (void)state, (void)key;
    return nullptr;
}

/** A tab row draws the cartridge's two arrows in their 4 by 10 shape, and a pause panel leaves with no empty bar. */
static void check_arrows_and_closing(const UI_Assets *assets) {
    const UI_ScreenDef tab = {.owner = TAB_SCREEN, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU, .name = "tab",
                              .build = build_tab, .text = no_text, .type = &UI_SCREEN_MENU};
    const UI_ScreenDef pause = {.owner = PAUSE_PANEL_SCREEN, .backdrop = UI_BACKDROP_PAUSE, .layer = UI_LAYER_MENU,
                                .name = "pause panel", .build = build_tab, .text = no_text, .type = &UI_SCREEN_PAUSE};
    Test_Check(UI_ScreenRegister(&tab) == MOTECH_OK && UI_ScreenRegister(&pause) == MOTECH_OK, "the two screens register");
    open_page(TAB_SCREEN);
    memset(&s_drawn, 0, sizeof s_drawn);
    Test_Check(UI_SceneEmit(assets, &k_api, 1920.0f, 1080.0f) == MOTECH_OK, "the tab row draws");
    const MwuiRect left = s_drawn.span[picture_of(UI_ART_ARROW_LEFT)], right = s_drawn.span[picture_of(UI_ART_ARROW_RIGHT)];
    Test_Check(left.x1 < right.x0 && left.y1 - left.y0 > 20.0f &&
                   fabsf((left.x1 - left.x0) - 0.4f * (left.y1 - left.y0)) <= 1.0f &&
                   fabsf((right.x1 - right.x0) - (left.x1 - left.x0)) <= 1.0f,
               "the arrows flank the name, as tall as its line and 4 by 10");
    UI_SceneRow row;
    Test_Check(row_of(1, &row) && fabsf((left.x0 - row.x0 * 1920.0f) - (row.x1 * 1920.0f - right.x1)) <= 1.0f &&
                   left.x0 - row.x0 * 1920.0f < 0.1f * (row.x1 - row.x0) * 1920.0f,
               "the arrows stand at the two edges of the row");
    static const char *const names[] = {"=A", "=CONTROLLER 1", "=A NAME THAT IS FAR TOO LONG FOR THE ROW IT IS IN"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        MwuiRect now_left, now_right;
        k_tab_rows[0].text_key = names[i];
        Test_Check(UI_ScreenRefresh(TAB_SCREEN) == MOTECH_OK, "the name changes");
        arrows_of(assets, &now_left, &now_right);
        Test_Check(same_box(now_left, left, 0.01f) && same_box(now_right, right, 0.01f), "and the arrows stand still");
        check_presses(1, now_left, now_right);
    }
    k_tab_rows[0].text_key = "=CONTROLLER 1";
    open_page(PAUSE_PANEL_SCREEN);
    Test_Check(UI_ScreenClose(PAUSE_PANEL_SCREEN) == MOTECH_OK, "the pause panel closes");
    UI_SceneStep(MENU_STEP, nullptr);
    UI_SceneStep(MENU_STEP, nullptr);
    memset(&s_drawn, 0, sizeof s_drawn);
    Test_Check(UI_SceneEmit(assets, &k_api, 1920.0f, 1080.0f) == MOTECH_OK && s_drawn.quads == 0,
               "a closing pause panel draws nothing");
    Test_Check(PauseShowsHud(-1) && PauseShowsHud(PAUSE_SCREEN_ROOT) && PauseShowsHud(PAUSE_SCREEN_QUIT) &&
                   !PauseShowsHud(PAUSE_SCREEN_RULES) && !PauseShowsHud(20001),
               "the HUD shows beside the pause bay and behind no options page");
}

/**
 * Runs the checks of the four pages and the notice after them, with the argument "cast" the pages that hold pack characters,
 * or with "loadout" the weapon select page.
 * @param argc The argument count.
 * @param argv The arguments.
 * @return 0 when every check passed.
 */
int main(int argc, char **argv) {
    const bool cast = argc == 2 && strcmp(argv[1], "cast") == 0;
    const bool loadout = argc == 2 && strcmp(argv[1], "loadout") == 0;
    Test_Check(argc == 1 || cast || loadout, "the one argument this test takes is cast or loadout");
    ui_test_pack_load();
    Test_Check(InTest_Engine() != nullptr, "the test engine builds before the plugin that reads it");
    const MoTechPluginInfo info = IN_Plugin();
    Test_Check(motech_engine_register_plugin(InTest_Engine(), &info) == MOTECH_OK, "the input plugin registers");
    motech_config_unbind_all(IN_Config());
    Test_Check(IN_KeymapAssignMenu(IN_Config(), "enter", IN_MENU_CONFIRM) == MOTECH_OK, "Enter confirms");
    UI_Assets *assets = fixture_assets();
    UI_ScreensSelect();
    UI_ScreensMatch();
    UI_ScreensPause();
    if (cast || loadout) {
        if (cast) {
            check_cast(assets);
            check_categories(assets);
            check_shift_sound(assets);
            check_grid_slides(assets);
            check_random_cursor(assets);
            check_ring_chrome(assets);
            check_cast_light(assets);
            check_unlock_square(assets);
            check_starter_squares(assets);
            check_trial_seats(assets);
        } else {
            check_loadouts(assets);
            check_shared_racks(assets);
            check_wires(assets);
            check_shapes(assets);
        }
        UI_ScreenReset();
        UI_SceneClearAll();
        UI_AssetsFree(assets);
        IN_Shutdown();
        return 0;
    }
    check_characters(assets);
    check_paired_bays();
    check_bay_crop();
    check_bag_racks(assets);
    check_wide_bays(assets);
    check_player_badges(assets);
    check_widescreen(assets);
    check_arenas(assets);
    check_mode_arrows(assets);
    check_actions(assets);
    check_mode_options(assets);
    check_options(assets);
    check_steel(assets);
    open_page(MATCH_SCREEN_MODE);
    check_steel(assets);
    check_corners(assets);
    check_bot_turn(assets);
    check_team_step(assets);
    check_panel_way(assets);
    check_panels_apart(assets);
    check_page_arrows(assets);
    check_notice(assets);
    check_notice_click();
    check_rack_swap();
    check_arrows_and_closing(assets);
    motech_config_unbind_all(IN_Config());
    open_page(MATCH_SCREEN_MAPS);
    draw_everywhere(assets, "map select with nothing bound to confirm");
    UI_ScreenReset();
    UI_SceneClearAll();
    UI_AssetsFree(assets);
    IN_Shutdown();
    return 0;
}

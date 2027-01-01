/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The frames of PLAYER AWARDS while its badges turn. A picture shows the page as it was last built and, over it, the coins that the 3D of
 * the same tick holds. So on every tick each badge on the glass must be drawn once: flat by the page, or as a coin in the same place.
 * The defect this guards against is a page that moves after its coins were read. Then the first picture of the slide has no badge, the
 * last one has every badge twice, and a badge at the right steel blinks or doubles. The page, its actions and the unit that draws the
 * coins are the real ones. The window, the models and the draw of a model are the test's own. */
#include <math.h>
#include <string.h>

#include "COMMON/FIXED_STEP.H"
#include "COMMON/OBJECTRECAT28.H"
#include "MENU/HONORS_MODELS.H"
#include "MENU/MENU_MODELS.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/ACHIEVEMENTS.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "assets/award_art.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "renderer/r_model.h"
#include "test_check.h"
#include "ui/screens/award_turn.h"
#include "ui/screens/console_page.h"
#include "ui/screens/honors_screens.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

/* ---- the window, the player and the awards ---------------------------------------------------------------------------- */

static float s_width, s_height;
void UI_SceneTarget(float *width, float *height) {
    *width = s_width;
    *height = s_height;
}
void Hud_TargetSize(uint32_t *width, uint32_t *height) {
    *width = (uint32_t)s_width;
    *height = (uint32_t)s_height;
}

int G_BadgesPlayer(BadgesPlayer *out) {
    *out = (BadgesPlayer){.name = "ALPHA", .rank = "ASSASSIN"};
    return MOTECH_OK;
}
const char *G_BadgesMedalName(int medal) {
    (void)medal;
    return "A MEDAL";
}
void Awards_Prepare(void) {}

static int s_award_count;
static int award_count(void) {
    return s_award_count;
}
/** Every second badge is earned, so the grid holds sockets, medals and awards of both looks. */
static bool award_read(int index, HonorsAward *out) {
    *out = (HonorsAward){.name = "AN AWARD", .goal = "PLAY A MATCH", .owner = "MONKEY WARS", .held = index % 2 == 0};
    Com_Text(out->picture, sizeof out->picture, "award/%d", index);
    Com_Text(out->locked, sizeof out->locked, "award/%d/locked", index);
    return index < s_award_count;
}
static HonorsMedal medal_read(int medal) {
    return (HonorsMedal){.held = medal % 2 == 0};
}

/* ---- the models, all of which load ------------------------------------------------------------------------------------- */

MoTechVfs *Geometry_ModelsVfs(void) {
    return nullptr;
}
bool Awards_Face(int index, bool held, AwardFace *out) {
    (void)held;
    *out = (AwardFace){0};
    return index >= 0 && index < s_award_count;
}
int Awards_LoadModel(int index, struct Pack_Model *out) {
    (void)index;
    (void)out;
    return MOTECH_OK;
}
int AwardArt_Coin(const MoTechVfs *vfs, const AwardFace *faces, uint32_t count, Pack_Model *out) {
    (void)vfs;
    (void)faces;
    (void)out;
    return count > 0 ? MOTECH_OK : MOTECH_ERR_INVALID;
}
R_ModelHandle R_ModelRegister(const Pack_Model *model) {
    (void)model;
    return 1;
}
static uint32_t s_held[64];
static int s_held_count;
void Geometry_ModelAdopt(uint32_t key, R_ModelHandle handle, struct Pack_Model *model) {
    (void)handle;
    (void)model;
    Test_Check(s_held_count < 64 && !Geometry_ModelHeld(key), "a model is taken once");
    s_held[s_held_count++] = key;
}
bool Geometry_ModelHeld(uint32_t key) {
    for (int i = 0; i < s_held_count; i++) {
        if (s_held[i] == key) {
            return true;
        }
    }
    return false;
}
void Geometry_ModelDrop(uint32_t key) {
    for (int i = 0; i < s_held_count; i++) {
        if (s_held[i] == key) {
            s_held[i] = s_held[--s_held_count];
            return;
        }
    }
}

/* ---- what a picture holds --------------------------------------------------------------------------------------------- */

/** A badge in a picture. */
typedef struct Seen {
    HonorsPoint at; /* its middle, in target pixels */
    float wide;     /* of a flat one, in cells of the page */
    float angle;    /* of a coin, in degrees */
} Seen;

/** The badges of one kind in a picture. */
typedef struct SeenList {
    Seen seen[HONORS_ITEMS_MOST * 2];
    int count;
} SeenList;

static void note(SeenList *list, Seen seen) {
    Test_Check(list->count < (int)(sizeof list->seen / sizeof list->seen[0]), "there is room for every badge");
    list->seen[list->count++] = seen;
}

static SeenList s_coins; /* of the newest tick */
static f32 s_angle;      /* of the model placed last */

void Menu_PlaceModel(MenuModelItem *item, s32 model, f32 scale, CVector3 position, f32 angle, f32 turn) {
    (void)item;
    (void)model;
    (void)scale;
    (void)position;
    (void)turn;
    s_angle = angle;
}

/** Notes a coin of the grid. The badge of the bay slides with its console, and no coin does. */
void Menu_DrawModelIn(MenuModelItem *item, MwuiRect page, float w, float h, MenuModelLook look, bool solid, bool slides) {
    (void)item;
    (void)solid;
    Test_Check(w == s_width && h == s_height && (slides || Geometry_ModelHeld(look.pack_key)), "a model that is there is drawn in the window");
    if (slides) {
        return;
    }
    /* The picture of the camera is 296 cells wide from 6 left of the page, and the coin stands at HONORS_STAND_MEDAL in it. */
    const float x = (HONORS_STAND_MEDAL.x + 6.0f) / 296.0f, y = HONORS_STAND_MEDAL.y / (float)MWUI_PAGE_ROWS;
    note(&s_coins, (Seen){.at = {page.x0 + (page.x1 - page.x0) * x, page.y0 + (page.y1 - page.y0) * y}, .angle = s_angle});
}

/** The pages as they register. The scene draws the tree that a page built last, so the test keeps its root and builds nothing itself. */
static UI_ScreenDef s_defs[3];
static const MwuiNode *s_roots[3];
static int s_builds[3];

static const MwuiNode *note_build(int page, void *state, int *focus_id) {
    s_roots[page] = s_defs[page].build(state, focus_id);
    s_builds[page]++;
    return s_roots[page];
}
static const MwuiNode *note_awards(void *state, int *focus_id) {
    return note_build(HONORS_OWNER_AWARDS - HONORS_OWNER_HUB, state, focus_id);
}
static const MwuiNode *note_career(void *state, int *focus_id) {
    return note_build(HONORS_OWNER_CAREER - HONORS_OWNER_HUB, state, focus_id);
}
int real_register(const UI_ScreenDef *def) __asm__("__real_UI_ScreenRegister");
int noted_register(const UI_ScreenDef *def) __asm__("__wrap_UI_ScreenRegister");
int noted_register(const UI_ScreenDef *def) {
    if (def->owner < HONORS_OWNER_HUB || def->owner > HONORS_OWNER_CAREER) {
        return real_register(def);
    }
    UI_ScreenDef noted = *def;
    s_defs[def->owner - HONORS_OWNER_HUB] = *def;
    if (def->owner == HONORS_OWNER_AWARDS) {
        noted.build = note_awards;
    } else if (def->owner == HONORS_OWNER_CAREER) {
        noted.build = note_career;
    }
    return real_register(&noted);
}

/** Finds the middle of a box of the page in target pixels. */
static HonorsPoint middle_of(MwuiCells cells) {
    const MwuiRect box = mwui_square_box((MwuiRect){0.0f, 0.0f, s_width, s_height}, &k_honors_widen, cells, MWUI_HOLD_PAGE);
    return (HonorsPoint){0.5f * (box.x0 + box.x1), 0.5f * (box.y0 + box.y1)};
}

/** Notes the flat badges of a tree by the height they have on the grid, and the buttons of the badges that have a part on the glass. */
static void read_page(const MwuiNode *node, SeenList *flat, SeenList *buttons) {
    const Seen seen = {.at = middle_of(node->cells), .wide = node->cells.w};
    if (node->kind == MWUI_IMAGE && node->cells.w <= 14.0f && node->cells.h == 14.0f) {
        note(flat, seen);
    }
    if (node->kind == MWUI_BUTTON && node->id >= HONORS_ID_ITEM_FIRST) {
        note(buttons, seen);
    }
    for (int i = 0; i < node->child_count; i++) {
        read_page(&node->children[i], flat, buttons);
    }
}

/** Counts the badges of a list whose middle is at a point, but for the whole pixels of a box. */
static int count_at(const SeenList *list, HonorsPoint at) {
    static constexpr float NEAR = 1.5f;
    int count = 0;
    for (int i = 0; i < list->count; i++) {
        const HonorsPoint found = list->seen[i].at;
        count += fabsf(found.x - at.x) < NEAR && fabsf(found.y - at.y) < NEAR;
    }
    return count;
}

/** Counts the badges of a list that a coin at a point covers in part. Its row is as high as a badge. */
static int count_under(const SeenList *list, HonorsPoint at) {
    const float side = 14.0f * s_height / (float)MWUI_PAGE_ROWS;
    int count = 0;
    for (int i = 0; i < list->count; i++) {
        const HonorsPoint found = list->seen[i].at;
        count += fabsf(found.x - at.x) < side && fabsf(found.y - at.y) < 0.5f * side;
    }
    return count;
}

/**
 * Checks the picture after a tick: the page as it was last built under the coins of the tick.
 * @return How many coins it holds.
 */
static int check_picture(void) {
    static constexpr float RADIANS = 0.017453293f;
    static SeenList flat, buttons;
    flat.count = 0;
    buttons.count = 0;
    read_page(s_roots[HONORS_OWNER_AWARDS - HONORS_OWNER_HUB], &flat, &buttons);
    Test_Check(buttons.count > 0, "the glass has badges, also when it scrolled past some medals");
    Test_Check(flat.count + s_coins.count > 0, "the grid is never blank");
    for (int i = 0; i < s_coins.count; i++) {
        const Seen *coin = &s_coins.seen[i];
        Test_Check(count_under(&flat, coin->at) == 0, "no coin lies over a flat badge");
        Test_Check(count_at(&buttons, coin->at) == 1, "a coin turns where its badge stands");
        Test_Check(coin->angle == s_coins.seen[0].angle, "all coins have one angle");
    }
    for (int i = 0; i < buttons.count; i++) {
        const HonorsPoint at = buttons.seen[i].at;
        const int drawn = count_at(&flat, at) + count_at(&s_coins, at);
        Test_Check(drawn > 0, "no badge on the glass drops out");
        Test_Check(drawn < 2, "and none is drawn twice");
    }
    const float wide = s_coins.count > 0 ? 14.0f * fabsf(cosf(RADIANS * s_coins.seen[0].angle)) : 14.0f;
    for (int i = 0; i < flat.count && s_coins.count > 0; i++) {
        Test_Check(fabsf(flat.seen[i].wide - wide) < 0.01f, "a badge at the steel is as narrow as the coins look");
    }
    return s_coins.count;
}

/* ---- the ticks ------------------------------------------------------------------------------------------------------- */

/** Runs a tick after its inputs in the order of the program: the game builds the 3D of the frame, and then the menus step. */
static void tick(void) {
    s_coins.count = 0;
    Menu_DrawHonorsModel();
    UI_SceneStep(g_tickSeconds, nullptr);
}

static void press(MwuiInput input) {
    Test_Check(UI_ScreenInput(input, 0, 0.0f, 0.0f) == MOTECH_OK, "an input is answered");
}

/** Runs the ticks of some seconds and checks each picture. Returns how many of them hold coins. */
static int run(double seconds) {
    int turning = 0;
    for (double at = 0.0; at < seconds; at += g_tickSeconds) {
        tick();
        turning += check_picture() > 0;
    }
    return turning;
}

static void open_page(int owner) {
    UI_ScreenReset();
    UI_SceneClearAll();
    Honors_Enter(owner);
    Test_Check(UI_ScreenOpen(owner) == MOTECH_OK, "the page opens");
    for (double at = 0.0; at < 1.5; at += g_tickSeconds) {
        tick();
    }
    Test_Check(UI_SceneSettled(UI_LAYER_MENU), "and stands");
}

/** The awards come and go, also when the strap turns them around on the way and when the player leaves before they stand. */
static void slides(void) {
    const int whole = (int)lround(AWARD_FOLD_SECONDS / g_tickSeconds);
    open_page(HONORS_OWNER_AWARDS);
    Test_Check(run(0.1) == 0, "nothing turns before the strap");
    for (int way = 0; way < 2; way++) {
        press(MWUI_IN_OPTIONS);
        const int turning = run(2.0 * AWARD_FOLD_SECONDS);
        Test_Check(turning >= whole - 1 && turning <= whole, "the badges turn in every picture of the slide");
    }
    for (int times = 0; times < 4; times++) {
        press(MWUI_IN_OPTIONS);
        Test_Check(run(0.3 * AWARD_FOLD_SECONDS) > 0, "they turn around where they are");
    }
    press(MWUI_IN_OPTIONS);
    Test_Check(run(0.5 * AWARD_FOLD_SECONDS) > 0, "and turn when the player leaves");
    press(MWUI_IN_BACK);
    for (int i = 0; i < whole && UI_SceneOwner(UI_LAYER_MENU) == HONORS_OWNER_AWARDS; i++) {
        tick();
        Test_Check(check_picture() == 0, "the page goes with every badge flat");
    }
}

/** A grid that scrolls shifts a column and folds, in both orders. */
static void scrolls(void) {
    open_page(HONORS_OWNER_AWARDS);
    press(MWUI_IN_OPTIONS);
    (void)run(1.0);
    for (int i = 0; i < 3; i++) {
        press(MWUI_IN_NEXT_PAGE);
        Test_Check(run(0.05) == 0, "a shift turns nothing");
    }
    press(MWUI_IN_OPTIONS);
    Test_Check(run(1.0) > 0, "the awards go from where they are");
}

/** CAREER STATS follows its fighter in the frame that loads it, as the bays step before this in the build. */
static void career(void) {
    const int *builds = &s_builds[HONORS_OWNER_CAREER - HONORS_OWNER_HUB];
    open_page(HONORS_OWNER_CAREER);
    for (int i = 0; i < 2; i++) {
        const int before = *builds;
        UI_SelectStateGet()->career_waits = i == 0;
        Menu_DrawHonorsModel();
        Test_Check(*builds == before + 1, "the window is built again at once");
        tick();
        Test_Check(*builds == before + 1, "and only then");
    }
}

int main(void) {
    static const HonorsSource source = {.count = award_count, .read = award_read, .medal = medal_read};
    static const float windows[][2] = {{1920.0f, 1080.0f}, {640.0f, 480.0f}};
    static const double rates[] = {60.0, 120.0, 144.0};
    static const int counts[] = {4, 31};
    UI_ScreensHonors();
    Honors_SetSource(&source);
    for (size_t w = 0; w < sizeof windows / sizeof windows[0]; w++) {
        s_width = windows[w][0];
        s_height = windows[w][1];
        for (size_t r = 0; r < sizeof rates / sizeof rates[0]; r++) {
            g_tickSeconds = 1.0 / rates[r];
            for (size_t c = 0; c < sizeof counts / sizeof counts[0]; c++) {
                s_award_count = counts[c];
                slides();
                scrolls();
            }
        }
    }
    career();
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The turning badges of PLAYER AWARDS.
 *
 * PLAYER AWARDS swings the badge under the cursor in a bay of its page: a map medal and an award as a round coin with its picture, and
 * each of the 14 other medals as its own model of the cartridge. When the awards of the port come in, every badge of the grid turns
 * once as a coin too. All of those are one model with a face for each badge, so a turn of the whole grid loads nothing.
 *
 * A badge that turns has no flat picture, so the coins and the page of one frame must come from one build of the page. The page
 * moves here for that reason, before its coins are read, and nothing moves it after that until the next frame.
 */
#include "MENU/HONORS_MODELS.H"

#include <math.h>
#include <stdio.h>

#include "COMMON/FIXED_STEP.H"
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/MENU_SCREEN_SETUP.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MENU/MENU_MODELS.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/ACHIEVEMENTS.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "RENDER/GEOMETRY_PART_LOOK.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "assets/award_art.h"
#include "assets/pack_model.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "renderer/r_model.h"
#include "ui/screens/honors_screens.h"
#include "ui/ui_scene.h"

/** How many medals are those of the maps, and the model of the first medal after them. */
static constexpr s32 MEDAL_MAPS = 36, MEDAL_FEATS_MODEL = 3701;
/** The placement of the medal on the cartridge: its scale, its place before the menu camera and how solid it is drawn. */
static constexpr f32 MEDAL_SCALE = 0.14f, MEDAL_ALPHA = 210.0f;
static const CVector3 k_medal_place = {17.0f, -10.0f, -50.0f};
/** The light of a medal is painted on it, so a badge in the bay swings to both sides: by this much, and once there and back in this many
 * built frames. */
static constexpr f32 MEDAL_SWING = 35.0f, MEDAL_SWING_FRAMES = 120.0f;
/** The keys of the badges of the bay by item, past those of the pickups. One stays loaded at a time. */
static constexpr uint32_t AWARD_KEY = GEOMETRY_PACK_KEY + 0xC000000u;
/** The keys of the coins of the grid, past those. Each coin carries AWARD_ART_FACES items. */
static constexpr uint32_t COINS_KEY = AWARD_KEY + 0x10000u;
constexpr int COINS_MOST = (HONORS_ITEMS_MOST + (int)AWARD_ART_FACES - 1) / (int)AWARD_ART_FACES;

static MenuModelItem s_item;
static int s_shown = -1; /* the item the model was placed for */
static int s_frames;     /* the built frames it stands there */
static int s_loaded = -1;  /* the item whose model is loaded */
static int s_refused = -1; /* the item whose model did not load, which is named once */

static MenuModelItem s_turning[HONORS_ITEMS_MOST]; /* one for each badge, so each keeps its own motion between two built frames */
static bool s_coin_refused[COINS_MOST];             /* a coin that did not load, which is named once for each visit of the page */

/**
 * Names the face of a badge.
 * @param item The badge.
 * @param out Receives it.
 * @return False past the last badge and for a path that is too long.
 */
static bool face_of(int item, AwardFace *out) {
    HonorsFace face;
    if (!Honors_Face(item, &face)) {
        return false;
    }
    if (face.medal == nullptr) {
        return Awards_Face(item - HONORS_ITEM_AWARD, face.held, out);
    }
    out->metal = face.held ? AWARD_METAL_GOLD : AWARD_METAL_DARK;
    return Com_Format(out->picture, sizeof out->picture, "%stextures/ui/%s.png", AWARD_ART_FACE, face.medal);
}

/**
 * Registers a model under a key.
 * @param key The key.
 * @param status The status of its load.
 * @param model The model, which is empty afterwards.
 * @return MOTECH_OK or why it is refused.
 */
static int adopt(uint32_t key, int status, Pack_Model *model) {
    if (status != MOTECH_OK) {
        return status;
    }
    const R_ModelHandle handle = R_ModelRegister(model);
    if (handle == R_MODEL_INVALID) {
        Pack_ModelFree(model);
        return MOTECH_ERR_UNSUPPORTED;
    }
    Geometry_ModelAdopt(key, handle, model);
    return MOTECH_OK;
}

/* ---- the badge of the bay ------------------------------------------------------------------------------------------- */

/**
 * Reads the coin of a map medal or the model of an award.
 * @param item The badge, which is earned.
 * @param out Receives the model.
 * @return MOTECH_OK or the refusal of the load.
 */
static int read_model(int item, Pack_Model *out) {
    AwardFace face;
    *out = (Pack_Model){0};
    if (item >= HONORS_ITEM_AWARD) {
        return Awards_LoadModel(item - HONORS_ITEM_AWARD, out);
    }
    return face_of(item, &face) ? AwardArt_Coin(Geometry_ModelsVfs(), &face, 1, out) : MOTECH_ERR_NOT_FOUND;
}

/**
 * Loads the model of a badge and lets the one before go.
 * @param item The badge.
 * @return Its key, or 0 for one that does not load.
 */
static uint32_t badge_model(int item) {
    const uint32_t key = AWARD_KEY + (uint32_t)item;
    if (s_loaded == item && Geometry_ModelHeld(key)) {
        return key;
    }
    if (s_loaded >= 0 && s_loaded != item) {
        Geometry_ModelDrop(AWARD_KEY + (uint32_t)s_loaded);
        s_loaded = -1;
    }
    if (s_refused == item) {
        return 0;
    }
    Pack_Model model;
    const int status = adopt(key, read_model(item, &model), &model);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "awards: the model of badge %d does not load: %s\n", item, motech_status_name(status));
        s_refused = item;
        return 0;
    }
    s_loaded = item;
    return key;
}

/** Turns the badge on to where it swings now. */
static void swing_badge(void) {
    static constexpr f32 WHOLE_TURN = 6.2831853f;
    const f32 angle = MEDAL_SWING * sinf(WHOLE_TURN * (f32)s_frames / MEDAL_SWING_FRAMES);
    Frontend_SetPreviewRotation(&s_item, (CVector3){0.0f, angle, 0.0f});
}

/**
 * Draws the badge under the cursor in its bay.
 * @param page The page.
 * @param w The width of the target.
 * @param h The height of the target.
 */
static void draw_bay(int page, float w, float h) {
    HonorsModel shown = {0};
    if (!Honors_Model(page, w, h, &shown)) {
        s_shown = -1;
        return;
    }
    const bool cartridge = shown.item >= MEDAL_MAPS && shown.item < HONORS_ITEM_AWARD;
    const uint32_t key = cartridge ? 0 : badge_model(shown.item);
    if (!cartridge && key == 0) {
        return;
    }
    if (s_shown != shown.item) {
        const s32 model = cartridge ? MEDAL_FEATS_MODEL + shown.item - MEDAL_MAPS : 0;
        Menu_PlaceModel(&s_item, model, MEDAL_SCALE, k_medal_place, 0.0f, 0.0f);
        s_shown = shown.item;
        s_frames = 0;
    }
    swing_badge();
    s_frames++;
    const f32 opaque = g_menuModelFillColor[3];
    g_menuModelFillEnabled = cartridge ? GEOMETRY_FILL_FADE : GEOMETRY_FILL_OFF;
    g_menuModelFillColor[3] = MEDAL_ALPHA;
    Menu_DrawModelIn(&s_item, shown.picture, w, h, (MenuModelLook){.pack_key = key}, !cartridge, true);
    g_menuModelFillEnabled = GEOMETRY_FILL_OFF;
    g_menuModelFillColor[3] = opaque;
}

/* ---- the badges of the grid ----------------------------------------------------------------------------------------- */

/**
 * Loads the coin that carries some of the badges.
 * @param coin The coin, whose first face is badge coin times AWARD_ART_FACES.
 * @return True when it is there.
 */
static bool coin_ready(int coin) {
    static AwardFace faces[AWARD_ART_FACES];
    const uint32_t key = COINS_KEY + (uint32_t)coin;
    if (s_coin_refused[coin] || Geometry_ModelHeld(key)) {
        return !s_coin_refused[coin];
    }
    uint32_t count = 0;
    while (count < AWARD_ART_FACES && face_of(coin * (int)AWARD_ART_FACES + (int)count, &faces[count])) {
        count++;
    }
    Pack_Model model = {0};
    const int status = adopt(key, AwardArt_Coin(Geometry_ModelsVfs(), faces, count, &model), &model);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "awards: the coin %d of the grid does not load: %s\n", coin, motech_status_name(status));
        s_coin_refused[coin] = true;
    }
    return status == MOTECH_OK;
}

/** Lets the coins of the grid go, whose faces show what was earned when the page opened. */
static void drop_coins(void) {
    for (int coin = 0; coin < COINS_MOST; coin++) {
        Geometry_ModelDrop(COINS_KEY + (uint32_t)coin);
        s_coin_refused[coin] = false;
    }
}

/**
 * Loads one coin that is missing, so that all are there before the first turn and no frame waits for more than one.
 */
static void load_ahead(void) {
    HonorsFace face;
    for (int coin = 0; coin < COINS_MOST && Honors_Face(coin * (int)AWARD_ART_FACES, &face); coin++) {
        if (!s_coin_refused[coin] && !Geometry_ModelHeld(COINS_KEY + (uint32_t)coin)) {
            (void)coin_ready(coin); /* a refusal is named there */
            return;
        }
    }
}

/**
 * Draws the badges of the grid that turn.
 * @param page The page.
 * @param w The width of the target.
 * @param h The height of the target.
 */
static void draw_grid(int page, float w, float h) {
    HonorsCoin turning;
    g_menuModelFillEnabled = GEOMETRY_FILL_OFF;
    for (int i = 0; Honors_Coin(page, w, h, i, &turning); i++) {
        const int coin = turning.item / (int)AWARD_ART_FACES;
        MenuModelItem *item = &s_turning[turning.item];
        if (!coin_ready(coin)) {
            continue;
        }
        Menu_PlaceModel(item, 0, MEDAL_SCALE, k_medal_place, turning.angle, 0.0f);
        const MenuModelLook look = {.pack_key = COINS_KEY + (uint32_t)coin, .face = turning.item % (int)AWARD_ART_FACES};
        Menu_DrawModelIn(item, turning.picture, w, h, look, true, false);
    }
}

/** Moves the page on top by the length of the tick. */
static void step_page(void) {
    const int status = Honors_Step(g_tickSeconds);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "awards: the page does not build again: %s\n", motech_status_name(status));
    }
}

/**
 * Moves the page and draws its turning badges where that build of it leaves them out.
 */
void Menu_DrawHonorsModel(void) {
    static bool s_open;
    step_page();
    const int page = UI_SceneOwner(UI_LAYER_MENU);
    uint32_t target_w = 0, target_h = 0;
    Hud_TargetSize(&target_w, &target_h);
    const float w = (float)target_w, h = (float)target_h;
    draw_bay(page, w, h);
    if (page != HONORS_OWNER_AWARDS) {
        if (s_open) {
            drop_coins();
            s_open = false;
        }
        return;
    }
    s_open = true;
    load_ahead();
    draw_grid(page, w, h);
}

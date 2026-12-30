/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The turning badge of PLAYER AWARDS.
 *
 * PLAYER AWARDS stands the badge under the cursor in a bay of its page: a map medal as a round coin with the picture of the medal,
 * each of the 14 other medals as its own model of the cartridge, and an award as its plate.
 */
#include "MENU/HONORS_MODELS.H"

#include <math.h>
#include <stdio.h>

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
/** A plate turns all the way, by this much in a built frame. The light of a medal is painted on it, so a medal swings to both sides:
 * by this much, and once there and back in this many built frames. */
static constexpr f32 PLATE_TURN = 5.0f, MEDAL_SWING = 35.0f, MEDAL_SWING_FRAMES = 120.0f;
/** The keys of the coins and the plates by item, past those of the pickups. One stays loaded at a time. */
static constexpr uint32_t AWARD_KEY = GEOMETRY_PACK_KEY + 0xC000000u;

static MenuModelItem s_item;
static int s_shown = -1; /* the item the model was placed for */
static int s_frames;     /* the built frames it stands there */
static int s_loaded = -1;  /* the item whose coin or plate is loaded */
static int s_refused = -1; /* the item whose coin or plate did not load, which is named once */

/**
 * Reads the coin of a map medal or the model of an award.
 * @param shown The badge.
 * @param out Receives the model.
 * @return MOTECH_OK or the refusal of the load.
 */
static int read_model(const HonorsModel *shown, Pack_Model *out) {
    if (shown->coin == nullptr) {
        return Awards_LoadModel(shown->item - HONORS_ITEM_AWARD, out);
    }
    char picture[PACK_IMAGE_PATH_BYTES];
    *out = (Pack_Model){0};
    Com_Text(picture, sizeof picture, "textures/ui/%s.png", shown->coin);
    return AwardArt_Coin(Geometry_ModelsVfs(), picture, out);
}

/**
 * Loads the coin or the plate of a badge and lets the one before go.
 * @param shown The badge.
 * @return Its key, or 0 for one that does not load.
 */
static uint32_t badge_model(const HonorsModel *shown) {
    const uint32_t key = AWARD_KEY + (uint32_t)shown->item;
    if (s_loaded == shown->item && Geometry_ModelHeld(key)) {
        return key;
    }
    if (s_loaded >= 0 && s_loaded != shown->item) {
        Geometry_ModelDrop(AWARD_KEY + (uint32_t)s_loaded);
        s_loaded = -1;
    }
    if (s_refused == shown->item) {
        return 0;
    }
    Pack_Model model;
    const int status = read_model(shown, &model);
    const R_ModelHandle handle = status == MOTECH_OK ? R_ModelRegister(&model) : R_MODEL_INVALID;
    if (handle == R_MODEL_INVALID) {
        (void)fprintf(stderr, "awards: the model of badge %d does not load: %s\n", shown->item, motech_status_name(status));
        Pack_ModelFree(&model);
        s_refused = shown->item;
        return 0;
    }
    Geometry_ModelAdopt(key, handle, &model);
    s_loaded = shown->item;
    return key;
}

/** Turns a medal on to where it swings now. */
static void swing_medal(void) {
    static constexpr f32 WHOLE_TURN = 6.2831853f;
    const f32 angle = MEDAL_SWING * sinf(WHOLE_TURN * (f32)s_frames / MEDAL_SWING_FRAMES);
    Frontend_SetPreviewRotation(&s_item, (CVector3){0.0f, angle, 0.0f});
}

/**
 * Draws the model of the badge under the cursor in its bay.
 */
void Menu_DrawHonorsModel(void) {
    const int page = UI_SceneOwner(UI_LAYER_MENU);
    HonorsModel shown = {0};
    uint32_t target_w = 0, target_h = 0;
    Hud_TargetSize(&target_w, &target_h);
    const float w = (float)target_w, h = (float)target_h;
    if (!Honors_Model(page, w, h, &shown)) {
        s_shown = -1;
        return;
    }
    const bool medal = shown.item < HONORS_ITEM_AWARD;
    const bool cartridge = medal && shown.coin == nullptr;
    const uint32_t key = cartridge ? 0 : badge_model(&shown);
    if (!cartridge && key == 0) {
        return;
    }
    if (s_shown != shown.item) {
        const s32 model = cartridge ? MEDAL_FEATS_MODEL + shown.item - MEDAL_MAPS : 0;
        Menu_PlaceModel(&s_item, model, MEDAL_SCALE, k_medal_place, 0.0f, medal ? 0.0f : PLATE_TURN);
        s_shown = shown.item;
        s_frames = 0;
    }
    if (medal) {
        swing_medal();
    }
    s_frames++;
    const f32 opaque = g_menuModelFillColor[3];
    g_menuModelFillEnabled = cartridge ? GEOMETRY_FILL_FADE : GEOMETRY_FILL_OFF;
    g_menuModelFillColor[3] = MEDAL_ALPHA;
    Menu_DrawModelIn(&s_item, shown.picture, w, h, key, !cartridge, true);
    g_menuModelFillEnabled = GEOMETRY_FILL_OFF;
    g_menuModelFillColor[3] = opaque;
}

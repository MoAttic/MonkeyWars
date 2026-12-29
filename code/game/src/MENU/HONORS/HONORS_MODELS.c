/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The turning medal, minigame icon and award of the HONORS pages.
 *
 * The cartridge stands the medal under the cursor in the lower bay of its page: the 36 medals of the maps share one model with a
 * picture each, and each of the 14 others has its own. The pages of the port stand the same models in their bays, and the plate of an
 * award in the place of the medal.
 */
#include "MENU/HONORS_MODELS.H"

#include <stdio.h>

#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MENU/MENU_MODELS.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/ACHIEVEMENTS.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "RENDER/GEOMETRY_PART_LOOK.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "assets/pack_model.h"
#include "motech/status.h"
#include "renderer/r_model.h"
#include "ui/screens/honors_screens.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

/** The model the medals of the maps share, how many they are, and the model of the first medal after them. */
static constexpr s32 MEDAL_MODEL = 3700, MEDAL_MAPS = 36, MEDAL_FEATS_MODEL = 3701;
/** The placement of the medal on the cartridge: its scale, its place before the menu camera, how far it turns in a built frame and
 * how solid it is drawn. */
static constexpr f32 MEDAL_SCALE = 0.14f, MEDAL_TURN = 5.0f, MEDAL_ALPHA = 210.0f;
static const CVector3 k_medal_place = {17.0f, -10.0f, -50.0f};
/** The minigame icon as the results of a trial place it. */
static constexpr s32 ICON_MODEL = 5053;
static constexpr f32 ICON_SCALE = 0.3f, ICON_TURN = 3.0f;
static const CVector3 k_icon_place = {0.0f, -5.0f, -100.0f};
/** The keys of the award models, past those of the pickups. One stays loaded at a time. */
static constexpr uint32_t AWARD_KEY = GEOMETRY_PACK_KEY + 0xC000000u;

static MenuModelItem s_item;
static int s_owner = -1, s_shown = -1; /* the page and the item the model was placed for */
static int s_award = -1;               /* the award whose model is loaded */
static int s_refused = -1;             /* the award whose model did not load, which is named once */

/**
 * Loads the model of an award and lets the one before go.
 * @param award The award.
 * @return Its key, or 0 for one that does not load.
 */
static uint32_t award_model(int award) {
    const uint32_t key = AWARD_KEY + (uint32_t)award;
    if (s_award == award && Geometry_ModelHeld(key)) {
        return key;
    }
    if (s_award >= 0 && s_award != award) {
        Geometry_ModelDrop(AWARD_KEY + (uint32_t)s_award);
        s_award = -1;
    }
    if (s_refused == award) {
        return 0;
    }
    Pack_Model model;
    const int status = Awards_LoadModel(award, &model);
    const R_ModelHandle handle = status == MOTECH_OK ? R_ModelRegister(&model) : R_MODEL_INVALID;
    if (handle == R_MODEL_INVALID) {
        (void)fprintf(stderr, "awards: the model of award %d does not load: %s\n", award, motech_status_name(status));
        Pack_ModelFree(&model);
        s_refused = award;
        return 0;
    }
    Geometry_ModelAdopt(key, handle, &model);
    s_award = award;
    return key;
}

/**
 * Places the model of an item.
 * @param item The item.
 * @param turns It turns. The one of AWARDS rests a little aside, so its thickness shows.
 */
static void place(int item, bool turns) {
    static constexpr f32 REST_ANGLE = 25.0f;
    const bool icons = item == HONORS_ITEM_ICONS;
    const bool map = item < MEDAL_MAPS;
    s32 model = 0;
    if (icons) {
        model = ICON_MODEL;
    } else if (item < HONORS_ITEM_AWARD) {
        model = map ? MEDAL_MODEL : MEDAL_FEATS_MODEL + item - MEDAL_MAPS;
    }
    const f32 scale = icons ? ICON_SCALE : MEDAL_SCALE;
    const f32 turn = icons ? ICON_TURN : MEDAL_TURN;
    const CVector3 stand = icons ? k_icon_place : k_medal_place;
    const f32 angle = turns ? 0.0f : REST_ANGLE;
    const f32 speed = turns ? turn : 0.0f;
    Menu_PlaceModel(&s_item, model, scale, stand, angle, speed);
    s_item.flags = map ? item : 0;
}

/**
 * Draws the model of the badge under the cursor in its bay.
 */
void Menu_DrawHonorsModel(void) {
    const int top = UI_ScreenTop(UI_LAYER_MENU);
    HonorsModel shown = {0};
    uint32_t target_w = 0, target_h = 0;
    Hud_TargetSize(&target_w, &target_h);
    const float w = (float)target_w, h = (float)target_h;
    const bool found = top == BADGES_OWNER ? UI_BadgesModel(w, h, &shown.item, &shown.picture) : Honors_Model(top, w, h, &shown);
    if (!found) {
        s_shown = -1;
        return;
    }
    const bool award = shown.item >= HONORS_ITEM_AWARD && shown.item != HONORS_ITEM_ICONS;
    const uint32_t key = award ? award_model(shown.item - HONORS_ITEM_AWARD) : 0;
    if (award && key == 0) {
        return;
    }
    if (s_owner != top || s_shown != shown.item) {
        place(shown.item, top != HONORS_OWNER_AWARDS);
        s_owner = top;
        s_shown = shown.item;
    }
    const f32 opaque = g_menuModelFillColor[3];
    g_menuModelFillEnabled = award ? GEOMETRY_FILL_OFF : GEOMETRY_FILL_FADE;
    g_menuModelFillColor[3] = MEDAL_ALPHA;
    Menu_DrawModelIn(&s_item, shown.picture, w, h, key, award);
    g_menuModelFillEnabled = GEOMETRY_FILL_OFF;
    g_menuModelFillColor[3] = opaque;
}

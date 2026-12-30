/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The turning badge of PLAYER AWARDS and the fighter of CAREER STATS.
 *
 * The cartridge stands the medal under the cursor in a bay of its page: the 36 medals of the maps share one model with a picture
 * each, and each of the 14 others has its own. PLAYER AWARDS stands the same models in its bay, and the plate of an award in the
 * place of the medal. The fighter of CAREER STATS is the preview of Character Select.
 */
#include "MENU/HONORS_MODELS.H"

#include <math.h>
#include <stdio.h>

#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/MENU_SCREEN_SETUP.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "MENU/MENU_MODELS.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/ACHIEVEMENTS.H"
#include "PORT/FIGHTER_SEAT.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "RENDER/GEOMETRY_PART_LOOK.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "assets/pack_cast.h"
#include "assets/pack_model.h"
#include "motech/status.h"
#include "renderer/r_model.h"
#include "ui/screens/honors_screens.h"
#include "ui/ui_screen.h"

/** The model the medals of the maps share, how many they are, and the model of the first medal after them. */
static constexpr s32 MEDAL_MODEL = 3700, MEDAL_MAPS = 36, MEDAL_FEATS_MODEL = 3701;
/** The placement of the medal on the cartridge: its scale, its place before the menu camera and how solid it is drawn. */
static constexpr f32 MEDAL_SCALE = 0.14f, MEDAL_ALPHA = 210.0f;
static const CVector3 k_medal_place = {17.0f, -10.0f, -50.0f};
/** A plate turns all the way, by this much in a built frame. The light of a medal is painted on it, so a medal swings to both sides:
 * by this much, and once there and back in this many built frames. */
static constexpr f32 PLATE_TURN = 5.0f, MEDAL_SWING = 35.0f, MEDAL_SWING_FRAMES = 120.0f;
/** The keys of the award models, past those of the pickups. One stays loaded at a time. */
static constexpr uint32_t AWARD_KEY = GEOMETRY_PACK_KEY + 0xC000000u;

static MenuModelItem s_item;
static int s_shown = -1; /* the item the model was placed for */
static int s_frames;     /* the built frames it stands there */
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
 */
static void place(int item) {
    const bool medal = item < HONORS_ITEM_AWARD, map = item < MEDAL_MAPS;
    s32 model = 0;
    if (medal) {
        model = map ? MEDAL_MODEL : MEDAL_FEATS_MODEL + item - MEDAL_MAPS;
    }
    Menu_PlaceModel(&s_item, model, MEDAL_SCALE, k_medal_place, 0.0f, medal ? 0.0f : PLATE_TURN);
    s_item.flags = map ? item : 0;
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
    const int top = UI_ScreenTop(UI_LAYER_MENU);
    HonorsModel shown = {0};
    uint32_t target_w = 0, target_h = 0;
    Hud_TargetSize(&target_w, &target_h);
    const float w = (float)target_w, h = (float)target_h;
    if (!Honors_Model(top, w, h, &shown)) {
        s_shown = -1;
        return;
    }
    const bool award = shown.item >= HONORS_ITEM_AWARD;
    const uint32_t key = award ? award_model(shown.item - HONORS_ITEM_AWARD) : 0;
    if (award && key == 0) {
        return;
    }
    if (s_shown != shown.item) {
        place(shown.item);
        s_shown = shown.item;
        s_frames = 0;
    }
    if (!award) {
        swing_medal();
    }
    s_frames++;
    const f32 opaque = g_menuModelFillColor[3];
    g_menuModelFillEnabled = award ? GEOMETRY_FILL_OFF : GEOMETRY_FILL_FADE;
    g_menuModelFillColor[3] = MEDAL_ALPHA;
    Menu_DrawModelIn(&s_item, shown.picture, w, h, key, award);
    g_menuModelFillEnabled = GEOMETRY_FILL_OFF;
    g_menuModelFillColor[3] = opaque;
}

/** The fighter of CAREER STATS: the seat it is loaded for, its preview, and whether the preview holds it. */
static struct Career {
    bool open;
    int number;
    Shared_PlayerSettingsRecord seat;
    ModelPreview preview;
    bool loaded;
} s_career;

/**
 * Stands the most played fighter in the upper bay of CAREER STATS and takes it out when the page closes. A model the world does not
 * hold yet is asked for again at the next step.
 */
void Menu_StepCareerFighter(void) {
    const bool open = UI_ScreenTop(UI_LAYER_MENU) == HONORS_OWNER_CAREER;
    if (!open && !s_career.open) {
        return;
    }
    if (!open) {
        s_career.open = false;
        Menu_ShowTreeFighters((BayFighter){}, (BayFighter){});
        return;
    }
    const int number = Honors_Fighter();
    if (!s_career.open || number != s_career.number) {
        s_career.open = true;
        s_career.number = number;
        s_career.loaded = false;
        Fighter_Seat(&s_career.seat, number);
    }
    if (!s_career.loaded) {
        s_career.loaded = Menu_LoadLoadoutPreview(&s_career.preview, s_career.seat.character, 0) == MOTECH_OK;
    }
    const int pack = number >= PACK_CHARACTER_FIRST ? number : 0;
    Menu_ShowTreeFighters(s_career.loaded ? (BayFighter){&s_career.preview, pack} : (BayFighter){}, (BayFighter){});
}

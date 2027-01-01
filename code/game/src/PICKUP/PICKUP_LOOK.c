/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The look, the motion and the sound of the pickups of the match in play.
 */
#include "PORT/PICKUP_LOOK.H"

#include <math.h>

#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MODEL_RENDER.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/PACK_AUDIO.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "TRIALS/TRIALS_DROPS.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "assets/pack_model.h"
#include "audio/s_events.h"
#include "level/level_build.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "renderer/r_lights.h"

extern int InstHdr_GetActorType(void *prop);
extern void GraphU64_PackFixedMatrix(float *source, void *record);

/** The keys of the pickup models, above those of the fighters, the menus, the parts of the fallen and the weapons. */
static constexpr uint32_t PICKUP_KEY = GEOMETRY_PACK_KEY + 0x8000000u;
/** The clock of the world runs a radian while a pickup of the game turns one. */
static constexpr f32 CLOCK_PER_SECOND = PACK_PICKUP_GAME_SPIN * 3.14159265f / 180.0f;
static constexpr f32 FULL_TURN = 6.28318531f;
/** The scale of an object that has grown to its full size. */
static constexpr f32 GROWN = 0.35f;
enum { NODE_IN_USE = 0x600 /* both use flags of a cache node, so marking it in use does nothing */ };

/**
 * Names the pack that dresses the match in play.
 * @return The pack id, empty for the game.
 */
const char *Pickup_Theme(void) {
    const char *floor = g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH ? TrialsFlow_Theme() : "";
    if (floor[0] != '\0') {
        return floor;
    }
    const Level *level = Level_InPlay();
    return level != nullptr ? Level_ArenaOf(level)->pack : "";
}

/**
 * Tells which looks a play mode shows.
 * @param playMode The play mode.
 * @return The mode of the looks.
 */
Pack_PickupMode Pickup_ModeOf(u8 playMode) {
    return playMode == 0 ? PACK_PICKUP_MULTIPLAYER : PACK_PICKUP_SINGLEPLAYER;
}

/**
 * Finds how an item shows in the match in play.
 * @param item The item id.
 * @param view Receives the answer.
 * @return False for an item that is no pickup.
 */
bool Pickup_ViewOf(s32 item, Pack_PickupView *view) {
    const Pack_PickupDef *placed = item > 0 ? Pack_PickupByItem((uint32_t)item) : nullptr;
    return placed != nullptr &&
           Pack_PickupResolve(Pickup_Theme(), placed->id, Pickup_ModeOf(g_gameSettings.controllerMode), view);
}

/**
 * Tells whether a pack dresses a pickup.
 * @param view The pickup.
 * @return False for the look of the game.
 */
static bool dressed(const Pack_PickupView *view) {
    return view->pack[0] != '\0';
}

/**
 * Plays what a pickup sounds like as a fighter takes it.
 * @param item The item id.
 * @param position Where the fighter stands.
 */
void Pickup_SoundTaken(s32 item, CVector3 position) {
    Pack_PickupView view;
    if (!Pickup_ViewOf(item, &view)) {
        return;
    }
    uint32_t sound = view.look->native.sound;
    uint32_t announce = view.look->native.announce;
    if (dressed(&view)) {
        sound = S_PackCue(view.pack, S_OWNER_PICKUP, view.look->voice, "pickup");
        announce = S_PackCue(view.pack, S_OWNER_PICKUP, view.look->voice, "announce");
    } else if (sound != 0 && G_PackLevelCue("pickup", position, -1)) {
        sound = 0; /* a pack arena plays a pickup cue of its own for what keeps the look of the game */
    }
    if (sound != 0) {
        (void)G_SoundAt(sound, position, -1);
    }
    if (announce != 0) {
        (void)G_SoundFlat(announce);
    }
}

/**
 * Plays the return of a pickup.
 * @param item The item id.
 * @param position Where it returns.
 * @return The effect to start at the item, 0 for none.
 */
s32 Pickup_Return(s32 item, CVector3 position) {
    Pack_PickupView view;
    if (!Pickup_ViewOf(item, &view)) {
        return PACK_PICKUP_GAME_RETURN; /* an item outside of the registry, such as the prize of a Trial */
    }
    if (dressed(&view)) {
        const uint32_t cue = S_PackCue(view.pack, S_OWNER_PICKUP, view.look->voice, "respawn");
        if (cue != 0) {
            (void)G_SoundAt(cue, position, -1);
        }
    }
    return (s32)view.look->native.effect;
}

/**
 * Follows a beat of the world clock.
 * @param clock The clock.
 * @param seconds The time of one beat, 0 for a pickup that has none.
 * @return 0 at the start and the end of a beat and 1 at its middle.
 */
static f32 beat(f32 clock, f32 seconds) {
    return seconds > 0.0f ? 0.5f - 0.5f * cosf(clock / CLOCK_PER_SECOND / seconds * FULL_TURN) : 0.0f;
}

/**
 * Moves a pickup by its look.
 * @param item The item id.
 * @param clock The clock of the world.
 * @return Its pose.
 */
PickupPose Pickup_PoseOf(s32 item, f32 clock) {
    Pack_PickupView view;
    if (!Pickup_ViewOf(item, &view)) {
        return (PickupPose){.yaw = clock, .scale = 1.0f};
    }
    const Pack_PickupMotion *motion = &view.look->motion;
    return (PickupPose){.yaw = clock * (motion->spin / PACK_PICKUP_GAME_SPIN),
                        .lift = motion->bob_height * LEVEL_UNITS_PER_METRE * beat(clock, motion->bob_seconds),
                        .scale = motion->scale * (1.0f + motion->pulse * beat(clock, motion->pulse_seconds))};
}

/**
 * Loads the model of a pickup that a pack dresses, once. One that does not load is hidden with its reason.
 * @param view The pickup.
 * @return The model key, or 0 for one that does not load.
 */
static uint32_t model_of(const Pack_PickupView *view) {
    const uint32_t key = PICKUP_KEY + view->look->number;
    if (Geometry_ModelHeld(key)) {
        return key;
    }
    Pack_Model model = {0};
    const int status = Pack_ModelLoadPath(Geometry_ModelsVfs(), view->look->model, &model);
    if (status == MOTECH_ERR_NOMEM) {
        G_Fatal("Pickup: no memory for %s", view->look->model);
    }
    const R_ModelHandle handle = status == MOTECH_OK ? R_ModelRegister(&model) : R_MODEL_INVALID;
    if (handle == R_MODEL_INVALID) {
        char why[PACK_PICKUP_PATH_BYTES + 64];
        Com_Text(why, sizeof why, "%s: %s", view->look->model,
                 status == MOTECH_OK ? "the renderer refuses it" : motech_status_name(status));
        Pack_ModelFree(&model);
        Pack_PickupHide(view, why);
        return 0;
    }
    Geometry_ModelAdopt(key, handle, &model);
    return key;
}

/**
 * Loads the models of the theme in play.
 */
void Pickup_LoadTheme(void) {
    const Pack_PickupSet *game = Pack_PickupsOf("");
    for (size_t i = 0; i < game->count; ++i) {
        Pack_PickupView view;
        if (Pickup_ViewOf((s32)game->defs[i].item, &view) && dressed(&view)) {
            (void)model_of(&view);
        }
    }
}

/**
 * Adds the light of a pickup to the view in work. It grows with the pickup and beats with its pulse.
 * @param object The pickup.
 * @param light The light.
 * @param pose The pose in this frame.
 */
static void shine(const StaticObject *object, const Pack_PickupLight *light, const PickupPose *pose) {
    if (light->radius > 0.0f) {
        R_LightsAddWorld((uintptr_t)object, object->position.x, object->position.y + object->height + pose->lift,
                         object->position.z, light->radius * LEVEL_UNITS_PER_METRE, light->color[0], light->color[1],
                         light->color[2], light->intensity * object->scale / GROWN * pose->scale, R_LIGHT_FALLOFF_DEFAULT,
                         R_LIGHT_WRAP_DEFAULT, R_LIGHT_SPEC_DEFAULT, R_LIGHT_PICKUP);
    }
}

/**
 * Adds the gold light that tells an item to carry from a plain pickup. It grows with the pickup.
 * @param object The pickup.
 */
static void shine_carried(const StaticObject *object) {
    static constexpr f32 RADIUS = 2.5f, INTENSITY = 1.5f, RED = 1.0f, GREEN = 0.72f, BLUE = 0.18f;
    R_LightsAddWorld((uintptr_t)object, object->position.x, object->position.y + object->height, object->position.z,
                     RADIUS * LEVEL_UNITS_PER_METRE, RED, GREEN, BLUE, INTENSITY * object->scale / GROWN,
                     R_LIGHT_FALLOFF_DEFAULT, R_LIGHT_WRAP_DEFAULT, R_LIGHT_SPEC_DEFAULT, R_LIGHT_PICKUP);
}

/**
 * Draws the model of a pack at a pickup.
 * @param object The pickup.
 * @param key The model key.
 * @param pose The pose in this frame.
 */
static void draw_model(StaticObject *object, uint32_t key, const PickupPose *pose) {
    /* A pack is right handed with y up and the game is its mirror, so x turns over. */
    const f32 size = object->scale / GROWN * LEVEL_UNITS_PER_METRE * pose->scale;
    const f32 c = cosf(pose->yaw) * size;
    const f32 s = sinf(pose->yaw) * size;
    f32 matrix[16] = {-c, 0.0f, s, 0.0f, 0.0f, size, 0.0f, 0.0f, s, 0.0f, c, 0.0f,
                      object->position.x, object->position.y + object->height + pose->lift, object->position.z, 1.0f};
    void *record = &object->matrices[g_lightingBufferIndex];
    uint32_t block[GEOMETRY_MODEL_BLOCK_BYTES / sizeof(uint32_t)];
    CacheResourceNode node = {.data = block, .references = 1, .flags = NODE_IN_USE};
    Geometry_ModelBlockWrite(block, key);
    GraphU64_PackFixedMatrix(matrix, record);
    Geometry_DrawPickupModel((void **)&node, record, object->lights, 0);
}

/**
 * Adds the light of a pickup and draws the model that a pack gives it.
 * @param object The pickup.
 * @return False when the caller draws the model of the game.
 */
bool Pickup_DrawDressed(StaticObject *object) {
    const s32 item = InstHdr_GetActorType(object);
    const bool carried = TrialsDrops_Lying(object) != TRIALS_NO_ITEM;
    Pack_PickupView view;
    if (carried) {
        shine_carried(object);
    }
    /* A model that does not load hides its pickup, and the second look finds the one of the game. */
    uint32_t key = 0;
    if (Pickup_ViewOf(item, &view) && dressed(&view)) {
        key = model_of(&view);
    }
    if (!Pickup_ViewOf(item, &view)) {
        return false;
    }
    const PickupPose pose = Pickup_PoseOf(item, g_world.elapsed);
    if (!carried) {
        shine(object, &view.look->light, &pose);
    }
    if (key != 0) {
        draw_model(object, key, &pose);
    }
    return key != 0;
}

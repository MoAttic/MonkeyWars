/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module How a pack weapon is seen: before the eye with its clips, in the hand of a body and at a pickup.
 */
#include <math.h>
#include <string.h>

#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/MODEL_RENDER.H"
#include "COMMON/WORLD.H"
#include "PORT/PACK_ARMS.H"
#include "PORT/PICKUP_LOOK.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "pack_arms.h"
#include "qcommon/com_opaque.h"

extern int InstHdr_GetActorType(void *prop);
extern void GraphU64_PackFixedMatrix(float *source, void *record);
extern void Graphu64_UnpackFixedMatrix(float *matrix, void *record);
extern void Player_BuildPlayerViewTransform(SharedPlayer *player, f32 *matrix);

enum { STATE_RAISE = 0, STATE_LOWER = 1 }; /* of the first person actor */
static constexpr float KICK_BACK = 8.0f;   /* the share of a kick that goes in a second, as a rate */
static constexpr float GROWN = 0.35f;      /* the scale of a pickup that has grown to its full size */
/* The grip of a gun model of the cartridge, which the matrix in a hand is made for. Its barrel runs along -z and its top
 * along -y. */
static const float k_grip[3] = {-12.0f, 0.0f, 72.0f};

/**
 * Tells whether an own clip of the weapon shows, and which.
 * @param seat The hands.
 * @param arm The weapon.
 * @return The clip that fits what the hands do.
 */
static Pack_ViewClipId clip_of(const ArmsSeat *seat, const Arm *arm) {
    const Pack_WeaponSpec *spec = arm->spec;
    const Pack_WeaponView *view = &spec->views[Arms_Detail(arm)];
    const SharedPlayer *player = seat->player;
    const s32 state = (u8)player->weapon.behavior.state;
    if (state == STATE_RAISE)
        return PACK_VIEW_RAISE;
    if (state == STATE_LOWER)
        return PACK_VIEW_LOWER;
    if (seat->hands.phase == ARMS_RELOADING)
        return PACK_VIEW_RELOAD;
    const bool fires = seat->clip == PACK_VIEW_FIRE || seat->clip == PACK_VIEW_ALT_FIRE;
    if (fires && seat->clock < Pack_WeaponClipSeconds(view, seat->clip))
        return seat->clip;
    const s32 mode = player->weapon.behavior.fireMode == 2 ? 2 : 1;
    if (seat->hands.phase == ARMS_WINDING) {
        const bool spins = spec->modes[mode - 1].trigger == PACK_TRIGGER_SPIN;
        const Pack_ViewClipId winds = spins ? PACK_VIEW_SPIN_UP : PACK_VIEW_CHARGE;
        if (view->clips[winds].frames != 0)
            return winds;
    }
    return arm->operations.armed(player, &arm->record, mode) ? PACK_VIEW_IDLE : PACK_VIEW_EMPTY;
}

/**
 * Advances the clip and the kick of a seat.
 * @param seat The hands.
 * @param arm The weapon.
 * @param seconds The step.
 */
void Arms_StepView(ArmsSeat *seat, const Arm *arm, float seconds) {
    seat->clock += seconds;
    seat->kick *= expf(-KICK_BACK * seconds);
    const Pack_ViewClipId wanted = clip_of(seat, arm);
    if (wanted == seat->clip)
        return;
    if (wanted == PACK_VIEW_LOWER)
        (void)Arms_Cue(arm, "lower", seat->player->actor.position0);
    seat->clip = wanted;
    seat->clock = 0.0f;
}

/**
 * Gives the matrix from the eye of a player to the world. The eye looks along its -z, with +x to its left and +y up.
 * @param player The player.
 * @param out Receives it, column major.
 */
void Arms_Eye(SharedPlayer *player, float out[16]) {
    const GameplayCamera *view = (const GameplayCamera *)player->view;
    if (view != NULL && view->bobSuppressed != 1)
        memcpy(out, view->viewOrient, sizeof view->viewOrient);
    else
        Player_BuildPlayerViewTransform(player, out);
}

/**
 * Gives the matrix from the first person model to the world.
 * @param player The player.
 * @param seat The hands.
 * @param arm The weapon.
 * @param out Receives it, column major.
 */
static void view_matrix(SharedPlayer *player, const ArmsSeat *seat, const Arm *arm, float out[16]) {
    float eye[16], model[16];
    Arms_Eye(player, eye);
    /* The model has x to its left and y up as the eye has, but looks along its +z. */
    for (size_t row = 0; row < 3; ++row) {
        eye[row] *= (float)FIGHTER_UNITS_PER_METRE;
        eye[4 + row] *= (float)FIGHTER_UNITS_PER_METRE;
        eye[8 + row] *= -(float)FIGHTER_UNITS_PER_METRE;
    }
    Pack_WeaponPose pose = arm->spec->views[Arms_Detail(arm)].place;
    pose.position[2] -= seat->kick;
    Pack_WeaponMatrix(pose.position, pose.rotation, pose.scale, model);
    Pack_WeaponMultiply(eye, model, out);
}

/**
 * Poses the joints of the first person model for the clip and the clock of a seat.
 * @param seat The hands.
 * @param arm The weapon.
 */
static void pose_joints(ArmsSeat *seat, const Arm *arm) {
    const Pack_ViewDetail detail = Arms_Detail(arm);
    const Pack_WeaponView *view = &arm->spec->views[detail];
    const float reload = arm->spec->ammo.reload_seconds;
    float seconds = seat->clock;
    if (seat->clip == PACK_VIEW_RELOAD && reload > 0.0f) /* fitted to the reload */
        seconds = (1.0f - seat->hands.reload / reload) * Pack_WeaponClipSeconds(view, PACK_VIEW_RELOAD);
    Pack_WeaponPoseAt(view, &arm->tracks[detail], seat->clip, seconds, seat->joints);
}

/**
 * Draws the weapon before the eye of a player.
 * @param player The player.
 * @param lights The light at the player.
 */
void Arms_DrawView(SharedPlayer *player, const void *lights) {
    Arm *arm;
    ArmsSeat *seat = Arms_SeatOf(player, &arm);
    if (seat == NULL)
        return;
    const Pack_ViewDetail detail = Arms_Detail(arm);
    const uint32_t key = Arms_Model(arm, detail == PACK_DETAIL_HIGH ? ARMS_PART_VIEW : ARMS_PART_VIEW_LOW);
    if (key == 0)
        return;
    float world[16];
    view_matrix(player, seat, arm, world);
    pose_joints(seat, arm);
    for (uint32_t j = 0; j < arm->spec->views[detail].joint_count; ++j) {
        float skin[16], out[16];
        Pack_WeaponMultiply(seat->joints[j], arm->inverse[detail][j], skin);
        Pack_WeaponMultiply(world, skin, out);
        GraphU64_PackFixedMatrix(out, seat->records[j]);
    }
    Arms_NodeSet(&seat->view, key);
    Geometry_DrawModelResource((void **)&seat->view.node, seat->records, 1, Com_Opaque(lights), NULL, 0);
}

/**
 * Draws the weapon in the hand of a body.
 * @param player The player.
 * @param hand The packed matrix that a gun of the cartridge would be drawn by.
 * @param lights The light at the body.
 */
void Arms_DrawHeld(SharedPlayer *player, const void *hand, const void *lights) {
    Arm *arm;
    ArmsSeat *seat = Arms_SeatOf(player, &arm);
    const uint32_t key = seat == NULL ? 0 : Arms_Model(arm, ARMS_PART_HELD);
    if (key == 0)
        return;
    float gun[16], out[16];
    Graphu64_UnpackFixedMatrix(gun, Com_Opaque(hand));
    const float size = sqrtf(gun[0] * gun[0] + gun[1] * gun[1] + gun[2] * gun[2]);
    if (!(size > 0.0f))
        return; /* the hand is not posed yet */
    const float scale = (float)FIGHTER_UNITS_PER_METRE / size;
    const float fit[16] = {scale, 0, 0, 0, 0, -scale, 0, 0, 0, 0, -scale, 0, k_grip[0], k_grip[1], k_grip[2], 1};
    Pack_WeaponMultiply(gun, fit, out);
    GraphU64_PackFixedMatrix(out, seat->held);
    seat->in_hand = true;
    Arms_NodeSet(&seat->body, key);
    Geometry_DrawModelResource((void **)&seat->body.node, seat->held, 1, Com_Opaque(lights), NULL, 0);
}

/**
 * Finds the place of the muzzle of a player in the world.
 * @param player The player.
 * @param arm The weapon.
 * @return The muzzle of the first person model for a player with a view of its own, else the one in the hand.
 */
CVector3 Arms_Muzzle(SharedPlayer *player, const Arm *arm) {
    ArmsSeat *seat;
    Arm *held;
    float place[16];
    const GameplayCamera *view = (const GameplayCamera *)player->view;
    seat = Arms_SeatOf(player, &held);
    if (seat != NULL && view != NULL && view->bobSuppressed != 1) {
        const Pack_ViewTag *tag = &arm->spec->views[Arms_Detail(arm)].tags[PACK_VIEW_MUZZLE];
        float world[16], joint[16], mounted[16];
        view_matrix(player, seat, arm, world);
        pose_joints(seat, arm);
        Pack_WeaponMatrix(tag->position, tag->rotation, 1.0f, mounted);
        Pack_WeaponMultiply(seat->joints[tag->joint], mounted, joint);
        Pack_WeaponMultiply(world, joint, place);
        return (CVector3){place[12], place[13], place[14]};
    }
    if (seat != NULL && seat->in_hand) {
        const float still[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        float body[16], mounted[16];
        Graphu64_UnpackFixedMatrix(body, seat->held);
        Pack_WeaponMatrix(arm->spec->muzzle_world, still, 1.0f, mounted);
        Pack_WeaponMultiply(body, mounted, place);
        const CVector3 muzzle = {place[12], place[13], place[14]};
        const CVector3 at = player->actor.position0;
        const float reach = fabsf(muzzle.x - at.x) + fabsf(muzzle.y - at.y) + fabsf(muzzle.z - at.z);
        if (reach < 4.0f * (float)FIGHTER_UNITS_PER_METRE) /* a body that was not drawn for a while left an old matrix */
            return muzzle;
    }
    Player_BuildPlayerViewTransform(player, place);
    return (CVector3){place[12], place[13], place[14]};
}

/**
 * Draws the pack weapon that lies at a pickup.
 * @param pickup The pickup.
 * @param lights The light at the pickup.
 * @return False when the pickup shows its own model.
 */
bool PackArms_DrawLying(const struct StaticObject *pickup, void *lights) {
    const s32 number = PackArms_Lying(pickup);
    Arm *arm = number < 0 ? NULL : Arms_Of((int)number);
    const uint32_t key = arm == NULL ? 0 : Arms_Model(arm, ARMS_PART_HELD);
    if (key == 0)
        return false;
    /* The item that the arena places gives the motion, so a pack weapon turns with every other pickup of the match. */
    const PickupPose pose = Pickup_PoseOf(InstHdr_GetActorType(Com_Opaque(pickup)), g_world.elapsed);
    const float size = (float)FIGHTER_UNITS_PER_METRE * pickup->scale / GROWN * pose.scale;
    const float c = cosf(pose.yaw) * size, s = sinf(pose.yaw) * size;
    const float world[16] = {-c, 0, s, 0, 0, size, 0, 0, s, 0, c, 0,
                             pickup->position.x, pickup->position.y + pickup->height + pose.lift, pickup->position.z, 1};
    float rest[16], out[16];
    uint32_t record[16];
    ArmsNode node;
    Pack_WeaponMatrix(arm->spec->pickup.position, arm->spec->pickup.rotation, arm->spec->pickup.scale, rest);
    Pack_WeaponMultiply(world, rest, out);
    GraphU64_PackFixedMatrix(out, record);
    Arms_NodeSet(&node, key);
    Geometry_DrawPickupModel((void **)&node.node, record, lights, 0);
    return true;
}

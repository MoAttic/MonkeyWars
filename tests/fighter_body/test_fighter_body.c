/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The glue of a pack character over a fake rig: a two joint "scout" whose nose looks along +z, as pack models do. */
#include <math.h>
#include <stdarg.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLD.H"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/GAME_AUDIO.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "assets/pack_cast.h"
#include "assets/pack_fighter.h"
#include "audio/s_events.h"
#include "fighter/fighter_doll.h"
#include "fighter/fighter_pose.h"
#include "test_check.h"

enum { JOINTS = 2, DEATH_CUE = 70001 };

Shared_World g_world;
GameSession g_gameSession;
struct Tuning g_playerGroundMovementParameters = {.speedLimit = 10.0f};
int g_fragTagModelId = 999;
uint32_t g_gameFrameCounter = 100;

struct FighterRig {
    int unused;
};
struct FighterPose {
    MoTechPose joints[JOINTS];
};
static struct FighterRig s_rig;
static struct FighterPose s_pose;
static FighterInput s_input;
static int s_falls, s_sounds;
static uint64_t s_rate;
static CVector3 s_heard;
enum { CAST = 40 }; /* more characters than looks are kept loaded */
static bool s_held[CAST];
static Pack_Character s_cast[CAST];
static int s_broken = -1; /* the place in the cast of a character that does not load */
static int s_tries;       /* how often it was tried */
static float s_low[3], s_high[3];

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    exit(EXIT_FAILURE);
}
int Fighter_Number(const struct Shared_PlayerSettingsRecord *record) {
    return PACK_CHARACTER_FIRST + record->look - 1;
}
const Pack_Character *Pack_CastByNumber(int number) {
    return number >= PACK_CHARACTER_FIRST && number < PACK_CHARACTER_FIRST + CAST ? &s_cast[number - PACK_CHARACTER_FIRST]
                                                                                  : NULL;
}
void Pack_CastHide(int number, const char *why) {
    Test_Check(number == PACK_CHARACTER_FIRST + s_broken && strcmp(why, "torn") == 0, "the broken one is hidden with the reason");
    s_cast[s_broken].hidden = true;
}
int Pack_FighterLoad(const MoTechVfs *vfs, const Pack_Character *character, Pack_Fighter *out, char *why, size_t capacity) {
    (void)vfs;
    if (s_broken >= 0 && character == &s_cast[s_broken]) {
        s_tries++;
        Test_Check(snprintf(why, capacity, "torn") > 0, "the reason fits");
        *out = (Pack_Fighter){0};
        return MOTECH_ERR_FORMAT;
    }
    *out = (Pack_Fighter){.joint_count = JOINTS, .model = {.bone_count = JOINTS}};
    return MOTECH_OK;
}
void Pack_FighterFree(Pack_Fighter *fighter) {
    *fighter = (Pack_Fighter){0};
}
MoTechVfs *Geometry_ModelsVfs(void) {
    return NULL;
}
void Geometry_ModelAdopt(uint32_t key, struct Pack_Model *model) {
    const uint32_t place = key - (GEOMETRY_PACK_KEY + PACK_CHARACTER_FIRST);
    Test_Check(place < CAST && !s_held[place] && model != NULL, "the look takes its own model key");
    s_held[place] = true;
}
bool Geometry_ModelHeld(uint32_t key) {
    return s_held[key - (GEOMETRY_PACK_KEY + PACK_CHARACTER_FIRST)];
}
void Geometry_ModelDrop(uint32_t key) {
    s_held[key - (GEOMETRY_PACK_KEY + PACK_CHARACTER_FIRST)] = false;
}
void Geometry_ModelBlockWrite(void *pack, uint32_t key) {
    memcpy(pack, &key, sizeof key);
}
int FighterRig_Create(const MoTechAnimationApi *api, const Pack_Fighter *source, FighterRig **out, char *why, size_t capacity) {
    (void)api, (void)source, (void)why, (void)capacity;
    *out = &s_rig;
    return MOTECH_OK;
}
void FighterRig_Destroy(FighterRig *rig) {
    (void)rig;
}
int FighterPose_Create(const FighterRig *rig, FighterPose **out) {
    (void)rig;
    s_pose.joints[0] = (MoTechPose){{0, 0, 0}, {0, 0, 0, 1}};
    s_pose.joints[1] = (MoTechPose){{0, 1.8432f, 0.1f}, {0, 0, 0, 1}};
    *out = &s_pose;
    return MOTECH_OK;
}
void FighterPose_Destroy(FighterPose *pose) {
    (void)pose;
}
void FighterPose_Reset(FighterPose *pose) {
    (void)pose;
}
int FighterPose_Step(FighterPose *pose, const FighterInput *input, float seconds) {
    (void)pose, (void)seconds;
    s_input = *input;
    return MOTECH_OK;
}
const MoTechPose *FighterPose_Joints(const FighterPose *pose) {
    return pose->joints;
}
const MoTechPose *FighterPose_Before(const FighterPose *pose) {
    return pose->joints;
}
int FighterRig_Death(const FighterRig *rig, float seconds, MoTechQuat *turns, size_t joint_count) {
    (void)rig, (void)seconds;
    memset(turns, 0, joint_count * sizeof *turns);
    return MOTECH_OK;
}
void FighterRig_Skin(const FighterRig *rig, const MoTechPose *joints, float (*out)[16]) {
    (void)rig;
    for (int j = 0; j < JOINTS; ++j) {
        memset(out[j], 0, sizeof out[j]);
        out[j][0] = out[j][5] = out[j][10] = out[j][15] = 1.0f;
        memcpy(&out[j][12], &joints[j].position, sizeof joints[j].position);
    }
}
void FighterRig_Tag(const FighterRig *rig, const MoTechPose *joints, Pack_TagId tag, MoTechPose *out) {
    (void)rig, (void)joints;
    *out = (MoTechPose){{0, 1.2f, 0}, {0, 0, 0, 1}}; /* the chest */
    if (tag == PACK_TAG_WEAPON)
        out->position = (MoTechVec3){0.3f, 1.2f, 0.5f};
}
int FighterDolls_Create(const MoTechPhysicsApi *api, FighterDolls **out) {
    (void)api;
    *out = (FighterDolls *)&s_rig;
    return MOTECH_OK;
}
void FighterDolls_Destroy(FighterDolls *dolls) {
    (void)dolls;
}
int FighterDoll_Start(FighterDolls *dolls, const FighterFall *fall, FighterDoll **out) {
    (void)dolls;
    s_falls++;
    s_rate = fall->rate.ticks;
    *out = (FighterDoll *)&s_pose;
    return MOTECH_OK;
}
void FighterDoll_End(FighterDoll *doll) {
    (void)doll;
}
int FighterDoll_Drive(FighterDoll *doll, const MoTechQuat *turns, size_t joint_count, float share) {
    (void)doll, (void)turns, (void)joint_count, (void)share;
    return MOTECH_OK;
}
int FighterDolls_Step(FighterDolls *dolls, float seconds) {
    (void)dolls, (void)seconds;
    return MOTECH_OK;
}
int FighterDoll_Joints(const FighterDoll *doll, MoTechPose *joints, size_t joint_count) {
    (void)doll;
    memcpy(joints, s_pose.joints, joint_count * sizeof *joints);
    return MOTECH_OK;
}
bool Fighter_Ground(const float low[3], const float high[3], MoTechLevelMesh *out) {
    memcpy(s_low, low, sizeof s_low);
    memcpy(s_high, high, sizeof s_high);
    *out = (MoTechLevelMesh){0};
    return false;
}
uint32_t S_PackCue(const char *pack, S_CueOwner kind, const char *owner, const char *cue) {
    (void)pack, (void)kind, (void)owner;
    return strcmp(cue, "death") == 0 ? DEATH_CUE : 0;
}
uint32_t G_SoundAt(uint32_t cue, CVector3 position, intptr_t owner) {
    (void)cue, (void)owner;
    s_sounds++;
    s_heard = position;
    return 1;
}
/* The fake record of a matrix is its sixteen floats. */
void GraphU64_PackFixedMatrix(float *source, void *record) {
    memcpy(record, source, 16 * sizeof *source);
}
void Graphu64_UnpackFixedMatrix(float *matrix, void *record) {
    memcpy(matrix, record, 16 * sizeof *matrix);
}

static bool stands_at(const float *matrix, float x, float y, float z) {
    return fabsf(matrix[12] - x) < 0.01f && fabsf(matrix[13] - y) < 0.01f && fabsf(matrix[14] - z) < 0.01f;
}

int main(void) {
    static float base[22][16];
    static SharedPlayer player;
    static Shared_PlayerSettingsRecord record;
    FighterBody body;
    static const MoTechAnimationApi animation;
    static const MoTechPhysicsApi physics;
    base[16][0] = base[16][5] = base[16][10] = 2.0f;
    base[16][12] = 10, base[16][13] = 20, base[16][14] = 30;
    player.record = &record;
    player.health = 100;
    player.actor.position0 = (CVector3){100, 200, 300};
    player.actor.animationMatrices = base;
    player.movementSpeed = 5.0f;
    player.sideSpeed = 20.0f;
    Fighter_Bind(&animation, &physics);

    Test_Check(!Fighter_BodyOf(&player, &body), "a base character has no look");
    Test_Check(!Fighter_PlayCue(&player, "death") && s_sounds == 0, "a base character keeps the sounds of the game");

    record.look = 1;
    player.actor.type = 999;
    Test_Check(!Fighter_BodyOf(&player, &body), "the frag tag body is drawn as the game draws it");
    player.actor.type = 0;
    Fighter_Placed(&player);
    g_gameFrameCounter++;
    Test_Check(Fighter_BodyOf(&player, &body), "a pack character has a body");
    const float (*records)[16] = body.body;
    Test_Check(stands_at(records[0], 100, 200, 300), "the feet stand at position0");
    Test_Check(stands_at(records[1], 100, 384.32f, 290), "at yaw 0 the nose points to -z, 100 units in a metre");
    Test_Check(fabsf(records[1][13] - records[0][13] - 184.32f) < 0.01f, "1.8432 metres stand as tall as a base character");
    Test_Check(s_input.along == 0.5f && s_input.side == -1.0f, "speeds are shares of the limit, side to the right");

    const float (*gun)[16] = body.gun;
    Test_Check(stands_at(gun[0], 70, 320, 250) && stands_at(gun[21], 70, 320, 250), "every gun record is at the gun tag");
    Test_Check(gun[0][0] == 2.0f, "the gun keeps the turn and size of base bone 16");
    const CVector3 shift = Fighter_GunShift(&player.actor, 16);
    Test_Check(fabsf(shift.x - 60) < 0.01f && fabsf(shift.y - 300) < 0.01f && fabsf(shift.z - 220) < 0.01f, "gun shift");
    Test_Check(Fighter_GunShift(&player.actor, 9).x == 0, "no other bone moves");

    Test_Check(Fighter_PlayCue(&player, "pain") && s_sounds == 0, "a cue the pack lacks is silent");
    Test_Check(Fighter_PlayCue(&player, "death") && s_sounds == 1 && fabsf(s_heard.y - 320) < 0.01f, "a cue at the chest");

    player.health = 60;
    g_gameFrameCounter++;
    Fighter_BodyOf(&player, &body);
    Test_Check(s_input.hurts == 1 && s_falls == 0, "lost health is a hurt");
    player.health = 0;
    g_gameFrameCounter++;
    Fighter_BodyOf(&player, &body);
    g_gameFrameCounter++;
    Fighter_BodyOf(&player, &body);
    Test_Check(s_falls == 1 && s_rate == 30, "one ragdoll starts at the death, at the built frame rate");
    Test_Check(fabsf(s_low[0] + 2) < 0.001f && fabsf(s_low[1] + 1) < 0.001f && fabsf(s_low[2]) < 0.001f &&
                   fabsf(s_high[0] - 4) < 0.001f && fabsf(s_high[1] - 5) < 0.001f && fabsf(s_high[2] - 6) < 0.001f,
               "the ground under a ragdoll reaches three metres around its feet");

    player.health = 100;
    Fighter_Placed(&player);
    player.health = 0;
    player.roundResetWordB = 1;
    g_gameFrameCounter++;
    Fighter_BodyOf(&player, &body);
    Test_Check(s_falls == 1, "a gibbed fighter gets no ragdoll");

    /* One seat goes through the whole cast, as a player who flicks through it. */
    player.health = 100;
    player.roundResetWordB = 0;
    for (int look = 2; look <= CAST; look++) {
        record.look = (u16)look;
        Fighter_Placed(&player);
    }
    int held = 0;
    for (int i = 0; i < CAST; i++)
        held += s_held[i];
    Test_Check(s_held[CAST - 1], "the look that is worn stays loaded");
    Test_Check(!s_held[1], "a look left long ago is dropped");
    Test_Check(held <= 16, "the loaded looks have a bound");

    /* A bay loads a look only once it rests on it, and shows a loaded one at once. */
    const int near = PACK_CHARACTER_FIRST + 1, far = PACK_CHARACTER_FIRST + 2;
    Test_Check(Fighter_PortraitReady(PACK_CHARACTER_FIRST + CAST - 1, 0), "a loaded look is ready at once");
    for (int pass = 0; pass < 20; pass++) {
        g_gameFrameCounter += 5;
        Test_Check(!Fighter_PortraitReady(pass % 2 ? near : far, 0), "a bay that moves on is not ready");
    }
    Test_Check(!s_held[1] && !s_held[2], "and loads nothing on the way");
    Test_Check(!Fighter_PortraitReady(far, 0), "the rest starts with the character");
    g_gameFrameCounter += 9;
    Test_Check(!Fighter_PortraitReady(far, 0) && !Fighter_PortraitReady(far, 1) && !s_held[2], "nine frames are too few");
    g_gameFrameCounter += 1;
    Test_Check(Fighter_PortraitReady(far, 0) && s_held[2], "a bay that rests loads the look");
    Test_Check(Fighter_PortraitReady(far, 1), "and it is ready for the other bays too");

    /* A character that does not load is hidden once, and its player keeps the base body. */
    s_broken = 5;
    Test_Check(!Fighter_Ready(PACK_CHARACTER_FIRST + s_broken) && s_cast[s_broken].hidden, "a broken look is not ready");
    g_gameFrameCounter += 20;
    Test_Check(!Fighter_PortraitReady(PACK_CHARACTER_FIRST + s_broken, 0), "a hidden character has no portrait");
    record.look = (u16)(s_broken + 1);
    Test_Check(!Fighter_BodyOf(&player, &body) && record.look == 0, "a player with a broken look is the base body");
    record.look = (u16)(s_broken + 1);
    Fighter_Placed(&player);
    Test_Check(record.look == 0 && s_tries == 1, "a hidden character is not read again");
    Test_Check(Fighter_Ready(near), "a good look is ready");
    Fighter_Shutdown();
    for (int i = 0; i < CAST; i++)
        Test_Check(!s_held[i], "shutdown releases every model");
    return 0;
}

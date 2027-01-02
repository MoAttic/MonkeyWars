/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The step of the world apart from its pictures: the actors that step and the digest are the same wherever a camera looks
 * and without any camera, a draw moves no shared number, and a view turns by the angles of the command alone, whoever sends
 * it. */
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/PLAYER_TIME_SCALE.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "COMMON/OBJRECAT4V7.H"
#include "COMMON/TRIPLE.H"
#include "ENGINE/GHOT.H"
#include "ENGINE/SCENE_LOADLEVELRESOURCES.H"
#include "PORT/PLAYER_COMMAND.H"
#include "PORT/WORLD_SNAPSHOT.H"
#include "SCENE/SCENE_STEP.H"
#include "SCENE/SCENE_UPDATEANDDRAWWORLD.H"
#include "SYSTEM/EVENTS_DELIVERCONTACTEFFECT.H"
#include "game/g_world.h"
#include "motech/participant.h"
#include "qcommon/com_rng.h"
#include "test_check.h"

#include <math.h>
#include <string.h>
extern u32 g_gameFrameCounter;

typedef struct ViewTuning {
    f32 yawScale, yawRate, pitchRate, pitchScale, downScale, upScale;
} ViewTuning;

extern void Player_UpdateViewAngles(SharedPlayer *player, LevelActor *body, ViewTuning *tuning, f32 frameStep);
extern void Camera_AccumulateDistanceScaledShake(CShake *shake, CVector3 position, CVector3 *out);
extern f32 Graphu64_RandomBetween(f32 low, f32 high);
extern void Ghot_DispatchAttachmentEffects(struct ModelAttachmentEffect *effects, s32 count, struct MatrixF *matrices,
                                           LevelActor *actor, AttachmentTable *nodes);

enum { ACTORS = 6, FAR_ACTOR = 5, SHAKES = 100 };

static LevelActor s_actors[ACTORS];
static ActorDefinitionHeader s_definition;
static SharedPlayer s_players[2];
static Shared_PlayerSettingsRecord s_records[2];
static GameplayCamera s_camera;
static bool s_drawTakesNumbers;

/* The views of Scene_DrawWorld: a shake of the camera, and on demand a pull that no draw may make. */
void Camera_DrawActiveViews(void *owner, void *world) {
    static CShake shake = {.m_Radius = 100.0f};
    CVector3 out = {0.0f, 0.0f, 0.0f};
    (void)owner;
    (void)world;
    for (int i = 0; i < SHAKES; i++) {
        Camera_AccumulateDistanceScaledShake(&shake, (CVector3){1.0f, 0.0f, 0.0f}, &out);
    }
    if (s_drawTakesNumbers) {
        (void)Graphu64_RandomBetween(0.0f, 1.0f);
    }
}

static void build_world(void) {
    G_WorldFreeLists(&g_world);
    memset(&g_world, 0, sizeof g_world);
    memset(&g_gameSession.menu[0], 0, sizeof g_gameSession.menu[0]);
    memset(&g_gameSession.players[0], 0, sizeof g_gameSession.players[0]);
    memset(s_actors, 0, sizeof s_actors);
    memset(s_players, 0, sizeof s_players);
    s_definition = (ActorDefinitionHeader){.kind = 5, .gate = 0x101};
    g_gameSettings.sceneMask = 1;
    for (int i = 0; i < ACTORS; i++) {
        const float x = i == FAR_ACTOR ? 1.0e6f : (float)i * 900.0f;
        s_actors[i].definition = &s_definition;
        s_actors[i].flags = 0x100;
        s_actors[i].position0.x = x;
        s_actors[i].bounds.min = (CVector3){x - 10.0f, -10.0f, -10.0f};
        s_actors[i].bounds.max = (CVector3){x + 10.0f, 10.0f, 10.0f};
    }
    g_world.actors = s_actors;
    g_world.actorCount = ACTORS;
    for (int i = 0; i < 2; i++) {
        s_players[i].record = &s_records[i];
        s_players[i].actor.definition = &s_definition;
        s_players[i].actor.position0.x = (float)i * 500.0f;
        s_players[i].health = 100;
    }
    s_players[0].next = &s_players[1];
    g_gameSession.menu[0].m_Players = s_players;
    g_gameSession.menu[0].count = 2;
    g_gameSession.menu[0].m_ActiveList.head = &s_players[0];
}

/* Turns and moves the one camera, or takes it away. */
static void look(const CVector3 *from, float turn) {
    memset(&s_camera, 0, sizeof s_camera);
    g_gameSession.players[0].active.head = from != NULL ? &s_camera : NULL;
    memset(&g_cameraVolumeBounds, 0, sizeof g_cameraVolumeBounds);
    memset(&g_cameraClipBounds, 0, sizeof g_cameraClipBounds);
    if (from == NULL) {
        return;
    }
    s_camera.position = *from;
    for (int plane = 0; plane < 6; plane++) {
        s_camera.clipPlanes[plane] = (CQuatern){cosf(turn + (float)plane), 0.0f, sinf(turn + (float)plane), -5.0f};
    }
    g_cameraClipBounds.min = g_cameraVolumeBounds.min = (CVector3){from->x - 50.0f, from->y - 50.0f, from->z - 50.0f};
    g_cameraClipBounds.max = g_cameraVolumeBounds.max = (CVector3){from->x + 50.0f, from->y + 50.0f, from->z + 50.0f};
}

/* The mask of the actors that step, by their place in the level. */
static unsigned stepping(void) {
    unsigned mask = 0;
    g_world.interactiveCount = g_world.moverCount = 0;
    Scene_StepVolumeUpdate();
    Scene_UpdateActorVisibility(&g_world);
    for (s32 i = 0; i < g_world.registeredCount; i++) {
        mask |= 1u << (unsigned)((LevelActor *)g_world.registered[i] - s_actors);
    }
    return mask;
}

static void test_camera_changes_nothing(void) {
    static const CVector3 places[] = {{0.0f, 0.0f, 0.0f}, {4500.0f, 0.0f, 0.0f}, {-1.0e6f, 9000.0f, 3.0f}};
    build_world();
    look(NULL, 0.0f);
    const unsigned alone = stepping();
    const uint64_t digest = World_SnapshotDigest();
    Test_Check(alone == (1u << (unsigned)FAR_ACTOR) - 1u, "a host without a view steps every actor in range and no other");
    for (size_t place = 0; place < sizeof places / sizeof places[0]; place++) {
        for (int turn = 0; turn < 8; turn++) {
            look(&places[place], (float)turn * 0.8f);
            Test_Check(stepping() == alone, "the same actors step wherever the camera looks");
            Test_Check(World_SnapshotDigest() == digest, "and the digest is the same");
        }
    }
    s_players[1].actor.position0.x = 1.0e6f;
    Test_Check(stepping() == (1u << (unsigned)ACTORS) - 1u, "a fighter wakes the actors around it");
    g_gameSession.menu[0].m_ActiveList.head = NULL;
    look(&(CVector3){1800.0f, 0.0f, 0.0f}, 0.0f);
    Test_Check(stepping() == 1u << 2u, "with no fighter the range is that of the camera");
}

static void test_draw_takes_no_number(void) {
    uint8_t before[COM_RNG_SNAPSHOT_BYTES], after[COM_RNG_SNAPSHOT_BYTES];
    build_world();
    Com_RngReseed(11);
    Test_Check(Com_RngSharedWrite(before) == 0, "the record before");
    s_drawTakesNumbers = false;
    Scene_DrawWorld(&g_world);
    Test_Check(Com_RngSharedWrite(after) == 0 && memcmp(before, after, sizeof before) == 0,
               "a draw with a shaking camera leaves the shared record alone");
    Test_Check(!Scene_DrawTookSharedRandom(), "and says so");
    s_drawTakesNumbers = true;
    Scene_DrawWorld(&g_world);
    Test_Check(Scene_DrawTookSharedRandom(), "a draw that takes a number is told");
}

/* Stands in for the model of an actor and counts who asks for it. No model glints here. */
static int s_modelsAsked;
void **Gobjinst_RequestAnimatedModelVariant(void *actor, int variant) {
    (void)actor;
    (void)variant;
    s_modelsAsked++;
    return NULL;
}

/* The glints of a second are as many at every tick rate. */
static void test_glints_follow_authored_frames(void) {
    build_world();
    s_players[0].view = &s_camera;
    s_players[0].score = 1; /* a monochrome view */
    s_players[1].actor.flags = 0x2000;
    s_players[1].actor.position0.x = 1.0f;
    for (int steps = 1; steps <= 8; steps *= 2) {
        s_modelsAsked = 0;
        for (int step = 1; step <= 30 * steps; step++) {
            g_tickSeconds = GAME_AUTHORED_SECONDS / steps;
            g_frameElapsedTime = Game_StepUnits(g_tickSeconds);
            Scene_StepGlints(&g_world);
        }
        Test_Check(s_modelsAsked == 30, "a model is looked at once an authored frame");
    }
}

/* Stand in for what an attachment sends, and count it. */
static int s_effectsSent, s_contactsSent;
void Barrel_SpawnActorEffect(void *actor, s32 kind, Triple input, s32 unused0) {
    (void)actor, (void)kind, (void)input, (void)unused0;
    s_effectsSent++;
}
void Events_DeliverContactEffect(void *target, void *source, s32 effect, s32 unused, CVector3 position, ContactEffectStyle style) {
    (void)target, (void)source, (void)effect, (void)unused, (void)position, (void)style;
    s_contactsSent++;
}

/* A flag that stays up sends its effect and its contact as often at every tick rate, and the muzzle follows each step. */
static void test_attachments_follow_authored_frames(void) {
    static _Alignas(16) u8 definition[512];
    static LevelActor actor;
    static struct MatrixF bone;
    static AttachmentTable nodes;
    struct ModelAttachmentEffect sent[3] = {{.effectMask = 2}, {.effectMask = 0x800000}, {.effectMask = 0x10000000}};
    actor.definition = definition;
    actor.renderFlags = (s32)(2u | 0x800000u | 0x10000000u);
    for (int steps = 1; steps <= 8; steps *= 2) {
        s_effectsSent = s_contactsSent = 0;
        for (int step = 1; step <= 30 * steps; step++) {
            g_tickSeconds = GAME_AUTHORED_SECONDS / steps;
            g_frameElapsedTime = Game_StepUnits(g_tickSeconds);
            ++g_gameFrameCounter; /* the sends are counted once a built frame */
            bone.m[3][0] = 65536.0f * (float)step;
            Ghot_DispatchAttachmentEffects(sent, 3, &bone, &actor, &nodes);
            Test_Check(actor.behavior.muzzle.x == (float)step, "the muzzle stands where the step has it");
        }
        Test_Check(s_effectsSent == 30 && s_contactsSent == 30, "an attachment sends once an authored frame");
    }

    static SharedPlayer slowed;
    slowed.fxFlags = PLAYER_FX_SLOWMO;
    actor.kind = 1;
    actor.flags = 0x300000;
    actor.behavior.animation = &slowed;
    actor.behavior.sendSeconds = 0.0f;
    s_effectsSent = s_contactsSent = 0;
    g_frameElapsedTime = GAME_AUTHORED_STEP;
    for (int step = 0; step < 120; step++) {
        ++g_gameFrameCounter;
        Ghot_DispatchAttachmentEffects(sent, 3, &bone, &actor, &nodes);
    }
    Test_Check(s_effectsSent == 30 && s_contactsSent == 30, "the weapon of a slowed player sends a quarter as often");
}

/* One step of the view after a command, for a player of any kind. */
static void turn_by(SharedPlayer *player, const MoTechMoveCmd *command) {
    ViewTuning tuning = {1.0f, 0.1f, 0.1f, 1.0f, -1.0f, 1.2f};
    Player_CommandApply(player, command);
    Player_UpdateViewAngles(player, &player->actor, &tuning, 0.5f);
}

/* A mouse player is recorded. A bot and a remote player that get the same commands reach the same angles, bit for bit. */
static void test_every_participant_turns_alike(void) {
    enum { STEPS = 400 };
    static MoTechMoveCmd recorded[STEPS];
    static float yaw[STEPS], pitch[STEPS];
    static struct ControllerProfile elsewhere; /* no pad of this machine */
    for (int kind = 0; kind < 3; kind++) {
        SharedPlayer *player = &s_players[0];
        build_world();
        Player_CommandReset();
        Com_RngReseed(5);
        s_records[0].profileMode = kind == 0 ? 2 : 0;
        player->computerControlled = kind == 1;
        player->controller = &elsewhere;
        for (int i = 0; i < STEPS; i++) {
            if (kind == 0) {
                Player_CommandLook(player, 0.05 * sin(i * 0.1), 0.02 * cos(i * 0.07));
                Player_CommandRead(player, &recorded[i]);
            }
            turn_by(player, &recorded[i]);
            if (kind == 0) {
                yaw[i] = player->actor.yaw;
                pitch[i] = player->pitch;
            }
            Test_Check(player->actor.yaw == yaw[i] && player->pitch == pitch[i], "the same commands give the same view");
        }
        Test_Check(yaw[20] != 0.0f && pitch[20] != 0.0f, "the view turned");
    }
}

/* A lost command is stood in for by a repeat, which may not turn the view again. */
static void test_repeat_turns_nothing(void) {
    SharedPlayer *player = &s_players[0];
    MoTechMoveCmd command, repeat;
    build_world();
    Player_CommandReset();
    Player_CommandLook(player, 0.5, 0.25);
    Player_CommandRead(player, &command);
    turn_by(player, &command);
    const float yaw = player->actor.yaw, pitch = player->pitch;
    Test_Check(fabsf(yaw - 0.5f) < 1e-6f && fabsf(pitch - 0.25f) < 1e-6f, "the command turns the view by the look");
    for (int i = 0; i < 5; i++) {
        motech_move_cmd_repeat(&command, 7, &repeat);
        turn_by(player, &repeat);
    }
    Test_Check(fabsf(player->actor.yaw - yaw) < 1e-6f && fabsf(player->pitch - pitch) < 1e-6f, "a repeat turns it no further");
    double rest = 0.0;
    Test_Check(!Player_CommandTakeLook(player, &rest, &rest), "a look is taken once");
}

int main(void) {
    test_camera_changes_nothing();
    test_draw_takes_no_number();
    test_glints_follow_authored_frames();
    test_attachments_follow_authored_frames();
    test_every_participant_turns_alike();
    test_repeat_turns_nothing();
    puts("world_step: ok");
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Turret_TrackTarget, Turret_BuildPlaneRot and Barrel_GetSignedAngleToPoint with the real units and link level fakes
 * (stubs.c). CVector3_GetDirectionRotation2 returns a CQuatern by value. On i386 the callee pops the hidden return
 * pointer, so a call through a void function pointer cast left the stack 4 bytes off and Barrel_GetSignedAngleToPoint
 * faulted on an aligned SSE access. On x86_64 the quaternion comes back in xmm0 and xmm1 and
 * the cast call wrote nothing. The fakes count a misaligned stack, and the quaternion the unit builds is read back.
 * The 32 bit game headers carry their own stddef.h, so this file takes no C library header and states what it uses. */
#include "COMMON/LIBSN_AND_RESIDENT_CALLBACKS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/OBJ.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "AI/ENEMIES/TURRETAI.H"

extern int printf(const char *format, ...);
extern int puts(const char *text);
extern void exit(int status);
extern float sinf(float value);
extern float cosf(float value);

extern int g_stub_misaligned;
extern int g_stub_matrix_calls;
extern float g_stub_matrix_quat[4];
extern int g_stub_turn_calls;
extern float g_stub_turn_error;
extern void (*g_stub_target_info_hook)(void *result);

extern s32 Turret_TrackTarget(NavActor *actor, void *riderState);

enum { PLAYER_KIND_DYNAMIC_TURRET = 1036, RIDER_BYTES = 0x200 };

static const float PI = 3.14159265f;
static const float EPS = 1e-4f;

static NavActor actor_storage;
static SharedPlayer target_storage;
static struct NavigationTrack track_storage;
static union { TurretRiderTargetView view; char raw[RIDER_BYTES]; } rider_storage;

static void Test_Check(int condition, const char *description) {
    if (!condition) {
        printf("FAIL: %s\n", description);
        exit(1);
    }
}

static void near(float actual, float expected, const char *what) {
    if (!(__builtin_fabsf(actual - expected) <= EPS)) {
        printf("FAIL: %s: %f, expected %f\n", what, (double)actual, (double)expected);
        exit(1);
    }
}

static void target_info(void *result) { ((Result *)result)->distance = 10.0f; }

/* The unit pulls the heading and the position of the actor through the views the game declares. */
static void place(float actor_heading, float tx, float ty, float tz, float ax, float ay, float az) {
    __builtin_memset(&actor_storage, 0, sizeof(actor_storage));
    __builtin_memset(&target_storage, 0, sizeof(target_storage));
    __builtin_memset(&track_storage, 0, sizeof(track_storage));
    __builtin_memset(&rider_storage, 0, sizeof(rider_storage));
    track_storage.segment.m_SightRadius = 100.0f;
    track_storage.segment.range = 50.0f;
    track_storage.segment.m_FireAngle = 0.1f;
    track_storage.segment.limit = 100.0f;
    track_storage.segment.rate = 1.0f;
    GUEST_SET(actor_storage.player.views18.navigationTrack, &track_storage);
    actor_storage.player.views1C.view6C_4.heading = actor_heading;
    actor_storage.player.views1C.viewE4_6.kind = PLAYER_KIND_DYNAMIC_TURRET;
    target_storage.views0.view8_2.position.x = tx;
    target_storage.views0.view8_2.position.y = ty;
    target_storage.views0.view8_2.position.z = tz;
    GUEST_SET(rider_storage.view.target, &target_storage);
    rider_storage.view.aim.x = ax;
    rider_storage.view.aim.y = ay;
    rider_storage.view.aim.z = az;
}

static void check_quaternion(const float *q, const char *what) {
    /* aim (1, 0, 0): a turn of pi / 2 from up (0, 1, 0) around (0, 0, -1), halved by k_turretTurnAngleScale. */
    near(q[0], 0.0f, what);
    near(q[1], 0.0f, what);
    near(q[2], -sinf(PI / 4.0f), what);
    near(q[3], cosf(PI / 4.0f), what);
}

static void test_barrel_angle(void) {
    CVector3 ahead = {0.0f, 0.0f, -10.0f};
    CVector3 right = {10.0f, 0.0f, 0.0f};
    CVector3 left = {-10.0f, 0.0f, 0.0f};
    CVector3 here = {0.0f, 0.0f, 0.0f};
    place(0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    near(Barrel_GetSignedAngleToPoint(&actor_storage.actor, ahead), 0.0f, "angle to a point ahead");
    near(Barrel_GetSignedAngleToPoint(&actor_storage.actor, right), -PI / 2.0f, "angle to a point on one side");
    near(Barrel_GetSignedAngleToPoint(&actor_storage.actor, left), PI / 2.0f, "angle to a point on the other side");
    near(Barrel_GetSignedAngleToPoint(&actor_storage.actor, here), 0.0f, "angle to the actor");
    Test_Check(g_stub_misaligned == 0, "Barrel_GetSignedAngleToPoint keeps the stack aligned");
}

static void test_build_plane_rot(void) {
    struct RotationObject rotation;
    CQuatern out;
    s32 word;
    s32 returned;
    __builtin_memset(&rotation, 0, sizeof(rotation));
    rotation.angleX = 1.0f;
    out.x = out.y = out.z = out.w = 7.0f;
    word = GUEST_WORD(s32, &out);
    returned = Turret_BuildPlaneRot(word, 0, &rotation);
    Test_Check(returned == word, "Turret_BuildPlaneRot returns its out word");
    check_quaternion(&out.x, "Turret_BuildPlaneRot writes the quaternion to out");
    Test_Check(g_stub_misaligned == 0, "Turret_BuildPlaneRot keeps the stack aligned");
}

static void test_track_target(void) {
    s32 fired;
    /* The target is to the side of the actor: the quaternion of the aim goes to the matrix, the turn is the angle. */
    g_stub_target_info_hook = target_info;
    g_stub_matrix_calls = 0;
    g_stub_turn_calls = 0;
    __builtin_memset(g_stub_matrix_quat, 0, sizeof(g_stub_matrix_quat));
    place(0.0f, 10.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    fired = Turret_TrackTarget(&actor_storage, &rider_storage);
    Test_Check(fired == 0, "a target to the side is outside the fire cone");
    Test_Check(g_stub_matrix_calls == 1, "Turret_TrackTarget builds one orientation matrix");
    check_quaternion(g_stub_matrix_quat, "Turret_TrackTarget passes the aim quaternion to the matrix");
    Test_Check(g_stub_turn_calls == 1, "Turret_TrackTarget turns the barrel once");
    near(g_stub_turn_error, -PI / 2.0f, "Turret_TrackTarget turn error");
    Test_Check(g_stub_misaligned == 0, "Turret_TrackTarget keeps the stack aligned after the struct return");
    /* The target is straight ahead: the signed angle is zero and the target is inside the fire cone. */
    place(0.0f, 0.0f, 0.0f, -10.0f, 1.0f, 0.0f, 0.0f);
    fired = Turret_TrackTarget(&actor_storage, &rider_storage);
    Test_Check(fired == 1, "a target straight ahead is inside the fire cone");
    near(g_stub_turn_error, 0.0f, "Turret_TrackTarget turn error for a target ahead");
    check_quaternion(g_stub_matrix_quat, "Turret_TrackTarget aim quaternion for a target ahead");
    Test_Check(g_stub_misaligned == 0, "Turret_TrackTarget keeps the stack aligned on every path");
}

int main(void) {
    Test_Check(sizeof(CQuatern) == 16, "CQuatern is four floats");
    test_barrel_angle();
    test_build_plane_rot();
    test_track_target();
    puts("ok");
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The same inputs give the same views, bit for bit. Every field a frame derives is filled with a
 * poison byte before the run, so a field the frame fails to write shows as two digests that differ.
 */
#include "camera_view.h"

#include "COMMON/MULTIPLAYEROPTIONS.H"

typedef struct ViewTuning {
    f32 yawScale, yawRate, pitchRate, pitchScale, downScale, upScale;
} ViewTuning;

extern void Player_UpdateViewAngles(SharedPlayer *player, LevelActor *body, ViewTuning *tuning, f32 frameStep);
extern void Player_UpdateWeaponSwayAndBob(SharedPlayer *player, LevelActor *body, f32 frameStep);
extern void Player_UpdatePlayerCamera(SharedPlayer *player, LevelActor *body);

#define DERIVED(do_field)                                                                          \
    do_field(viewWidth) do_field(viewHeight) do_field(viewLeft) do_field(viewTop)                  \
        do_field(perspNorm) do_field(fovY) do_field(aspect) do_field(farHalfWidth)                 \
            do_field(farHalfHeight) do_field(position) do_field(cached) do_field(orientation)      \
                do_field(billboardQuaternion) do_field(viewOrient) do_field(inverseViewOrient)     \
                    do_field(viewProjection) do_field(worldToView) do_field(corners)               \
                        do_field(clipPlanes) do_field(clipBounds) do_field(volumeBounds)           \
                            do_field(faceScreen) do_field(faceScreenUpright)                       \
                                do_field(hudPerspNorm)

static uint64_t digest_bytes(uint64_t digest, const void *bytes, size_t size) {
    const unsigned char *at = bytes;
    for (size_t i = 0; i < size; i++)
        digest = (digest ^ at[i]) * 0x100000001b3ull;
    return digest;
}

typedef struct Run {
    int players, width, height, hz;
    float stick;
} Run;

static uint64_t run(const Run *input, int poison) {
    /* The game clock runs 15 units a second. */
    view_world(input->players, (ViewSurface){input->width, input->height},
               15.0f / (float)input->hz);
#define FILL(field) memset(&view_cams[i].field, poison, sizeof view_cams[i].field);
    for (int i = 0; i < input->players; i++) {
        DERIVED(FILL)
        memset(view_cams[i].projection, poison, sizeof view_cams[i].projection[0]);
    }
#undef FILL
    g_playerDebugThrowHeadingOffset = 0.0f;
    g_playerDebugThrowDistance = 200.0f;

    static LevelActor bodies[VIEW_PLAYERS];
    ViewTuning tuning = {1.0f, 0.1f, 0.1f, 1.0f, -1.0f, 1.2f};
    memset(bodies, 0, sizeof bodies);
    for (int i = 0; i < input->players; i++) {
        view_players[i].controlKind = 1;
        view_players[i].stick = input->stick * (float)(i + 1) * 0.25f;
        view_players[i].pitchInput = input->stick * 0.5f;
        view_players[i].strafe = input->stick;
        view_players[i].verticalSpeed = 4.0f;
        view_players[i].bobSpeed = 10.0f;
        view_players[i].bobStrength = 0.1f;
        view_records[i].sensitivity = view_records[i].yawSensitivity = 160;
        bodies[i].position0 = (CVector3){(float)i * 300.0f, 10.0f, -20.0f};
    }

    uint64_t digest = 0xcbf29ce484222325ull;
    for (int tick = 0; tick < 48; tick++) {
        if (tick == 8) {
            view_cams[0].kickStep = 0;
            view_shake(&view_cams[0], 30.0f);
        }
        view_players[0].stateTimer = tick >= 24 ? 0x40 : 0;
        view_players[0].zoomed = tick >= 16 && tick < 32;
        for (int i = 0; i < input->players; i++) {
            view_players[i].stateTime += g_frameElapsedTime;
            Player_UpdateViewAngles(&view_players[i], &bodies[i], &tuning, g_frameElapsedTime);
            Player_UpdateWeaponSwayAndBob(&view_players[i], &bodies[i], g_frameElapsedTime);
            Player_UpdatePlayerCamera(&view_players[i], &bodies[i]);
        }
        Camera_UpdateViewportLayoutAndBounds(&g_gameSession.players[0]);
        for (int i = 0; i < input->players; i++) {
            const GameplayCamera *camera = &view_cams[i];
#define MIX(field) digest = digest_bytes(digest, &camera->field, sizeof camera->field);
            DERIVED(MIX)
#undef MIX
            digest = digest_bytes(digest, camera->projection[0], sizeof camera->projection[0]);
            digest = digest_bytes(digest, &view_players[i].pitch, sizeof view_players[i].pitch);
            digest = digest_bytes(digest, &bodies[i].yaw, sizeof bodies[i].yaw);
        }
    }
    return digest;
}

int main(void) {
    static const int sizes[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
    static const int rates[] = {37, 60, 144, 984};
    enum { SIZES = 4, RATES = 4 };
    static uint64_t seen[SIZES * RATES * 3];
    int count = 0;
    view_boot();
    for (int s = 0; s < SIZES; s++) {
        for (int r = 0; r < RATES; r++) {
            const Run base = {1 + (s + r) % VIEW_PLAYERS, sizes[s][0], sizes[s][1], rates[r], 0.6f};
            const uint64_t first = run(&base, 0xA5);
            const uint64_t second = run(&base, 0x5A);
            EXPECT(first == second, "%dx%d %d Hz: %016llx and %016llx", base.width, base.height,
                   base.hz, (unsigned long long)first, (unsigned long long)second);
            Run steered = base, joined = base;
            steered.stick = -0.6f;
            joined.players = 1 + base.players % VIEW_PLAYERS;
            seen[count++] = first;
            seen[count++] = run(&steered, 0xA5);
            seen[count++] = run(&joined, 0x5A);
        }
    }
    for (int a = 0; a < count; a++)
        for (int b = a + 1; b < count; b++)
            EXPECT(seen[a] != seen[b], "inputs %d and %d share digest %016llx", a, b,
                   (unsigned long long)seen[a]);
    return view_finish("camera determinism");
}

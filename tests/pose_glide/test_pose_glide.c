/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The glide of actor bones and of the held weapon between two built frames. Models are drawn through the real
 * registry and queue, the poses come from the real pose registry, and each picture is evaluated at its phase and projected
 * through the eye of the built frame, as the weapon pass is.
 */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_model.h"
#include "CAMERA/CAMERA_VIEW.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "PORT/GAME_FAIL.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "qcommon/com_rng.h"
#include "renderer/r_interp.h"
#include "renderer/r_model.h"
#include "test_check.h"

enum { TICK_HZ = 60, WIDTH = 1920, HEIGHT = 1080 };

int g_geometryFogEffectEnabled;
uint32_t g_gameLoopFrameCount;
R_ModelState g_selectPreviewState;
Shared_ParticleLighting g_playerModelLighting[4];
u8 g_sceneLightDirection[8];
int g_geometryViewEffect;
int g_menuModelFillEnabled;
float g_menuModelFillColor[5];
unsigned char g_primitiveColorOverrideEnabled;
unsigned char g_primitiveColorOverrideRed;
unsigned char g_primitiveColorOverrideGreen;
unsigned char g_primitiveColorOverrideBlue;
unsigned char g_primitiveAlphaOverrideEnabled;
unsigned char g_primitiveAlphaOverride;

static R_ModelState s_drawn;
static uint32_t s_draws;
static float s_height; /* of the first bone of the last draw */

_Noreturn void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "fatal: %s\n", format);
    exit(EXIT_FAILURE);
}

R_ModelHandle R_ModelRegister(const Pack_Model *model) {
    static uint32_t registered;
    (void)model;
    return ++registered;
}

void R_ModelRelease(R_ModelHandle model) { (void)model; }

void R_ModelImagesForget(void) {}

void Pack_ModelFree(Pack_Model *model) { (void)model; }

const CameraViewState *Camera_ActiveViewState(void) { return nullptr; }

MoTechRng *Com_RngLocal(Com_RngModule module) {
    (void)module;
    return nullptr;
}

void Graphu64_UnpackFixedMatrix(float *matrix, void *record);
/** The matrix seam: a record of this test holds sixteen floats. */
void Graphu64_UnpackFixedMatrix(float *matrix, void *record) { memcpy(matrix, record, 16 * sizeof(float)); }

/** The renderer seam: keeps the state of the last draw. */
int R_ModelDraw(R_ModelHandle model, uint32_t part, const float (*bones)[16], uint32_t bone_count,
                const R_ModelState *state) {
    (void)model, (void)part, (void)bone_count;
    s_height = bones[0][13];
    s_drawn = *state;
    ++s_draws;
    return MOTECH_OK;
}

static uint32_t adopt(uint32_t number) {
    static R_MaterialDef material;
    static Pack_ModelPart part = {.index_count = 3};
    static R_Vertex corners[3] = {{.position = {1, 0, 0}}, {.position = {0, 1, 0}}, {.position = {0, 0, 1}}};
    static uint16_t order[3] = {0, 1, 2};
    Pack_Model model = {.vertices = corners, .vertex_count = 3, .indices = order, .index_count = 3,
                        .parts = &part, .part_count = 1, .materials = &material, .material_count = 1};
    const uint32_t key = GEOMETRY_PACK_KEY + number * 128u;
    memset(material.prim, 255, sizeof material.prim);
    memset(material.env, 255, sizeof material.env);
    Geometry_ModelAdopt(key, R_ModelRegister(&model), &model);
    return key;
}

/** An affine matrix, row vectors: a turn about the up axis and a place. */
static void turned(float x, float y, float z, float yaw_deg, float out[16]) {
    const float rad = yaw_deg * 0.01745329252f, c = cosf(rad), s = sinf(rad);
    const float m[16] = {c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0, x, y, z, 1};
    memcpy(out, m, sizeof m);
}

static void multiply(const float a[16], const float b[16], float out[16]) {
    for (size_t i = 0; i < 4; ++i)
        for (size_t j = 0; j < 4; ++j)
            out[i * 4 + j] = a[i * 4] * b[j] + a[i * 4 + 1] * b[4 + j] + a[i * 4 + 2] * b[8 + j] + a[i * 4 + 3] * b[12 + j];
}

/** A tick of an eye that walks and turns. */
static void eye_at(int tick, float out[16]) {
    turned(900.0f + 5.0f * (float)tick, 60.0f, -700.0f + 3.0f * (float)tick, 4.0f * (float)tick, out);
}

/** The weapon at a place in the frame of the eye: right, up, ahead. */
static void held_at(const float eye[16], float right, float up, float ahead, float out[16]) {
    float local[16];
    turned(right, up, ahead, 0.0f, local);
    multiply(local, eye, out);
}

/** Where the weapon pass of a built frame shows a point of a model, in pixels. The eye looks along its own z. */
static void project(const float eye[16], const float pose[16], const float point[3], double *x, double *y) {
    double world[3], seen[3];
    for (int k = 0; k < 3; ++k)
        world[k] = (double)point[0] * pose[k] + (double)point[1] * pose[4 + k] + (double)point[2] * pose[8 + k] + pose[12 + k];
    for (int axis = 0; axis < 3; ++axis) {
        seen[axis] = 0.0;
        for (int k = 0; k < 3; ++k)
            seen[axis] += (world[k] - eye[12 + k]) * eye[axis * 4 + k];
    }
    *x = seen[0] / seen[2] * 1.2 * WIDTH * 0.5;
    *y = seen[1] / seen[2] * 1.6 * HEIGHT * 0.5;
}

/** Draws one model as a thing of the game does and gives the key its poses were published under. */
static uint64_t draw(const void *thing, uint32_t key, const float pose[16]) {
    static _Alignas(8) float record[16];
    static const uint8_t light[24];
    static const GeometryLook look = {0};
    memcpy(record, pose, sizeof record);
    const GeometryDraw geometry = {.matrix = record, .lights = light, .look = &look};
    Geometry_PoseOwner(thing);
    GeometryOpenModel model;
    Geometry_ModelOpen(key, &model);
    Test_Check(Geometry_ModelDrawPart(&model, 0, &geometry) == MOTECH_OK && s_drawn.owner != 0, "the draw has an owner");
    Geometry_PoseOwner(nullptr);
    return s_drawn.owner;
}

static uint64_t draw_held(const void *thing, uint32_t key, const float eye[16], uint64_t tag, const float pose[16]) {
    Geometry_HeldEye(eye, tag);
    const uint64_t owner = draw(thing, key, pose);
    Geometry_HeldEye(nullptr, 0);
    return owner;
}

static R_InterpSample sample_of(uint64_t owner) {
    R_InterpSample sample = {0};
    Test_Check(R_InterpGlobalLookupOwner(owner, R_INTERP_ACTOR_BONE, 0, &sample), "the owner published its bone");
    return sample;
}

static void picture(const R_InterpSample *sample, float phase, float out[16]) {
    R_InterpEvalMatrix(sample->prev, sample->curr, phase, R_INTERP_ACTOR_BONE, out);
}

/** A weapon fixed to the eye stays where it is on screen at every phase, however the eye walks and turns. */
static void check_fixed_weapon(uint32_t key) {
    static int weapon;
    static const float points[3][3] = {{0, 0, 0}, {4, 0, 0}, {0, 2, 6}};
    double worst = 0.0;
    for (int tick = 0; tick < 24; ++tick) {
        float eye[16], pose[16], shown[16];
        R_InterpGlobalBeginTick();
        eye_at(tick, eye);
        held_at(eye, 8.0f, -6.0f, 30.0f, pose);
        const R_InterpSample sample = sample_of(draw_held(&weapon, key, eye, 1, pose));
        Test_Check(tick == 0 || !sample.snapped, "a walking eye is one motion");
        for (int step = 0; step <= 32; ++step) {
            picture(&sample, (float)step / 32.0f, shown);
            for (int p = 0; p < 3; ++p) {
                double x, y, built_x, built_y;
                project(eye, shown, points[p], &x, &y);
                project(eye, pose, points[p], &built_x, &built_y);
                worst = fmax(worst, hypot(x - built_x, y - built_y));
            }
        }
        float built[16];
        picture(&sample, 1.0f, built);
        for (int i = 0; i < 16; ++i)
            Test_Check(built[i] == pose[i], "a picture at phase 1 is the built pose");
    }
    (void)fprintf(stderr, "fixed weapon: worst drift %.5f px\n", worst);
    Test_Check(worst < 0.01, "a weapon fixed to the eye is still on screen");
}

/** A weapon that bobs by a known step each tick moves evenly on screen at any picture rate. */
static void check_even_bob(uint32_t key) {
    static const int rates[] = {60, 120, 144, 240};
    static const float point[3] = {0, 0, 0};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        static int weapons[4];
        R_InterpSample sample = {0};
        float eye[16] = {0};
        int tick = -1;
        double last_x = 0.0, last_y = 0.0, largest = 0.0, sum = 0.0;
        int steps = 0;
        for (int k = 0; k < rates[r]; ++k) {
            while (tick < k * TICK_HZ / rates[r]) {
                float pose[16];
                ++tick;
                R_InterpGlobalBeginTick();
                eye_at(tick, eye);
                held_at(eye, 8.0f + 0.1f * (float)tick, -6.0f + 0.05f * (float)tick, 30.0f, pose);
                sample = sample_of(draw_held(&weapons[r], key, eye, 1, pose));
            }
            float shown[16];
            double x, y;
            picture(&sample, (float)(k * TICK_HZ % rates[r]) / (float)rates[r], shown);
            project(eye, shown, point, &x, &y);
            if (tick >= 2) { /* the first tick has no motion to show yet */
                if (steps > 0) {
                    const double step = hypot(x - last_x, y - last_y);
                    largest = fmax(largest, step);
                    sum += step;
                }
                ++steps;
                last_x = x;
                last_y = y;
            }
        }
        const double mean = sum / (steps - 1);
        (void)fprintf(stderr, "bob at %d pictures: mean %.4f px, largest %.4f px\n", rates[r], mean, largest);
        Test_Check(mean > 0.5 && largest <= 1.25 * mean, "the weapon moves evenly");
    }
}

/** A bone that turns at a constant rate shows even angles. */
static void check_even_turn(uint32_t key) {
    static int fighter;
    R_InterpSample sample = {0};
    float pose[16], shown[16];
    for (int tick = 0; tick < 3; ++tick) {
        R_InterpGlobalBeginTick();
        turned(10.0f, 0.0f, 10.0f, 12.0f * (float)tick, pose);
        sample = sample_of(draw(&fighter, key, pose));
    }
    for (int step = 0; step <= 8; ++step) {
        picture(&sample, (float)step / 8.0f, shown);
        const float angle = atan2f(shown[8], shown[0]) / 0.01745329252f;
        Test_Check(fabsf(angle - (12.0f + 1.5f * (float)step)) < 1e-3f, "the angles are even");
    }
}

/** Another model, another weapon on the same model, a respawn and an unheld draw start afresh. */
static void check_fresh_starts(uint32_t key, uint32_t other) {
    static int weapon, fighter;
    float eye[16], pose[16];
    uint64_t owner = 0;
    for (int tick = 0; tick < 2; ++tick) {
        R_InterpGlobalBeginTick();
        eye_at(tick, eye);
        held_at(eye, 8.0f, -6.0f, 30.0f, pose);
        owner = draw_held(&weapon, key, eye, 1, pose);
    }
    Test_Check(!sample_of(owner).snapped, "one weapon glides");

    R_InterpGlobalBeginTick();
    held_at(eye, -8.0f, -6.0f, 30.0f, pose);
    Test_Check(sample_of(draw_held(&weapon, key, eye, 2, pose)).snapped, "another weapon of the model does not blend");

    R_InterpGlobalBeginTick();
    held_at(eye, 2.0f, -6.0f, 30.0f, pose);
    Test_Check(sample_of(draw_held(&weapon, other, eye, 3, pose)).snapped, "another model does not blend");

    R_InterpGlobalBeginTick();
    R_InterpGlobalCutOwner((uint64_t)(uintptr_t)&weapon);
    held_at(eye, 4.0f, -6.0f, 30.0f, pose);
    Test_Check(sample_of(draw_held(&weapon, other, eye, 3, pose)).snapped, "a cut of the weapon reaches its models");
    R_InterpGlobalBeginTick();
    Test_Check(!sample_of(draw_held(&weapon, other, eye, 3, pose)).snapped, "and it glides again after");

    R_InterpGlobalBeginTick();
    Test_Check(sample_of(draw(&weapon, other, pose)).snapped, "a thing let go starts afresh");

    for (int tick = 0; tick < 2; ++tick) {
        R_InterpGlobalBeginTick();
        turned(10.0f * (float)tick, 0.0f, 0.0f, 0.0f, pose);
        owner = draw(&fighter, key, pose);
    }
    Test_Check(!sample_of(owner).snapped, "a fighter glides");
    R_InterpGlobalBeginTick();
    R_InterpGlobalCutOwner((uint64_t)(uintptr_t)&fighter);
    turned(400.0f, 0.0f, 0.0f, 0.0f, pose);
    Test_Check(sample_of(draw(&fighter, key, pose)).snapped, "a respawn reaches the models of the fighter");
}

/** A lifted thing is shown over its records and glides there. The draw after it stands on its own. */
static void check_lift(uint32_t key) {
    static int fighter, other;
    float pose[16], shown[16];
    R_InterpSample sample = {0};
    for (int tick = 0; tick < 2; ++tick) {
        R_InterpGlobalBeginTick();
        turned(0.0f, 7.5f * (float)tick, 0.0f, 90.0f, pose);
        Geometry_LiftSet(-6.5f * (float)tick);
        sample = sample_of(draw(&fighter, key, pose));
        Geometry_LiftSet(0.0f);
        Test_Check(s_height == pose[13] - 6.5f * (float)tick, "the renderer gets the lifted bone");
    }
    picture(&sample, 0.5f, shown);
    Test_Check(fabsf(shown[13] - 0.5f) < 1e-4f, "the lift glides with the pose");
    Test_Check(sample_of(draw(&other, key, pose)).curr[13] == pose[13], "the next thing stands on its records");
}

void Geometry_DrawMaterialGroups(void);

/** A queued model is drawn under the name it was queued with, and the flush leaves the name it found. */
static void check_queue(uint32_t key) {
    static int fighter, menu;
    static _Alignas(8) float record[16];
    turned(0.0f, 0.0f, 0.0f, 0.0f, record);
    R_InterpGlobalBeginTick();
    const uint64_t owner = draw(&fighter, key, record);
    Geometry_PoseOwner(&fighter);
    Geometry_QueueKey(key, record, 0, nullptr, nullptr, 0, false, 0, 0);
    Geometry_PreviewOwner(&menu);
    const uint32_t before = s_draws;
    Geometry_DrawMaterialGroups();
    GeometryPoseName name;
    Geometry_PoseNameGet(&name);
    Test_Check(s_draws == before + 1 && s_drawn.owner == owner && !s_drawn.preview, "a queued model keeps its owner");
    Test_Check(name.preview && name.owner == (uint64_t)(uintptr_t)&menu, "and the flush keeps the name it found");
    Geometry_PreviewOwner(nullptr);
}

int main(void) {
    const uint32_t key = adopt(1), other = adopt(2);
    check_fixed_weapon(key);
    check_even_bob(key);
    check_even_turn(key);
    check_fresh_starts(key, other);
    check_lift(key);
    check_queue(key);
    Geometry_ModelsRelease();
    printf("pose_glide: ok\n");
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A looping sound belongs to its owner by a voice handle, a number of the audio module and never an address. A steered
 * particle keeps its loop while the voice still plays it and starts it again when the voice ended or plays something else,
 * as the cartridge does. The real owners run over the real game side audio calls. Only the event player is a stand in. */
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_AUDIO.H"
#include "audio/s_events.h"
#include "test_check.h"

#include <string.h>

extern void Particle_SteerHoming(void *particle, f32 frameStep);
extern void Particle_SteerSoundTrackingParticle(void *particle, f32 frameStep);
extern void Particle_PlayAttachedSound(void *particle, s32 cue);
extern void Barrel_SetLoopingSound(void *actor, void *state, s32 cue);
extern void Barrel_StopActorLoopingSound(void *actor, void *state);
extern void Playerai_StartPrimaryAttachedSound(SharedPlayer *player, s32 cue);
extern void Playerai_StopPrimaryAttachedSound(void *player);
extern void Playerai_StartSecondaryAttachedSound(SharedPlayer *player, s32 cue);
extern void Playerai_StopSecondaryAttachedSound(void *player);
extern void Playerai_MoveAttachedSounds(const SharedPlayer *player);

enum { RAZOR_CUE = 2220, TRACKER_CUE = 1840, OTHER_CUE = 3135, FIRST_VOICE = 15, VOICES = 64, RIDING = 0x10000 };

Shared_World g_world;
GameSession g_gameSession;

/* The event player: numbered voices from FIRST_VOICE on, each with the cue it plays, 0 once it ended. */
static uint32_t playing[VOICES];
static uint32_t next_voice = FIRST_VOICE;
static int plays, stops, moves;
static S_EventSource sources[VOICES]; /* where each voice plays */
static bool silent;

int S_EventsPreload(void) {
    return MOTECH_OK;
}

int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    if (silent) return MOTECH_ERR_NOT_FOUND;
    sources[next_voice] = *source;
    playing[next_voice] = cue;
    *voice = next_voice++;
    ++plays;
    return MOTECH_OK;
}
int S_EventState(uint32_t voice) { return voice < VOICES && playing[voice] != 0; }
int S_EventStop(uint32_t voice) {
    Test_Check(voice >= FIRST_VOICE && voice < next_voice, "only a voice that was started is stopped");
    playing[voice] = 0;
    ++stops;
    return MOTECH_OK;
}
int S_EventSet(uint32_t voice, const S_EventSource *source) {
    if (!S_EventState(voice)) return MOTECH_ERR_NOT_FOUND;
    sources[voice] = *source;
    ++moves;
    return MOTECH_OK;
}

/* The steering itself is not the subject here: the particle flies straight on. */
void *GetPackSection(void *table, s32 index) { (void)index; return table; }
CQuatern Graphu64_BuildDirectionQuaternion(f32 *direction) { (void)direction; return (CQuatern){0.0f, 0.0f, 0.0f, 1.0f}; }
void Graphu64_InterpolateQuaternionWithLinearFallback(void *out, f32 amount, void *a, void *b) {
    (void)amount; (void)b;
    *(CQuatern *)out = *(CQuatern *)a;
}
void MatrixFromQuaternion(f32 *rotation, f32 *matrix) { (void)rotation; memset(matrix, 0, 16 * sizeof *matrix); }
void Graphu64_TransformPoint(void *matrix, void *in, void *out) { (void)matrix; *(CVector3 *)out = *(CVector3 *)in; }
void Graphu64_NormalizeQuaternion(f32 *rotation) { (void)rotation; }
void Graphu64_NormalizeVec3(f32 *vector) { (void)vector; }
f32 Graphu64_ArcCos(f32 cosine) { (void)cosine; return 0.0f; }
void Graphu64_SubtractVectors(CVector3 *out, CVector3 *a, CVector3 *b) { *out = (CVector3){a->x - b->x, a->y - b->y, a->z - b->z}; }
void Graphu64_AddVec3(CVector3 *out, CVector3 *a, CVector3 *b) { *out = (CVector3){a->x + b->x, a->y + b->y, a->z + b->z}; }
void Graphu64_ScaleVector(CVector3 *out, CVector3 *in, f32 scale) { *out = (CVector3){in->x * scale, in->y * scale, in->z * scale}; }
f32 Gobjinst_GetActorHeight(void *actor) { (void)actor; return 0.0f; }
void Particle_UpdateSineMotion(void *particle, f32 scale, f32 frameStep) { (void)frameStep; (void)particle; (void)scale; }
void Player_TransformPointByViewOrOwnerMatrix(void *player, CVector3 *point) { (void)player; (void)point; }

/* What a released particle lets go of besides its sound. None has any of it here. */
struct RibbonWorld g_actorParticleScene;
s32 g_lightingBufferIndex;
void Particle_BuildMatrix(struct Shared_Particle *effect, struct PackedMatrixWords *out, struct GameplayCamera *camera, f32 depth) {
    (void)effect; (void)out; (void)camera; (void)depth;
}
void Particle_DispatchActorContactEvents(void *particle) { (void)particle; }
void Particle_FinishActorEffects(void *particle) { (void)particle; }
void Fx_DetachParticleSwooshes(void *world, void *particle) { (void)world; (void)particle; }
void Gdynlight_ReleaseLight(IntrusiveList *pool, struct CDLight_t *light) { (void)pool; (void)light; }
void List_RemoveIntrusive(void *list, void *node) { (void)list; (void)node; }
void List_PrependIntrusive(void *list, void *node) { (void)list; (void)node; }

static LevelActor shooter, prey;
static Shared_Particle particle;

static void launch(void) {
    static struct EffectEntry effect;
    static SteeringSettings motion;

    memset(&particle, 0, sizeof particle);
    particle.desc = &effect;
    particle.owner = &shooter;
    particle.target = &prey;
    particle.inst.velocity.z = 10.0f;
    particle.direction.z = 1.0f;
    prey.position0.z = 1000.0f;
    g_world.batchSlotPool.resource = &motion;
    plays = 0;
    silent = false;
}

/** Steers one particle with a loop of its own through the life of its voice. */
static void check_loop(void (*steer)(void *, f32), uint32_t cue) {
    launch();
    steer(&particle, 1.0f);
    const uint32_t first = next_voice - 1;
    Test_Check(plays == 1 && playing[first] == cue && (uintptr_t)particle.sound == first, "a launched particle starts its loop");
    steer(&particle, 1.0f);
    Test_Check(plays == 1 && playing[first] == cue && (uintptr_t)particle.sound == first, "the loop goes on while its voice plays");

    playing[first] = 0;
    steer(&particle, 1.0f);
    Test_Check(plays == 2 && (uintptr_t)particle.sound == next_voice - 1, "a loop whose voice ended starts again");

    /* Another particle's voice of the same cue does not stand in for this one's. */
    const uint32_t own = next_voice - 1;
    static Shared_Particle other;
    other = (Shared_Particle){};
    Particle_PlayAttachedSound(&other, (s32)cue);
    playing[own] = 0;
    steer(&particle, 1.0f);
    Test_Check(plays == 4 && (uintptr_t)particle.sound == next_voice - 1, "each particle keeps a voice of its own");

    const uint32_t before = next_voice - 1;
    Particle_PlayAttachedSound(&particle, OTHER_CUE);
    Test_Check(playing[before] == 0 && playing[next_voice - 1] == OTHER_CUE, "another sound replaces the loop");
    steer(&particle, 1.0f);
    Test_Check(playing[next_voice - 2] == 0 && playing[next_voice - 1] == cue, "a voice with another sound gives way to the loop");

    launch();
    silent = true;
    steer(&particle, 1.0f);
    steer(&particle, 1.0f);
    Test_Check((uintptr_t)particle.sound == 0, "a loop that did not start leaves no voice");
}

static void razor_wind(void) { check_loop(Particle_SteerHoming, RAZOR_CUE); }

static void tracker(void) {
    check_loop(Particle_SteerSoundTrackingParticle, TRACKER_CUE);

    launch();
    Particle_SteerSoundTrackingParticle(&particle, 1.0f);
    particle.flags = RIDING;
    Particle_SteerSoundTrackingParticle(&particle, 1.0f);
    Test_Check(playing[next_voice - 1] == 0 && (uintptr_t)particle.sound == 0, "a particle that struck its target falls silent");
}

/* The loops of turrets and players: a new one replaces the old one and a stop leaves none. */
static void owners(void) {
    static LevelActor turret;
    static SharedPlayer player;

    turret.kind = 1;
    Barrel_SetLoopingSound(&turret, &turret.behavior, TRACKER_CUE);
    Barrel_SetLoopingSound(&turret, &turret.behavior, OTHER_CUE);
    Test_Check(playing[next_voice - 2] == 0 && (uintptr_t)turret.behavior.sound == next_voice - 1, "another turret loop replaces the old one");
    const uint32_t held = next_voice - 1;
    g_gameSession.simFrozen = 1;
    Barrel_SetLoopingSound(&turret, &turret.behavior, OTHER_CUE);
    Test_Check(next_voice - 1 == held && playing[held] == OTHER_CUE && (uintptr_t)turret.behavior.sound == held,
               "a paused turret keeps the loop the pause holds and starts none");
    g_gameSession.simFrozen = 0;
    Barrel_StopActorLoopingSound(&turret, &turret.behavior);
    Test_Check(playing[next_voice - 1] == 0 && (uintptr_t)turret.behavior.sound == 0, "a stopped turret loop leaves no voice");

    Playerai_StartPrimaryAttachedSound(&player, OTHER_CUE);
    Playerai_StartSecondaryAttachedSound(&player, OTHER_CUE);
    Test_Check((uintptr_t)player.firstHandle == next_voice - 2 && (uintptr_t)player.startupSoundNode == next_voice - 1,
               "a weapon keeps both of its loops");
    Playerai_StopPrimaryAttachedSound(&player);
    Test_Check(playing[next_voice - 2] == 0 && playing[next_voice - 1] == OTHER_CUE, "the loops of a weapon stop one by one");
    Playerai_StopSecondaryAttachedSound(&player);
    Test_Check((uintptr_t)player.firstHandle == 0 && (uintptr_t)player.startupSoundNode == 0, "a stopped weapon loop leaves no voice");
}

/* A turret that turns asks for its loop on every step. The one voice goes on, and a loop that ended starts again. */
static void turning_turret(void) {
    static LevelActor turret;

    turret.kind = 1;
    plays = stops = 0;
    for (int step = 0; step < 120; ++step)
        Barrel_SetLoopingSound(&turret, &turret.behavior, OTHER_CUE);
    const uint32_t loop = turret.behavior.sound;
    Test_Check(plays == 1 && stops == 0 && playing[loop] == OTHER_CUE, "a turning turret starts its loop once");
    playing[loop] = 0;
    Barrel_SetLoopingSound(&turret, &turret.behavior, OTHER_CUE);
    Test_Check(plays == 2 && turret.behavior.sound != loop && playing[turret.behavior.sound] == OTHER_CUE,
               "a turret loop that ended starts again");
    Barrel_StopActorLoopingSound(&turret, &turret.behavior);
}

/** Tells whether a voice plays at a place. */
static bool plays_at(uint32_t voice, float x, float y, float z) {
    const float *at = sources[voice].position;
    return at[0] == x && at[1] == y && at[2] == z;
}

/* A placed voice follows its owner and keeps its gain. A flat voice, an ended one and no voice at all stay as they are. */
static void moved(void) {
    static SharedPlayer player;
    static GameplayCamera view;
    const CVector3 start = {1.0f, 2.0f, 3.0f}, end = {4.0f, 5.0f, 6.0f};

    const uint32_t placed = G_SoundAtGain(OTHER_CUE, start, 7, 0.5f);
    moves = 0;
    G_SoundMove(placed, end);
    Test_Check(moves == 1 && plays_at(placed, 4.0f, 5.0f, 6.0f) && sources[placed].gain == 0.5f, "a placed voice moves");
    const uint32_t flat = G_SoundFlat(OTHER_CUE);
    G_SoundMove(flat, end);
    G_SoundMove(0, end);
    G_SoundStop(placed);
    G_SoundMove(placed, start);
    Test_Check(moves == 1 && !sources[flat].spatial, "no other voice moves");
    G_SoundStop(flat);

    Test_Check(sources[placed].body == 0, "a sound of the world names no body");

    Playerai_StartPrimaryAttachedSound(&player, OTHER_CUE);
    Playerai_StartSecondaryAttachedSound(&player, OTHER_CUE);
    Test_Check(sources[player.firstHandle].body == (intptr_t)&player &&
                   sources[player.startupSoundNode].body == (intptr_t)&player,
               "the loops of a weapon name the body that fires it");
    player.actor.position0 = end;
    Playerai_MoveAttachedSounds(&player);
    Test_Check(plays_at(player.firstHandle, 4.0f, 5.0f, 6.0f) && plays_at(player.startupSoundNode, 4.0f, 5.0f, 6.0f),
               "the loops of a weapon follow a body with no camera");
    view.position = start;
    player.view = (void *)&view;
    Playerai_MoveAttachedSounds(&player);
    Test_Check(plays_at(player.firstHandle, 1.0f, 2.0f, 3.0f) && plays_at(player.startupSoundNode, 1.0f, 2.0f, 3.0f),
               "and the camera of a player who looks through one");
    Playerai_StopPrimaryAttachedSound(&player);
    Playerai_StopSecondaryAttachedSound(&player);
}

int main(int argc, char **argv) {
    static const struct { const char *name; void (*run)(void); } cases[] = {
        {"razor_wind", razor_wind}, {"tracker", tracker}, {"owners", owners},
        {"turning_turret", turning_turret}, {"moved", moved}};

    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i)
        if (argc < 2 || strcmp(argv[1], cases[i].name) == 0)
            cases[i].run();
    puts("voice_handles: ok");
    return 0;
}

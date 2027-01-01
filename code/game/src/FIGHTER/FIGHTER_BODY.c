/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The picture of pack characters: their loaded looks, one pose for each player and the bone records the draw
 * passes take. It reads the match and writes nothing back. FIGHTER_FALLEN.c has the bodies of the dead.
 */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/MODEL_RENDER.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/PLAYER_TIME_SCALE.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/WORLD.H"
#include "MENU/GFX/COMBINE_CONFIGUREPRIMITIVERENDERFLAGS.H"
#include "PORT/FIGHTER_BODY.H"
#include "WEAPONS/WEAPON_RACK.H"
#include "PORT/FIGHTER_FALLEN.H"
#include "PORT/FIGHTER_MOTION.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/PREVIEW_STAGE.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "assets/pack_cast.h"
#include "assets/pack_fighter.h"
#include "assets/pack_gibs.h"
#include "audio/s_events.h"
#include "fighter/fighter_pose.h"
#include "motech/status.h"
#include "qcommon/com_seat.h"
#include "qcommon/com_threads.h"
#include "renderer/r_model.h"
#include "sys/sys_jobs.h"
#include "sys/sys_public.h"
#include "ui/preview_bay.h"
#include "qcommon/com_opaque.h"

extern void GraphU64_PackFixedMatrix(float *source, void *record);
extern void Graphu64_UnpackFixedMatrix(float *matrix, void *record);
extern void Graphu64_TransformPoint(void *matrix, void *inputPoint, void *transformedPoint);
extern uint32_t g_gameFrameCounter, g_gameLoopFrameCount;
extern int g_geometryFogEffectEnabled;
extern void Random_NameSeat(Shared_PlayerSettingsRecord *player);
extern R_ModelState g_selectPreviewState;
extern PreviewBay g_selectPreviewBay;

enum {
    SEATS = COM_SEAT_MAX,
    CORNERS = 4,
    BAYS = 2 * CORNERS, /* two fighters to a corner of character select */
    PART_BONES = 22, /* the records a base gun or flag model may pick from */
    BASE_FLAG_BONE = 9,
    BASE_GUN_BONE = 16,
    GUN_FIRING = 8,
    NODE_IN_USE = 0x600 /* both use flags of a cache node, so marking it in use does nothing */
};
static constexpr float LONGEST_STEP = 0.25f;  /* a fighter that was not drawn for a while does not rush to catch up */
static constexpr float HALF_TURN = 3.14159265f;
static constexpr float SWING_LEAN = 0.78539816f; /* 45 degrees: a blade in a fist that swings, over the line of the hand */
/* The place of a gun model that the right hand of a base body holds, in the units of the model: the middle of the wrists of
 * the base bodies. Every gun of the game is made for it. The barrel runs from there along -z, and -y of the model is up. */
static constexpr CVector3 GUN_GRIP = {-12.0f, 0.0f, 72.0f};
static constexpr float PORTRAIT_DEPTH = 100.0f; /* before the camera of the menu, as the portraits of the cartridge stand */

static constexpr uint32_t PREVIEW_KEY = GEOMETRY_PACK_KEY + 0x100000u; /* model keys of the bays, above those of the matches */

typedef uint32_t Record[16];

/* A pack character, loaded once and shared by all who wear it. */
typedef struct Look {
    Pack_Fighter fighter;
    FighterRig *rig;
    uint32_t used; /* the turn it was last asked for */
    float top;     /* the highest vertex of what a bay shows at rest, in metres */
    bool previewed; /* a bay shows a model of its own */
    uint32_t waits; /* the place in the line for the question mark, 0 for a look that does not wait */
} Look;

/* One wearer: a player of the match or a bay of the menu. */
typedef struct Seat {
    SharedPlayer *player;
    FighterPose *pose;
    Record *body;
    CacheResourceNode node;
    int number;
    uint32_t frame;
    s32 health;
    uint32_t shots, hurts;
    WeaponAttack attack; /* the last one that shots counts */
    uint32_t block[4];
    Record gun[PART_BONES], flag[PART_BONES];
} Seat;

static const MoTechAnimationApi *s_animation;
/* By the place in the cast, grown as looks are asked for. Each look stays where it is, its rig and the bodies of the dead point into it. */
static Look **s_looks;
static size_t s_look_slots;
static Seat s_seats[SEATS], s_bays[BAYS];
/* The looks that stay loaded, so a player who steps back does not wait for a load. Only looks that are worn go past it. */
enum { LOOKS_KEPT = 28 };
static size_t s_looks_loaded;
static uint64_t s_looks_made; /* since the program started, dropped ones too */
static uint32_t s_look_turn;
/* The built frames a bay rests on a character before its look is loaded: a third of a second. */
enum { PORTRAIT_REST_FRAMES = 10 };
/* The built frames between two looks the question mark takes in once the kept ones are full: it shows the others meanwhile, and a
 * cast larger than that takes its turn without a load in every frame. A look the question mark is refused joins a line, and the one
 * that waited longest is read first: were it the one asked when the rest ends, a walk in step with the rest would pass some for ever. */
enum { WHEEL_REST_FRAMES = 30 };
static uint32_t s_wheel_since;
static uint32_t s_wheel_line; /* the last place given in the line */
/* The one look that is read now. A worker reads its files and registers its model with the images. The animation plugin takes one
 * thread at a time, so the game thread builds the rig afterwards, a few pieces in each built frame. So no picture waits for a look,
 * and one at a time gives a flick through the cast a bound in memory. The game thread touches this, and the fighter of the look,
 * only while the fence is done. */
static constexpr uint64_t PIECES_NS = 2000000; /* no piece of a rig begins later than this in a built frame */
static struct Reading {
    int number; /* 0 while none is read or waits to be taken */
    const Pack_Character *character;
    Look *look; /* its place, which has no rig until the look is taken */
    R_ModelHandle model, preview; /* preview is invalid for a look whose bay shows the model of the matches */
    float top;
    int status;
    char why[256];
    Sys_JobFence fence;
    FighterRig *rig; /* its skeleton and the first clips, NULL before the first piece */
    int clips;
    uint32_t piece_frame; /* the built frame of the last piece */
} s_reading;
/* What each bay was last asked for, and since which built frame. */
static struct {
    int number;
    uint32_t since;
} s_rest[BAYS];
/* The head tag of the fighter of each bay, in metres in the space of the fighter, and what stands over it. */
static MoTechVec3 s_heads[BAYS];
static float s_crowns[BAYS];
static constexpr float LEAST_HEAD = 0.1f; /* metres, for a rig whose head tag lies at its feet */

static void drop_seat(Seat *seat) {
    if (seat->pose != NULL)
        FighterPose_Destroy(seat->pose);
    free(seat->body);
    *seat = (Seat){0};
}

/* The place of a number that a cast record holds, made empty on first use. */
static Look *look_slot(int number) {
    const size_t slot = (size_t)(number - PACK_CHARACTER_FIRST);
    if (slot >= s_look_slots) {
        Look **grown = (Look **)realloc((void *)s_looks, (slot + 1) * sizeof *grown);
        if (grown == NULL)
            G_Fatal("Fighter: no memory for the look of character %d", number);
        while (s_look_slots <= slot)
            grown[s_look_slots++] = NULL;
        s_looks = grown;
    }
    if (s_looks[slot] == NULL)
        s_looks[slot] = calloc(1, sizeof(Look));
    if (s_looks[slot] == NULL)
        G_Fatal("Fighter: no memory for the look of character %d", number);
    return s_looks[slot];
}

static void drop_look(int number) {
    Look *look = look_slot(number);
    Fighter_FallenDropLook(number);
    for (int i = 0; i < SEATS + BAYS; ++i) {
        Seat *seat = i < SEATS ? &s_seats[i] : &s_bays[i - SEATS];
        if (seat->number == number)
            drop_seat(seat);
    }
    if (look->rig != NULL) {
        Geometry_ModelDrop(GEOMETRY_PACK_KEY + (uint32_t)number);
        if (look->previewed)
            Geometry_ModelDrop(PREVIEW_KEY + (uint32_t)number);
        FighterRig_Destroy(look->rig);
        Pack_FighterFree(&look->fighter);
        s_looks_loaded--;
    }
    *look = (Look){0};
}

static bool worn(int number) {
    for (int i = 0; i < SEATS + BAYS; ++i) {
        const Seat *seat = i < SEATS ? &s_seats[i] : &s_bays[i - SEATS];
        if (seat->pose != NULL && seat->number == number)
            return true;
    }
    return false;
}

/* Drops the looks that nobody wears, the longest unused first, until one more fits or all of them are worn. */
static void make_room(void) {
    while (s_looks_loaded >= LOOKS_KEPT) {
        int oldest = -1;
        uint32_t idle = 0;
        for (size_t i = 0; i < s_look_slots; ++i) {
            const Look *look = s_looks[i];
            const int number = PACK_CHARACTER_FIRST + (int)i;
            if (look == NULL || look->rig == NULL || worn(number))
                continue;
            if (oldest < 0 || s_look_turn - look->used > idle) {
                oldest = number;
                idle = s_look_turn - look->used;
            }
        }
        if (oldest < 0)
            return;
        drop_look(oldest);
    }
}

void Fighter_Bind(const MoTechAnimationApi *animation, const MoTechPhysicsApi *physics) {
    if (animation == NULL || physics == NULL)
        G_Fatal("Fighter_Bind: a plugin table is missing");
    s_animation = animation;
    Fighter_FallenBind(physics);
}

/* Worker body: the files, the highest vertex and the models with their images. The renderer refuses a model
 * by an invalid handle, which stops the game when the look is taken. */
static void read_look(void *context) {
    struct Reading *reading = context;
    Pack_Fighter *fighter = &reading->look->fighter;
    int status = Pack_FighterLoad(Geometry_ModelsVfs(), reading->character, fighter, reading->why, sizeof reading->why);
    const bool fits = fighter->joint_count <= MOTECH_SKELETON_MAX_JOINTS && fighter->model.bone_count <= fighter->joint_count;
    if (status == MOTECH_OK && !fits) {
        static constexpr char TOO_MANY_BONES[] = "it has more bones than joints";
        static_assert(sizeof TOO_MANY_BONES <= sizeof reading->why, "the reason fits");
        memcpy(reading->why, TOO_MANY_BONES, sizeof TOO_MANY_BONES);
        status = MOTECH_ERR_FORMAT;
    }
    reading->status = status;
    if (status != MOTECH_OK)
        return;
    const bool previewed = fighter->preview_model.vertex_count != 0;
    const Pack_Model *shown = previewed ? &fighter->preview_model : &fighter->model;
    for (uint32_t v = 0; v < shown->vertex_count; ++v)
        reading->top = fmaxf(reading->top, shown->vertices[v].position[1]);
    reading->look->previewed = previewed;
    reading->model = R_ModelRegister(&fighter->model);
    if (previewed)
        reading->preview = R_ModelRegister(&fighter->preview_model);
}

static void wait_reading(void) {
    if (!Sys_JobFenceDone(&s_reading.fence))
        Sys_JobsWait(Com_ThreadsJobs(), &s_reading.fence);
}

/* Begins to read a look that is not loaded. No other is being read. */
static void begin_look(int number) {
    const Pack_Character *character = Pack_CastByNumber(number);
    Sys_Jobs *jobs = Com_ThreadsJobs();
    if (character == NULL || s_animation == NULL || jobs == NULL)
        G_Fatal("Fighter: character %d has no pack, no animation plugin or no job pool", number);
    drop_look(number); /* a live reload released its model */
    s_reading.number = number;
    s_reading.character = character;
    s_reading.look = look_slot(number);
    s_reading.rig = NULL;
    s_reading.clips = 0;
    s_reading.piece_frame = g_gameLoopFrameCount;
    s_reading.model = s_reading.preview = R_MODEL_INVALID;
    s_reading.top = 0.0f;
    Sys_JobsSubmitOrRun(jobs, read_look, &s_reading, &s_reading.fence);
}

/* Builds the next piece of the rig of a look that is read: the skeleton, then clip after clip. True once none is left, or after a
 * refusal, which stands in the status. */
static bool build_piece(void) {
    if (s_reading.status != MOTECH_OK)
        return true;
    s_reading.status = s_reading.rig == NULL
                           ? FighterRig_Begin(s_animation, &s_reading.look->fighter, &s_reading.rig, s_reading.why, sizeof s_reading.why)
                           : FighterRig_AddClip(s_reading.rig, (Pack_ClipId)s_reading.clips++, s_reading.why, sizeof s_reading.why);
    return s_reading.status != MOTECH_OK || s_reading.clips == PACK_CLIP_COUNT;
}

/* Lets go of the look that is read with all that was made for it. */
static void drop_reading(void) {
    FighterRig_Destroy(s_reading.rig);
    if (s_reading.model != R_MODEL_INVALID)
        R_ModelRelease(s_reading.model);
    if (s_reading.preview != R_MODEL_INVALID)
        R_ModelRelease(s_reading.preview);
    Pack_FighterFree(&s_reading.look->fighter);
    *s_reading.look = (Look){0};
    s_reading.number = 0;
}

/* Takes the look that is read and rigged in among the loaded ones. One that did not load is hidden. */
static void take_look(void) {
    const int number = s_reading.number;
    const Pack_Character *character = s_reading.character;
    Look *look = s_reading.look;
    if (s_reading.status == MOTECH_ERR_NOMEM)
        G_Fatal("Fighter: no memory for %s:%s", character->pack, character->id);
    if (s_reading.status != MOTECH_OK) {
        drop_reading();
        Pack_CastHide(number, s_reading.why);
        return;
    }
    s_reading.number = 0;
    make_room();
    Geometry_ModelAdopt(GEOMETRY_PACK_KEY + (uint32_t)number, s_reading.model, &look->fighter.model);
    if (look->previewed)
        Geometry_ModelAdopt(PREVIEW_KEY + (uint32_t)number, s_reading.preview, &look->fighter.preview_model);
    look->rig = s_reading.rig;
    look->top = s_reading.top;
    look->used = ++s_look_turn;
    look->waits = 0;
    s_looks_loaded++;
    s_looks_made++;
}

uint64_t Fighter_LooksMade(void) {
    return s_looks_made;
}

void Fighter_DropReading(void) {
    wait_reading();
    if (s_reading.number != 0)
        drop_reading();
    for (size_t i = 0; i < s_look_slots; ++i) {
        if (s_looks[i] != NULL)
            s_looks[i]->waits = 0; /* the packs mounted next may number their characters anew */
    }
}

void Fighter_Shutdown(void) {
    Fighter_DropReading();
    for (size_t i = 0; i < s_look_slots; ++i) {
        if (s_looks[i] != NULL)
            drop_look(PACK_CHARACTER_FIRST + (int)i);
        free(s_looks[i]);
    }
    free((void *)s_looks);
    s_looks = NULL;
    s_look_slots = 0;
    memset(s_rest, 0, sizeof s_rest);
    Fighter_FallenBind(NULL);
    s_animation = NULL;
}

static bool hidden(int number) {
    const Pack_Character *character = Pack_CastByNumber(number);
    if (character == NULL)
        G_Fatal("Fighter: character %d has no pack", number);
    return character->hidden;
}

/* The look of a number when it is loaded and not hidden, else NULL. A live reload releases the models, and then the look is read
 * again. A pack that is turned off hides looks that are loaded. */
static Look *loaded_look(int number) {
    if (number < PACK_CHARACTER_FIRST || number > PACK_CHARACTER_LAST)
        G_Fatal("Fighter: %d is no pack character", number);
    const size_t slot = (size_t)(number - PACK_CHARACTER_FIRST);
    Look *look = slot < s_look_slots ? s_looks[slot] : NULL;
    const bool loaded = look != NULL && look->rig != NULL && Geometry_ModelHeld(GEOMETRY_PACK_KEY + (uint32_t)number);
    const bool shown = loaded && look->previewed ? Geometry_ModelHeld(PREVIEW_KEY + (uint32_t)number) : loaded;
    return shown && !hidden(number) ? look : NULL;
}

/* The loaded look of a number, NULL for a hidden one: it does not load, or its pack is off. It waits for a look that is not there. */
static const Look *look_of(int number) {
    Look *look = loaded_look(number);
    while (look == NULL && !hidden(number)) {
        if (s_reading.number == 0)
            begin_look(number);
        wait_reading();
        while (!build_piece()) {
        }
        take_look();
        look = loaded_look(number);
    }
    if (look != NULL)
        look->used = ++s_look_turn;
    return look;
}

/* Builds pieces of the look that is read, once in a built frame, and takes it in when it is whole. */
static void advance_reading(void) {
    if (s_reading.number != 0 && Sys_JobFenceDone(&s_reading.fence) && s_reading.piece_frame != g_gameLoopFrameCount) {
        s_reading.piece_frame = g_gameLoopFrameCount;
        const uint64_t began = Sys_Nanoseconds();
        bool whole = build_piece();
        while (!whole && Sys_Nanoseconds() - began < PIECES_NS)
            whole = build_piece();
        if (whole)
            take_look();
    }
}

/* Asks for a look and never waits. While another one is read it has to be asked for again. True once it is loaded. */
static bool ask_look(int number) {
    advance_reading();
    if (loaded_look(number) != NULL)
        return true;
    if (s_reading.number == 0 && !hidden(number))
        begin_look(number);
    return false;
}

bool Fighter_Ready(int number) {
    return look_of(number) != NULL;
}

bool Fighter_PortraitReady(int number, int seat) {
    if (seat < 0 || seat >= BAYS)
        G_Fatal("Fighter_PortraitReady: there is no bay %d", seat);
    if (s_rest[seat].number != number) {
        s_rest[seat].number = number;
        s_rest[seat].since = g_gameLoopFrameCount;
    }
    if (loaded_look(number) != NULL)
        return true;
    return g_gameLoopFrameCount - s_rest[seat].since >= PORTRAIT_REST_FRAMES && ask_look(number);
}

/* The number that waited longest in the line of the question mark and may be shown, 0 for none. */
static int first_in_line(void) {
    int first = 0;
    uint32_t place = 0;
    for (size_t i = 0; i < s_look_slots; ++i) {
        const Look *look = s_looks[i];
        const int number = PACK_CHARACTER_FIRST + (int)i;
        if (look == NULL || look->waits == 0 || hidden(number))
            continue;
        if (first == 0 || look->waits < place) {
            first = number;
            place = look->waits;
        }
    }
    return first;
}

bool Fighter_WheelReady(int number) {
    if (loaded_look(number) != NULL)
        return true;
    if (!hidden(number) && look_slot(number)->waits == 0)
        look_slot(number)->waits = ++s_wheel_line;
    if (s_looks_loaded >= LOOKS_KEPT && g_gameLoopFrameCount - s_wheel_since < WHEEL_REST_FRAMES)
        return false;
    s_wheel_since = g_gameLoopFrameCount;
    advance_reading();
    if (s_reading.number == 0) {
        const int next = first_in_line();
        if (next != 0)
            begin_look(next);
    }
    return loaded_look(number) != NULL;
}

/* Makes a seat ready to wear a look, with a fresh pose. first is the key that its models count from. */
static void dress(Seat *seat, int number, const Look *look, uint32_t first) {
    if (seat->pose != NULL && seat->number == number) {
        FighterPose_Reset(seat->pose);
        return;
    }
    drop_seat(seat);
    seat->number = number;
    seat->body = calloc(look->fighter.joint_count, sizeof *seat->body);
    if (seat->body == NULL || FighterPose_Create(look->rig, &seat->pose) != MOTECH_OK)
        G_Fatal("Fighter: no memory for the pose of character %d", number);
    Geometry_ModelBlockWrite(seat->block, first + (uint32_t)number);
    seat->node = (CacheResourceNode){.data = seat->block, .references = 1, .flags = NODE_IN_USE};
}

static Seat *seat_of(const SharedPlayer *player) {
    if (player->playerIndex < 0 || player->playerIndex >= SEATS)
        G_Fatal("Fighter: player %d has no seat", player->playerIndex);
    return &s_seats[player->playerIndex];
}

/* Dresses the seat of a player that stands where it starts. */
static void wear(SharedPlayer *player, Seat *seat, int number, const Look *look) {
    dress(seat, number, look, GEOMETRY_PACK_KEY);
    seat->player = player;
    seat->frame = g_gameFrameCounter;
    seat->health = player->health;
}

/* Makes a player whose look does not load the base character it plays as, by name too, so its body, its voice and its name are of one
 * fighter. The character is hidden by then. */
static void undress(SharedPlayer *player, Seat *seat) {
    drop_seat(seat);
    Fighter_Seat(player->record, FIGHTER_BODY_CHARACTER);
    Random_NameSeat(player->record);
}

void Fighter_Placed(SharedPlayer *player) {
    Seat *seat = seat_of(player);
    Fighter_FallenLeave(player);
    if (player->record->look == 0) {
        drop_seat(seat);
        return;
    }
    const int number = Fighter_Number(player->record);
    const Look *look = look_of(number);
    if (look == NULL)
        undress(player, seat);
    else
        wear(player, seat, number, look);
}

/* The seat of a player that wears a look, dressed now when it was not placed with it or a reload took the look. NULL when the
 * look does not load again. */
static Seat *worn_by(SharedPlayer *player, const Look **look) {
    Seat *seat = seat_of(player);
    const int number = Fighter_Number(player->record);
    *look = look_of(number);
    if (*look == NULL) {
        undress(player, seat);
        return NULL;
    }
    if (seat->pose == NULL || seat->player != player || seat->number != number)
        wear(player, seat, number, *look);
    return seat;
}

/* Column major: move to a place, turn by yaw plus half a turn about y, scale. A model at rest faces +z. */
static void place_matrix(float out[16], CVector3 at, float yaw, float scale) {
    const float c = cosf(yaw + HALF_TURN) * scale;
    const float s = sinf(yaw + HALF_TURN) * scale;
    const float m[16] = {c, 0, -s, 0, 0, scale, 0, 0, s, 0, c, 0, at.x, at.y, at.z, 1};
    memcpy(out, m, sizeof m);
}

static CVector3 apply(const float m[16], MoTechVec3 p) {
    return (CVector3){m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12], m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
                      m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]};
}

static void write_records(Record *records, const FighterRig *rig, uint32_t count, const MoTechPose *joints,
                          const float world[16]) {
    static float skin[MOTECH_SKELETON_MAX_JOINTS][16];
    FighterRig_Skin(rig, joints, skin);
    for (uint32_t j = 0; j < count; ++j) {
        float out[16];
        for (int column = 0; column < 4; ++column) {
            for (int row = 0; row < 4; ++row) {
                out[column * 4 + row] = 0.0f;
                for (int k = 0; k < 4; ++k)
                    out[column * 4 + row] += world[k * 4 + row] * skin[j][column * 4 + k];
            }
        }
        GraphU64_PackFixedMatrix(out, records[j]);
    }
}

static void write_body(Record *records, const Look *look, const MoTechPose *joints, const float world[16]) {
    write_records(records, look->rig, look->fighter.joint_count, joints, world);
}

void Fighter_LookRecords(const FighterDeath *look, const MoTechPose *joints, uint32_t (*records)[16]) {
    float world[16];
    place_matrix(world, (CVector3){0, 0, 0}, -HALF_TURN, FIGHTER_UNITS_PER_METRE); /* no turn, the places are world places */
    write_records(records, look->rig, look->source->joint_count, joints, world);
}

static CVector3 tag_place(const Look *look, const MoTechPose *joints, const float world[16], Pack_TagId tag) {
    MoTechPose at;
    FighterRig_Tag(look->rig, joints, tag, &at);
    return apply(world, at.position);
}

static void base_bone(float out[16], const LevelActor *actor, int bone) {
    Graphu64_UnpackFixedMatrix(out, (uint8_t *)actor->animationMatrices + (size_t)bone * sizeof(Record));
}

/* One matrix for every record of a part. */
static void write_part(Record out[PART_BONES], float matrix[16]) {
    GraphU64_PackFixedMatrix(matrix, out[0]);
    for (int i = 1; i < PART_BONES; ++i)
        memcpy(out[i], out[0], sizeof(Record));
}

/* The matrix of the gun in the hand of a look. The weapon tag holds the grip, its +z is the way of the barrel and its +y is up. A fist
 * holds a blade across the hand and not along it, so a weapon that swings leans up from +z toward +y.
 * The base bone gives the size alone, for its turn belongs to the arms of the base body, which nobody sees. As on the
 * cartridge, the matrix turns all three axes of the model over. */
static void gun_matrix(float out[16], const LevelActor *actor, const Look *look, const MoTechPose *joints,
                       const float world[16], float fist) {
    const float half = fist * SWING_LEAN * 0.5f;
    MoTechPose tag;
    FighterRig_Tag(look->rig, joints, PACK_TAG_WEAPON, &tag);
    tag.rotation = motech_quat_mul(tag.rotation, motech_quat(-sinf(half), 0.0f, 0.0f, cosf(half)));
    base_bone(out, actor, BASE_GUN_BONE);
    const float size = sqrtf(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]) / (f32)FIGHTER_UNITS_PER_METRE;
    const CVector3 at = apply(world, tag.position);
    for (size_t axis = 0; axis < 3; ++axis) {
        float along[3] = {0.0f, 0.0f, 0.0f};
        along[axis] = -size;
        const MoTechVec3 way = {along[0], along[1], along[2]};
        const CVector3 end = apply(world, motech_vec3_add(tag.position, motech_quat_rotate(tag.rotation, way)));
        out[axis * 4] = end.x - at.x;
        out[axis * 4 + 1] = end.y - at.y;
        out[axis * 4 + 2] = end.z - at.z;
    }
    const float hand[3] = {at.x, at.y, at.z};
    for (int row = 0; row < 3; ++row)
        out[12 + row] = hand[row] - (out[row] * GUN_GRIP.x + out[4 + row] * GUN_GRIP.y + out[8 + row] * GUN_GRIP.z);
}

static float seconds_since(uint32_t frame) {
    const float seconds = (float)(g_gameFrameCounter - frame) * (float)g_tickSeconds; /* a tick builds one frame */
    return seconds < LONGEST_STEP ? seconds : LONGEST_STEP;
}

static bool match_paused(void) {
    return g_world.frozen != 0 || g_gameSession.simFrozen != 0;
}

/* Joint places of the model, moved to where the player stands, in metres. */
static void to_world(const MoTechPose *model, uint32_t count, CVector3 feet, float yaw, MoTechPose *out) {
    const MoTechQuat turn = motech_quat(0.0f, sinf((yaw + HALF_TURN) * 0.5f), 0.0f, cosf((yaw + HALF_TURN) * 0.5f));
    const MoTechVec3 at = motech_vec3(feet.x / (f32)FIGHTER_UNITS_PER_METRE, feet.y / (f32)FIGHTER_UNITS_PER_METRE,
                                      feet.z / (f32)FIGHTER_UNITS_PER_METRE);
    for (uint32_t j = 0; j < count; ++j) {
        out[j].position = motech_vec3_add(at, motech_quat_rotate(turn, model[j].position));
        out[j].rotation = motech_quat_mul(turn, model[j].rotation);
    }
}

bool Fighter_DeathOf(SharedPlayer *player, CVector3 before, FighterDeath *out) {
    static MoTechPose previous[MOTECH_SKELETON_MAX_JOINTS], current[MOTECH_SKELETON_MAX_JOINTS];
    const Look *look;
    Seat *seat = worn_by(player, &look);
    if (seat == NULL)
        return false;
    const uint32_t count = look->fighter.joint_count;
    to_world(FighterPose_Before(seat->pose), count, before, player->actor.yaw, previous);
    to_world(FighterPose_Joints(seat->pose), count, player->actor.position0, player->actor.yaw, current);
    *out = (FighterDeath){&look->fighter, look->rig, seat->number, previous, current};
    return true;
}

bool Fighter_ComesApart(const SharedPlayer *player) {
    if (player->record->look == 0)
        return true;
    const Look *look = look_of(Fighter_Number(player->record));
    return look == NULL || look->fighter.gibs != NULL; /* one that does not load leaves the base body */
}

bool Fighter_LookSheet(const SharedPlayer *player, const GibSheet **sheet) {
    if (player->record->look == 0)
        return false;
    const Look *look = look_of(Fighter_Number(player->record));
    if (look == NULL)
        return false; /* it shows the base body */
    *sheet = look->fighter.gibs;
    return true;
}

/* The speed of a player over the ground in metres a second, forward in along and to the right in side. A side speed above 0 goes
 * to -x at yaw 0, which is the right of a body that looks to -z in the mirrored space of the game. The game counts both speeds
 * alone and holds the way they make together below the limit of the greater one (Player_UpdateGroundThrustAndBoost). */
static void ground_speed(const SharedPlayer *player, float *along, float *side) {
    const struct Tuning *limits = player->crouch > g_playerWalkingCrouchReleaseThreshold ? &g_playerGroundMovementParameters
                                                                                         : &g_playerJumpMovementParameters;
    const float ahead = fabsf(player->movementSpeed), across = fabsf(player->sideSpeed);
    const float most = ahead < across ? limits->strafeLimitOrBoostDecay : limits->speedLimit;
    const float both = hypotf(ahead, across);
    const float kept = both > most ? most / both : 1.0f;
    const float metres = kept * player->movementRate * (float)GAME_TIME_UNITS_PER_SECOND / (float)FIGHTER_UNITS_PER_METRE;
    *along = player->movementSpeed * metres;
    *side = player->sideSpeed * metres;
}

/* The speed of a player on a wall in metres a second, up in along and to the right in side (move_on_wall in
 * PLAYER_UPDATESWIMMINGSTATE.c). The pace of the walk counts for the side alone. */
static void wall_speed(const SharedPlayer *player, float *along, float *side) {
    static constexpr float METRES = (float)GAME_TIME_UNITS_PER_SECOND / (float)FIGHTER_UNITS_PER_METRE;
    *along = player->movementSpeed * k_playerSwimmingVerticalMotionScale * METRES;
    *side = player->sideSpeed * player->movementRate * METRES;
}

static bool fire_animation(s32 id) {
    if (id >= 24150 && id <= 24158)
        return true;
    switch (id) {
    case 4000:
    case 4100:
    case 4400:
    case 4405:
    case 4420:
        return true;
    default:
        return false;
    }
}

void Fighter_Fired(SharedPlayer *player, int mode) {
    if (player->record->look == 0)
        return;
    const WeaponRecord *weapon = Weapon_Info(player, player->selectedWeapon);
    if (weapon == NULL || mode < 1 || mode > (int)(sizeof weapon->attacks / sizeof weapon->attacks[0]))
        G_Fatal("Fighter: weapon %d of player %d has no mode %d", player->selectedWeapon, player->playerIndex, mode);
    Seat *seat = seat_of(player);
    seat->attack = weapon->attacks[mode - 1];
    seat->shots++;
}

static void step_pose(Seat *seat, float seconds) {
    const SharedPlayer *player = seat->player;
    if (player->health < seat->health)
        seat->hurts++;
    const bool climbs = Fighter_Climbs(player);
    float along, side;
    if (climbs) {
        wall_speed(player, &along, &side);
    } else {
        ground_speed(player, &along, &side);
    }
    const FighterInput input = {.along = along, .side = side, .pitch = player->pitch, .grounded = player->onGround != 0,
                                .climbing = climbs, .swimming = Fighter_Swims(player),
                                .dead = player->health == 0, .shots = seat->shots, .hurts = seat->hurts,
                                .attack = (Pack_Attack)seat->attack.move, .attack_seconds = seat->attack.seconds};
    if (FighterPose_Step(seat->pose, &input, seconds) != MOTECH_OK)
        G_Fatal("Fighter: the pose of character %d did not step", seat->number);
}

/* The joints and the world matrix that show the seat now. */
static const MoTechPose *shown(const Seat *seat, float world[16]) {
    const LevelActor *actor = &seat->player->actor;
    place_matrix(world, actor->position0, actor->yaw, FIGHTER_UNITS_PER_METRE);
    return FighterPose_Joints(seat->pose);
}

bool Fighter_BodyOf(SharedPlayer *player, FighterBody *out) {
    if (player->record->look == 0 || player->actor.type == g_fragTagModelId)
        return false;
    const Look *look;
    Seat *seat = worn_by(player, &look);
    if (seat == NULL)
        return false;
    const bool fresh = seat->frame != g_gameFrameCounter;
    /* The body keeps the pace of its player, as the body of a base character does. */
    step_pose(seat, fresh && !match_paused() ? seconds_since(seat->frame) * Player_TimeScale(player) : 0.0f);
    seat->health = player->health;
    seat->frame = g_gameFrameCounter;
    float world[16];
    const MoTechPose *joints = shown(seat, world);
    write_body(seat->body, look, joints, world);
    float part[16];
    gun_matrix(part, &player->actor, look, joints, world, FighterPose_Fist(seat->pose));
    write_part(seat->gun, part);
    const CVector3 flag = tag_place(look, joints, world, PACK_TAG_FLAG);
    base_bone(part, &player->actor, BASE_FLAG_BONE); /* the flag keeps the turn and the size of its bone */
    part[12] = flag.x;
    part[13] = flag.y;
    part[14] = flag.z;
    write_part(seat->flag, part);
    *out = (FighterBody){(void **)&seat->node, seat->body, seat->gun, seat->flag};
    return true;
}

CVector3 Fighter_GunPlace(const LevelActor *actor, int bone, CVector3 place) {
    if (bone != BASE_GUN_BONE)
        return place;
    for (int i = 0; i < SEATS; ++i) {
        Seat *seat = &s_seats[i];
        if (seat->pose == NULL || &seat->player->actor != actor)
            continue;
        if (seat->player->record->look == 0 || actor->type == g_fragTagModelId)
            continue;
        const Look *look = s_looks[seat->number - PACK_CHARACTER_FIRST];
        float world[16], base[16], gun[16];
        const MoTechPose *joints = shown(seat, world);
        gun_matrix(gun, actor, look, joints, world, FighterPose_Fist(seat->pose));
        base_bone(base, actor, BASE_GUN_BONE);
        /* The three axes of a bone are square to each other and of one length, so a product with each gives the way back. */
        const float off[3] = {place.x - base[12], place.y - base[13], place.z - base[14]};
        float out[3] = {gun[12], gun[13], gun[14]};
        for (size_t axis = 0; axis < 3; ++axis) {
            const float *from = &base[axis * 4];
            const float along = (off[0] * from[0] + off[1] * from[1] + off[2] * from[2]) /
                                (from[0] * from[0] + from[1] * from[1] + from[2] * from[2]);
            for (size_t row = 0; row < 3; ++row)
                out[row] += gun[axis * 4 + row] * along;
        }
        return (CVector3){out[0], out[1], out[2]};
    }
    return place;
}

bool Fighter_Shoots(const SharedPlayer *player) {
    return (uint8_t)player->weapon.behavior.state == GUN_FIRING || fire_animation(player->animationId);
}

/* What came of a cue: the player shows no look, the look has no such sound, or it plays. */
typedef enum Heard { HEARD_NO_LOOK, HEARD_NOTHING, HEARD_CUE } Heard;

static Heard play_cue(SharedPlayer *player, const char *cue) {
    if (player->record->look == 0 || player->actor.type == g_fragTagModelId)
        return HEARD_NO_LOOK;
    const Look *look;
    Seat *seat = worn_by(player, &look);
    if (seat == NULL)
        return HEARD_NO_LOOK;
    const Pack_Character *character = Pack_CastByNumber(seat->number);
    const uint32_t sound = S_PackCue(character->pack, S_OWNER_CHARACTER, character->id, cue);
    if (sound == 0)
        return HEARD_NOTHING;
    float world[16];
    const MoTechPose *joints = shown(seat, world);
    G_SoundShot(sound, tag_place(look, joints, world, PACK_TAG_CHEST), -1, player);
    return HEARD_CUE;
}

bool Fighter_PlayCue(SharedPlayer *player, const char *cue) {
    return play_cue(player, cue) != HEARD_NO_LOOK;
}

bool Fighter_PlayContact(SharedPlayer *player, const char *cue) {
    return play_cue(player, cue) == HEARD_CUE;
}

/* Stands a fighter where it fills the panel of its bay, before the lens the camera has now. The cartridge has models of their own
 * for its portraits, and the scales and places of its roster table fit those alone. */
static void stand_portrait(float world[16], const GameplayCamera *view, int seat, float yaw, const Pack_Preview *preview) {
    const MoTechVec3 head = s_heads[seat];
    const PreviewFigure figure = {.head = head.y, .crown = s_crowns[seat], .zoom = preview->zoom, .right = preview->right,
                                  .up = preview->up};
    PreviewStand stand;
    const int status = PreviewBay_Stand(&g_selectPreviewBay, &figure, &stand);
    if (status != MOTECH_OK)
        G_Fatal("Fighter_DrawPortrait: bay %d has no place for its character: %s", seat, motech_status_name(status));
    const float picture = 2.0f * PORTRAIT_DEPTH * tanf(view->fovY * HALF_TURN / 360.0f); /* its height at that depth */
    /* The camera shows x mirrored. */
    CVector3 local = {(0.5f - stand.x / PREVIEW_PICTURE) * picture * view->aspect, (0.5f - stand.y) * picture, -PORTRAIT_DEPTH};
    CVector3 at;
    Graphu64_TransformPoint(Com_Opaque(view->viewOrient), &local, &at);
    place_matrix(world, (CVector3){0, 0, 0}, yaw, picture * stand.metre);
    const CVector3 off = apply(world, head);
    world[12] = at.x - off.x;
    world[13] = at.y - off.y;
    world[14] = at.z - off.z;
}

void Fighter_LeavePortrait(int seat) {
    if (seat < 0 || seat >= BAYS)
        G_Fatal("Fighter_LeavePortrait: there is no bay %d", seat);
    drop_seat(&s_bays[seat]);
}

void Fighter_DrawPortrait(int number, int seat, float turn) {
    if (seat < 0 || seat >= BAYS)
        G_Fatal("Fighter_DrawPortrait: there is no bay %d", seat);
    Seat *bay = &s_bays[seat];
    const Look *look = look_of(number);
    if (look == NULL)
        G_Fatal("Fighter_DrawPortrait: character %d is not ready", number);
    const bool fresh = bay->pose == NULL || bay->number != number;
    if (fresh) {
        dress(bay, number, look, look->previewed ? PREVIEW_KEY : GEOMETRY_PACK_KEY);
        bay->frame = g_gameFrameCounter;
    }
    const FighterInput input = {.grounded = true, .portrait = true};
    if (FighterPose_Step(bay->pose, &input, seconds_since(bay->frame)) != MOTECH_OK)
        G_Fatal("Fighter_DrawPortrait: the pose of character %d did not step", number);
    bay->frame = g_gameFrameCounter;
    if (fresh) { /* measured once, so the camera stands still while the fighter breathes */
        MoTechPose head;
        FighterRig_Tag(look->rig, FighterPose_Joints(bay->pose), PACK_TAG_HEAD, &head);
        s_heads[seat] = motech_vec3(head.position.x, fmaxf(head.position.y, LEAST_HEAD), head.position.z);
        s_crowns[seat] = fmaxf(look->top - s_heads[seat].y, 0.0f);
    }

    /* It turns as the base body it plays as turns in this bay, and by what its pack adds, seen by the camera of the menu. */
    const CharacterRosterRow *row = &g_frontendKeyEntries[Fighter_RosterRow(FIGHTER_BODY_CHARACTER)];
    const GameplayCamera *view = &g_gameSession.players->rendering;
    static const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    float projection[16], world[16];
    if (motech_viewport_embed_project(&g_selectPreviewBay.fit, view->viewProjection, projection) != MOTECH_OK)
        G_Fatal("Fighter_DrawPortrait: the fit of bay %d is refused", seat);
    if (R_ViewSet((int)g_selectPreviewState.owner - 1, projection, identity) != MOTECH_OK)
        G_Fatal("Fighter_DrawPortrait: the renderer refused the view of bay %d", seat);
    const Pack_Preview *preview = &Pack_CastByNumber(number)->preview;
    stand_portrait(world, view, seat, (row->rotationY[seat % CORNERS] - preview->yaw + turn) * (HALF_TURN / 180.0f), preview);
    write_body(bay->body, look, FighterPose_Joints(bay->pose), world);
    const int fog = g_geometryFogEffectEnabled;
    g_geometryFogEffectEnabled = 0;
    Combine_ConfigurePrimitiveRenderFlags(0x33335);
    Geometry_InitializeModelRenderState();
    Geometry_PreviewOwner(bay);
    Geometry_DrawModelResource((void **)&bay->node, bay->body, 1, Preview_BayLight(), NULL, 0);
    Geometry_PreviewOwner(NULL);
    g_geometryFogEffectEnabled = fog;
}

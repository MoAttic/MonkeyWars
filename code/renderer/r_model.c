/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Native model, ribbon and sky submission over R_FramePass, with R_Interp owner poses.
 *
 * R_ModelRegister copies a Pack_Model into one compact mesh per part and registers the material images. The dynamic lights
 * read the authored normals of a part its draw lights. A part the game lights itself or no light shades has the flat
 * normal of each face instead, so light stops at a sharp corner. That normal follows the winding of the face as it is
 * placed, so a placement that mirrors the model turns it round. A draw shades the lit vertices with the colours the
 * caller computed (vertex_light) or with the ambient and directional term of its R_LightState.
 * A material keeps the image of every texture variation, and each draw names the one it shows. A draw that steps through them
 * may fade each one into the next (R_ModelTextureInterpSet, R_MaterialDef interp).
 * Every draw submits one R_Pass of the open frame with its vertices already placed in the world, so the draws of one view
 * share one camera matrix and the command list joins them. A draw whose owner is not zero draws the newest pose the game
 * published for that owner (R_InterpGlobalRecord), so the built frame is the same at any display rate and for any number
 * of viewports. When that pose moved since the tick before, the draw is kept (Motion) and R_ModelsPose places its vertices
 * again for each picture between two built frames. A still level prop is not drawn here: r_world.c holds it on MoTech World, and
 * the R_ModelStatic calls build its mesh once and draw its ranges. The frame's lights and the shadow tiles of its bodies travel with
 * every lit pass. All storage a pass points at lives until the next R_FrameBegin.
 */
#include "renderer/r_model.h"

#include "qcommon/com_curves.h"
#include "renderer/r_interp.h"
#include "renderer/r_lights.h"
#include "renderer/r_lip.h"
#include "renderer/r_outline.h"
#include "renderer/r_plugin.h"
#include "renderer/r_level_light.h"
#include "renderer/r_normals.h"
#include "renderer/r_rig.h"
#include "renderer/r_weld.h"
#include "sys/sys_engine.h"

#include "motech/hold.h"

#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** Largest number of vertices a single model, ribbon or sky draw may hold, so every index fits in 32 bits. */
#define R_MODEL_LIMIT UINT32_MAX

/** One part of a registered model: a compact mesh with its own vertices, indices and normals. */
typedef struct ModelPart {
    R_Vertex *vertices;
    float (*normals)[3];       /* what the dynamic lights read, unit length */
    float (*mirrored)[3];      /* the flat face normals under a mirrored placement, nullptr for authored normals */
    float (*shade_normals)[3]; /* what the light state of a draw reads, zero takes the ambient term only */
    uint8_t *lit; /* per vertex, 0 for a vertex whose colour is stored, which only the dynamic lights reach */
    uint32_t *slots; /* per vertex, its entry of R_ModelState vertex_light, PACK_LIT_NONE for a vertex with none */
    uint32_t *indices;
    uint16_t *bones; /* per-vertex bone index when a part spans multiple bones, else nullptr */
    uint16_t *used;  /* each bone that bones names, once, or nullptr beside it */
    uint32_t used_count;
    uint32_t vertex_count;
    uint32_t index_count;     /* of the faces of the pack */
    uint32_t lip_index_count; /* of the lips after them (r_lip.h), which a level piece leaves out */
    uint32_t first_index; /* of the part in the index list of its model */
    uint32_t material;
    uint32_t bone;
} ModelPart;

/** The registered image of every texture variation of one material. */
typedef struct Variations {
    R_TextureHandle *textures; /* nullptr for an untextured material */
    uint32_t *normals;         /* the normal map of each image as R_Material.normal_map names it, 0 for none */
    uint32_t count;
    uint32_t frame_ticks;
    uint32_t interp; /* PACK_INTERP_* */
    uint64_t epoch;  /* the registry epoch the textures were taken in */
} Variations;

/** One registered model. */
typedef struct Model {
    bool used;
    bool retired; /* released, kept until the next frame begins because the open frame may still point into it */
    ModelPart *parts;
    uint32_t part_count;
    R_Material *materials;
    Variations *variations; /* one entry for each material */
    R_DrawState *states;
    uint32_t material_count;
    uint32_t bone_count;
    uint32_t lit_count;
} Model;

/** The matrices one player view was set to. */
typedef struct View {
    int player;
    float projection[16];
    float modelview[16];
    float clip[16]; /* projection by modelview, with the depth range of the GPU */
    bool mirrored;  /* clip shows the world as in a mirror, as the camera of the game does */
    float step[3];  /* see R_ViewStepSet */
    float turn[2];
    /* The matrix that the walls of the level were last drawn with in this frame. The game sets the view of a player again for
     * the display, so the two above say at the end of a frame nothing about where the player stands. */
    float world[16];
    bool has_world;
    bool world_current; /* world is made of the two matrices above as they are */
    float weapon[2]; /* the light on the weapon, this frame and the last. 0 for none */
} View;

/** A pose an owner published, and the one before it. */
typedef struct Pose {
    float prev[16];
    float curr[16];
    bool moved; /* the two differ and the owner was not cut between them */
} Pose;

/** The matrices that place the vertices of a part. */
typedef struct Placement {
    const uint16_t *bones;       /* the matrix of each vertex, or nullptr when the first matrix places them all */
    const float (*matrices)[16];
    const float (*before)[16];   /* where the matrices stood a tick ago, or nullptr for a draw that stands still */
    uint32_t count;              /* matrices in each array */
    const uint8_t *mirrored;     /* for each matrix, 1 when it turns the face normals round */
} Placement;

/** A draw of the open frame whose pose moved since the tick before. Its arrays live in the arena of the frame. */
typedef struct Motion {
    struct Motion *next;
    struct Motion *beside; /* the next one of the same slot of motion_slots */
    const ModelPart *part;
    Placement at;
    R_ModelState state;
    bool painted;        /* the draw takes no light of the original */
    float (*now)[16];    /* the matrices of the picture */
    R_Vertex *vertices;  /* the vertices the pass of the draw points at */
    float (*normals)[3]; /* its normals, or nullptr */
    float phase;         /* where the vertices stand now */
    const R_BodyLight *light; /* the light around them under the lights of state, once a view asked for it, or nullptr */
    size_t light_body;        /* the body that light was read for */
    bool sound;               /* a recorded pass checked the vertices, the normals and the indices */
} Motion;

/** The storage a pass of the frame points at, besides the arena of the frame. */
typedef struct DrawSlot {
    R_Material material;
    R_Batch batch;
    R_DrawState state;
} DrawSlot;

/** One block of the frame arena. */
typedef struct Chunk {
    unsigned char *base;
    size_t size;
    size_t used;
} Chunk;

/** The angle between two faces up to which the dynamic lights see one smooth surface: cos 60 degrees. */
static constexpr float CREASE_COSINE = 0.5f;

/** A body of the frame: every draw that names it, as the box around their vertices. */
typedef struct ShadowBody {
    uint64_t key; /* R_ModelState.caster */
    int player;   /* the view that drew it first. Its draws in other views would only fill the same tile again. */
    bool casts;   /* a draw of it goes into the shadow tiles */
    bool elevated; /* level geometry that hangs or moves */
    float drop;    /* of a still platform of the level, how far the lowest floor lies under it, else 0 */
    float low[3], high[3];
    float share[R_LEVEL_LIGHTS]; /* of each light of the level, what no wall holds off it */
    bool weapon;                 /* the weapon in the hand of its player */
    bool pickup;                 /* an item, which takes its tiles after the other bodies */
    uint32_t own_light;          /* of a menu preview, the light row that shades it alone, counted from 1, else 0 */
    float level;                 /* what it takes of the light of the level */
    float air[6][4];             /* of a weapon, the even light on it in place of that of the probes */
} ShadowBody;

/** Light of a draw that waits for the whole box of its body. */
typedef struct LightNote {
    struct LightNote *next;
    R_BodyLight *light;
    size_t body;
    R_LightState room; /* the game's own light on the model, off for a draw of the level */
} LightNote;

static_assert(PACK_LIGHT_NAMED_MAX + PACK_LAMPS_MAX <= R_LEVEL_LIGHTS + 8, "eight lamps count on both sides");
enum { PREVIEW_LIGHTS_MAX = 8 }; /* previews of one frame that shade themselves: the bays of a menu and a few signs */
enum { FRAME_LIGHTS_MAX = R_LEVEL_LIGHTS + R_RIG_MAX_LIGHTS + R_MAX_DYNAMIC_LIGHTS + PREVIEW_LIGHTS_MAX };

/** The outline of a preview with a light behind it. */
typedef struct BodyOutline {
    struct BodyOutline *next;
    uint64_t caster;            /* whose body it is */
    float view[16];             /* the matrix it is seen through */
    uint32_t number;            /* counted from 1 */
    const R_OutlinePart *parts; /* what covers the background, the newest first */
} BodyOutline;

/** The level's lights and the dynamic lights of the frame, the shadow tiles of its bodies and the outlines of its previews. */
typedef struct FrameLights {
    R_LightSet set;
    MoTechLight lights[FRAME_LIGHTS_MAX];
    MoTechLightRow rows[FRAME_LIGHTS_MAX];
    MoTechShadowPlan plan;
    const R_LevelLight *level; /* of a level with a light profile under Dynamic, else null */
    LightNote *notes;
    bool relief;                /* surfaces with a normal map show it: Dynamic level lighting with bump maps on */
    bool casting;         /* bodies cast shadows in this frame */
    bool dynamic;         /* the level lighting is Dynamic, so pickups shade themselves too */
    bool weapon_lighting; /* off, the first person weapon takes no dynamic light and keeps its baked shade */
    uint64_t shooters[R_MAX_DYNAMIC_LIGHTS]; /* who fired each light after those of the level, or 0 */
    BodyOutline *outlines; /* of the previews with a light behind them, the newest first */
    bool ready;
} FrameLights;

/** What the shadows of each tier may cost, by R_SHADOW_*. Lengths are world units, 50 a metre. Every tile of a tier has one
 * side, or a shadow would jump in sharpness when the camera moves. In a level with a light profile the last tile of a body holds
 * the light that has no tile of its own, so Low gives it the shadow of its strongest lamp beside that, Medium two and High
 * three. Such a body has tiles for shots beside those of the level, so no flash takes the shadow of a lamp away. The nearest
 * platforms of the level take one tile each before the bodies, so a crowd never takes the shadow under a platform away. */
typedef struct ShadowTier {
    MoTechShadowBudget budget;
    uint32_t shots;
    uint32_t hangs;
} ShadowTier;
static const ShadowTier shadow_tiers[R_SHADOW_LEVELS] = {
    [R_SHADOW_LOW] = {.budget = {.atlas_side = 1024, .tile_side_max = 256, .tile_side_min = 256, .tile_count = 16,
                                 .tiles_per_caster = 2, .throw_length = 250.0f},
                      .hangs = 2},
    [R_SHADOW_MEDIUM] = {.budget = {.atlas_side = 2048, .tile_side_max = 256, .tile_side_min = 256, .tile_count = 36,
                                    .tiles_per_caster = 3, .throw_length = 300.0f},
                         .shots = 1,
                         .hangs = 4},
    [R_SHADOW_HIGH] = {.budget = {.atlas_side = 2048, .tile_side_max = 256, .tile_side_min = 256, .tile_count = 64,
                                  .tiles_per_caster = 4, .throw_length = 300.0f},
                       .shots = 2,
                       .hangs = 8}};

/** How far the shadow of level geometry that hangs or moves reaches: full over 8 metres, as it fades over its last quarter. */
static constexpr float ELEVATED_THROW = 540.0f;

/** The size of a lamp as a share of its reach, for a light that states no size of its own. A body nearer to a lamp than
 * its size casts no shadow, so it stays small: a fighter beside a blast has to cast one. */
static constexpr float LAMP_SIZE_SHARE = 0.05f;
/** The strength of a lamp times its reach squared, so it gives a quarter of its strength half way out. */
static constexpr float LAMP_STRENGTH_SHARE = 0.226f;
static constexpr float PI = 3.14159265358979f;

/** Everything one draw needs to become a pass. */
typedef struct DrawArgs {
    const R_Vertex *vertices; /* in the world, the space the lights are in */
    const float (*normals)[3];
    const uint32_t *indices;
    uint32_t vertex_count;
    uint32_t index_count;
    const R_Material *material;
    const R_DrawState *base;
    bool sky;              /* the view keeps its rotation and loses its translation, and nothing writes depth */
    const R_ModelState *state;
    bool inward; /* the normals are the turned round ones of a mirrored placement */
    bool mirrored; /* the placement mirrors the mesh, so its faces wind the other way */
    bool moves;  /* R_ModelsPose places the vertices again */
    uint32_t world_mesh;  /* the static mesh the range is in, or 0 for the arrays above */
    uint32_t first_index; /* of the range in the static mesh */
    MoTechLightBox box;   /* around that range */
    MoTechLightBox faces; /* around the flat normals of its triangles, on the side that they are lit on */
    bool body;   /* the mesh is a part of a body that moves, in every view */
    uint32_t caster; /* the body the mesh belongs to, counted from 1, or 0 when it casts nothing */
    uint32_t own_light; /* the light row that shades a preview, counted from 1, or 0 */
    bool baked;      /* the vertex colours hold places in the baked images */
    bool lit;        /* the static mesh has normals that the lights read */
    const R_BodyLight *body_light;
    R_Checked checked; /* what a pass of the same arrays was checked for */
} DrawArgs;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static Model *models;
static uint64_t models_made; /* registered so far, released ones too */
static size_t model_count, model_capacity;
static View *views;
static size_t view_count, view_capacity;
static int active_player = -1;
static ShadowBody *bodies;
static size_t body_count, body_capacity;
enum { SHARE_LINES = 5 }; /* lines from a lamp to a body, one above the other */
/** What the walls leave of each lamp for one body, kept while it stands still. */
typedef struct ShareNote {
    uint64_t key;    /* the caster, or 0 for an empty place */
    uint64_t lamps;  /* the lamps_serial it was worked out under */
    float box[5];    /* the middle of the body, its height and half its length across */
    float share[R_LEVEL_LIGHTS];
    uint32_t walls[R_LEVEL_LIGHTS][SHARE_LINES]; /* the wall that last held each line of each lamp off, counted from 1, or 0 */
} ShareNote;
enum { SHARE_NOTES = 256 };
static ShareNote share_notes[SHARE_NOTES]; /* by the key of the body */
/* The walls that held the lines to a piece without a body off last, by the place of the piece. Two pieces that share an entry only
 * search more. */
static uint32_t piece_walls[SHARE_NOTES][R_LEVEL_LIGHTS][SHARE_LINES];
/** What the shares of a lamp hang on besides the body. */
typedef struct LampPlace {
    MoTechVec3 position, direction;
    float range;
    uint32_t type, flags;
} LampPlace;
static LampPlace lamp_places[R_LEVEL_LIGHTS];
static size_t lamp_place_count, lamp_walls;
static uint64_t lamp_level;       /* serial of the level light of the kept shares */
static uint64_t lamps_serial = 1; /* another one each time a lamp or a wall of the level changed */
static uint64_t weapon_level; /* the serial of the level light that the weapon lights of the views belong to, or 0 */
static R_WeaponLight weapon_measured;
static bool frame_unseen;   /* no picture shows the open frame, so its draws are left out */
static bool frame_finished; /* the last frame was built, so the lights that move over some frames go on from it */
static R_ModelImageSource images;
/* The textures of the image paths the source has loaded, each counted by the models that show it. They have a lock of their
 * own, since a model loads on another thread than the one that frees one. */
static pthread_mutex_t image_lock = PTHREAD_MUTEX_INITIALIZER;
static MoTechHoldKeys *image_keys;
static uint64_t image_epoch; /* the registry epoch the textures of image_keys belong to */
static bool weapon_pass;
static bool held_draws; /* see R_ModelHeldSet */
static bool texture_interp; /* see R_ModelTextureInterpSet */
static uint64_t shooter_drawn; /* see R_ModelShooter */
static bool elevated_draws; /* see R_ModelElevated */
static Chunk *chunks;
static size_t chunk_count, chunk_capacity, chunk_current;
static FrameLights frame_lights;
static Motion *motions; /* the moving draws of the frame */
/* The same draws by part and owner, so each view after the first finds the vertices that are placed already. */
enum { MOTION_SLOTS = 1024 };
static Motion *motion_slots[MOTION_SLOTS];

/** Forgets the moving draws. Their arrays go with the arena of the frame. */
static void motions_drop(void) {
    motions = nullptr;
    memset(motion_slots, 0, sizeof motion_slots);
}

/** Gives what the shadows of the frame may cost. */
static const ShadowTier *shadow_tier(void) { return &shadow_tiers[frame_lights.set.shadow_quality]; }

/**
 * Reports a failure through the host log and returns its status.
 *
 * @param status MoTechStatus code to return.
 * @param message What was refused and why.
 * @return status, unchanged.
 */
static int fail(int status, const char *message) {
    const MoTechHost *host = Sys_Host();
    if (host && host->log)
        host->log(host, MOTECH_LOG_ERROR, message);
    else
        (void)fprintf(stderr, "renderer: %s\n", message);
    return status;
}

/**
 * Checks that every float of an array is finite.
 *
 * @param values First float.
 * @param count Number of floats.
 * @return True when all are finite.
 */
static bool all_finite(const float *values, size_t count) {
    for (size_t i = 0; i < count; ++i)
        if (!isfinite(values[i]))
            return false;
    return true;
}

/**
 * Checks that an array was given and that every float of it is finite.
 *
 * @param values First float, or NULL.
 * @param count Number of floats.
 * @return True when the array is there and all are finite.
 */
static bool finite_given(const float *values, size_t count) {
    return values && all_finite(values, count);
}

/**
 * Takes bytes from the frame arena, which lives until the next R_FrameBegin. The arena keeps its blocks between frames.
 *
 * @param bytes Size wanted.
 * @return Memory aligned to 16 bytes, or nullptr when memory ran out.
 */
static void *arena_alloc(size_t bytes) {
    if (bytes > SIZE_MAX - 15u)
        return nullptr;
    bytes = (bytes + 15u) & ~(size_t)15u;
    while (chunk_current < chunk_count) {
        Chunk *chunk = &chunks[chunk_current];
        if (chunk->size - chunk->used >= bytes) {
            void *memory = chunk->base + chunk->used;
            chunk->used += bytes;
            return memory;
        }
        ++chunk_current;
    }
    if (chunk_count == chunk_capacity) {
        const size_t next = chunk_capacity ? chunk_capacity * 2 : 8;
        Chunk *bigger = realloc(chunks, next * sizeof *bigger);
        if (!bigger)
            return nullptr;
        chunks = bigger;
        chunk_capacity = next;
    }
    const size_t floor = (size_t)1 << 16u;
    const size_t size = bytes > floor ? bytes : floor;
    unsigned char *base = malloc(size);
    if (!base)
        return nullptr;
    chunks[chunk_count] = (Chunk){base, size, bytes};
    chunk_current = chunk_count++;
    return base;
}

/**
 * Frees the storage of one part.
 *
 * @param part Part to empty.
 */
static void part_free(ModelPart *part) {
    free(part->vertices);
    free(part->normals);
    free(part->mirrored);
    free(part->shade_normals);
    free(part->lit);
    free(part->slots);
    free(part->indices);
    free(part->bones);
    free(part->used);
    *part = (ModelPart){0};
}

/** Gives one registration of an image texture back to the registry. */
static void image_give_back(void *user, uint32_t texture) {
    (void)user;
    R_ReleaseTexture(texture);
}

/** The keys of the registry as it is now, or nullptr without memory. The caller holds image_lock. */
static MoTechHoldKeys *image_keys_now(void) {
    const MoTechHoldHost host = {.release = image_give_back};
    if (!image_keys && motech_hold_keys_create(&host, &image_keys) != MOTECH_OK)
        return nullptr;
    const uint64_t epoch = R_RegistryEpoch();
    if (image_epoch != epoch) {
        motech_hold_keys_forfeit(image_keys);
        image_epoch = epoch;
    }
    return image_keys;
}

/** One more use of the texture of a key, or R_TEXTURE_NONE when it has none. */
static R_TextureHandle image_use(const char *key) {
    uint32_t texture = R_TEXTURE_NONE;
    pthread_mutex_lock(&image_lock);
    MoTechHoldKeys *keys = image_keys_now();
    const bool held = keys && motech_hold_keys_use(keys, key, &texture) == MOTECH_OK;
    pthread_mutex_unlock(&image_lock);
    return held ? texture : R_TEXTURE_NONE;
}

/** Takes over a registration under a key with one use. R_TEXTURE_NONE without memory, which gives it back. */
static R_TextureHandle image_add(const char *key, R_TextureHandle texture) {
    if (texture == R_TEXTURE_NONE)
        return texture;
    uint32_t held = R_TEXTURE_NONE;
    pthread_mutex_lock(&image_lock);
    MoTechHoldKeys *keys = image_keys_now();
    const bool added = keys && motech_hold_keys_add(keys, key, texture, &held) == MOTECH_OK;
    pthread_mutex_unlock(&image_lock);
    if (!keys)
        R_ReleaseTexture(texture);
    return added ? held : R_TEXTURE_NONE;
}

/** Ends one use of a texture taken in the registry epoch. A use of an earlier epoch is already gone. */
static void image_done(R_TextureHandle texture, uint64_t epoch) {
    pthread_mutex_lock(&image_lock);
    MoTechHoldKeys *keys = image_keys_now();
    if (keys && epoch == image_epoch)
        motech_hold_keys_done(keys, texture);
    pthread_mutex_unlock(&image_lock);
}

/** From now on no path names a texture, as the source of the images may be another one. */
static void images_forget(void) {
    pthread_mutex_lock(&image_lock);
    motech_hold_keys_forget(image_keys);
    pthread_mutex_unlock(&image_lock);
}

/** Gives back every image texture that is left and frees the keys. */
static void images_close(void) {
    pthread_mutex_lock(&image_lock);
    motech_hold_keys_destroy(image_keys_now());
    image_keys = nullptr;
    pthread_mutex_unlock(&image_lock);
}

/**
 * Gives back the textures and maps of one material and frees their names. The last model to show an image lets its texture
 * go, so this is called where no recorded pass holds the model.
 *
 * @param v Variations to empty.
 */
static void variations_free(Variations *v) {
    for (uint32_t i = 0; i < v->count; ++i) {
        image_done(v->textures[i], v->epoch);
        if (v->normals[i])
            image_done(v->normals[i] - 1u, v->epoch);
    }
    free(v->textures);
    free(v->normals);
    *v = (Variations){0};
}

/**
 * Frees the storage of one model.
 *
 * @param model Model to empty. The slot becomes free.
 */
static void model_free(Model *model) {
    for (uint32_t i = 0; i < model->part_count; ++i)
        part_free(&model->parts[i]);
    free(model->parts);
    for (uint32_t i = 0; model->variations && i < model->material_count; ++i)
        variations_free(&model->variations[i]);
    free(model->variations);
    free(model->materials);
    free(model->states);
    *model = (Model){0};
}

/**
 * Builds area weighted unit vertex normals of a triangle list. A vertex no triangle reaches faces +z.
 *
 * @param vertices Vertices of the mesh.
 * @param vertex_count Number of vertices.
 * @param indices Triangle list.
 * @param index_count Number of indices, a multiple of 3.
 * @param normals Receives vertex_count normals, which the caller zeroed.
 */
static void derive_normals(const R_Vertex *vertices, uint32_t vertex_count, const uint32_t *indices,
                           uint32_t index_count, float (*normals)[3]) {
    for (uint32_t t = 0; t + 2 < index_count; t += 3) {
        float n[3];
        R_FaceCross(vertices[indices[t]].position, vertices[indices[t + 1]].position, vertices[indices[t + 2]].position, n);
        for (uint32_t k = 0; k < 3; ++k)
            for (int axis = 0; axis < 3; ++axis)
                normals[indices[t + k]][axis] += n[axis];
    }
    R_NormalsFinish(normals, vertex_count);
}

/**
 * Checks the images of one pack material.
 *
 * @param material Pack material.
 * @return True when every image has a path that ends inside its buffer, several images have a time to show and the way from
 *         one to the next is known.
 */
static bool material_images_ok(const R_MaterialDef *material) {
    if (material->image_count && !material->images)
        return false;
    if (material->image_count > 1 && !material->frame_ticks)
        return false;
    if (material->interp > PACK_INTERP_STEP)
        return false;
    for (uint32_t i = 0; i < material->image_count; ++i)
        if (!material->images[i][0] || !memchr(material->images[i], '\0', sizeof material->images[i]))
            return false;
    return memchr(material->normal_image, '\0', sizeof material->normal_image) != nullptr;
}

/**
 * Checks one pack material against the enums the draw state takes.
 *
 * @param material Pack material.
 * @return True when every field is in range, every image has a path that ends inside its buffer and several images have a
 *         time to show.
 */
static bool material_ok(const R_MaterialDef *material) {
    if (!material_images_ok(material))
        return false;
    if (material->wrap_u > R_WRAP_MIRROR || material->wrap_v > R_WRAP_MIRROR || material->filter > R_FILTER_LINEAR)
        return false;
    if (material->alpha_mode > R_ALPHA_BLEND || material->blend_mode > R_BLEND_SCREEN ||
        material->cull_mode > R_CULL_BACK)
        return false;
    return isfinite(material->alpha_cutoff) && material->alpha_cutoff >= 0.0f && material->alpha_cutoff <= 1.0f;
}

/**
 * Registers a loaded image under its key with one use and releases its pixels.
 *
 * @param key What it is remembered as.
 * @param loaded_image Image the source loaded.
 * @param texture Receives the texture handle.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for an image with no pixels, or MOTECH_ERR_NOMEM.
 */
static int image_register(const char *key, Pack_Image *loaded_image, R_TextureHandle *texture) {
    const Pack_Image image = *loaded_image;
    int result = MOTECH_OK;
    if (!image.rgba || image.width == 0 || image.height == 0) {
        result = fail(MOTECH_ERR_INVALID, "a material image has no pixels");
    } else {
        *texture = image_add(key, R_RegisterTexture(image.width, image.height, image.rgba));
        if (*texture == R_TEXTURE_NONE)
            result = fail(MOTECH_ERR_NOMEM, "the texture registry refused a material image");
    }
    images.release(images.user, loaded_image);
    return result;
}

/**
 * Loads and registers one image of a pack material. A path loads once: the models of a level share their images, and a
 * second decode of one costs a read of the pack.
 *
 * @param path Pack path of the image.
 * @param texture Receives the texture handle.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT without a bound source, the failure of the load, or MOTECH_ERR_NOMEM.
 */
static int material_texture(const char *path, R_TextureHandle *texture) {
    *texture = image_use(path);
    if (*texture != R_TEXTURE_NONE)
        return MOTECH_OK;
    if (!images.load || !images.release)
        return fail(MOTECH_ERR_CONTRACT, "a model has a textured material and no image source is bound");
    Pack_Image image = {0};
    const int status = images.load(images.user, path, &image);
    if (status != MOTECH_OK)
        return fail(status < 0 ? status : MOTECH_ERR_IO, "a material image could not be loaded");
    return image_register(path, &image, texture);
}

/**
 * Finds the normal map of one image of a pack material: the one the material names, else the one beside the image.
 *
 * @param material Pack material that material_ok accepts.
 * @param path Pack path of the image.
 * @param map Receives the map as R_Material.normal_map names it, 0 for an image with none.
 * @return MOTECH_OK, the failure of the load, or MOTECH_ERR_NOMEM.
 */
static int material_normal(const R_MaterialDef *material, const char *path, uint32_t *map) {
    R_TextureHandle texture = R_TEXTURE_NONE;
    *map = 0;
    if (material->normal_image[0]) {
        const int named = material_texture(material->normal_image, &texture);
        if (named == MOTECH_OK)
            *map = texture + 1u;
        return named;
    }
    if (!images.normal)
        return MOTECH_OK;
    /* No pack path holds a colon, so the map never answers for an image. */
    char key[PACK_IMAGE_PATH_BYTES + 8];
    const int length = snprintf(key, sizeof key, "normal:%s", path);
    if (length < 0 || (size_t)length >= sizeof key)
        return fail(MOTECH_ERR_INVALID, "the path of a material image is too long");
    texture = image_use(key);
    if (texture == R_TEXTURE_NONE) {
        Pack_Image image = {0};
        const int status = images.normal(images.user, path, &image);
        if (status == MOTECH_ERR_NOT_FOUND)
            return MOTECH_OK;
        if (status != MOTECH_OK)
            return fail(status < 0 ? status : MOTECH_ERR_IO, "a normal map could not be loaded");
        const int kept = image_register(key, &image, &texture);
        if (kept != MOTECH_OK)
            return kept;
    }
    *map = texture + 1u;
    return MOTECH_OK;
}

/**
 * Loads and registers the image of every texture variation of a pack material, and their normal maps.
 *
 * @param material Pack material that material_ok accepts.
 * @param out Receives the variations, empty for an untextured material. The caller frees its textures, also on failure.
 * @return MOTECH_OK, MOTECH_ERR_NOMEM or the failure of material_texture.
 */
static int variations_load(const R_MaterialDef *material, Variations *out) {
    *out = (Variations){.frame_ticks = material->frame_ticks, .interp = material->interp, .epoch = R_RegistryEpoch()};
    if (!material->image_count)
        return MOTECH_OK;
    out->textures = malloc((size_t)material->image_count * sizeof *out->textures);
    out->normals = calloc(material->image_count, sizeof *out->normals);
    if (!out->textures || !out->normals)
        return MOTECH_ERR_NOMEM;
    while (out->count < material->image_count) {
        const char *path = material->images[out->count];
        const int status = material_texture(path, &out->textures[out->count]);
        if (status != MOTECH_OK)
            return status;
        /* The image is counted before its map is asked for, so a failed map gives the image back too. */
        const uint32_t at = out->count++;
        const int mapped = material_normal(material, path, &out->normals[at]);
        if (mapped != MOTECH_OK)
            return mapped;
    }
    return MOTECH_OK;
}

/**
 * Picks the image a draw shows of a material.
 *
 * @param v Variations of a textured material.
 * @param state Draw state that names the variation, and the clock R_VARIATION_CYCLE steps by.
 * @return The number of the image, below v->count.
 */
static uint32_t variation_pick(const Variations *v, const R_ModelState *state) {
    if (v->count == 1)
        return 0;
    return (state->variation >= 0 ? (uint32_t)state->variation : state->clock / v->frame_ticks) % v->count;
}

/**
 * Tells whether a draw fades each image of a material into the next. A draw that names its image and plays none shows that
 * one whole. The caller holds the lock.
 *
 * @param v Variations of a textured material.
 * @param state Draw state.
 * @return True to fade.
 */
static bool variation_fades(const Variations *v, const R_ModelState *state) {
    const bool still = state->variation >= 0 && state->play.rate <= 0.0f;
    if (v->count == 1 || still || v->interp == PACK_INTERP_STEP)
        return false;
    return v->interp == PACK_INTERP_BLEND || texture_interp;
}

/**
 * Gives the images a fading draw runs through: those of the caller, or those a cycle shows from the clock on.
 *
 * @param v Variations that variation_fades accepts.
 * @param state Draw state.
 * @return The numbers of the images, below v->count, and where the clock stands among them.
 */
static R_ImagePlay variation_play(const Variations *v, const R_ModelState *state) {
    R_ImagePlay play = state->play;
    if (state->variation < 0) {
        const uint32_t pick = variation_pick(v, state);
        play = (R_ImagePlay){.images = {pick, pick + 1u, pick + 2u},
                             .place = (float)(state->clock % v->frame_ticks) / (float)v->frame_ticks,
                             .rate = 1.0f / (float)v->frame_ticks};
    }
    for (int i = 0; i < 3; ++i)
        play.images[i] %= v->count;
    return play;
}

/**
 * Gives a material the images a draw runs through and where the clock stands among them, so each picture of the frame can
 * fade between them. The clock moves up to two images on before the next frame is built. A relief cannot fade into none, so
 * an image without a normal map takes the one before it, or the first that has one.
 *
 * @param v Variations that variation_fades accepts.
 * @param state Draw state.
 * @param mapped True for a draw that shows normal maps.
 * @param out Material of the draw, which receives the images and their normal maps.
 */
static void variation_fade(const Variations *v, const R_ModelState *state, bool mapped, R_Material *out) {
    R_ImagePlay play = variation_play(v, state);
    uint32_t normals[3];
    for (int i = 0; i < 3; ++i) {
        normals[i] = mapped ? v->normals[play.images[i]] : 0u;
        play.images[i] = v->textures[play.images[i]];
    }
    R_MaterialPlay(out, &play);
    const uint32_t later_map = normals[1] ? normals[1] : normals[2];
    out->normal_map = normals[0] ? normals[0] : later_map;
    out->later_normal[0] = normals[1] ? normals[1] : out->normal_map;
    out->later_normal[1] = normals[2] ? normals[2] : out->later_normal[0];
}

void R_ModelTextureInterpSet(bool on) {
    pthread_mutex_lock(&lock);
    texture_interp = on;
    pthread_mutex_unlock(&lock);
}

bool R_ModelTextureInterp(void) {
    pthread_mutex_lock(&lock);
    const bool on = texture_interp;
    pthread_mutex_unlock(&lock);
    return on;
}

/**
 * Checks that a pack model holds every array it needs.
 *
 * @param model Pack model.
 * @return True when no array is missing or empty.
 */
static bool pack_arrays_ok(const Pack_Model *model) {
    if (!model->vertices || !model->indices)
        return false;
    if (!model->parts || !model->materials)
        return false;
    if (model->vertex_count == 0 || model->index_count == 0)
        return false;
    return model->part_count != 0 && model->material_count != 0;
}

/**
 * Checks the light slot and the bone of every vertex of a pack model.
 *
 * @param model Pack model.
 * @return True when each one a vertex names is there.
 */
static bool pack_links_ok(const Pack_Model *model) {
    for (uint32_t i = 0; model->lit_slots && i < model->vertex_count; ++i)
        if (model->lit_slots[i] != PACK_LIT_NONE && model->lit_slots[i] >= model->lit_count)
            return false;
    if (model->vertex_bones && model->bone_count == 0)
        return false;
    for (uint32_t i = 0; model->vertex_bones && i < model->vertex_count; ++i)
        if (model->vertex_bones[i] >= model->bone_count)
            return false;
    return true;
}

/**
 * Checks one part of a pack model.
 *
 * @param model Pack model.
 * @param part Its part.
 * @return True when the part holds whole triangles and its indices, its material and its bone are there.
 */
static bool pack_part_ok(const Pack_Model *model, const Pack_ModelPart *part) {
    if (part->index_count == 0 || part->index_count % 3 != 0)
        return false;
    if (part->first_index > model->index_count || part->index_count > model->index_count - part->first_index)
        return false;
    if (part->material >= model->material_count)
        return false;
    return model->bone_count == 0 || part->bone < model->bone_count;
}

/**
 * Checks the shape of a pack model: every part, index and material reference must land inside its array.
 *
 * @param model Pack model.
 * @return True when the model can be registered.
 */
static bool pack_model_ok(const Pack_Model *model) {
    if (!pack_arrays_ok(model))
        return false;
    for (uint32_t i = 0; i < model->index_count; ++i)
        if (model->indices[i] >= model->vertex_count)
            return false;
    for (uint32_t i = 0; i < model->vertex_count; ++i) {
        const R_Vertex *v = &model->vertices[i];
        if (!all_finite(v->position, 3) || !all_finite(v->color, 4) || !all_finite(v->uv, 2))
            return false;
    }
    if (!pack_links_ok(model))
        return false;
    for (uint32_t i = 0; i < model->part_count; ++i)
        if (!pack_part_ok(model, &model->parts[i]))
            return false;
    for (uint32_t i = 0; i < model->material_count; ++i)
        if (!material_ok(&model->materials[i]))
            return false;
    return true;
}

/**
 * Computes the unit normal of one face from its winding. A face with no area faces up.
 *
 * @param model Pack model.
 * @param corner The three indices of the face.
 * @param normal Receives the normal.
 */
static void face_normal(const Pack_Model *model, const uint16_t corner[3], float normal[3]) {
    float n[3];
    R_FaceCross(model->vertices[corner[0]].position, model->vertices[corner[1]].position,
                model->vertices[corner[2]].position, n);
    const float len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    for (int axis = 0; axis < 3; ++axis)
        normal[axis] = isfinite(len) && len > 1e-12f ? n[axis] / len : (float)(axis == 1);
}

/** A vertex and where it stands, for finding the vertices a seam split apart. */
typedef struct Weld {
    float position[3];
    uint32_t vertex;
} Weld;

static int weld_order(const void *left, const void *right) {
    /* Bit for bit: a weld joins the positions that are the same to the bit. */
    return memcmp((const unsigned char *)((const Weld *)left)->position,
                  (const unsigned char *)((const Weld *)right)->position, sizeof(float[3]));
}

/**
 * Smooths the normals of the vertices that share a position, across UV seams and split faces, where their faces meet at
 * less than the crease angle. Harder edges stay hard.
 *
 * @param vertices Vertices of the mesh.
 * @param count Number of vertices.
 * @param normals Unit normals, one a vertex, rewritten in place.
 * @return False when there was no memory.
 */
static bool crease_smooth(const R_Vertex *vertices, uint32_t count, float (*normals)[3]) {
    Weld *welds = malloc((size_t)count * sizeof *welds);
    float (*before)[3] = malloc((size_t)count * sizeof *before);
    const bool ok = welds && before;
    if (ok) {
        memcpy(before, normals, (size_t)count * sizeof *before);
        for (uint32_t i = 0; i < count; ++i) {
            /* Adding zero turns -0 into +0, so both sides of an axis compare equal. */
            for (int axis = 0; axis < 3; ++axis)
                welds[i].position[axis] = vertices[i].position[axis] + 0.0f;
            welds[i].vertex = i;
        }
        qsort(welds, count, sizeof *welds, weld_order);
        for (uint32_t first = 0, end = 0; first < count; first = end) {
            for (end = first + 1; end < count && weld_order(&welds[first], &welds[end]) == 0; ++end) {
            }
            for (uint32_t i = first; i < end; ++i) {
                const float *own = before[welds[i].vertex];
                float sum[3] = {0};
                for (uint32_t j = first; j < end; ++j) {
                    const float *other = before[welds[j].vertex];
                    if (own[0] * other[0] + own[1] * other[1] + own[2] * other[2] > CREASE_COSINE)
                        for (int axis = 0; axis < 3; ++axis)
                            sum[axis] += other[axis];
                }
                const float length = sqrtf(sum[0] * sum[0] + sum[1] * sum[1] + sum[2] * sum[2]);
                if (length > 1e-6f)
                    for (int axis = 0; axis < 3; ++axis)
                        normals[welds[i].vertex][axis] = sum[axis] / length;
            }
        }
    }
    free(welds);
    free(before);
    return ok;
}

/** A part while it is copied out of its pack model. */
typedef struct PartBuild {
    const Pack_Model *model;
    const Pack_ModelPart *source;
    uint32_t *head; /* for each pack vertex, the last compact vertex split from it */
    uint32_t *from; /* the pack vertex of each compact vertex */
    uint32_t *next; /* the next compact vertex split from the same pack vertex */
    bool faceted;   /* its faces keep their own flat normals */
    uint32_t rims;  /* how many get a lip, which takes two vertices and two faces */
    ModelPart part;
} PartBuild;

/**
 * Finds the compact vertex of a face corner, or adds one.
 *
 * @param b Part being built.
 * @param v Pack vertex of the corner.
 * @param normal Normal of its face, zero for a part whose faces share their vertices.
 * @return Index of the compact vertex.
 */
static uint32_t corner_weld(PartBuild *b, uint32_t v, const float normal[3]) {
    uint32_t at = b->head[v];
    while (b->faceted && at != UINT32_MAX) {
        const float *n = b->part.normals[at];
        if (n[0] * normal[0] + n[1] * normal[1] + n[2] * normal[2] > 0.9999f)
            break;
        at = b->next[at];
    }
    if (at != UINT32_MAX)
        return at;
    at = b->part.vertex_count++;
    b->from[at] = v;
    b->next[at] = b->head[v];
    b->head[v] = at;
    memcpy(b->part.normals[at], normal, sizeof(float[3]));
    return at;
}

/**
 * Builds the index list of a part and finds which pack vertices it needs.
 *
 * @param b Part being built.
 * @return False when there was no memory.
 */
static bool part_index(PartBuild *b) {
    const Pack_ModelPart *source = b->source;
    const size_t corners = source->index_count;
    b->from = malloc(corners * sizeof *b->from);
    b->next = malloc(corners * sizeof *b->next);
    b->part.indices = malloc((corners + (size_t)b->rims * 6u) * sizeof *b->part.indices);
    b->part.normals = calloc(corners + (size_t)b->rims * 2u, sizeof *b->part.normals);
    const bool no_map = !b->from || !b->next;
    const bool no_mesh = !b->part.indices || !b->part.normals;
    if (no_map || no_mesh)
        return false;
    memset(b->head, 0xff, (size_t)b->model->vertex_count * sizeof *b->head);
    for (uint32_t i = 0; i < source->index_count; ++i) {
        const uint16_t *face = &b->model->indices[source->first_index + i - i % 3u];
        float normal[3] = {0};
        if (b->faceted)
            face_normal(b->model, face, normal);
        b->part.indices[i] = corner_weld(b, face[i % 3u], normal);
    }
    return true;
}

/**
 * Lists the bones the vertices of a part hang on, in the order the vertices name them.
 *
 * @param part Part with its bones. Lips hang on the bones of their rims, so they add none.
 * @return False when there was no memory.
 */
static bool part_bones_list(ModelPart *part) {
    uint32_t most = 0;
    for (uint32_t i = 0; i < part->vertex_count; ++i)
        most = part->bones[i] > most ? part->bones[i] : most;
    bool *listed = calloc((size_t)most + 1u, sizeof *listed);
    part->used = malloc(((size_t)most + 1u) * sizeof *part->used);
    const bool room = listed && part->used;
    for (uint32_t i = 0; room && i < part->vertex_count; ++i) {
        const uint16_t bone = part->bones[i];
        if (!listed[bone])
            part->used[part->used_count++] = bone;
        listed[bone] = true;
    }
    free(listed);
    return room;
}

/**
 * Copies the vertices of a part, their light slots and, when they do not all hang on the bone of the part, their bones.
 *
 * @param b Part being built.
 * @return False when there was no memory.
 */
static bool part_copy(PartBuild *b) {
    const Pack_Model *model = b->model;
    ModelPart *part = &b->part;
    const uint32_t used = part->vertex_count;
    const size_t room = (size_t)used + (size_t)b->rims * 2u;
    part->vertices = calloc(room, sizeof *part->vertices);
    part->shade_normals = calloc(room, sizeof *part->shade_normals);
    part->lit = malloc(room);
    part->slots = malloc(room * sizeof *part->slots);
    const bool no_points = !part->vertices || !part->shade_normals;
    const bool no_tables = !part->lit || !part->slots;
    if (no_points || no_tables)
        return false;
    bool multi_bone = false;
    for (uint32_t i = 0; i < used; ++i) {
        const uint32_t v = b->from[i];
        part->vertices[i] = model->vertices[v];
        part->slots[i] = model->lit_slots ? model->lit_slots[v] : PACK_LIT_NONE;
        const bool other_bone = model->vertex_bones && model->vertex_bones[v] != b->source->bone;
        multi_bone = multi_bone || other_bone;
    }
    if (!multi_bone)
        return true;
    part->bones = malloc(room * sizeof *part->bones);
    if (!part->bones)
        return false;
    for (uint32_t i = 0; i < used; ++i)
        part->bones[i] = model->vertex_bones[b->from[i]];
    return part_bones_list(part);
}

/**
 * Gives the vertices of a part the normals its shade reads: the authored ones, else those of its faces.
 *
 * A zero normal marks a stored colour only in a part the game lights or no light shades. In a part its draw lights it faces no
 * directional light, so the vertex takes the ambient term.
 *
 * @param b Part being built.
 */
static void part_shade(PartBuild *b) {
    ModelPart *part = &b->part;
    for (uint32_t i = 0; i < part->vertex_count; ++i) {
        part->lit[i] = 1;
        if (!b->model->normals) {
            memcpy(part->shade_normals[i], part->normals[i], sizeof part->shade_normals[i]);
            continue;
        }
        const float *a = b->model->normals[b->from[i]];
        /* In double, so a huge normal keeps its direction. One that is not finite counts as none. */
        const double len =
            all_finite(a, 3) ? sqrt((double)a[0] * (double)a[0] + (double)a[1] * (double)a[1] + (double)a[2] * (double)a[2]) : 0.0;
        if (!(len > 1e-6)) {
            part->lit[i] = !b->faceted || part->slots[i] != PACK_LIT_NONE;
            continue;
        }
        for (int axis = 0; axis < 3; ++axis)
            part->shade_normals[i][axis] = (float)((double)a[axis] / len);
        if (!b->faceted)
            memcpy(part->normals[i], part->shade_normals[i], sizeof part->normals[i]);
    }
}

/**
 * Turns the flat normals of a part round for a placement that mirrors it.
 *
 * @param b Part being built.
 * @return False when there was no memory.
 */
static bool part_mirror(PartBuild *b) {
    ModelPart *part = &b->part;
    part->mirrored = malloc(((size_t)part->vertex_count + (size_t)b->rims * 2u) * sizeof *part->mirrored);
    if (!part->mirrored)
        return false;
    for (uint32_t i = 0; i < part->vertex_count; ++i)
        for (int axis = 0; axis < 3; ++axis)
            part->mirrored[i][axis] = -part->normals[i][axis];
    return true;
}

/**
 * Adds the far corner of a lip: the rim vertex again, moved off the rim.
 *
 * @param part Part with room for it.
 * @param from The rim vertex.
 * @param push The way off the rim.
 * @return Index of the new vertex.
 */
static uint32_t lip_corner(ModelPart *part, uint32_t from, const float push[3]) {
    const uint32_t to = part->vertex_count++;
    part->vertices[to] = part->vertices[from];
    for (int axis = 0; axis < 3; ++axis)
        part->vertices[to].position[axis] += push[axis];
    memcpy(part->normals[to], part->normals[from], sizeof part->normals[to]);
    memcpy(part->shade_normals[to], part->shade_normals[from], sizeof part->shade_normals[to]);
    if (part->mirrored)
        memcpy(part->mirrored[to], part->mirrored[from], sizeof part->mirrored[to]);
    part->lit[to] = part->lit[from];
    part->slots[to] = part->slots[from];
    if (part->bones)
        part->bones[to] = part->bones[from];
    return to;
}

/**
 * Adds a lip of two faces to every rim of a part that meets a rim of another shell, wound as the face it goes on from.
 *
 * @param b Part being built, its own faces done and with room for its rims.
 * @param lips Rims of the model.
 */
static void part_lips(PartBuild *b, const R_Lips *lips) {
    const Pack_ModelPart *source = b->source;
    ModelPart *part = &b->part;
    uint32_t *indices = part->indices;
    for (uint32_t i = 0; i < source->index_count; ++i) {
        if (!lips->rim[source->first_index + i])
            continue;
        const uint32_t next = i - i % 3u + (i % 3u + 1u) % 3u;
        const uint16_t *pack = &b->model->indices[source->first_index];
        const uint32_t from = indices[i], to = indices[next];
        const uint32_t from_far = lip_corner(part, from, lips->push[pack[i]]);
        const uint32_t to_far = lip_corner(part, to, lips->push[pack[next]]);
        const uint32_t faces[6] = {to, from, from_far, to, from_far, to_far};
        memcpy(&indices[part->index_count + part->lip_index_count], faces, sizeof faces);
        part->lip_index_count += 6u;
    }
}

/**
 * Counts the rims of a part that get a lip. Where the eye sees through a surface, a lip would show through the next shell.
 *
 * @param model Pack model.
 * @param source Its part.
 * @param lips Rims of the model.
 * @return How many.
 */
static uint32_t part_rims(const Pack_Model *model, const Pack_ModelPart *source, const R_Lips *lips) {
    const R_MaterialDef *material = &model->materials[source->material];
    const bool opaque = material->blend_mode == R_BLEND_NONE && material->alpha_mode != PACK_ALPHA_BLEND;
    uint32_t rims = 0;
    for (uint32_t i = 0; lips->rim && opaque && i < source->index_count; ++i)
        rims += lips->rim[source->first_index + i];
    return rims;
}

/**
 * Copies one part of a pack model into a compact mesh with its own normals. The faces of a part the game lights itself,
 * or no light shades, keep their own flat normals: a vertex two such faces share is split unless the faces lie in one
 * plane. The faces of any other part share their vertices. The game's own shade reads those normals. The dynamic lights
 * read them smoothed up to the crease angle, unless the part was authored with smooth normals.
 *
 * @param model Pack model.
 * @param source Part to copy.
 * @param lips Rims of the model that meet a rim of another shell, empty for a model with none.
 * @param head Scratch of model->vertex_count entries.
 * @param out Receives the compact part.
 * @return True on success. On failure out holds nothing to free.
 */
static bool part_build(const Pack_Model *model, const Pack_ModelPart *source, const R_Lips *lips, uint32_t *head,
                       ModelPart *out) {
    PartBuild b = {.model = model, .source = source, .head = head, .rims = part_rims(model, source, lips),
                   .faceted = ((uint32_t)source->flags & ((uint32_t)PACK_PART_CPU_LIT | (uint32_t)PACK_PART_UNSHADED)) != 0,
                   .part = {.index_count = source->index_count, .first_index = source->first_index,
                            .material = source->material, .bone = source->bone}};
    bool ok = part_index(&b) && part_copy(&b);
    if (ok) {
        if (!b.faceted)
            derive_normals(b.part.vertices, b.part.vertex_count, b.part.indices, b.part.index_count, b.part.normals);
        part_shade(&b);
        const bool hard = b.faceted || !model->normals;
        ok = !hard || crease_smooth(b.part.vertices, b.part.vertex_count, b.part.normals);
    }
    if (ok && b.faceted)
        ok = part_mirror(&b);
    if (ok && b.rims != 0)
        part_lips(&b, lips);
    free(b.from);
    free(b.next);
    if (!ok) {
        part_free(&b.part);
        return false;
    }
    *out = b.part;
    return true;
}

/**
 * Loads the images of one pack material and builds the draw state of its surfaces.
 *
 * @param pack Pack material that material_ok accepts.
 * @param built Model being registered.
 * @param i Index of the material.
 * @return True, or false when an image is missing or memory ran out.
 */
static bool material_build(const R_MaterialDef *pack, Model *built, uint32_t i) {
    Variations *v = &built->variations[i];
    if (variations_load(pack, v) != MOTECH_OK)
        return false;
    /* The first image makes the draw state a textured one. Each draw then puts in the image of its own variation. */
    built->materials[i] = (R_Material){.texture_index = v->count ? v->textures[0] : R_TEXTURE_NONE,
                                       .wrap_u = pack->wrap_u,
                                       .wrap_v = pack->wrap_v,
                                       .filter = pack->filter,
                                       .alpha_mode = pack->alpha_mode,
                                       .alpha_cutoff = pack->alpha_cutoff};
    built->states[i] = R_DrawStateFromMaterial(&built->materials[i]);
    built->states[i].cull_mode = pack->cull_mode;
    if (pack->blend_mode != R_BLEND_NONE)
        built->states[i].blend_mode = pack->blend_mode;
    return true;
}

/**
 * Builds the materials and the parts of a model.
 *
 * @param model Pack model that pack_model_ok accepts.
 * @param built Receives them. model_free empties it, also on failure.
 * @return True, or false when an image is missing or memory ran out.
 */
static bool model_build(const Pack_Model *model, Model *built) {
    const uint32_t part_count = model->part_count;
    built->parts = calloc(part_count, sizeof *built->parts);
    built->materials = calloc(model->material_count, sizeof *built->materials);
    built->variations = calloc(model->material_count, sizeof *built->variations);
    built->states = calloc(model->material_count, sizeof *built->states);
    uint32_t *remap = malloc((size_t)model->vertex_count * sizeof *remap);
    const bool surfaces = built->materials && built->variations && built->states;
    R_Lips lips;
    const bool found = R_LipsFind(model, &lips) && remap;
    bool ok = built->parts && surfaces && found;
    for (uint32_t i = 0; ok && i < model->material_count; ++i)
        ok = material_build(&model->materials[i], built, i);
    for (uint32_t i = 0; ok && i < part_count; ++i) {
        ok = part_build(model, &model->parts[i], &lips, remap, &built->parts[i]);
        if (ok)
            built->part_count = i + 1u;
    }
    R_LipsFree(&lips);
    free(remap);
    return ok;
}

/**
 * Finds a free place for a model. The caller holds the lock.
 *
 * @return Its index, or SIZE_MAX when memory ran out.
 */
static size_t model_place(void) {
    for (size_t i = 0; i < model_count; ++i)
        if (!models[i].used)
            return i;
    if (model_count == model_capacity) {
        const size_t next = model_capacity ? model_capacity * 2 : 16;
        Model *bigger = next < R_MODEL_LIMIT ? realloc(models, next * sizeof *bigger) : nullptr;
        if (!bigger)
            return SIZE_MAX;
        models = bigger;
        model_capacity = next;
    }
    return model_count++;
}

/**
 * Registers a loaded Pack_Model for native 3D rendering.
 *
 * @param model Loaded pack model geometry and materials. Nothing of it is kept.
 * @return Non-zero R_ModelHandle, or R_MODEL_INVALID when the model is malformed, an image is missing or memory ran out.
 */
R_ModelHandle R_ModelRegister(const Pack_Model *model) {
    if (!model || !pack_model_ok(model)) {
        (void)fail(MOTECH_ERR_INVALID, "the pack model is missing data or refers outside its arrays");
        return R_MODEL_INVALID;
    }
    Model built = {.used = true, .material_count = model->material_count, .bone_count = model->bone_count,
                   .lit_count = model->lit_slots ? model->lit_count : 0u};
    if (!model_build(model, &built)) {
        model_free(&built);
        (void)fail(MOTECH_ERR_NOMEM, "the model could not be registered");
        return R_MODEL_INVALID;
    }
    pthread_mutex_lock(&lock);
    const size_t slot = model_place();
    if (slot != SIZE_MAX) {
        models[slot] = built;
        ++models_made;
    }
    pthread_mutex_unlock(&lock);
    if (slot == SIZE_MAX) {
        model_free(&built);
        (void)fail(MOTECH_ERR_NOMEM, "no room for another model");
        return R_MODEL_INVALID;
    }
    return (R_ModelHandle)(slot + 1u);
}

uint64_t R_ModelsMade(void) {
    pthread_mutex_lock(&lock);
    const uint64_t made = models_made;
    pthread_mutex_unlock(&lock);
    return made;
}

/**
 * Looks up a live model. The caller holds the lock.
 *
 * @param handle Handle from R_ModelRegister.
 * @return The model, or nullptr for an unknown, zero or released handle.
 */
static Model *model_at(R_ModelHandle handle) {
    if (handle == R_MODEL_INVALID || handle > model_count)
        return nullptr;
    Model *model = &models[handle - 1u];
    return model->used && !model->retired ? model : nullptr;
}

/**
 * Releases a registered render model handle. Its storage stays until the next R_FrameBegin, because passes of the open
 * frame may still point into it. An unknown or released handle does nothing.
 *
 * @param model Handle previously returned by R_ModelRegister.
 */
void R_ModelRelease(R_ModelHandle model) {
    pthread_mutex_lock(&lock);
    Model *found = model_at(model);
    if (found)
        found->retired = true;
    pthread_mutex_unlock(&lock);
}

void R_ModelElevated(bool on) {
    pthread_mutex_lock(&lock);
    elevated_draws = on;
    pthread_mutex_unlock(&lock);
}

void R_ModelFrameUnseen(void) {
    pthread_mutex_lock(&lock);
    frame_unseen = true;
    pthread_mutex_unlock(&lock);
    R_InterpGlobalTickUnseen();
}

/**
 * Starts a frame: the frame's draw storage and the lights of the last frame are dropped, and the models released since
 * are freed.
 */
void R_ModelFrameBegin(void) {
    pthread_mutex_lock(&lock);
    frame_unseen = false;
    for (size_t i = 0; i < chunk_count; ++i)
        chunks[i].used = 0;
    chunk_current = 0;
    motions_drop();
    frame_lights.ready = false;
    frame_lights.level = nullptr;
    R_LevelLightSweep();
    body_count = 0;
    for (size_t i = 0; i < view_count; ++i)
        views[i].has_world = views[i].world_current = false;
    for (size_t i = 0; frame_finished && i < view_count; ++i) {
        views[i].weapon[1] = views[i].weapon[0];
        views[i].weapon[0] = 0.0f;
    }
    frame_finished = false;
    for (size_t i = 0; i < model_count; ++i)
        if (models[i].used && models[i].retired)
            model_free(&models[i]);
    pthread_mutex_unlock(&lock);
}

/**
 * Releases every model, the stored views and the frame storage, and clears the image source, the alpha and the weapon flag.
 */
void R_ModelShutdown(void) {
    pthread_mutex_lock(&lock);
    for (size_t i = 0; i < model_count; ++i)
        if (models[i].used)
            model_free(&models[i]);
    free(models);
    models = nullptr;
    model_count = model_capacity = 0;
    free(views);
    views = nullptr;
    view_count = view_capacity = 0;
    active_player = -1;
    for (size_t i = 0; i < chunk_count; ++i)
        free(chunks[i].base);
    free(chunks);
    chunks = nullptr;
    chunk_count = chunk_capacity = chunk_current = 0;
    motions_drop();
    images = (R_ModelImageSource){0};
    images_close();
    weapon_pass = false;
    held_draws = false;
    shooter_drawn = 0;
    frame_lights.ready = false;
    frame_lights.level = nullptr;
    R_LevelLightForget();
    R_LevelLightSweep();
    free(bodies);
    bodies = nullptr;
    body_count = body_capacity = 0;
    pthread_mutex_unlock(&lock);
}

/**
 * Binds the source of material images.
 *
 * @param source Source to bind, or nullptr to unbind. The struct is copied.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID when a source lacks load or release.
 */
int R_ModelBindImages(const R_ModelImageSource *source) {
    const bool complete = source && source->load && source->release;
    if (source && !complete)
        return fail(MOTECH_ERR_INVALID, "an image source needs both load and release");
    pthread_mutex_lock(&lock);
    images = source ? *source : (R_ModelImageSource){0};
    images_forget();
    pthread_mutex_unlock(&lock);
    return MOTECH_OK;
}

void R_ModelImagesForget(void) {
    pthread_mutex_lock(&lock);
    images_forget();
    pthread_mutex_unlock(&lock);
}

void R_ModelShooter(uint64_t shooter) {
    pthread_mutex_lock(&lock);
    shooter_drawn = shooter;
    pthread_mutex_unlock(&lock);
}

/**
 * Marks the following draws as the first person weapon.
 *
 * @param weapon True to start the weapon pass, false to end it.
 */
void R_ModelWeaponSet(bool weapon) {
    pthread_mutex_lock(&lock);
    weapon_pass = weapon;
    pthread_mutex_unlock(&lock);
}

void R_ModelHeldSet(bool held) {
    pthread_mutex_lock(&lock);
    held_draws = held;
    pthread_mutex_unlock(&lock);
}

/**
 * Finds the stored view of a player. The caller holds the lock.
 *
 * @param player Player index.
 * @return The view, or nullptr when the player never set one.
 */
static View *view_of(int player) {
    for (size_t i = 0; i < view_count; ++i)
        if (views[i].player == player)
            return &views[i];
    return nullptr;
}

/**
 * Folds a view into the one matrix its draws are placed on the screen with.
 *
 * @param projection Column-major projection.
 * @param modelview Column-major modelview.
 * @param clip Receives the matrix.
 */
static void view_fold(const float projection[16], const float modelview[16], float clip[16]) {
    float fix[16], unfixed[16];
    R_MatrixMultiply(unfixed, projection, modelview);
    /* GL clip depth runs from -w to w. The GPU backend's runs from 0 to w. */
    R_MatrixIdentity(fix);
    fix[10] = 0.5f;
    fix[14] = 0.5f;
    R_MatrixMultiply(clip, fix, unfixed);
}

/**
 * Tells whether a view shows the world as in a mirror, so a face that winds counter clockwise from outside winds
 * clockwise on the screen. Depth that grows away from the eye gives a view that keeps the winding a negative determinant.
 *
 * @param m Matrix that view_fold wrote, column major.
 * @return True for a positive determinant.
 */
static bool view_mirrors(const float m[16]) {
    double low[6], high[6]; /* the 2 by 2 minors of the first two columns and of the last two */
    static const int pair[6][2] = {{0, 1}, {0, 2}, {0, 3}, {1, 2}, {1, 3}, {2, 3}};
    for (int i = 0; i < 6; ++i) {
        const int a = pair[i][0], b = pair[i][1];
        low[i] = (double)m[a] * (double)m[4 + b] - (double)m[b] * (double)m[4 + a];
        high[i] = (double)m[8 + a] * (double)m[12 + b] - (double)m[8 + b] * (double)m[12 + a];
    }
    return low[0] * high[5] - low[1] * high[4] + low[2] * high[3] + low[3] * high[2] - low[4] * high[1] +
               low[5] * high[0] > 0.0;
}

/**
 * Turns the culled side of a draw over when its faces reach the screen wound the other way.
 *
 * @param mode R_CullMode of the material, which names a side of the mesh as it was authored.
 * @param turned True when the winding on the screen is the reverse of the authored one.
 * @return R_CullMode for the winding on the screen.
 */
static uint32_t cull_on_screen(uint32_t mode, bool turned) {
    if (!turned || mode == R_CULL_NONE)
        return mode;
    return mode == R_CULL_BACK ? R_CULL_FRONT : R_CULL_BACK;
}

/**
 * Sets the projection and modelview of one player view, and makes that player the active view of the draws.
 *
 * @param player Zero-based player viewport index.
 * @param projection Column-major 4x4 projection matrix.
 * @param modelview Column-major 4x4 modelview matrix.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a negative player, a missing matrix or a value that is not finite.
 */
int R_ViewSet(int player, const float projection[16], const float modelview[16]) {
    const bool missing = player < 0 || !projection || !modelview;
    if (missing || !all_finite(projection, 16) || !all_finite(modelview, 16))
        return fail(MOTECH_ERR_INVALID, "a view needs a player index and two finite matrices");
    pthread_mutex_lock(&lock);
    View *view = view_of(player);
    if (!view) {
        if (view_count == view_capacity) {
            const size_t next = view_capacity ? view_capacity * 2 : 8;
            View *bigger = realloc(views, next * sizeof *bigger);
            if (!bigger) {
                pthread_mutex_unlock(&lock);
                return fail(MOTECH_ERR_NOMEM, "no memory for the view");
            }
            views = bigger;
            view_capacity = next;
        }
        view = &views[view_count++];
        *view = (View){.player = player};
    }
    memcpy(view->projection, projection, sizeof view->projection);
    memcpy(view->modelview, modelview, sizeof view->modelview);
    view->world_current = false;
    view_fold(projection, modelview, view->clip);
    view->mirrored = view_mirrors(view->clip);
    memset(view->step, 0, sizeof view->step);
    memset(view->turn, 0, sizeof view->turn);
    active_player = player;
    pthread_mutex_unlock(&lock);
    return MOTECH_OK;
}

int R_ViewStepSet(int player, const float step[3], const float turn[2]) {
    if (!finite_given(step, 3) || !finite_given(turn, 2))
        return fail(MOTECH_ERR_INVALID, "the step of a view is not finite");
    pthread_mutex_lock(&lock);
    View *view = view_of(player);
    if (view) {
        memcpy(view->step, step, sizeof view->step);
        memcpy(view->turn, turn, sizeof view->turn);
    }
    pthread_mutex_unlock(&lock);
    return view ? MOTECH_OK : fail(MOTECH_ERR_NOT_FOUND, "the view of a step was never set");
}

/**
 * Reads back the matrices R_ViewSet stored for a player.
 *
 * @param player Zero-based player viewport index.
 * @param projection Receives the column-major projection, or nullptr.
 * @param modelview Receives the column-major modelview, or nullptr.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND when the player never set a view.
 */
int R_ViewGet(int player, float projection[16], float modelview[16]) {
    pthread_mutex_lock(&lock);
    const View *view = view_of(player);
    if (view) {
        if (projection)
            memcpy(projection, view->projection, sizeof view->projection);
        if (modelview)
            memcpy(modelview, view->modelview, sizeof view->modelview);
    }
    pthread_mutex_unlock(&lock);
    return view ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

/**
 * Makes a lamp from its reach and its strength.
 *
 * @param position Place in the world.
 * @param color Colour.
 * @param intensity Strength.
 * @param range Reach in world units, above 0.
 * @param flags MoTechLightFlags.
 * @return The light.
 */
static MoTechLight lamp_of(const float position[3], const float color[3], float intensity, float range, uint32_t flags) {
    return (MoTechLight){.type = MOTECH_LIGHT_POINT,
                         .flags = flags,
                         .position = {position[0], position[1], position[2]},
                         .color = {color[0], color[1], color[2]},
                         .intensity = LAMP_STRENGTH_SHARE * intensity * range * range,
                         .attenuation = motech_attenuation_inverse_square(range),
                         .source_radius = LAMP_SIZE_SHARE * range};
}

/**
 * Makes the light of one light of the level's rig.
 *
 * @param light Rig light.
 * @return The light.
 */
static MoTechLight rig_light_of(const R_RigLight *light) {
    const uint32_t flags = light->shadow ? 0u : (uint32_t)MOTECH_LIGHT_NO_SHADOW;
    const MoTechVec3 direction = {light->direction[0], light->direction[1], light->direction[2]};
    if (light->type == R_RIG_DIRECTIONAL)
        return (MoTechLight){.type = MOTECH_LIGHT_DIRECTIONAL,
                             .flags = flags,
                             .direction = direction,
                             .color = {light->color[0], light->color[1], light->color[2]},
                             /* MoTech divides diffuse light by pi. */
                             .intensity = light->intensity * PI};
    MoTechLight out = lamp_of(light->position, light->color, light->intensity, light->range, flags);
    /* The range of a lamp past R_RIG_LAMP_POOL only says how far it reaches. Its strength grows no more, or a lamp of 30 metres
     * would shine six times as bright as one of 12. */
    const float pool = fminf(light->range, R_RIG_LAMP_POOL);
    out.intensity = LAMP_STRENGTH_SHARE * light->intensity * pool * pool;
    /* The lamps of a rig stand close to walls and crates. A lamp two metres across leaves no white spot there and gives nearly the
     * same light a few metres away. One that casts stays smaller, since a body nearer to it than its size has no shadow. */
    static constexpr float WIDE_LAMP = 100.0f, CASTING_LAMP = 50.0f;
    out.source_radius = light->shadow ? CASTING_LAMP : WIDE_LAMP;
    if (light->type == R_RIG_SPOT) {
        out.type = MOTECH_LIGHT_SPOT;
        out.direction = direction;
        out.right = fabsf(direction.y) < 0.9f ? (MoTechVec3){0.0f, 1.0f, 0.0f} : (MoTechVec3){1.0f, 0.0f, 0.0f};
        out.outer_cone = light->cone;
        out.inner_cone = acosf(fminf(cosf(light->cone) + 0.05f, 1.0f));
    }
    return out;
}

/**
 * Collects the lights of a level with a light profile, and what its light looks like. The caller holds the lock.
 *
 * @return How many lights the level has.
 */
static size_t level_lights_fill(void) {
    R_LightSet *set = &frame_lights.set;
    const R_LevelLight *on = frame_lights.level;
    const MoTechLevelLight *look = &on->profile.level;
    size_t at = 0;
    for (uint32_t i = 0; i < on->profile.light_count; ++i) {
        frame_lights.lights[at] = on->profile.lights[i];
        set->channels[at++] = (float)on->channels[i];
    }
    for (uint32_t i = 0; i < on->profile.baked_light_count && at < R_LEVEL_LIGHTS; ++i) {
        frame_lights.lights[at++] = on->profile.baked_lights[i];
        ++set->room_count;
    }
    /* The last one stands for the light on a body that has no tile of its own: the weak light in the air, and lamps past those
     * that have one. It gives none itself. Every body casts from it, along the way that most of the weak light comes. */
    frame_lights.lights[at++] = (MoTechLight){.type = MOTECH_LIGHT_DIRECTIONAL,
                                              .direction = {0.0f, -1.0f, 0.0f},
                                              .color = {1.0f, 1.0f, 1.0f},
                                              .intensity = 1.0e-6f};
    ++set->room_count;
    set->rig_on = set->linear = true;
    set->exposure = look->exposure;
    set->rig_ceiling = look->ceiling;
    set->bake_scale = on->bake.light_scale;
    set->bake_light = on->light_texture;
    set->bake_visibility = on->visibility_texture;
    const MoTechVec3 rim = motech_light_style_weigh(&look->style, MOTECH_LIGHT_PART_SUNS, look->rim);
    memcpy(set->rig_shadow_tint, (const float[3]){look->shadow_tint.x, look->shadow_tint.y, look->shadow_tint.z},
           sizeof set->rig_shadow_tint);
    memcpy(set->rig_rim, (const float[3]){rim.x, rim.y, rim.z}, sizeof set->rig_rim);
    memcpy(set->rig_rim_direction, (const float[3]){look->rim_direction.x, look->rim_direction.y, look->rim_direction.z},
           sizeof set->rig_rim_direction);
    return at;
}

/**
 * Collects the lights of the level's rig. The caller holds the lock.
 *
 * @param bump True when surfaces show relief under the rig.
 * @return How many lights the rig has, 0 for a level without one.
 */
static size_t rig_lights_fill(bool bump) {
    R_LightSet *set = &frame_lights.set;
    R_Rig rig;
    if (!R_RigSnapshot(&rig))
        return 0;
    R_RigBalance(&rig);
    for (uint32_t i = 0; i < rig.light_count; ++i)
        frame_lights.lights[i] = rig_light_of(&rig.lights[i]);
    set->rig_on = true;
    set->rig_ceiling = R_RIG_CEILING;
    set->rig_bump = bump;
    memcpy(set->rig_sky, rig.ambient, sizeof set->rig_sky);
    memcpy(set->rig_ground, rig.ambient, sizeof set->rig_ground);
    return rig.light_count;
}

/**
 * Makes one dynamic light of the frame. The caller holds the lock.
 *
 * @param light The light as the world states it.
 * @param viewmodel True for a light of the first person weapon.
 * @return The light.
 */
static MoTechLight dynamic_light_of(const R_DynamicLight *light, bool viewmodel) {
    const bool casts = (light->flags & R_LIGHT_SHADOW) != 0 && !viewmodel;
    MoTechLight made = lamp_of(light->pos, light->color, light->intensity, light->radius,
                               (uint32_t)MOTECH_LIGHT_EFFECT | (casts ? 0u : (uint32_t)MOTECH_LIGHT_NO_SHADOW));
    if ((light->flags & R_LIGHT_SPEC) == 0)
        return made;
    /* The spec states the light one metre away. MoTech divides diffuse light by pi. */
    made.intensity = light->intensity * PI * (float)(R_RIG_UNITS_PER_METRE * R_RIG_UNITS_PER_METRE);
    made.source_radius = light->size;
    if (viewmodel) {
        /* It fades with the light, so the limit of the weapon never jumps. */
        static constexpr float WEAPON_LIFT = 0.2f;
        frame_lights.set.weapon_lift =
            fmaxf(frame_lights.set.weapon_lift, WEAPON_LIFT * light->intensity / (light->intensity + 1.0f));
    }
    return made;
}

/**
 * Puts the dynamic lights of the world or those of the first person weapon behind the lights of the frame. The caller holds the
 * lock.
 *
 * @param lf The lights the world states.
 * @param viewmodel True for those of the weapon.
 * @param at Number of lights so far.
 * @param level Number of lights of the level.
 * @return Number of lights with them.
 */
static size_t dynamic_lights_fill(const R_LightFrame *lf, bool viewmodel, size_t at, size_t level) {
    for (int i = 0; i < lf->count; ++i) {
        const R_DynamicLight *light = &lf->lights[i];
        if (((light->flags & R_LIGHT_VIEWMODEL) != 0) != viewmodel)
            continue;
        frame_lights.lights[at] = dynamic_light_of(light, viewmodel);
        if (!viewmodel)
            frame_lights.shooters[at - level] = light->shooter;
        ++at;
    }
    return at;
}

/**
 * Collects the frame's lights once per frame: the level rig's lights when Level Lighting is Dynamic, then the world's
 * dynamic lights and the viewmodel lights, so a pass that is not the weapon pass takes the first world_light_count. The
 * rows and the tiles the passes point at are filled when the frame ends, once every body is known. The caller holds the
 * lock.
 */
static void lights_fill(void) {
    if (frame_lights.ready)
        return;
    R_LightFrame lf;
    memset(&frame_lights, 0, sizeof frame_lights);
    memset(&lf, 0, sizeof lf);
    R_LightsSnapshot(&lf);
    R_LightSet *set = &frame_lights.set;
    set->rig_ceiling = 1.0f;
    set->exposure = 1.0f;
    const bool dynamic = lf.mode == R_LIGHT_MODE_DYNAMIC;
    frame_lights.relief = dynamic && lf.bump_maps;
    if (dynamic && R_LevelLightWallsFollow() != MOTECH_OK)
        (void)fail(MOTECH_ERR_NOMEM, "no memory for the tree of the level, so its new walls are found slowly");
    if (dynamic && R_LevelLightHangsFollow() != MOTECH_OK)
        (void)fail(MOTECH_ERR_NOMEM, "no memory for the platforms of the level, so none casts a shadow");
    frame_lights.level = dynamic ? R_LevelLightGet() : nullptr;
    size_t level = 0;
    if (frame_lights.level)
        level = level_lights_fill();
    else if (dynamic)
        level = rig_lights_fill(lf.bump_maps);
    set->rig_count = level - set->room_count;
    set->shadow_quality = (uint32_t)lf.shadow_quality;
    frame_lights.casting = lf.shadow_quality != R_SHADOW_OFF;
    set->soft = frame_lights.dynamic = dynamic;
    frame_lights.weapon_lighting = lf.weapon_lighting;
    const size_t world = dynamic_lights_fill(&lf, false, level, level);
    set->lights = frame_lights.rows;
    set->light_count = dynamic_lights_fill(&lf, true, world, level);
    set->world_light_count = world;
    set->tiles = frame_lights.plan.tiles;
    memcpy(set->camera, lf.camera_pos, sizeof set->camera);
    frame_lights.ready = true;
}

/**
 * Finds the lights that one shooter fired. The caller holds the lock and has filled the lights.
 *
 * @param shooter Whom R_ModelShooter named, or 0.
 * @return Bit n for the light n after those of the level.
 */
static uint32_t own_shots(uint64_t shooter) {
    uint32_t mask = 0;
    for (uint32_t n = 0; shooter != 0 && n < R_MAX_DYNAMIC_LIGHTS; ++n)
        if (frame_lights.shooters[n] == shooter)
            mask |= 1u << n;
    return mask;
}

/**
 * Finds a body of the frame. The caller holds the lock.
 *
 * @param key Body a draw names.
 * @return Its number counted from 1, or 0 when no draw named it yet.
 */
static size_t body_find(uint64_t key) {
    for (size_t i = 0; i < body_count; ++i)
        if (bodies[i].key == key)
            return i + 1u;
    return 0;
}

/**
 * Counts the vertices of a draw to the body it belongs to. Another view draws the same body again, which adds nothing. The
 * caller holds the lock.
 *
 * @param key Body the draw names.
 * @param vertices Vertices in the world.
 * @param count Their number.
 * @param out Receives the number of the body, counted from 1.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int body_note(uint64_t key, const R_Vertex *vertices, uint32_t count, size_t *out) {
    *out = body_find(key);
    if (*out && bodies[*out - 1u].player != active_player)
        return MOTECH_OK;
    if (*out == 0) {
        if (body_count == body_capacity) {
            const size_t next = body_capacity ? body_capacity * 2u : 32u;
            ShadowBody *bigger = realloc(bodies, next * sizeof *bigger);
            if (!bigger)
                return fail(MOTECH_ERR_NOMEM, "no memory for a body that casts a shadow");
            bodies = bigger;
            body_capacity = next;
        }
        bodies[body_count++] = (ShadowBody){.key = key,
                                            .player = active_player,
                                            .low = {INFINITY, INFINITY, INFINITY},
                                            .high = {-INFINITY, -INFINITY, -INFINITY}};
        *out = body_count;
    }
    ShadowBody *body = &bodies[*out - 1u];
    for (uint32_t v = 0; v < count; ++v)
        for (int k = 0; k < 3; ++k) {
            body->low[k] = fminf(body->low[k], vertices[v].position[k]);
            body->high[k] = fmaxf(body->high[k], vertices[v].position[k]);
        }
    return MOTECH_OK;
}

/**
 * Counts the vertices of a preview to its body, and gives that body the light row whose tile holds the light of the preview off
 * the preview alone. Every preview stands in a space of its own, so no two of them share a row. The caller holds the lock.
 *
 * @param state Draw state with the light of the preview.
 * @param vertices Vertices as the draw places them.
 * @param count Their number.
 * @param out Receives the number of the body, counted from 1.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int preview_note(const R_ModelState *state, const R_Vertex *vertices, uint32_t count, size_t *out) {
    const int status = body_note(state->caster, vertices, count, out);
    if (status != MOTECH_OK)
        return status;
    ShadowBody *own = &bodies[*out - 1u];
    const float *to = state->lights.diffuse_direction;
    const MoTechVec3 toward = {to[0], to[1], to[2]};
    R_LightSet *set = &frame_lights.set;
    const bool closed = own->own_light != 0 || !state->lights.enabled || set->preview_count >= PREVIEW_LIGHTS_MAX;
    if (closed || !(motech_vec3_length(toward) > 0.0f))
        return MOTECH_OK;
    const size_t row = set->light_count + set->preview_count++;
    /* It only names the tile. The light itself is in the colours of the vertices. */
    frame_lights.lights[row] = (MoTechLight){.type = MOTECH_LIGHT_DIRECTIONAL,
                                             .flags = MOTECH_LIGHT_EFFECT,
                                             .direction = motech_vec3_scale(motech_vec3_normalize(toward), -1.0f),
                                             .color = {1.0f, 1.0f, 1.0f},
                                             .intensity = 1.0e-6f};
    own->own_light = (uint32_t)row + 1u;
    return MOTECH_OK;
}

/**
 * Finds the share of each light of the level that no wall holds off a box: a line to its middle and to points above and
 * below it. A body half behind a corner takes a part of the light, so it does not switch as it walks out. The caller holds
 * the lock.
 *
 * @param low Least corner in world units.
 * @param high Greatest corner.
 * @param share Receives the shares, from 0 to 1.
 * @param walls The wall that held each line off for the body last. A body moves little in a frame, so it is tried first.
 */
static void lamp_shares(const float low[3], const float high[3], float share[R_LEVEL_LIGHTS],
                        uint32_t walls[R_LEVEL_LIGHTS][SHARE_LINES]) {
    static constexpr float HEIGHTS[SHARE_LINES] = {-0.7f, -0.35f, 0.0f, 0.35f, 0.7f};
    /* A sun stands far outside of any level. */
    static constexpr float SUN_UNITS = 20000.0f;
    const float half = motech_vec3_length((MoTechVec3){high[0] - low[0], high[1] - low[1], high[2] - low[2]}) * 0.5f;
    for (size_t i = 0; i < R_LEVEL_LIGHTS; ++i) {
        share[i] = 1.0f;
        const MoTechLight *light = &frame_lights.lights[i];
        if (i >= frame_lights.set.rig_count + frame_lights.set.room_count ||
            i + 1u == frame_lights.set.rig_count + frame_lights.set.room_count ||
            (light->flags & (uint32_t)MOTECH_LIGHT_NO_SHADOW) != 0)
            continue;
        const float middle[3] = {(low[0] + high[0]) * 0.5f, (low[1] + high[1]) * 0.5f, (low[2] + high[2]) * 0.5f};
        const bool sun = light->type == MOTECH_LIGHT_DIRECTIONAL;
        const MoTechVec3 way = {middle[0] - light->position.x, middle[1] - light->position.y, middle[2] - light->position.z};
        if (!sun && motech_vec3_length(way) > light->attenuation.range + half) {
            share[i] = 0.0f; /* out of reach, so no line has to be drawn */
            continue;
        }
        int open = 0;
        for (size_t h = 0; h < SHARE_LINES; ++h) {
            const float body[3] = {middle[0], middle[1] + HEIGHTS[h] * (high[1] - low[1]) * 0.5f, middle[2]};
            const float lamp_x = sun ? body[0] - light->direction.x * SUN_UNITS : light->position.x;
            const float lamp_y = sun ? body[1] - light->direction.y * SUN_UNITS : light->position.y;
            const float lamp[3] = {lamp_x, lamp_y, sun ? body[2] - light->direction.z * SUN_UNITS : light->position.z};
            open += !R_LevelLightBlockedAgain(frame_lights.level, lamp, body, &walls[i][h]);
        }
        share[i] = (float)open / (float)SHARE_LINES;
    }
}

/**
 * Tells whether two directions or places are the same.
 *
 * @param a The one.
 * @param b The other.
 * @return Whether every part agrees.
 */
static bool same_vec3(MoTechVec3 a, MoTechVec3 b) {
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

/**
 * Tells whether the lamps of two frames reach a body alike.
 *
 * @param now The lamps of this frame, R_LEVEL_LIGHTS of them.
 * @param kept The lamps of the kept shares, as many.
 * @return Whether none of them changed.
 */
static bool same_lamps(const LampPlace *now, const LampPlace *kept) {
    bool same = true;
    for (size_t i = 0; same && i < R_LEVEL_LIGHTS; ++i) {
        const bool placed = same_vec3(now[i].position, kept[i].position) && same_vec3(now[i].direction, kept[i].direction);
        const bool kind = now[i].type == kept[i].type && now[i].flags == kept[i].flags;
        same = placed && kind && now[i].range == kept[i].range;
    }
    return same;
}

/**
 * Compares the lamps and the walls of the frame with those of the kept shares, and lets go of the shares when one changed. The
 * caller holds the lock.
 */
static void lamps_follow(void) {
    LampPlace now[R_LEVEL_LIGHTS] = {0};
    const size_t count = (size_t)frame_lights.set.rig_count + frame_lights.set.room_count;
    for (size_t i = 0; i < count && i < R_LEVEL_LIGHTS; ++i) {
        const MoTechLight *light = &frame_lights.lights[i];
        now[i].position = light->position;
        now[i].direction = light->direction;
        now[i].range = light->attenuation.range;
        now[i].type = (uint32_t)light->type;
        now[i].flags = light->flags;
    }
    const bool same_level = frame_lights.level->serial == lamp_level && frame_lights.level->wall_count == lamp_walls;
    if (count == lamp_place_count && same_level && same_lamps(now, lamp_places))
        return;
    memcpy(lamp_places, now, sizeof now);
    lamp_place_count = count;
    lamp_level = frame_lights.level->serial;
    lamp_walls = frame_lights.level->wall_count;
    ++lamps_serial;
}

/**
 * Gives a body its share of each lamp. One that moved less than 4 centimetres since its shares were worked out keeps them, as
 * most items and fallen fighters do. The caller holds the lock.
 *
 * @param b The body.
 */
static void body_shares(ShadowBody *b) {
    static constexpr float STILL_UNITS = 2.0f;
    const MoTechVec3 size = {b->high[0] - b->low[0], b->high[1] - b->low[1], b->high[2] - b->low[2]};
    const float box[5] = {(b->low[0] + b->high[0]) * 0.5f, (b->low[1] + b->high[1]) * 0.5f, (b->low[2] + b->high[2]) * 0.5f, size.y,
                          motech_vec3_length(size) * 0.5f};
    ShareNote *note = &share_notes[(b->key ^ (b->key >> 8u) ^ (b->key >> 16u)) % SHARE_NOTES];
    bool still = b->key != 0 && note->key == b->key && note->lamps == lamps_serial;
    for (size_t k = 0; still && k < 5; ++k)
        still = fabsf(box[k] - note->box[k]) < STILL_UNITS;
    if (still) {
        memcpy(b->share, note->share, sizeof b->share);
        return;
    }
    lamp_shares(b->low, b->high, b->share, note->walls);
    note->key = b->key;
    note->lamps = lamps_serial;
    memcpy(note->box, box, sizeof note->box);
    memcpy(note->share, b->share, sizeof note->share);
}

/**
 * Finds the eye of a matrix from the world to clip space: the one point that it sends to the middle of the picture with no depth.
 *
 * @param m The matrix, column major.
 * @param out Receives the eye in world units.
 * @return False for a matrix without an eye, such as that of a flat menu.
 */
static bool matrix_eye(const float m[16], MoTechVec3 *out) {
    const MoTechVec3 x = {m[0], m[4], m[8]}, y = {m[1], m[5], m[9]}, w = {m[3], m[7], m[11]};
    const MoTechVec3 yw = motech_vec3_cross(y, w), wx = motech_vec3_cross(w, x), xy = motech_vec3_cross(x, y);
    const float det = motech_vec3_dot(x, yw);
    const MoTechVec3 sum = motech_vec3_add(motech_vec3_add(motech_vec3_scale(yw, m[12]), motech_vec3_scale(wx, m[13])),
                                           motech_vec3_scale(xy, m[15]));
    *out = motech_vec3_scale(sum, -1.0f / det);
    return isfinite(out->x) && isfinite(out->y) && isfinite(out->z);
}

/**
 * Finds the eye of a view. The game folds its camera into the projection, so the modelview alone does not hold it.
 *
 * @param view The view.
 * @param out Receives the eye in world units.
 * @return False for a view that showed no wall in this frame, or without an eye, such as a flat menu.
 */
static bool view_eye(const View *view, MoTechVec3 *out) { return view->has_world && matrix_eye(view->world, out); }

/**
 * Reads the weak light around a place from the probes of the level, weighed by its style.
 *
 * @param metres The place in metres.
 * @param air Receives the light from +x, -x, +y, -y, +z and -z.
 */
static void level_air(const float metres[3], float air[6][4]) {
    const MoTechLightStyle *style = &frame_lights.level->profile.level.style;
    Pack_LightCube cube;
    Pack_LightAirAt(&frame_lights.level->bake.air, metres, &cube);
    for (int face = 0; face < PACK_LIGHT_FACES; ++face) {
        const float *sky = cube.sky[face], *bounce = cube.bounce[face];
        const MoTechVec3 light =
            motech_vec3_add(motech_light_style_weigh(style, MOTECH_LIGHT_PART_SKY, (MoTechVec3){sky[0], sky[1], sky[2]}),
                            motech_light_style_weigh(style, MOTECH_LIGHT_PART_BOUNCE,
                                                     (MoTechVec3){bounce[0], bounce[1], bounce[2]}));
        memcpy(air[face], (const float[4]){light.x, light.y, light.z, 0.0f}, sizeof air[face]);
    }
}

/** The brightness of a linear colour. */
static float brightness(float r, float g, float b) { return 0.2126f * r + 0.7152f * g + 0.0722f * b; }

/**
 * Gives the weak light around a moving model the colour of the room light the game holds for it, and no less of it than the
 * original shows there. The probes of the level hold sky and bounce alone, so without it a model loses the colour of its room.
 * The original multiplies a model with that record alone, so the record states the hue: the colour of the probes on top of it
 * would turn a green body yellow beside warm stone. A white record therefore gives white light, and the probes state the hue
 * only for a black one.
 *
 * @param room The game's own light on the model. One that is off changes nothing.
 * @param scale What the shader multiplies this light with: the exposure of the level times the level of the body.
 * @param air The weak light from +x, -x, +y, -y, +z and -z.
 */
static void room_light(const R_LightState *room, float scale, float air[6][4]) {
    /* How much light a record states before its hue counts: near this and under it the hue of the probes shows. */
    static constexpr float NO_HUE = 0.0001f;
    if (!room->enabled || !(scale > 0.0f))
        return;
    for (int face = 0; face < 6; ++face) {
        const float along = room->diffuse_direction[face / 2];
        const float toward = fmaxf(face % 2 ? -along : along, 0.0f);
        float shade[3];
        for (int k = 0; k < 3; ++k)
            shade[k] = Com_SrgbToLinear(fminf(room->ambient[k] + room->diffuse_color[k] * toward, 1.0f));
        const float had = brightness(air[face][0], air[face][1], air[face][2]);
        const float given = brightness(shade[0], shade[1], shade[2]);
        const float strength = fmaxf(had, given / scale);
        /* Both hues have a brightness of 1, so their mix has it too. */
        for (int k = 0; k < 3; ++k) {
            const float probe_hue = (air[face][k] + NO_HUE) / (had + NO_HUE);
            air[face][k] = (shade[k] + NO_HUE * probe_hue) / (given + NO_HUE) * strength;
        }
    }
}

/**
 * Gives the part of a lamp's light that is left at the end of a way from it.
 *
 * @param light The lamp, a point or a spot.
 * @param way From the lamp to the place.
 * @return The part for each square unit, 0 out of the reach of the lamp or outside its cone.
 */
static float lamp_left(const MoTechLight *light, MoTechVec3 way) {
    const float square = motech_vec3_dot(way, way), range = light->attenuation.range;
    const float share_of_range = square / (range * range);
    if (share_of_range >= 1.0f || !(square > 0.0f))
        return 0.0f;
    if (light->type == MOTECH_LIGHT_SPOT &&
        motech_vec3_dot(motech_vec3_normalize(way), motech_vec3_normalize(light->direction)) <= cosf(light->outer_cone))
        return 0.0f;
    const float window = 1.0f - share_of_range * share_of_range;
    return window * window / (square + light->source_radius * light->source_radius);
}

/** The mean cosine of a surface that faces a light at all, over every way it may face. */
static constexpr float MEAN_COSINE = 0.5f;

/**
 * Measures what one light of the level gives a place, before any wall.
 *
 * @param light A lamp or a sun.
 * @param at The place in world units.
 * @param from Receives where the light comes from. A sun stands far outside of any level.
 * @return Its brightness on a surface that faces it, in the measure of the baked light.
 */
static float light_arrives(const MoTechLight *light, MoTechVec3 at, MoTechVec3 *from) {
    static constexpr float SUN_UNITS = 20000.0f;
    const float whole = brightness(light->color.x, light->color.y, light->color.z) * light->intensity / PI;
    if (light->type == MOTECH_LIGHT_DIRECTIONAL) {
        *from = motech_vec3_add(at, motech_vec3_scale(light->direction, -SUN_UNITS));
        return whole;
    }
    *from = light->position;
    return whole * lamp_left(light, motech_vec3_sub(at, light->position));
}

/**
 * Measures the light of the level at a place. The caller holds the lock.
 *
 * @param at The place in world units.
 * @param share What the walls let through of each light, or nullptr to trace it.
 * @param faces Three directions that a surface there faces, half of it the first and a quarter each other one, to measure the
 *        lamps and the sun on it alone. nullptr measures all light on a surface that may face any way.
 * @return Its brightness, in the measure of the baked light.
 */
static float light_at(MoTechVec3 at, const float *share, const MoTechVec3 faces[3]) {
    static constexpr float PARTS[3] = {0.5f, 0.25f, 0.25f};
    const float place[3] = {at.x, at.y, at.z};
    const float metres[3] = {at.x / (float)R_RIG_UNITS_PER_METRE, at.y / (float)R_RIG_UNITS_PER_METRE,
                             at.z / (float)R_RIG_UNITS_PER_METRE};
    float air[6][4], sum = 0.0f;
    level_air(metres, air);
    for (int face = 0; !faces && face < 6; ++face)
        sum += brightness(air[face][0], air[face][1], air[face][2]) / 6.0f;
    for (size_t i = 0; i < frame_lights.set.rig_count + frame_lights.set.room_count; ++i) {
        const MoTechLight *light = &frame_lights.lights[i];
        if (share && !(share[i] > 0.0f))
            continue;
        MoTechVec3 from;
        float arrives = light_arrives(light, at, &from);
        if (arrives == 0.0f)
            continue;
        float facing = faces ? 0.0f : MEAN_COSINE;
        const MoTechVec3 toward = motech_vec3_normalize(motech_vec3_sub(from, at));
        for (int k = 0; faces && k < 3; ++k)
            facing += PARTS[k] * fmaxf(motech_vec3_dot(faces[k], toward), 0.0f);
        arrives *= facing;
        if (share)
            sum += arrives * share[i];
        else if ((light->flags & (uint32_t)MOTECH_LIGHT_NO_SHADOW) != 0 ||
                 !R_LevelLightBlocked(frame_lights.level, (const float[3]){from.x, from.y, from.z}, place))
            sum += arrives;
    }
    return sum;
}

/**
 * Gives the brightness that a wall in view shows: its texture under the baked light and the live lamps, as the shader has it.
 * The caller holds the lock.
 *
 * @param look A look that met a wall.
 * @return The brightness before the exposure.
 */
static float wall_shown(const R_LevelLook *look) {
    float light[3] = {look->baked[0], look->baked[1], look->baked[2]};
    const MoTechVec3 at = {look->place[0], look->place[1], look->place[2]};
    const MoTechVec3 normal = {look->normal[0], look->normal[1], look->normal[2]};
    /* The images hold the light of every lamp that is not live. */
    for (size_t i = 0; i < frame_lights.set.rig_count; ++i) {
        const MoTechLight *lamp = &frame_lights.lights[i];
        float arrives = lamp->intensity / PI * look->open[(size_t)frame_lights.set.channels[i] & 3u];
        MoTechVec3 toward = motech_vec3_scale(lamp->direction, -1.0f);
        if (lamp->type != MOTECH_LIGHT_DIRECTIONAL) {
            const MoTechVec3 way = motech_vec3_sub(lamp->position, at);
            const float square = motech_vec3_dot(way, way), range = lamp->attenuation.range;
            const float part = square / (range * range), window = fmaxf(1.0f - part * part, 0.0f);
            if (!(square > 0.0f) || part >= 1.0f)
                continue;
            toward = motech_vec3_normalize(way);
            arrives *= window * window / (square + lamp->source_radius * lamp->source_radius);
            if (lamp->type == MOTECH_LIGHT_SPOT) {
                const float inner = cosf(lamp->inner_cone), outer = cosf(lamp->outer_cone);
                const float beam = -motech_vec3_dot(toward, motech_vec3_normalize(lamp->direction));
                arrives *= fminf(fmaxf((beam - outer) / fmaxf(inner - outer, 1e-4f), 0.0f), 1.0f);
            }
        }
        arrives *= fmaxf(motech_vec3_dot(normal, toward), 0.0f);
        light[0] += arrives * lamp->color.x;
        light[1] += arrives * lamp->color.y;
        light[2] += arrives * lamp->color.z;
    }
    return brightness(light[0] * look->paint[0], light[1] * look->paint[1], light[2] * look->paint[2]);
}

/**
 * Measures what the walls that a player sees show. Thirty looks over the picture above the weapon meet them, and
 * weapon_measured receives the mean of the brightest third. The caller holds the lock.
 *
 * @param view View of the player.
 * @param eye Its eye.
 * @param ahead The way it looks, of unit length.
 */
static void weapon_looks(const View *view, MoTechVec3 eye, MoTechVec3 ahead) {
    static constexpr float FAR_WALL = 3000.0f;
    /* The looks stand in rows over the picture, from -1 to 1, without the weapon below and the counters at the right. */
    enum { COLUMNS = 6, ROWS = 5, LOOKS = COLUMNS * ROWS };
    static constexpr float LEFT = -0.9f, COLUMN_STEP = 0.29f, LOW = -0.12f, ROW_STEP = 0.195f;
    const float *m = view->world;
    const MoTechVec3 across = {m[0], m[4], m[8]}, upright = {m[1], m[5], m[9]}, depth = {m[3], m[7], m[11]};
    const MoTechVec3 right = motech_vec3_normalize(across), top = motech_vec3_normalize(upright);
    const float half_wide = motech_vec3_length(depth) / fmaxf(motech_vec3_length(across), 1e-6f);
    const float half_high = motech_vec3_length(depth) / fmaxf(motech_vec3_length(upright), 1e-6f);
    const float from[3] = {eye.x, eye.y, eye.z};
    const float exposure = frame_lights.set.exposure;
    float shown[LOOKS];
    size_t met = 0;
    weapon_measured = (R_WeaponLight){
        .eye = {eye.x, eye.y, eye.z},
        .reach = R_LevelLightLook(frame_lights.level, from, (const float[3]){ahead.x, ahead.y, ahead.z}, FAR_WALL).distance};
    for (size_t i = 0; i < LOOKS; ++i) {
        const float x = (LEFT + COLUMN_STEP * (float)(i % COLUMNS)) * half_wide;
        const size_t row = i / COLUMNS;
        const float y = (LOW + ROW_STEP * (float)row) * half_high;
        const MoTechVec3 way = motech_vec3_normalize(
            motech_vec3_add(ahead, motech_vec3_add(motech_vec3_scale(right, x), motech_vec3_scale(top, y))));
        const R_LevelLook look =
            R_LevelLightLook(frame_lights.level, from, (const float[3]){way.x, way.y, way.z}, FAR_WALL);
        if (!look.met)
            continue; /* the sky */
        /* A wall beside a lamp shows no more than the ceiling of the level. */
        const float value = fminf(wall_shown(&look) * exposure, frame_lights.set.rig_ceiling) / exposure;
        size_t at = met++;
        for (; at > 0 && shown[at - 1u] < value; --at)
            shown[at] = shown[at - 1u];
        shown[at] = value;
    }
    const size_t brightest = met > 3u ? met / 3u : 1u;
    for (size_t i = 0; met > 0 && i < brightest; ++i)
        weapon_measured.shown += shown[i] / (float)brightest;
    weapon_measured.walls = (uint32_t)met;
}

/**
 * Gives a weapon its even light. It has half the colour of the weak light there, and falls a little more from above.
 *
 * @param b The weapon, with its level and the weak light around it. Receives its even light.
 * @param even How much even light it takes.
 */
static void weapon_even(ShadowBody *b, float even) {
    float color[3] = {0.0f, 0.0f, 0.0f};
    for (int face = 0; face < 6; ++face)
        for (int k = 0; k < 3; ++k)
            color[k] += b->air[face][k];
    const float bright = brightness(color[0], color[1], color[2]);
    static const float falls[6] = {1.0f, 1.0f, 1.25f, 0.6f, 1.0f, 1.0f};
    for (int face = 0; face < 6; ++face)
        for (int k = 0; k < 3; ++k)
            b->air[face][k] = even * falls[face] * (bright > 0.0f ? 0.5f + 0.5f * color[k] / bright : 1.0f) / b->level;
}

/**
 * Lights a weapon in the hand by the scene its player looks at. Thirty looks over the picture above the weapon measure what
 * the walls show, and the mean of the brightest third sets the amount, since the eye holds the weapon against the lit part.
 * The lamps that reach the weapon give it its shape: up to two fifths of the amount come from them, and the rest is even
 * light. So a lamp behind the weapon does not turn it black and one in front not white. The caller holds the lock.
 *
 * @param b The weapon. Receives its level and its even light.
 */
static void weapon_light(ShadowBody *b) {
    /* The light on the weapon for each part of brightness that the walls show, set on stills of four levels. The minigun then
     * shows on the screen at 0.4 to 1.2 of the lit walls. A black gun stays black under it. */
    static constexpr float BESIDE_WALLS = 3.5f;
    static constexpr float BESIDE_AIR = 0.42f; /* with no wall in view, for each part of the even light */
    static constexpr float SHAPE = 0.4f;
    static constexpr float MOST = 4.0f; /* a far lamp is not blown up beyond this */
    static constexpr float EASE = 0.2f; /* a third of a second from room to room */
    const MoTechVec3 middle = {(b->low[0] + b->high[0]) * 0.5f, (b->low[1] + b->high[1]) * 0.5f,
                               (b->low[2] + b->high[2]) * 0.5f};
    const float metres[3] = {middle.x / (float)R_RIG_UNITS_PER_METRE, middle.y / (float)R_RIG_UNITS_PER_METRE,
                             middle.z / (float)R_RIG_UNITS_PER_METRE};
    b->level = 1.0f;
    level_air(metres, b->air);
    /* A bot has a number past the seats, so its view is found by that number and not by its place in the list. */
    View *view = view_of(b->player);
    MoTechVec3 eye;
    if (!view || !view_eye(view, &eye))
        return;
    const float *m = view->world;
    const MoTechVec3 ahead = motech_vec3_normalize((MoTechVec3){m[3], m[7], m[11]});
    const MoTechVec3 side = motech_vec3_normalize(motech_vec3_cross(ahead, (MoTechVec3){0.0f, 1.0f, 0.0f}));
    const MoTechVec3 up = motech_vec3_cross(side, ahead);
    /* The picture says where its right lies, for the world of the game has the other hand than a cross product. */
    const MoTechVec3 right = motech_vec3_normalize((MoTechVec3){m[0], m[4], m[8]});
    weapon_looks(view, eye, ahead);
    float amount = BESIDE_WALLS * weapon_measured.shown;
    if (weapon_measured.walls == 0) {
        amount = 0.0f;
        for (int face = 0; face < 6; ++face)
            amount += BESIDE_AIR * brightness(b->air[face][0], b->air[face][1], b->air[face][2]) / 6.0f;
    }
    const float before = view->weapon[1];
    amount = before > 0.0f ? before + (amount - before) * EASE : amount;
    view->weapon[0] = amount;
    if (!(amount > 0.0f))
        return;
    /* The player sees the top of the weapon, its back and its left, since it is held at the right of the picture. */
    const MoTechVec3 faces[3] = {up, motech_vec3_scale(ahead, -1.0f), motech_vec3_scale(right, -1.0f)};
    const float lamps = light_at(middle, b->share, faces);
    b->level = lamps * MOST > SHAPE * amount ? SHAPE * amount / lamps : MOST;
    /* A lamp may stand where none of the three faces looks and still shine on a part of the weapon. So a side that faces all
     * of the lamps gets no more than the whole amount. */
    const float full = 2.0f * light_at(middle, b->share, nullptr);
    if (full * b->level > amount)
        b->level = amount / full;
    const float even = amount - lamps * b->level;
    weapon_measured.amount = amount;
    weapon_measured.lamps = lamps;
    weapon_measured.level = b->level;
    weapon_even(b, even);
}

/** A body in the order it takes its tiles. */
typedef struct Turn {
    const ShadowBody *body;
    uint32_t number; /* counted from 1 */
    int rank;        /* a preview goes first, then the platforms, then the bodies of the level and at last its pickups */
    float away;      /* squared distance to the nearest eye, from the box of a platform and from the middle of a body */
} Turn;

/**
 * Plans tiles of one body and puts them behind the tiles of the frame. The caller holds the lock.
 *
 * @param caster The body.
 * @param eyes Eyes of the views.
 * @param eye_count Their number, at least 1.
 * @param lights The lights it may cast from.
 * @param numbers Their numbers in the frame.
 * @param count Their number.
 * @param tiles The most tiles it takes.
 * @param throw_length How far behind the body its shadow ends.
 * @return MOTECH_OK or the refusal of the planner.
 */
static int tiles_plan(const MoTechShadowCaster *caster, const MoTechVec3 *eyes, size_t eye_count, const MoTechLight *lights,
                      const uint32_t *numbers, uint32_t count, uint32_t tiles, float throw_length) {
    MoTechShadowPlan *plan = &frame_lights.plan;
    MoTechShadowBudget budget = shadow_tier()->budget;
    const uint32_t left = budget.tile_count - plan->tile_count, across = budget.atlas_side / budget.tile_side_max;
    const float side = (float)budget.tile_side_max / (float)budget.atlas_side;
    if (count == 0 || tiles == 0 || left == 0)
        return MOTECH_OK;
    budget.tile_count = budget.tiles_per_caster = tiles < left ? tiles : left;
    budget.throw_length = throw_length;
    const MoTechShadowRequest request = {.lights = lights,
                                         .casters = caster,
                                         .eyes = eyes,
                                         .light_count = count,
                                         .caster_count = 1,
                                         .eye_count = (uint32_t)eye_count,
                                         .budget = budget};
    MoTechShadowPlan own;
    const int status = motech_shadow_plan(&request, &own);
    if (status != MOTECH_OK)
        return fail(status, "the shadows of the frame were refused");
    /* Every tile of a tier has one side, so the tiles of all bodies stand in one grid. */
    for (uint32_t t = 0; t < own.tile_count; ++t) {
        const uint32_t column = plan->tile_count % across, row = plan->tile_count / across;
        MoTechShadowTile *tile = &plan->tiles[plan->tile_count];
        *tile = own.tiles[t];
        tile->light = (float)numbers[(uint32_t)own.tiles[t].light];
        tile->offset[0] = (float)column * side;
        tile->offset[1] = (float)row * side;
        ++plan->tile_count;
    }
    return MOTECH_OK;
}

/** The way the light falls that a platform holds off the floor right under it. A slanted one would carry the shadow of a high platform
 * to another place than the floor below. */
static constexpr MoTechVec3 STRAIGHT_DOWN = {0.0f, -1.0f, 0.0f};

/**
 * Finds the way most of the weak light around a place travels, held between a steep and a slanted fall.
 *
 * @param middle The place in world units.
 * @return The way, of unit length.
 */
static MoTechVec3 air_way(MoTechVec3 middle) {
    static constexpr float LEAN = 0.6f, FALL = 0.8f; /* 37 degrees from straight down */
    const float metres[3] = {middle.x / (float)R_RIG_UNITS_PER_METRE, middle.y / (float)R_RIG_UNITS_PER_METRE,
                             middle.z / (float)R_RIG_UNITS_PER_METRE};
    float air[6][4], from[6], all = 0.0f;
    level_air(metres, air);
    for (int face = 0; face < 6; ++face)
        all += from[face] = brightness(air[face][0], air[face][1], air[face][2]);
    /* A small lean of its own keeps the way steady where the light comes evenly from all sides. */
    const MoTechVec3 side = motech_vec3_normalize(
        (MoTechVec3){from[0] - from[1] + 0.06f * all + 1.0e-6f, 0.0f, from[4] - from[5] + 0.04f * all});
    return (MoTechVec3){-side.x * LEAN, -FALL, -side.z * LEAN};
}

/**
 * Gives one body its tiles of the level: one for each of the lamps and suns that give it most light, and one for all the rest of
 * its light. The shadow of a lamp takes the light of that lamp alone. The last one has as much strength as the rest has of all
 * light on the body, so what the lamps without a tile give is never lost and a lamp that gains or loses its tile changes nothing
 * at once. Under a platform that moves the last one falls straight down and is as dark as under a still one. The caller holds the
 * lock.
 *
 * @param b The body.
 * @param caster The body as the planner takes it.
 * @param eyes Eyes of the views.
 * @param eye_count Their number, at least 1.
 * @param level Number of lights of the level, at least 1.
 * @param lights Room for every world light of the frame.
 * @param numbers Room for their numbers.
 * @param thrown How far behind the body its shadow ends.
 * @return MOTECH_OK or the refusal of the planner.
 */
static int level_tiles_plan(const ShadowBody *b, const MoTechShadowCaster *caster, const MoTechVec3 *eyes, size_t eye_count,
                            size_t level, MoTechLight *lights, uint32_t *numbers, float thrown) {
    /* The rest has no far shadow, and a longer one would show on the floor below. */
    static constexpr float SHORT_THROW = 100.0f;
    static constexpr uint32_t PICKUP_TILES = 2;
    MoTechShadowPlan *plan = &frame_lights.plan;
    const uint32_t rest = (uint32_t)level - 1u, before = plan->tile_count;
    uint32_t most = shadow_tier()->budget.tiles_per_caster, count = 0;
    if (b->pickup && most > PICKUP_TILES)
        most = PICKUP_TILES;
    for (uint32_t i = 0; i < rest; ++i) {
        if ((frame_lights.lights[i].flags & (uint32_t)MOTECH_LIGHT_NO_SHADOW) != 0 || !(b->share[i] > 0.0f))
            continue;
        /* A wall that holds a part of the lamp off the body leaves it that much less to count by. */
        lights[count] = frame_lights.lights[i];
        lights[count].intensity *= b->share[i];
        numbers[count++] = i;
    }
    const int status = tiles_plan(caster, eyes, eye_count, lights, numbers, count, most - 1u, thrown);
    if (status != MOTECH_OK)
        return status;
    float held = 0.0f;
    for (uint32_t t = before; t < plan->tile_count; ++t) {
        MoTechShadowTile *tile = &plan->tiles[t];
        const uint32_t number = (uint32_t)tile->light;
        MoTechVec3 from;
        tile->strength *= b->share[number];
        held += tile->strength * MEAN_COSINE * light_arrives(&frame_lights.lights[number], caster->center, &from);
    }
    const uint32_t last = plan->tile_count;
    MoTechLight light = frame_lights.lights[rest];
    light.direction = b->elevated ? STRAIGHT_DOWN : air_way(caster->center);
    const int ended = tiles_plan(caster, eyes, eye_count, &light, &rest, 1, 1, b->elevated ? thrown : SHORT_THROW);
    const float all = light_at(caster->center, b->share, nullptr);
    const float taken = b->elevated ? 1.0f : R_REST_BODY / R_REST_PLATFORM;
    if (plan->tile_count > last)
        plan->tiles[last].strength = taken * (all > 0.0f ? fminf(fmaxf(1.0f - held / all, 0.0f), 1.0f) : 1.0f);
    return ended;
}

/**
 * Gives one body its tiles: those of the level, and the strongest shots beside them. A preview takes the tile of its own light
 * and no other. The caller holds the lock.
 *
 * @param turn The body.
 * @param eyes Eyes of the views.
 * @param eye_count Their number, at least 1.
 * @param lights Room for every world light of the frame.
 * @param numbers Room for their numbers.
 * @return MOTECH_OK or the refusal of the planner.
 */
static int body_plan(const Turn *turn, const MoTechVec3 *eyes, size_t eye_count, MoTechLight *lights, uint32_t *numbers) {
    const ShadowBody *b = turn->body;
    const size_t level = frame_lights.level ? frame_lights.set.rig_count + frame_lights.set.room_count : 0u;
    const ShadowTier *tier = shadow_tier();
    const MoTechVec3 low = {b->low[0], b->low[1], b->low[2]}, high = {b->high[0], b->high[1], b->high[2]};
    const MoTechShadowCaster caster = {.center = motech_vec3_scale(motech_vec3_add(low, high), 0.5f),
                                       .radius = motech_vec3_length(motech_vec3_sub(high, low)) * 0.5f,
                                       .id = turn->number};
    const float thrown = b->elevated ? fmaxf(tier->budget.throw_length, ELEVATED_THROW) : tier->budget.throw_length;
    if (b->own_light != 0) {
        /* Nothing behind a preview takes its shadow, so the tile ends close behind it and keeps its depth fine. */
        const uint32_t row = b->own_light - 1u;
        return tiles_plan(&caster, eyes, eye_count, &frame_lights.lights[row], &row, 1, 1, caster.radius);
    }
    const int status =
        level > 0 ? level_tiles_plan(b, &caster, eyes, eye_count, level, lights, numbers, thrown) : MOTECH_OK;
    if (status != MOTECH_OK)
        return status;
    uint32_t count = 0;
    for (size_t i = level; i < frame_lights.set.world_light_count; ++i) {
        if ((frame_lights.lights[i].flags & (uint32_t)MOTECH_LIGHT_NO_SHADOW) != 0)
            continue;
        lights[count] = frame_lights.lights[i];
        numbers[count++] = (uint32_t)i;
    }
    return tiles_plan(&caster, eyes, eye_count, lights, numbers, count, level > 0 ? tier->shots : tier->budget.tiles_per_caster,
                      thrown);
}

/**
 * Gives a still platform of the level its one tile, of the light that has no tile of its own. The bake holds the shadows that the
 * platform throws from every lamp, so a tile of a lamp would darken the floor twice. The shadow is whole on the lowest floor under
 * the platform and ends right behind it, so a wide one darkens no storey further down. The caller holds the lock.
 *
 * @param turn The platform.
 * @param eyes Eyes of the views.
 * @param eye_count Their number, at least 1.
 * @return MOTECH_OK or the refusal of the planner.
 */
static int hang_plan(const Turn *turn, const MoTechVec3 *eyes, size_t eye_count) {
    /* How much lower than measured the floor may lie, and how far behind that the shadow fades out. */
    static constexpr float SPARE = 50.0f, FADE = 50.0f;
    MoTechShadowPlan *plan = &frame_lights.plan;
    const uint32_t before = plan->tile_count;
    const ShadowBody *b = turn->body;
    const MoTechVec3 low = {b->low[0], b->low[1], b->low[2]}, high = {b->high[0], b->high[1], b->high[2]};
    const MoTechShadowCaster caster = {.center = motech_vec3_scale(motech_vec3_add(low, high), 0.5f),
                                       .radius = motech_vec3_length(motech_vec3_sub(high, low)) * 0.5f,
                                       .id = turn->number};
    const uint32_t rest = (uint32_t)(frame_lights.set.rig_count + frame_lights.set.room_count - 1u);
    MoTechLight light = frame_lights.lights[rest];
    light.direction = STRAIGHT_DOWN;
    const int status = tiles_plan(&caster, eyes, eye_count, &light, &rest, 1, 1, FADE);
    /* The tile begins at the top of the ball around the platform. */
    if (plan->tile_count == before)
        return status;
    const float end = caster.radius + (high.y - low.y) * 0.5f + b->drop + SPARE + FADE;
    return motech_shadow_tile_end(&plan->tiles[before], end, FADE);
}

/**
 * Gives one platform or body its tiles. The caller holds the lock.
 *
 * @param turn The platform or the body.
 * @param eyes Eyes of the views.
 * @param eye_count Their number, at least 1.
 * @param lights Room for every world light of the frame.
 * @param numbers Room for their numbers.
 * @param hangs The platforms that had their turn. One past the most of the tier takes no tile.
 * @return MOTECH_OK or the refusal of the planner.
 */
static int turn_plan(const Turn *turn, const MoTechVec3 *eyes, size_t eye_count, MoTechLight *lights, uint32_t *numbers,
                     uint32_t *hangs) {
    if (!(turn->body->drop > 0.0f))
        return body_plan(turn, eyes, eye_count, lights, numbers);
    if (*hangs >= shadow_tier()->hangs)
        return MOTECH_OK;
    ++*hangs;
    return hang_plan(turn, eyes, eye_count);
}

/**
 * Finds the eyes of the frame. The caller holds the lock.
 *
 * @param eyes Receives them, with room for one a view and at least one.
 * @return Their number. A frame whose views have none is seen from its camera.
 */
static size_t eyes_find(MoTechVec3 *eyes) {
    size_t count = 0;
    for (size_t i = 0; i < view_count; ++i)
        count += view_eye(&views[i], &eyes[count]) ? 1u : 0u;
    if (count == 0) {
        const float *camera = frame_lights.set.camera;
        eyes[count++] = (MoTechVec3){camera[0], camera[1], camera[2]};
    }
    return count;
}

/**
 * Tells whether a body takes its tiles after another one.
 *
 * @param left The one body.
 * @param right The other.
 * @return True when left goes after right.
 */
static bool turn_after(const Turn *left, const Turn *right) {
    if (left->rank != right->rank)
        return left->rank > right->rank;
    return left->away > right->away;
}

/** Gives the rank of a body, as Turn has it. */
static int body_rank(const ShadowBody *b) {
    if (b->own_light != 0)
        return 0;
    if (b->drop > 0.0f)
        return 1;
    return b->pickup ? 3 : 2;
}

/**
 * Puts the bodies that cast in the order they take their tiles. The caller holds the lock.
 *
 * @param eyes Eyes of the views.
 * @param eye_count Their number.
 * @param turns Receives the bodies, with room for every one of the frame.
 * @return How many cast.
 */
static size_t turns_find(const MoTechVec3 *eyes, size_t eye_count, Turn *turns) {
    size_t count = 0;
    for (size_t i = 0; i < body_count; ++i) {
        const ShadowBody *b = &bodies[i];
        const MoTechVec3 low = {b->low[0], b->low[1], b->low[2]}, high = {b->high[0], b->high[1], b->high[2]};
        const float across = motech_vec3_length(motech_vec3_sub(high, low));
        if (!b->casts || !isfinite(across) || !(across > 0.0f))
            continue;
        Turn turn = {.body = b, .number = (uint32_t)i + 1u, .rank = body_rank(b), .away = INFINITY};
        for (size_t e = 0; e < eye_count; ++e) {
            MoTechVec3 to = motech_vec3_scale(motech_vec3_add(low, high), 0.5f);
            if (b->drop > 0.0f)
                to = (MoTechVec3){fminf(fmaxf(eyes[e].x, low.x), high.x), fminf(fmaxf(eyes[e].y, low.y), high.y),
                                  fminf(fmaxf(eyes[e].z, low.z), high.z)};
            const MoTechVec3 way = motech_vec3_sub(to, eyes[e]);
            turn.away = fminf(turn.away, motech_vec3_dot(way, way));
        }
        size_t at = count++;
        for (; at > 0 && turn_after(&turns[at - 1u], &turn); --at)
            turns[at] = turns[at - 1u];
        turns[at] = turn;
    }
    return count;
}

/**
 * Sorts the tiles of a plan by their light, since a light reads its tiles as one run.
 *
 * @param plan Plan of the frame.
 */
static void tiles_sort(MoTechShadowPlan *plan) {
    for (uint32_t i = 1; i < plan->tile_count; ++i) {
        const MoTechShadowTile tile = plan->tiles[i];
        uint32_t at = i;
        for (; at > 0 && plan->tiles[at - 1u].light > tile.light; --at)
            plan->tiles[at] = plan->tiles[at - 1u];
        plan->tiles[at] = tile;
    }
}

/** Forgets the eased light of the weapon of every view when the level changed. The caller holds the lock. */
static void weapons_forget(void) {
    const uint64_t level = frame_lights.level ? frame_lights.level->serial : 0u;
    if (weapon_level == level)
        return;
    weapon_level = level;
    for (size_t i = 0; i < view_count; ++i)
        memset(views[i].weapon, 0, sizeof views[i].weapon);
}

/**
 * Plans the shadow tiles of the frame's bodies, the nearest body first. Each body is planned alone, since a wall holds a lamp
 * off one body and not off the next. The caller holds the lock.
 *
 * @return MOTECH_OK, MOTECH_ERR_NOMEM or the refusal of the planner.
 */
static int shadows_plan(void) {
    MoTechShadowPlan *plan = &frame_lights.plan;
    const size_t world = frame_lights.set.world_light_count;
    *plan = (MoTechShadowPlan){0};
    weapons_forget();
    if (!frame_lights.casting || world + frame_lights.set.preview_count == 0)
        return MOTECH_OK;
    if (body_count == 0 || view_count == 0 || body_count > MOTECH_SHADOW_MAX_ID)
        return MOTECH_OK;
    Turn *turns = arena_alloc(body_count * sizeof *turns);
    MoTechVec3 *eyes = arena_alloc(view_count * sizeof *eyes);
    MoTechLight *lights = arena_alloc((world + 1u) * sizeof *lights);
    uint32_t *numbers = arena_alloc((world + 1u) * sizeof *numbers);
    const bool no_places = !turns || !eyes;
    const bool no_lamps = !lights || !numbers;
    if (no_places || no_lamps)
        return fail(MOTECH_ERR_NOMEM, "no memory for the shadows of the frame");
    const size_t eye_count = eyes_find(eyes);
    const size_t count = turns_find(eyes, eye_count, turns);
    int status = MOTECH_OK;
    uint32_t hangs = 0;
    for (size_t i = 0; status == MOTECH_OK && i < count && plan->tile_count < shadow_tier()->budget.tile_count; ++i)
        status = turn_plan(&turns[i], eyes, eye_count, lights, numbers, &hangs);
    tiles_sort(plan);
    return status;
}

/**
 * Measures the mean colour that an image shows.
 *
 * @param texture Registered texture, or R_TEXTURE_NONE.
 * @param out Receives the mean of its parts that are not see through, linear, and white without an image.
 */
static void texture_paint(R_TextureHandle texture, float out[3]) {
    static constexpr size_t SAMPLES = 4096;
    out[0] = out[1] = out[2] = 1.0f;
    const R_Texture *image = R_TextureFromHandle(texture);
    if (!image || !image->rgba8)
        return;
    float linear[256], sum[3] = {0.0f, 0.0f, 0.0f}, solid = 0.0f;
    for (int i = 0; i < 256; ++i)
        linear[i] = Com_SrgbToLinear((float)i / 255.0f);
    const size_t count = (size_t)image->width * image->height;
    /* An odd step, so the samples of a wide image do not stand in one column. */
    const size_t step = (count / SAMPLES) | 1u;
    for (size_t i = 0; i < count; i += step) {
        const uint8_t *texel = image->rgba8 + i * 4u;
        for (int k = 0; k < 3; ++k)
            sum[k] += linear[texel[k]] * (float)texel[3];
        solid += (float)texel[3];
    }
    for (int k = 0; k < 3; ++k)
        out[k] = solid > 0.0f ? sum[k] / solid : 0.0f;
}

/**
 * Tells whether a matrix mirrors what it places: the winding of a face then runs the other way round.
 *
 * @param m Matrix, column major.
 * @return True for a negative determinant of its upper three rows and columns.
 */
static bool mirrors(const float m[16]) {
    return m[0] * (m[5] * m[10] - m[9] * m[6]) - m[4] * (m[1] * m[10] - m[9] * m[2]) +
               m[8] * (m[1] * m[6] - m[5] * m[2]) <
           0.0f;
}

/** The walls of a level piece while they are gathered. */
typedef struct Walls {
    float (*triangles)[3][3];
    R_WallSkin *skins;
    size_t count; /* how many both have room for */
    size_t made;
} Walls;

/**
 * Finds the piece of the bake that holds the light on the walls of a prop.
 *
 * @param level Light of the level, or nullptr.
 * @param bake Number of the piece, counted from 1, or 0.
 * @param corners Number of corners the prop has.
 * @return The piece, or nullptr. A piece of another shape is drawn without the images, so its walls hold light off and show none
 *         that is known.
 */
static const Pack_LightPiece *walls_piece(const R_LevelLight *level, uint32_t bake, uint32_t corners) {
    if (!level || bake == 0 || bake > level->bake.piece_count)
        return nullptr;
    const Pack_LightPiece *piece = &level->bake.pieces[bake - 1u];
    return piece->corner_count == corners && level->bake.corners ? piece : nullptr;
}

/**
 * Adds the triangles of one part to the walls.
 *
 * @param p Part of the prop.
 * @param world Matrix the prop stands with.
 * @param paint Mean colour of its image.
 * @param places Where each corner of the part lies in the baked images, or nullptr.
 * @param walls Receives the triangles.
 */
static void walls_part(const ModelPart *p, const float world[16], const float paint[3], const float (*places)[2],
                       Walls *walls) {
    const bool turned = mirrors(world); /* the placement turns the faces round, so two corners change places */
    for (uint32_t k = 0; k + 2u < p->index_count && walls->made < walls->count; k += 3u, ++walls->made) {
        R_WallSkin *skin = &walls->skins[walls->made];
        skin->known = places != nullptr;
        memcpy(skin->paint, paint, sizeof skin->paint);
        for (uint32_t c = 0; c < 3u; ++c) {
            const uint32_t from = k + (turned && c != 0 ? 3u - c : c);
            R_WeldPlace(world, p->vertices[p->indices[from]].position, walls->triangles[walls->made][c]);
            if (places)
                memcpy(skin->places[c], places[from], sizeof skin->places[c]);
        }
    }
}

/**
 * Gathers the walls of a prop that hold light off and gives them to the light of the level. The caller holds the lock.
 *
 * @param model Live model.
 * @param world Matrix the prop stands with.
 * @param bake Number of its piece of the bake, counted from 1, or 0.
 * @return MOTECH_OK, MOTECH_ERR_NOMEM or the failure of R_LevelLightWallsAdd.
 */
static int walls_add(const Model *model, const float world[16], uint32_t bake) {
    Walls walls = {0};
    uint32_t corners = 0;
    for (uint32_t i = 0; i < model->part_count; ++i) {
        corners += model->parts[i].index_count;
        if (model->states[model->parts[i].material].blend_mode == R_BLEND_NONE)
            walls.count += model->parts[i].index_count / 3u;
    }
    const R_LevelLight *level = R_LevelLightGet();
    const Pack_LightPiece *piece = walls_piece(level, bake, corners);
    const size_t room = walls.count ? walls.count : 1u;
    walls.triangles = malloc(room * sizeof *walls.triangles);
    walls.skins = calloc(room, sizeof *walls.skins);
    const bool ready = walls.triangles && walls.skins;
    for (uint32_t i = 0; ready && i < model->part_count; ++i) {
        const ModelPart *p = &model->parts[i];
        /* Light passes a surface that the eye sees through. */
        if (model->states[p->material].blend_mode != R_BLEND_NONE)
            continue;
        const Variations *shown = &model->variations[p->material];
        float paint[3];
        texture_paint(shown->count ? shown->textures[0] : R_TEXTURE_NONE, paint);
        const float (*places)[2] =
            piece ? (const float (*)[2])level->bake.corners + piece->first_corner + p->first_index : nullptr;
        walls_part(p, world, paint, places, &walls);
    }
    const int status = ready ? R_LevelLightWallsAdd(bake, (const float (*)[3][3])walls.triangles, walls.skins, walls.made)
                             : fail(MOTECH_ERR_NOMEM, "no memory for the walls of a prop");
    free(walls.skins);
    free(walls.triangles);
    return status;
}

int R_ModelWallsAdd(R_ModelHandle handle, const float world[16], uint32_t bake) {
    if (!world || !all_finite(world, 16))
        return fail(MOTECH_ERR_INVALID, "the walls of a prop need a finite matrix");
    pthread_mutex_lock(&lock);
    const Model *model = model_at(handle);
    const int status =
        model ? walls_add(model, world, bake) : fail(MOTECH_ERR_NOT_FOUND, "the model handle is not registered");
    pthread_mutex_unlock(&lock);
    return status;
}

void R_ModelWeaponLight(R_WeaponLight *out) {
    if (!out)
        return;
    pthread_mutex_lock(&lock);
    *out = weapon_measured;
    pthread_mutex_unlock(&lock);
}

/** Gives every body and every waiting draw its light of the level. The caller holds the lock. */
static void bodies_light(void) {
    for (size_t i = 0; i < body_count; ++i)
        if (bodies[i].weapon)
            weapon_light(&bodies[i]);
        else
            bodies[i].level = 1.0f;
    for (const LightNote *note = frame_lights.notes; note; note = note->next) {
        const ShadowBody *body = &bodies[note->body - 1u];
        memcpy(note->light->share, body->share, sizeof note->light->share);
        note->light->level = body->level;
        if (body->weapon)
            memcpy(note->light->air, body->air, sizeof note->light->air);
        room_light(&note->room, frame_lights.set.exposure * note->light->level, note->light->air);
    }
}

/**
 * Writes the rows of the frame's lights that the shader reads. The caller holds the lock.
 *
 * @return MOTECH_OK or the refusal of a light.
 */
static int lights_pack(void) {
    const R_LightSet *set = &frame_lights.set;
    const MoTechLevelLight *look = frame_lights.level ? &frame_lights.level->profile.level : nullptr;
    for (uint32_t i = 0; i < set->light_count + set->preview_count; ++i) {
        const int status = motech_light_pack(&frame_lights.lights[i], i, look, &frame_lights.plan, &frame_lights.rows[i]);
        if (status != MOTECH_OK)
            return fail(status, "a light of the frame was refused");
    }
    return MOTECH_OK;
}

/**
 * Puts the outlines of the previews behind the light rows of the frame. The caller holds the lock.
 *
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int outlines_pack(void) {
    R_LightSet *set = &frame_lights.set;
    if (set->outline_count == 0)
        return MOTECH_OK;
    const size_t before = set->light_count + set->preview_count;
    MoTechLightRow *rows = arena_alloc(R_LightRows(set) * sizeof *rows);
    if (!rows)
        return fail(MOTECH_ERR_NOMEM, "no memory for the outlines of the previews");
    memcpy(rows, frame_lights.rows, before * sizeof *rows);
    for (const BodyOutline *own = frame_lights.outlines; own; own = own->next)
        R_OutlineDraw(own->view, own->parts, rows + before + (size_t)(own->number - 1u) * R_OUTLINE_ROWS);
    set->lights = rows;
    return MOTECH_OK;
}

int R_ModelFrameFinish(void) {
    pthread_mutex_lock(&lock);
    int status = MOTECH_OK;
    if (frame_lights.ready) {
        if (frame_lights.level)
            lamps_follow();
        for (size_t i = 0; frame_lights.level && i < body_count; ++i)
            if (bodies[i].own_light == 0 && !(bodies[i].drop > 0.0f))
                body_shares(&bodies[i]);
        status = shadows_plan();
        if (frame_lights.level)
            bodies_light();
        R_LightSet *set = &frame_lights.set;
        set->tile_count = frame_lights.plan.tile_count;
        set->atlas_side = set->tile_count ? shadow_tier()->budget.atlas_side : 0u;
        if (status == MOTECH_OK)
            status = lights_pack();
        if (status == MOTECH_OK)
            status = outlines_pack();
    }
    frame_finished = true;
    pthread_mutex_unlock(&lock);
    return status;
}

/**
 * Finds the poses to draw with. An owner of zero draws the given matrix as it is, in every picture. A tracked owner draws
 * the newest pose it published, so the given matrix is not read. A frame is built once, on that pose, and R_ModelsPose
 * alone moves it for a picture between two ticks.
 *
 * @param owner Engine identity of the draw, or zero for an untracked draw.
 * @param kind R_InterpKind the owner published the pose under.
 * @param sub Sub index the owner published the pose under.
 * @param given Matrix the caller passed, column major.
 * @param out Receives the matrix to draw with and the one of the tick before.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND when a tracked owner published no such pose.
 */
static int pose_for(uint64_t owner, uint32_t kind, uint32_t sub, const float given[16], Pose *out) {
    out->moved = false;
    if (owner == 0) {
        memcpy(out->curr, given, sizeof out->curr);
        memcpy(out->prev, given, sizeof out->prev);
        return MOTECH_OK;
    }
    R_InterpSample sample;
    if (!R_InterpGlobalLookupOwner(owner, kind, sub, &sample))
        return fail(MOTECH_ERR_NOT_FOUND, "the owner of a model draw published no pose");
    memcpy(out->curr, sample.curr, sizeof out->curr);
    memcpy(out->prev, sample.prev, sizeof out->prev);
    out->moved = sample.moved != 0;
    return MOTECH_OK;
}

/** The four inputs of one combiner channel, (A - B) * C + D. */
typedef struct Slots {
    uint8_t input[4];
} Slots;

/** Both channels of one combiner cycle. */
typedef struct Cycle {
    Slots color;
    Slots alpha;
} Cycle;

#define SLOTS(a, b, c, d) {{R_CI_##a, R_CI_##b, R_CI_##c, R_CI_##d}}

/** Passes the first cycle on. */
#define SLOTS_KEEP SLOTS(ZERO, ZERO, ZERO, COMBINED)

/** The first cycle of every R_ColorMix. */
static const Cycle mix_first[R_MIX_COUNT] = {
    [R_MIX_MODULATE] = {SLOTS(TEXEL, ZERO, SHADE, ZERO), SLOTS(TEXEL, ZERO, SHADE, ZERO)},
    [R_MIX_FLAT] = {SLOTS(ZERO, ZERO, ZERO, PRIM), SLOTS(ZERO, ZERO, ZERO, PRIM)},
    [R_MIX_FLAT_LIT] = {SLOTS(PRIM, ZERO, SHADE, ZERO), SLOTS(ZERO, ZERO, ZERO, PRIM)},
    [R_MIX_TEXEL] = {SLOTS(ZERO, ZERO, ZERO, TEXEL), SLOTS(TEXEL, ZERO, PRIM, ZERO)},
    [R_MIX_TEXEL_LIT] = {SLOTS(TEXEL, ZERO, SHADE, ZERO), SLOTS(TEXEL, ZERO, PRIM, ZERO)},
    [R_MIX_DUOTONE] = {SLOTS(PRIM, ENV, TEXEL, ENV), SLOTS(TEXEL, ZERO, PRIM, ZERO)},
    [R_MIX_DUOTONE_LIT] = {SLOTS(PRIM, ENV, TEXEL, ENV), SLOTS(TEXEL, ZERO, PRIM, ZERO)},
    [R_MIX_DUOTONE_FADED] = {SLOTS(PRIM, ENV, TEXEL, ENV), SLOTS(TEXEL, ZERO, SHADE, ZERO)},
};

/** The second cycle of every R_ColorFill. */
static const Cycle fill_second[R_FILL_COUNT] = {
    [R_FILL_NONE] = {SLOTS_KEEP, SLOTS_KEEP},
    [R_FILL_FADE] = {SLOTS_KEEP, SLOTS(COMBINED, ZERO, ENV, ZERO)},
    [R_FILL_TINT] = {SLOTS(ENV, COMBINED, ENV_ALPHA, COMBINED), SLOTS_KEEP},
    [R_FILL_TINT_FADE] = {SLOTS(ENV, COMBINED, ENV_ALPHA, COMBINED), SLOTS(COMBINED, ZERO, PRIM, ZERO)},
};

/**
 * Tells whether a mix takes a fill.
 *
 * @param mix The mix.
 * @return True for the mixes that leave env and the second cycle free.
 */
static bool mix_takes_fill(R_ColorMix mix) {
    return mix == R_MIX_FLAT_LIT || mix == R_MIX_TEXEL || mix == R_MIX_TEXEL_LIT;
}

/**
 * Tells whether a mix colours its surface by the shade. The others are self lit: what they show is their own colour.
 *
 * @param mix The mix.
 * @return True for the mixes whose colour has a shade term.
 */
static bool mix_shaded(R_ColorMix mix) {
    const bool plain = mix == R_MIX_MODULATE || mix == R_MIX_FLAT_LIT;
    const bool textured = mix == R_MIX_TEXEL_LIT || mix == R_MIX_DUOTONE_LIT;
    return plain || textured;
}

/**
 * Writes one combiner cycle. A surface with no texture reads one for the texel.
 *
 * @param ds Draw state to write.
 * @param cycle Which cycle, 0 or 1.
 * @param from The inputs.
 * @param textured True when the surface has a texture.
 */
static void cycle_set(R_DrawState *ds, uint32_t cycle, const Cycle *from, bool textured) {
    const Slots *channels[2] = {&from->color, &from->alpha};
    for (uint32_t channel = 0; channel < 2; ++channel)
        for (uint32_t slot = 0; slot < 4; ++slot) {
            const uint32_t input = channels[channel]->input[slot];
            ds->combine[R_COMBINE_SLOT(cycle, channel, slot)] = input == R_CI_TEXEL && !textured ? R_CI_ONE : input;
        }
}

/**
 * Tells whether no colour of the draw makes the surface clear or fills it.
 *
 * @param s Draw state of the caller.
 * @return True for an opaque draw with no fill.
 */
static bool mix_opaque(const R_ModelState *s) {
    return s->prim[3] == 255 && s->fill == R_FILL_NONE;
}

/**
 * Tells whether a draw shows its texel times the shade and nothing else, which the plain fragment bodies do.
 *
 * @param s Draw state of the caller.
 * @return True for an opaque lit texel that no colour of the draw changes.
 */
static bool mix_plain(const R_ModelState *s) {
    const bool white = s->prim[0] == 255 && s->prim[1] == 255 && s->prim[2] == 255;
    const bool modulated_white = s->mix == R_MIX_MODULATE && white;
    const bool lit_texel = s->mix == R_MIX_TEXEL_LIT || modulated_white;
    return mix_opaque(s) && lit_texel;
}

/**
 * Sets the combiner of a draw from its mix, its fill and its colours. The two mixes that need no colour of the draw keep
 * the plain fragment bodies: an opaque lit texel is the texel times the shade, and an opaque texel is the texel alone.
 *
 * @param s Draw state of the caller.
 * @param textured True when the surface has a texture.
 * @param ds Draw state of the pass.
 */
static void mix_set(const R_ModelState *s, bool textured, R_DrawState *ds) {
    static const Cycle by_prim = {SLOTS(COMBINED, ZERO, PRIM, ZERO), SLOTS(COMBINED, ZERO, PRIM, ZERO)};
    static const Cycle by_shade = {SLOTS(COMBINED, ZERO, SHADE, ZERO), SLOTS_KEEP};
    for (int i = 0; i < 4; ++i) {
        ds->prim_color[i] = (float)s->prim[i] / 255.0f;
        ds->env_color[i] = (float)s->env[i] / 255.0f;
    }
    if (mix_plain(s))
        return;
    if (s->mix == R_MIX_TEXEL && mix_opaque(s) && textured) {
        ds->combiner_mode = R_COMBINER_TEXTURE_ONLY;
        return;
    }
    ds->combiner_mode = R_COMBINER_GUEST;
    ds->two_cycle = true;
    cycle_set(ds, 0, &mix_first[s->mix], textured);
    const Cycle *second;
    if (s->mix == R_MIX_MODULATE)
        second = &by_prim;
    else
        second = s->mix == R_MIX_DUOTONE_LIT ? &by_shade : &fill_second[s->fill];
    cycle_set(ds, 1, second, textured);
}

/**
 * Places a pass in a view.
 *
 * @param view View of the draw.
 * @param args What to draw.
 * @param pass Pass to place.
 */
static void pass_project(const View *view, const DrawArgs *args, R_Pass *pass) {
    if (args->sky) {
        float modelview[16];
        memcpy(modelview, view->modelview, sizeof modelview);
        modelview[12] = modelview[13] = modelview[14] = 0.0f;
        view_fold(view->projection, modelview, pass->projection.matrix);
    } else {
        memcpy(pass->projection.matrix, view->clip, sizeof view->clip);
    }
    pass->view = (uint32_t)view->player + 1U;
    pass->held = weapon_pass || held_draws;
    /* The sky is as far as ever wherever the eye stands, and what the hand holds goes with the eye. */
    for (int k = 0; k < 3 && !pass->held && !args->sky; ++k)
        pass->step[k] = view->step[k] - args->state->step[k];
    if (!pass->held)
        memcpy(pass->turn, view->turn, sizeof pass->turn);
}

/**
 * Sets what a pass takes from the light of the level. The caller holds the lock and has filled the lights.
 *
 * @param args What to draw.
 * @param ds Draw state of the pass.
 * @param pass Pass to set.
 */
static void pass_rig(const DrawArgs *args, const R_DrawState *ds, R_Pass *pass) {
    const R_ModelState *s = args->state;
    /* The rig lights the level's world, not the menu's previews. */
    pass->rig = frame_lights.set.rig_on && !s->overlay && !s->preview;
    if (!pass->rig)
        return;
    pass->rig_inward = args->inward;
    /* The glow and the glass of a pickup keep the shade of the original, and a surface with no shade its own light. */
    const bool glass = s->pickup && ds->blend_mode != R_BLEND_NONE;
    pass->self_lit = !mix_shaded(s->mix) || glass;
    pass->pickup = s->pickup && !pass->self_lit;
}

/**
 * Tells whether two matrices are the same.
 *
 * @param one A matrix.
 * @param other Another one.
 * @return True when every value of them is equal.
 */
static bool same_matrix(const float one[16], const float other[16]) {
    for (int i = 0; i < 16; ++i)
        if (one[i] != other[i])
            return false;
    return true;
}

/**
 * Finds the outline of a preview, or starts one. All draws of one caster through one view are one body. The caller holds the
 * lock.
 *
 * @param caster The body.
 * @param view Matrix it is seen through, which has an eye.
 * @return The outline, or nullptr when memory ran out.
 */
static BodyOutline *outline_of(uint64_t caster, const float view[16]) {
    for (BodyOutline *own = frame_lights.outlines; own; own = own->next)
        if (own->caster == caster && same_matrix(own->view, view))
            return own;
    BodyOutline *own = arena_alloc(sizeof *own);
    if (!own)
        return nullptr;
    *own = (BodyOutline){.next = frame_lights.outlines, .caster = caster};
    memcpy(own->view, view, sizeof own->view);
    own->number = (uint32_t)++frame_lights.set.outline_count;
    frame_lights.outlines = own;
    return own;
}

/**
 * Sets how a pass shades itself: by the light of its preview, by the light behind that and by the relief of its normal map.
 *
 * @param args What to draw.
 * @param pass Pass to set. Its projection, its draw state and its rig members are set already.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int pass_own(const DrawArgs *args, R_Pass *pass) {
    const R_ModelState *s = args->state;
    const bool keyed = s->lights.enabled && !s->vertex_light && mix_shaded(s->mix);
    pass->own_shadow = s->preview && keyed ? args->own_light : 0u;
    /* A preview has the shade of its own light in its colours, and the clear parts of a pickup show their paint as if under
     * it. A mapped surface that the level lights takes the map in that light instead. */
    const bool mapped = args->material->normal_map != 0 && keyed;
    const bool takes_map = !pass->rig || pass->self_lit;
    pass->relief = mapped && takes_map;
    MoTechVec3 eye = {0};
    const bool rimmed = s->preview && keyed && s->lights.rim > 0.0f;
    if (rimmed && matrix_eye(pass->projection.matrix, &eye)) {
        memcpy(pass->eye, (const float[3]){eye.x, eye.y, eye.z}, sizeof pass->eye);
        BodyOutline *own = outline_of(s->caster, pass->projection.matrix);
        R_OutlinePart *part = arena_alloc(sizeof *part);
        if (!own || !part)
            return fail(MOTECH_ERR_NOMEM, "no memory for the outline of a preview");
        /* What shows through covers no background. */
        if (pass->draw_states[0].blend_mode == R_BLEND_NONE) {
            *part = (R_OutlinePart){.next = own->parts, .vertices = args->vertices, .indices = args->indices,
                                    .index_count = args->index_count};
            own->parts = part;
        }
        pass->lighting.rim = s->lights.rim;
        pass->outline = own->number;
    }
    return MOTECH_OK;
}

/**
 * Gives a pass with normals the lights of the frame. The caller holds the lock.
 *
 * @param args What to draw.
 * @param ds Draw state of the pass.
 * @param pass Pass to light. Its projection and its draw state are set already.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int pass_light(const DrawArgs *args, const R_DrawState *ds, R_Pass *pass) {
    const R_ModelState *s = args->state;
    lights_fill();
    if (weapon_pass && !frame_lights.weapon_lighting)
        return MOTECH_OK;
    pass_rig(args, ds, pass);
    const int status = pass_own(args, pass);
    if (status != MOTECH_OK)
        return status;
    /* The weapon keeps its key light with no light in the frame, so its shade does not jump with the first one. */
    const bool reached = frame_lights.set.light_count > 0 || pass->rig || weapon_pass;
    const bool shades = pass->relief || pass->own_shadow || pass->lighting.rim > 0.0f;
    if (!reached && !shades)
        return MOTECH_OK;
    pass->lit = true;
    pass->weapon_pass = weapon_pass;
    pass->body = args->body && !weapon_pass;
    pass->shadow_caster = args->caster;
    pass->own_shots = weapon_pass || s->preview ? 0u : own_shots(shooter_drawn);
    pass->baked = pass->rig && args->baked;
    pass->body_light = pass->rig ? args->body_light : nullptr;
    pass->lights = &frame_lights.set;
    pass->mesh.normals = args->normals;
    return MOTECH_OK;
}

/**
 * Tells how a draw blends: by the blend its state names, else by that of its material. A solid draw takes no alpha blend.
 *
 * @param s Draw state of the caller.
 * @param material Blend of the material.
 * @return The blend.
 */
static uint32_t blend_of(const R_ModelState *s, uint32_t material) {
    const uint32_t blend = s->blend != R_BLEND_NONE ? (uint32_t)s->blend : material;
    return s->solid && blend == (uint32_t)R_BLEND_ALPHA ? (uint32_t)R_BLEND_NONE : blend;
}

/**
 * Sets how a draw blends, mixes its colours and writes depth. A blend turned solid closes the surface: it cuts out what is
 * clear. A cutout that a draw blends cuts out no more than that, so it fades.
 *
 * @param s Draw state of the caller.
 * @param material Blend of the material.
 * @param textured Whether the material has a texture.
 * @param ds State of the draw, whose depth write is already set.
 */
static void surface_set(const R_ModelState *s, uint32_t material, bool textured, R_DrawState *ds) {
    ds->blend_mode = blend_of(s, material);
    ds->soft = s->soft;
    const bool asks = s->blend != R_BLEND_NONE;
    const bool blends = asks || material != R_BLEND_NONE;
    const bool closed = ds->blend_mode == R_BLEND_NONE && blends;
    if (asks && !closed)
        ds->depth_write = false;
    mix_set(s, textured, ds);
    if (s->solid)
        ds->prim_color[3] = 1.0f;
    const bool fading = asks && ds->alpha_compare == R_ALPHA_COMPARE_THRESHOLD;
    if (closed || fading) {
        ds->alpha_compare = R_ALPHA_COMPARE_THRESHOLD;
        ds->alpha_cutoff = 1.0f / 255.0f;
    }
}

/**
 * Builds the pass of one draw and records it in the open frame. The caller holds the lock.
 *
 * @param args What to draw.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND without a view, MOTECH_ERR_INVALID for a pass the renderer refuses or no open
 *         frame, or MOTECH_ERR_NOMEM.
 */
static int submit(const DrawArgs *args) {
    const R_ModelState *s = args->state;
    const View *view = active_player >= 0 ? view_of(active_player) : nullptr;
    if (!view)
        return fail(MOTECH_ERR_NOT_FOUND, "no view was set before the draw");
    const R_Texture *table = nullptr;
    size_t table_count = 0;
    int status = R_FrameTextures(&table, &table_count);
    if (status != MOTECH_OK)
        return status;
    DrawSlot *slot = arena_alloc(sizeof *slot);
    if (!slot)
        return fail(MOTECH_ERR_NOMEM, "no memory for the draw");
    slot->material = *args->material;
    slot->batch = (R_Batch){.first_index = 0, .index_count = args->index_count, .material_index = 0,
                            .draw_state_index = 0};
    slot->state = *args->base;
    R_DrawState *ds = &slot->state;
    ds->cull_mode = cull_on_screen(ds->cull_mode, view->mirrored != args->mirrored);
    ds->depth_test = ds->depth_write = s->zbuffer && !args->sky;
    surface_set(s, args->base->blend_mode, args->material->texture_index != R_TEXTURE_NONE, ds);

    R_Pass pass;
    R_PassInit(&pass);
    pass_project(view, args, &pass);
    pass.viewport = s->view;
    pass.scissor = s->scissor;
    pass.fog = R_FogResolve(&s->fog);
    pass.lighting = s->lights;
    pass.lighting.rim = 0.0f; /* pass_own gives it to a preview */
    pass.clear_flags = R_CLEAR_NONE;
    pass.overlay = s->overlay;
    pass.slides = s->slides;
    pass.ui = s->overlay || s->preview;
    pass.moves = args->moves;
    pass.checked = (uint8_t)args->checked;
    pass.mesh = (R_Mesh){.world_mesh = args->world_mesh,
                         .first_index = args->first_index,
                         .box = args->box,
                         .faces = args->faces,
                         .vertices = args->vertices,
                         .vertex_count = args->vertex_count,
                         .indices = args->indices,
                         .index_count = args->index_count,
                         .textures = table,
                         .texture_count = table_count,
                         .materials = &slot->material,
                         .material_count = 1,
                         .batches = &slot->batch,
                         .batch_count = 1};
    pass.has_mesh = true;
    pass.draw_states = &slot->state;
    pass.draw_state_count = 1;
    /* A static mesh holds its normals itself, so its caller gives none and asks for the lights by lit. */
    if (args->normals || args->lit)
        status = pass_light(args, ds, &pass);
    if (status == MOTECH_OK)
        status = R_FramePass(&pass);
    return status;
}

/**
 * Checks that a draw can fade near the scene when it asks to.
 *
 * @param state Draw state.
 * @return True for a hard draw, and for a soft one that tests depth and whose alpha says how much of it shows.
 */
static bool soft_ok(const R_ModelState *state) {
    if (state->soft == 0.0f)
        return true;
    const bool by_alpha = state->blend == R_BLEND_ALPHA || state->blend == R_BLEND_ADDITIVE;
    const bool length = isfinite(state->soft) && state->soft > 0.0f;
    return length && state->zbuffer && by_alpha;
}

/**
 * Checks what a draw state says of the surface.
 *
 * @param state Draw state, or nullptr.
 * @return True when it is present, its enums are in range and its mix takes its fill.
 */
static bool surface_ok(const R_ModelState *state) {
    if (!state || !all_finite(state->step, 3) || !R_ImagePlayOk(&state->play))
        return false;
    const bool known = state->blend <= R_BLEND_SCREEN && (uint32_t)state->mix < R_MIX_COUNT &&
                       (uint32_t)state->fill < R_FILL_COUNT;
    if (!known)
        return false;
    if (!soft_ok(state))
        return false;
    return state->fill == R_FILL_NONE || mix_takes_fill(state->mix);
}

/**
 * Checks the view, the cut, the fog and the light of a draw state.
 *
 * @param state Draw state.
 * @return True when the renderer takes them.
 */
static bool framing_ok(const R_ModelState *state) {
    const bool framed = R_ValidateViewport(&state->view) && R_ValidateScissor(&state->scissor);
    return framed && R_ValidateFog(&state->fog) && R_ValidateLight(&state->lights);
}

/**
 * Checks the draw state every draw needs.
 *
 * @param state Draw state, or nullptr.
 * @return True when it is present, its colors and enums are in range and its mix takes its fill.
 */
static bool state_ok(const R_ModelState *state) { return surface_ok(state) && framing_ok(state); }

/**
 * As framing_ok for the parts of bodies, which follow each other with the same view and light: what holds the bytes of the last
 * sound one is sound. The caller holds the lock.
 *
 * @param state Draw state.
 * @return True when the renderer takes its view, cut, fog and light.
 */
static bool framing_known(const R_ModelState *state) {
    static struct {
        R_Viewport view;
        R_Scissor scissor;
        R_FogState fog;
        R_LightState lights;
        bool held;
    } last;
    const bool seen = memcmp(&last.view, &state->view, sizeof last.view) == 0 &&
                      memcmp(&last.scissor, &state->scissor, sizeof last.scissor) == 0;
    const bool lit = memcmp(&last.fog, &state->fog, sizeof last.fog) == 0 &&
                     memcmp(&last.lights, &state->lights, sizeof last.lights) == 0;
    if (last.held && seen && lit)
        return true;
    if (!framing_ok(state))
        return false;
    memcpy(&last.view, &state->view, sizeof last.view);
    memcpy(&last.scissor, &state->scissor, sizeof last.scissor);
    memcpy(&last.fog, &state->fog, sizeof last.fog);
    memcpy(&last.lights, &state->lights, sizeof last.lights);
    last.held = true;
    return true;
}

/**
 * Shades one vertex colour of a draw: by the light the caller computed for the vertex, else by the light state.
 *
 * @param p Part the vertex belongs to.
 * @param v Index of the vertex.
 * @param m Matrix the vertex is placed with, column major.
 * @param state Draw state.
 * @param color Colour of the vertex, whose rgb is multiplied by the shade.
 */
static void vertex_shade(const ModelPart *p, uint32_t v, const float m[16], const R_ModelState *state, float color[4]) {
    if (!p->lit[v])
        return;
    if (state->vertex_light && p->slots[v] != PACK_LIT_NONE) {
        const uint8_t *light = state->vertex_light[p->slots[v]];
        for (int k = 0; k < 3; ++k)
            color[k] *= (float)light[k] / 255.0f;
        return;
    }
    if (!state->lights.enabled)
        return;
    const float *n = p->shade_normals[v];
    /* The original gives a vertex with no normal the ambient light alone, which stands out as a dark corner beside a mapped
     * face. Where maps show, it takes the mean of the faces around it, each by its area. */
    const bool blank = n[0] == 0.0f && n[1] == 0.0f && n[2] == 0.0f;
    if (frame_lights.relief && !state->level && blank)
        n = p->normals[v];
    const float n_world[3] = {m[0] * n[0] + m[4] * n[1] + m[8] * n[2], m[1] * n[0] + m[5] * n[1] + m[9] * n[2],
                              m[2] * n[0] + m[6] * n[1] + m[10] * n[2]};
    R_LightShadeVertex(&state->lights, n_world, color);
}

/**
 * Checks that a model draw names a texture variation the renderer knows.
 *
 * @param state Draw state.
 * @return True for a variation from 0 up and R_VARIATION_CYCLE.
 */
static bool variation_ok(const R_ModelState *state) { return state->variation >= R_VARIATION_CYCLE; }

/**
 * Checks that the computed vertex light of a draw covers the model.
 *
 * @param model Live model.
 * @param state Draw state.
 * @return True when the draw has none or exactly one entry for each lit slot.
 */
static bool vertex_light_ok(const Model *model, const R_ModelState *state) {
    return !state->vertex_light || state->vertex_light_count == model->lit_count;
}

/**
 * Moves a position by an affine matrix.
 *
 * @param m Matrix, column major.
 * @param from Position to move.
 * @param to Receives the moved position. It may be from.
 */
static void place(const float m[16], const float from[3], float to[3]) {
    const float x = from[0], y = from[1], z = from[2];
    to[0] = m[0] * x + m[4] * y + m[8] * z + m[12];
    to[1] = m[1] * x + m[5] * y + m[9] * z + m[13];
    to[2] = m[2] * x + m[6] * y + m[10] * z + m[14];
}

/**
 * Turns a normal by the upper three rows and columns of a matrix and makes it unit length. A normal the matrix flattens
 * faces +z.
 *
 * @param m Matrix, column major.
 * @param n Normal to turn.
 * @param out Receives the turned normal.
 */
static void turn(const float m[16], const float n[3], float out[3]) {
    const float r[3] = {m[0] * n[0] + m[4] * n[1] + m[8] * n[2], m[1] * n[0] + m[5] * n[1] + m[9] * n[2],
                        m[2] * n[0] + m[6] * n[1] + m[10] * n[2]};
    const float len = sqrtf(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
    for (int axis = 0; axis < 3; ++axis)
        out[axis] = isfinite(len) && len > 1e-12f ? r[axis] / len : (float)(axis == 2);
}

/**
 * Places, turns and shades the vertices of one part.
 *
 * @param p Part to place.
 * @param at The placement, which covers every bone it names.
 * @param state Draw state.
 * @param painted True when the colour of a vertex is paint and the light that the original gave it stays out of the draw.
 * @param vertices Receives the vertices.
 * @param normals Receives the normals the dynamic lights read, or nullptr.
 */
static void part_place(const ModelPart *p, const Placement *at, const R_ModelState *state, bool painted, R_Vertex *vertices,
                       float (*normals)[3]) {
    for (uint32_t v = 0; v < p->vertex_count; ++v) {
        const uint32_t b = at->bones ? at->bones[v] : 0u;
        const float *m = at->matrices[b];
        vertices[v] = p->vertices[v];
        if (state->level)
            R_WeldPlace(m, p->vertices[v].position, vertices[v].position);
        else
            place(m, p->vertices[v].position, vertices[v].position);
        if (normals)
            turn(m, p->mirrored && at->mirrored[b] ? p->mirrored[v] : p->normals[v], normals[v]);
        if (!painted)
            vertex_shade(p, v, m, state, vertices[v].color);
    }
}

/**
 * Copies bytes into the frame arena.
 *
 * @param from Bytes to copy.
 * @param bytes How many.
 * @return The copy, or nullptr when memory ran out.
 */
static void *arena_copy(const void *from, size_t bytes) {
    void *copy = arena_alloc(bytes);
    if (copy)
        memcpy(copy, from, bytes);
    return copy;
}

/**
 * Finds the slot of the moving draws of a part.
 *
 * @param p Part drawn.
 * @param state Draw state with the owner.
 * @return Its slot of motion_slots.
 */
static Motion **motion_slot(const ModelPart *p, const R_ModelState *state) {
    const uint64_t mixed = ((uint64_t)(uintptr_t)p / sizeof *p ^ state->owner * 31u) * 0x9E3779B97F4A7C15u;
    return &motion_slots[mixed >> 54u];
}

/**
 * Finds a moving draw of the frame that placed the same vertices. The views of a split screen show the same bodies, and where a
 * body stands does not depend on who looks at it. The caller holds the lock.
 *
 * @param p Part drawn.
 * @param at The placement of the draw, with the matrices of the tick before.
 * @param state Draw state.
 * @param painted True when the draw takes no light of the original.
 * @param lit True when the draw needs normals.
 * @return The draw, or nullptr when none holds the same poses and the same light of the original.
 */
static Motion *motion_like(const ModelPart *p, const Placement *at, const R_ModelState *state, bool painted, bool lit) {
    const size_t bytes = (size_t)at->count * sizeof *at->matrices;
    for (Motion *motion = *motion_slot(p, state); motion; motion = motion->beside) {
        const bool alike = motion->part == p && motion->at.bones == at->bones && motion->at.count == at->count;
        const bool turned = motion->normals || !lit;
        const bool whole = motion->painted == painted && motion->phase == 1.0f;
        if (!alike || !whole || !turned)
            continue;
        const bool posed = memcmp(motion->at.matrices, at->matrices, bytes) == 0 && memcmp(motion->at.before, at->before, bytes) == 0;
        if (!posed || memcmp(motion->at.mirrored, at->mirrored, at->count) != 0)
            continue;
        /* A painted draw takes no light of the original, so that light may differ. */
        if (painted || memcmp(&motion->state.lights, &state->lights, sizeof state->lights) == 0)
            return motion;
    }
    return nullptr;
}

/**
 * Keeps a draw whose pose moved, so R_ModelsPose can place its vertices again.
 *
 * @param p Part drawn. Its model outlives the frame, released or not.
 * @param at The placement of the draw, with the matrices of the tick before.
 * @param state Draw state.
 * @param painted True when the draw takes no light of the original.
 * @param vertices Vertices of the pass.
 * @param normals Normals of the pass, or nullptr.
 * @return The kept draw, or nullptr when memory ran out.
 */
static Motion *motion_keep(const ModelPart *p, const Placement *at, const R_ModelState *state, bool painted, R_Vertex *vertices,
                           float (*normals)[3]) {
    const size_t bytes = (size_t)at->count * sizeof *at->matrices;
    Motion *motion = arena_alloc(sizeof *motion);
    if (!motion)
        return nullptr;
    *motion = (Motion){.next = motions, .part = p, .at = *at, .state = *state, .painted = painted, .vertices = vertices,
                       .normals = normals, .phase = 1.0f};
    motion->at.matrices = arena_copy(at->matrices, bytes);
    motion->at.before = arena_copy(at->before, bytes);
    motion->at.mirrored = arena_copy(at->mirrored, at->count);
    motion->now = arena_alloc(bytes);
    const bool no_poses = !motion->at.matrices || !motion->at.before;
    const bool no_turns = !motion->at.mirrored || !motion->now;
    if (no_poses || no_turns)
        return nullptr;
    motions = motion;
    Motion **slot = motion_slot(p, state);
    motion->beside = *slot;
    *slot = motion;
    return motion;
}

void R_ModelsPose(float phase) {
    pthread_mutex_lock(&lock);
    for (Motion *motion = motions; motion; motion = motion->next) {
        if (motion->phase == phase)
            continue;
        /* A part on one bone has the one matrix. The other parts read the matrices of their bones and no more. */
        const ModelPart *p = motion->part;
        const uint32_t posed = motion->at.bones ? p->used_count : motion->at.count;
        for (uint32_t i = 0; i < posed; ++i) {
            const uint32_t b = motion->at.bones ? p->used[i] : i;
            R_InterpEvalMatrix(motion->at.before[b], motion->at.matrices[b], phase, R_INTERP_ACTOR_BONE, motion->now[b]);
        }
        Placement at = motion->at;
        at.matrices = (const float(*)[16])motion->now;
        part_place(p, &at, &motion->state, motion->painted, motion->vertices, motion->normals);
        motion->phase = phase;
    }
    pthread_mutex_unlock(&lock);
}

/**
 * Finds the baked piece of a level prop.
 *
 * @param model Live model.
 * @param state Draw state.
 * @param level Light of the level that the frame draws with, or nullptr.
 * @return The piece, or nullptr when there is no bake, the prop has no piece or it shows another model than the baker saw.
 */
static const Pack_LightPiece *baked_piece(const Model *model, const R_ModelState *state, const R_LevelLight *level) {
    const bool unbaked = !level || !state->level;
    if (unbaked || state->bake == 0 || state->bake > level->bake.piece_count)
        return nullptr;
    const Pack_LightPiece *piece = &level->bake.pieces[state->bake - 1u];
    uint32_t corners = 0;
    for (uint32_t i = 0; i < model->part_count; ++i)
        corners += model->parts[i].index_count;
    return corners == piece->corner_count ? piece : nullptr;
}

/**
 * Finds the walls that are kept for a piece at a place.
 *
 * @param metres Middle of the piece in metres.
 * @return Its entry of piece_walls.
 */
static uint32_t (*piece_walls_at(const float metres[3]))[SHARE_LINES] {
    uint32_t hash = 0;
    for (int k = 0; k < 3; ++k) {
        const float whole = fminf(fmaxf(floorf(metres[k]), -30000.0f), 30000.0f);
        hash = hash * 31u + (uint32_t)((int32_t)whole + 30000);
    }
    return piece_walls[hash % SHARE_NOTES];
}

/**
 * Reads the weak light around a drawn mesh from the probes of the level.
 *
 * @param vertices Vertices in the world.
 * @param count Their number.
 * @param body Number of the body it belongs to, whose whole box decides which lamps reach it, or 0.
 * @param room The game's own light on the draw (room_light).
 * @return The light, or nullptr when memory ran out.
 */
static const R_BodyLight *body_light_of(const R_Vertex *vertices, uint32_t count, size_t body, const R_LightState *room) {
    R_BodyLight *out = arena_alloc(sizeof *out);
    if (!out)
        return nullptr;
    float low[3] = {INFINITY, INFINITY, INFINITY}, high[3] = {-INFINITY, -INFINITY, -INFINITY}, metres[3];
    for (uint32_t v = 0; v < count; ++v)
        for (int k = 0; k < 3; ++k) {
            low[k] = fminf(low[k], vertices[v].position[k]);
            high[k] = fmaxf(high[k], vertices[v].position[k]);
        }
    for (int k = 0; k < 3; ++k)
        metres[k] = (low[k] + high[k]) * 0.5f / (float)R_RIG_UNITS_PER_METRE;
    *out = (R_BodyLight){.level = 1.0f};
    level_air(metres, out->air);
    if (body == 0) {
        room_light(room, frame_lights.set.exposure, out->air);
        lamp_shares(low, high, out->share, piece_walls_at(metres));
        return out;
    }
    LightNote *note = arena_alloc(sizeof *note);
    if (!note)
        return nullptr;
    *note = (LightNote){.next = frame_lights.notes, .light = out, .body = body, .room = *room};
    frame_lights.notes = note;
    return out;
}

/** How the lights of the frame meet one draw. */
typedef struct DrawKind {
    bool lit;     /* the draw needs normals */
    bool linear;  /* a level with a light profile lights it */
    bool leveled; /* the light of the level or of its rig lights it */
    bool solid;   /* nothing shows through it */
    bool painted; /* its vertex colours are paint alone, with no light of the original in them */
} DrawKind;

/** The body a draw belongs to. */
typedef struct BodyUse {
    size_t body;        /* its number, counted from 1, or 0 */
    uint32_t caster;    /* the same for a draw that casts, else 0 */
    uint32_t own_light; /* the light row that shades a preview, counted from 1, or 0 */
} BodyUse;

/** The vertices of a draw in the world. */
typedef struct DrawMesh {
    R_Vertex *vertices;
    float (*normals)[3]; /* nullptr for a draw no light reaches */
    Motion *motion;      /* the moving draw that holds them for every view, or nullptr */
} DrawMesh;

/**
 * Builds the material of a draw with the image and the normal map of the variation it shows. The caller holds the lock.
 *
 * @param model Live model.
 * @param material Index of the material.
 * @param state Draw state.
 * @return The material.
 */
static R_Material material_shown(const Model *model, uint32_t material, const R_ModelState *state) {
    R_Material out = model->materials[material];
    const Variations *shown = &model->variations[material];
    if (shown->count) {
        const uint32_t pick = variation_pick(shown, state);
        out.texture_index = shown->textures[pick];
        /* The weapon fills the view from a hand's length, where relief from a small image reads as noise. */
        const bool mapped = frame_lights.relief && !weapon_pass;
        out.normal_map = mapped ? shown->normals[pick] : 0u;
        if (variation_fades(shown, state))
            variation_fade(shown, state, mapped, &out);
    }
    return out;
}

/**
 * Tells whether any light of the frame reads the normals of a draw. The caller holds the lock.
 *
 * @param material Material of the draw.
 * @param state Draw state.
 * @return True when the draw needs normals.
 */
static bool draw_lit(const R_Material *material, const R_ModelState *state) {
    if (frame_lights.set.light_count > 0 || frame_lights.set.rig_on || material->normal_map != 0)
        return true;
    if (weapon_pass && frame_lights.weapon_lighting)
        return true;
    /* A preview shades itself by its own light, also in a frame that holds no other. The light behind it needs no shadows. */
    const bool shades = state->caster != 0 && frame_lights.casting;
    const bool own = shades || state->lights.rim > 0.0f;
    return state->preview && state->lights.enabled && own;
}

/**
 * Finds how the lights of the frame meet a draw. The caller holds the lock.
 *
 * @param model Live model.
 * @param p Part drawn.
 * @param material Material of the draw.
 * @param state Draw state.
 * @return What the draw takes from them.
 */
static DrawKind draw_kind(const Model *model, const ModelPart *p, const R_Material *material, const R_ModelState *state) {
    const bool world = !state->overlay && !state->preview;
    DrawKind kind = {.lit = draw_lit(material, state),
                     .linear = frame_lights.level != nullptr && world,
                     .leveled = frame_lights.set.rig_on && world,
                     .solid = blend_of(state, model->states[p->material].blend_mode) == R_BLEND_NONE};
    /* A clear part of a pickup takes no light of the level, so it keeps the shade of the original. Its bare paint would show as
     * if under full light, a pale pane in a dark room. Under a rig a textured surface keeps that shade too: the shader takes its
     * hue and its dark corners from it and all brightness from the rig. A level with a light profile holds both in its bake. */
    const bool pane = state->pickup && !kind.solid;
    const bool textured = model->variations[p->material].count != 0;
    const bool matte = !kind.linear && textured && mix_plain(state);
    const bool shaded = pane || matte;
    kind.painted = kind.leveled && !shaded;
    return kind;
}

/**
 * Places the vertices of a draw in the world. The caller holds the lock.
 *
 * @param model Live model.
 * @param part Index of the part.
 * @param at The placement.
 * @param state Draw state.
 * @param kind How the lights meet the draw.
 * @param out Receives the vertices.
 * @return True, or false when memory ran out.
 */
static bool draw_mesh(const Model *model, uint32_t part, const Placement *at, const R_ModelState *state,
                      const DrawKind *kind, DrawMesh *out) {
    const ModelPart *p = &model->parts[part];
    *out = (DrawMesh){0};
    out->vertices = arena_alloc((size_t)p->vertex_count * sizeof *out->vertices);
    if (kind->lit)
        out->normals = arena_alloc((size_t)p->vertex_count * sizeof *out->normals);
    const bool no_normals = kind->lit && !out->normals;
    if (!out->vertices || no_normals)
        return false;
    part_place(p, at, state, kind->painted, out->vertices, out->normals);
    return true;
}

/**
 * Remembers the matrix the walls of the level are drawn with in the active view. The caller holds the lock.
 *
 * @param state Draw state.
 */
static void view_world_keep(const R_ModelState *state) {
    if (!state->level || state->overlay || state->preview)
        return;
    View *view = active_player >= 0 ? view_of(active_player) : nullptr;
    if (!view || view->world_current)
        return;
    R_MatrixMultiply(view->world, view->projection, view->modelview);
    view->has_world = view->world_current = true;
}

/**
 * Counts a draw of a preview to its body. The caller holds the lock.
 *
 * @param state Draw state.
 * @param vertices Vertices in the world.
 * @param count Their number.
 * @param solid True when nothing shows through the draw.
 * @param use Receives the body.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int preview_use(const R_ModelState *state, const R_Vertex *vertices, uint32_t count, bool solid, BodyUse *use) {
    if (!solid) {
        use->body = body_find(state->caster);
    } else {
        const int noted = preview_note(state, vertices, count, &use->body);
        if (noted != MOTECH_OK)
            return noted;
        ShadowBody *own = &bodies[use->body - 1u];
        if (own->own_light != 0 && own->player == active_player) {
            own->casts = true;
            use->caster = (uint32_t)use->body;
        }
    }
    use->own_light = use->body != 0 ? bodies[use->body - 1u].own_light : 0u;
    return MOTECH_OK;
}

/**
 * Counts a draw of the world to its body. The caller holds the lock.
 *
 * @param state Draw state.
 * @param vertices Vertices in the world.
 * @param count Their number.
 * @param solid True when nothing shows through the draw.
 * @param use Receives the body.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int world_use(const R_ModelState *state, const R_Vertex *vertices, uint32_t count, bool solid, BodyUse *use) {
    /* The weapon in the hand is a body of its own beside the fighter that holds it. */
    const uint64_t key = weapon_pass ? ~state->caster : state->caster;
    if (!solid) {
        use->body = body_find(key);
        return MOTECH_OK;
    }
    const int noted = body_note(key, vertices, count, &use->body);
    if (noted != MOTECH_OK)
        return noted;
    ShadowBody *own = &bodies[use->body - 1u];
    own->weapon = weapon_pass;
    own->pickup = state->pickup;
    own->elevated = own->elevated || elevated_draws;
    if (frame_lights.casting && !weapon_pass && own->player == active_player) {
        own->casts = true;
        use->caster = (uint32_t)use->body;
    }
    return MOTECH_OK;
}

/**
 * Finds the platform of the level that a draw is a piece of. The caller holds the lock.
 *
 * @param state Draw state.
 * @return Its number, counted from 1, or 0.
 */
static uint32_t hang_of(const R_ModelState *state) {
    const R_LevelLight *level = frame_lights.level;
    const bool world = !state->overlay && !state->preview;
    if (!level || !level->hangs.of || !world)
        return 0;
    const bool piece = state->bake != 0 && state->bake <= level->bake.piece_count;
    return state->level && piece ? level->hangs.of[state->bake - 1u] : 0u;
}

/**
 * Counts a draw of a still platform of the level to the body that all its pieces make. It stays a wall, with its light in the bake.
 * The caller holds the lock.
 *
 * @param platform Number of the platform, counted from 1.
 * @param vertices Vertices in the world.
 * @param count Their number.
 * @param use Receives the caster and no body.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int hang_use(uint32_t platform, const R_Vertex *vertices, uint32_t count, BodyUse *use) {
    /* Neither the address of an actor nor its complement, the key of a weapon, has this bit alone at its top. */
    static constexpr uint64_t PLATFORM_KEY = UINT64_C(1) << 63u;
    size_t body = 0;
    const int noted = body_note(PLATFORM_KEY | platform, vertices, count, &body);
    if (noted != MOTECH_OK)
        return noted;
    ShadowBody *own = &bodies[body - 1u];
    own->drop = frame_lights.level->hangs.drops[platform - 1u];
    if (own->player == active_player) {
        own->casts = true;
        use->caster = (uint32_t)body;
    }
    return MOTECH_OK;
}

/**
 * Tells whether a draw is part of a body. The viewer's own weapon and a see through part cast nothing. A pickup is a body only
 * where the level lights it.
 *
 * @param state Draw state.
 * @param kind How the lights meet the draw.
 * @return True for a part of a body.
 */
static bool draw_bodily(const R_ModelState *state, const DrawKind *kind) {
    const bool worn = !state->pickup || kind->leveled;
    return state->caster != 0 && worn;
}

/**
 * Counts a draw to the body it belongs to. A preview casts on itself alone. The caller holds the lock.
 *
 * @param state Draw state.
 * @param kind How the lights meet the draw.
 * @param vertices Vertices in the world.
 * @param count Their number.
 * @param use Receives the body, which stays empty for a draw of none.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int body_use(const R_ModelState *state, const DrawKind *kind, const R_Vertex *vertices, uint32_t count,
                    BodyUse *use) {
    const uint32_t platform = kind->lit && kind->solid && frame_lights.casting ? hang_of(state) : 0u;
    if (platform != 0)
        return hang_use(platform, vertices, count, use);
    if (!kind->lit || state->caster == 0)
        return MOTECH_OK;
    if (state->preview) {
        const bool shades = !weapon_pass && frame_lights.casting;
        return shades ? preview_use(state, vertices, count, kind->solid, use) : MOTECH_OK;
    }
    const bool wanted = frame_lights.casting || kind->linear;
    if (state->overlay || !wanted || !draw_bodily(state, kind))
        return MOTECH_OK;
    return world_use(state, vertices, count, kind->solid, use);
}

/**
 * Gives a draw its vertices in the world: those of a view before it when it placed the same, else its own. The caller holds the
 * lock.
 *
 * @param model Live model.
 * @param part Index of the part.
 * @param at The placement.
 * @param state Draw state.
 * @param kind How the lights meet the draw.
 * @param moves True when the pose moved since the tick before, so every picture places the vertices again.
 * @param out Receives the vertices.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int mesh_give(const Model *model, uint32_t part, const Placement *at, const R_ModelState *state, const DrawKind *kind,
                     bool moves, DrawMesh *out) {
    const ModelPart *p = &model->parts[part];
    Motion *placed = moves ? motion_like(p, at, state, kind->painted, kind->lit) : nullptr;
    if (placed) {
        *out = (DrawMesh){.vertices = placed->vertices, .normals = kind->lit ? placed->normals : nullptr, .motion = placed};
        return MOTECH_OK;
    }
    if (!draw_mesh(model, part, at, state, kind, out))
        return fail(MOTECH_ERR_NOMEM, "no memory for the placed vertices");
    if (!moves)
        return MOTECH_OK;
    out->motion = motion_keep(p, at, state, kind->painted, out->vertices, out->normals);
    return out->motion ? MOTECH_OK : fail(MOTECH_ERR_NOMEM, "no memory for the motion of the draw");
}

/**
 * Gives a draw the light around it: that of a view before it when the same vertices, body and light of the game gave it, else its
 * own. The light does not depend on who looks. The caller holds the lock.
 *
 * @param mesh The vertices of the draw.
 * @param count Their number.
 * @param body Number of the body it belongs to, or 0.
 * @param state Draw state.
 * @return The light, or nullptr when memory ran out.
 */
static const R_BodyLight *light_give(const DrawMesh *mesh, uint32_t count, size_t body, const R_ModelState *state) {
    /* A part of the level has its light in the bake, so the light of the room is for the other models alone. */
    static const R_LightState none = {0};
    Motion *motion = mesh->motion;
    /* A painted draw shares the vertices of one under another light of the game. */
    const bool kept = motion && memcmp(&motion->state.lights, &state->lights, sizeof state->lights) == 0;
    if (kept && motion->light && motion->light_body == body)
        return motion->light;
    const R_BodyLight *light = body_light_of(mesh->vertices, count, body, state->level ? &none : &state->lights);
    if (kept) {
        motion->light = light;
        motion->light_body = body;
    }
    return light;
}

/**
 * Submits a draw, and has the vertices that several views share checked by the first pass alone. The caller holds the lock.
 *
 * @param args What to draw. Every view draws the part with the same indices.
 * @param motion The moving draw that holds the vertices, or nullptr.
 * @return The result of submit.
 */
static int submit_shared(DrawArgs *args, Motion *motion) {
    if (!motion)
        return submit(args);
    args->checked = motion->sound ? R_CHECKED_MESH : R_CHECKED_NONE;
    const int status = submit(args);
    /* A draw that no light reads leaves the normals unchecked. */
    const bool whole = args->normals || !motion->normals;
    if (status == MOTECH_OK && whole)
        motion->sound = true;
    return status;
}

/**
 * Places the vertices of one part in the world, shades them and draws them. The caller holds the lock.
 *
 * @param model Live model.
 * @param part Index of the part.
 * @param at The placement, which covers every bone it names.
 * @param state Draw state.
 * @return MOTECH_OK, MOTECH_ERR_NOMEM or the failure of submit.
 */
static int draw_moving(const Model *model, uint32_t part, const Placement *at, const R_ModelState *state) {
    const ModelPart *p = &model->parts[part];
    lights_fill();
    const R_Material material = material_shown(model, p->material, state);
    const DrawKind kind = draw_kind(model, p, &material, state);
    DrawMesh mesh;
    /* A level prop stands still, and so does a model whose vertex light the game computed for the place it stands in. */
    const bool moves = at->before && !state->level && !state->vertex_light;
    const int given = mesh_give(model, part, at, state, &kind, moves, &mesh);
    if (given != MOTECH_OK)
        return given;
    view_world_keep(state);
    BodyUse use = {0};
    const int noted = body_use(state, &kind, mesh.vertices, p->vertex_count, &use);
    if (noted != MOTECH_OK)
        return noted;
    /* The bones of one part share their handedness, so the first vertex speaks for all. */
    const bool mirrored = at->mirrored[at->bones ? at->bones[0] : 0u] != 0;
    const bool bodily = draw_bodily(state, &kind) && !elevated_draws;
    const uint32_t lip_indices = state->level ? 0u : p->lip_index_count;
    DrawArgs args = {.vertices = mesh.vertices,
                     .caster = use.caster,
                     .own_light = use.own_light,
                     .normals = (const float(*)[3])mesh.normals,
                     .indices = p->indices,
                     .vertex_count = p->vertex_count,
                     .index_count = p->index_count + lip_indices,
                     .material = &material,
                     .base = &model->states[p->material],
                     .sky = false,
                     .state = state,
                     .inward = p->mirrored && mirrored,
                     .mirrored = mirrored,
                     .body = model->bone_count != 0 || bodily,
                     .moves = moves};
    if (kind.linear) {
        args.body_light = light_give(&mesh, p->vertex_count, use.body, state);
        if (!args.body_light)
            return fail(MOTECH_ERR_NOMEM, "no memory for the light of a draw");
    }
    return submit_shared(&args, mesh.motion);
}

/**
 * Draws one part of a registered model with one matrix. The caller holds the lock.
 *
 * @param model Live model.
 * @param part Index of the part.
 * @param pose Matrix the part is drawn with, column major, and the one of the tick before.
 * @param state Draw state.
 * @return MOTECH_OK or the failure of draw_moving.
 */
static int draw_part(const Model *model, uint32_t part, const Pose *pose, const R_ModelState *state) {
    const uint8_t mirrored = mirrors(pose->curr) ? 1u : 0u;
    const Placement at = {.bones = nullptr, .matrices = &pose->curr, .before = pose->moved ? &pose->prev : nullptr, .count = 1,
                          .mirrored = &mirrored};
    return draw_moving(model, part, &at, state);
}

/**
 * Draws one skinned or articulated part of a registered model. The part is placed by the matrix of its bone. A state with
 * an owner draws the newest pose the owner published for that bone (R_INTERP_ACTOR_BONE, sub = bone), and the bones the
 * caller passed only have to cover the part's bone.
 *
 * @param model Registered model handle.
 * @param part Part index within the model.
 * @param bones Array of column-major 4x4 bone matrices, which are the final skinning matrices.
 * @param bone_count Number of matrices in bones.
 * @param state Draw state, lighting, fog, and interpolation owner key.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad argument or a refused pass, MOTECH_ERR_NOT_FOUND for an unknown model,
 *         a missing view or an owner that published no pose, or MOTECH_ERR_NOMEM.
 */
static int draw_part_skinned(const Model *model, uint32_t part, const float (*bones)[16], uint32_t bone_count,
                             const R_ModelState *state) {
    const ModelPart *p = &model->parts[part];
    const size_t bytes = (size_t)bone_count * sizeof(float[16]);
    float (*world_bones)[16] = arena_alloc(bytes);
    float (*before)[16] = arena_alloc(bytes);
    uint8_t *mirrored = arena_alloc((size_t)bone_count);
    if (!world_bones || !before || !mirrored)
        return fail(MOTECH_ERR_NOMEM, "no memory for the bone matrices");
    /* A bone no vertex of the part names keeps zeros. */
    memset(world_bones, 0, bytes);
    memset(before, 0, bytes);
    memset(mirrored, 0, (size_t)bone_count);
    bool moved = false;
    for (uint32_t i = 0; i < p->used_count; ++i) {
        const uint32_t b = p->used[i];
        if (b >= bone_count)
            return fail(MOTECH_ERR_INVALID, "the bones do not cover a vertex bone of the part");
        if (!all_finite(bones[b], 16))
            return fail(MOTECH_ERR_INVALID, "a bone matrix is not finite");
        Pose pose;
        const int status = pose_for(state->owner, R_INTERP_ACTOR_BONE, b, bones[b], &pose);
        if (status != MOTECH_OK)
            return status;
        memcpy(world_bones[b], pose.curr, sizeof world_bones[b]);
        memcpy(before[b], pose.moved ? pose.prev : pose.curr, sizeof before[b]);
        moved = moved || pose.moved;
        mirrored[b] = mirrors(world_bones[b]) ? 1u : 0u;
    }
    const Placement at = {.bones = p->bones, .matrices = (const float(*)[16])world_bones,
                          .before = moved ? (const float(*)[16])before : nullptr, .count = bone_count, .mirrored = mirrored};
    return draw_moving(model, part, &at, state);
}

int R_ModelDraw(R_ModelHandle model, uint32_t part, const float (*bones)[16], uint32_t bone_count,
                const R_ModelState *state) {
    if (!surface_ok(state) || !variation_ok(state) || !bones)
        return fail(MOTECH_ERR_INVALID, "a model draw needs a state, a known texture variation and bones");
    if (state->level && state->bake != 0)
        return fail(MOTECH_ERR_INVALID, "a baked level prop is drawn by R_World");
    pthread_mutex_lock(&lock);
    const Model *m = model_at(model);
    int status = MOTECH_OK;
    if (!framing_known(state)) {
        status = fail(MOTECH_ERR_INVALID, "a model draw needs a sound view, fog and light");
    } else if (!m) {
        status = fail(MOTECH_ERR_NOT_FOUND, "the model handle is not registered");
    } else if (part >= m->part_count) {
        status = fail(MOTECH_ERR_INVALID, "the part index is outside the model");
    } else if (!vertex_light_ok(m, state)) {
        status = fail(MOTECH_ERR_INVALID, "the vertex light does not cover the lit vertices of the model");
    } else if (frame_unseen) {
        status = MOTECH_OK;
    } else if (m->parts[part].bones != nullptr) {
        status = draw_part_skinned(m, part, bones, bone_count, state);
    } else if (m->parts[part].bone >= bone_count) {
        status = fail(MOTECH_ERR_INVALID, "the bones do not cover the bone of the part");
    } else if (!all_finite(bones[m->parts[part].bone], 16)) {
        status = fail(MOTECH_ERR_INVALID, "a bone matrix is not finite");
    } else {
        Pose pose;
        status = pose_for(state->owner, R_INTERP_ACTOR_BONE, m->parts[part].bone, bones[m->parts[part].bone], &pose);
        if (status == MOTECH_OK)
            status = draw_part(m, part, &pose, state);
    }
    pthread_mutex_unlock(&lock);
    return status;
}

/**
 * Draws all parts of a static registered model under one world transform. A state with an owner draws the newest pose the
 * owner published (R_INTERP_SIMPLE, sub 0).
 *
 * @param model Registered model handle.
 * @param world Column-major 4x4 world transform matrix.
 * @param state Draw state, lighting, fog, and interpolation owner key.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad argument or a refused pass, MOTECH_ERR_NOT_FOUND for an unknown model,
 *         a missing view or an owner that published no pose, or MOTECH_ERR_NOMEM.
 */
int R_ModelDrawStatic(R_ModelHandle model, const float world[16], const R_ModelState *state) {
    const bool bad_state = !state_ok(state) || !variation_ok(state);
    if (bad_state || !world || !all_finite(world, 16))
        return fail(MOTECH_ERR_INVALID, "a static model draw needs a state, a known texture variation and a finite world matrix");
    if (state->level && state->bake != 0)
        return fail(MOTECH_ERR_INVALID, "a baked level prop is drawn by R_World");
    pthread_mutex_lock(&lock);
    const Model *m = model_at(model);
    int status = MOTECH_OK;
    Pose pose = {0};
    if (!m)
        status = fail(MOTECH_ERR_NOT_FOUND, "the model handle is not registered");
    else if (!vertex_light_ok(m, state))
        status = fail(MOTECH_ERR_INVALID, "the vertex light does not cover the lit vertices of the model");
    else if (!frame_unseen)
        status = pose_for(state->owner, R_INTERP_SIMPLE, 0, world, &pose);
    const bool drawn = !frame_unseen && m;
    for (uint32_t i = 0; status == MOTECH_OK && drawn && i < m->part_count; ++i)
        status = draw_part(m, i, &pose, state);
    pthread_mutex_unlock(&lock);
    return status;
}

/**
 * Copies caller vertices into the frame arena with the triangle list of a strip or a fan.
 *
 * @param vertices Caller vertices.
 * @param count Number of vertices, at least 3.
 * @param fan True for a fan around vertex 0, false for a strip.
 * @param out_vertices Receives the arena copy.
 * @param out_indices Receives the arena index list.
 * @param out_index_count Receives the number of indices.
 * @return True on success.
 */
static bool strip_copy(const R_Vertex *vertices, uint32_t count, bool fan, R_Vertex **out_vertices,
                       uint32_t **out_indices, uint32_t *out_index_count) {
    const size_t triangles = (size_t)count - 2u;
    R_Vertex *copy = arena_alloc((size_t)count * sizeof *copy);
    uint32_t *indices = arena_alloc(triangles * 3u * sizeof *indices);
    if (!copy || !indices)
        return false;
    memcpy(copy, vertices, (size_t)count * sizeof *copy);
    for (size_t t = 0; t < triangles; ++t) {
        if (fan) {
            indices[t * 3 + 0] = 0;
            indices[t * 3 + 1] = (uint32_t)t + 1u;
            indices[t * 3 + 2] = (uint32_t)t + 2u;
        } else {
            /* Every second triangle of a strip flips so all of them keep one winding. */
            indices[t * 3 + 0] = (uint32_t)t;
            indices[t * 3 + 1] = (uint32_t)t + 1u + (uint32_t)(t & 1u);
            indices[t * 3 + 2] = (uint32_t)t + 2u - (uint32_t)(t & 1u);
        }
    }
    *out_vertices = copy;
    *out_indices = indices;
    *out_index_count = (uint32_t)(triangles * 3u);
    return true;
}

/**
 * Checks the vertices of a ribbon or a sky fan.
 *
 * @param vertices Caller vertices.
 * @param count Number of vertices.
 * @return True when there are at least three and all are finite.
 */
static bool strip_ok(const R_Vertex *vertices, uint32_t count) {
    /* A strip or fan of count vertices takes three indices for each of count - 2 triangles, counted in 32 bits. */
    if (!vertices || count < 3 || count - 2u > R_MODEL_LIMIT / 3u)
        return false;
    for (uint32_t i = 0; i < count; ++i)
        if (!all_finite(vertices[i].position, 3) || !all_finite(vertices[i].color, 4) || !all_finite(vertices[i].uv, 2))
            return false;
    return true;
}

/**
 * Draws a dynamic particle or effect ribbon strip. With an owner the vertices are in the owner's space and the owner's
 * published pose (R_INTERP_RIBBON, sub 0) places them. Without one the vertices are in world space.
 *
 * @param vertices Vertex array forming the ribbon as a triangle strip.
 * @param count Number of vertices, at least 3.
 * @param material Registered material handle.
 * @param state Draw state, fog, and interpolation owner key.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad argument or a refused pass, MOTECH_ERR_NOT_FOUND for an unknown material,
 *         a missing view or an owner that published no pose, or MOTECH_ERR_NOMEM.
 */
int R_RibbonDraw(const R_Vertex *vertices, uint32_t count, R_MaterialHandle material, const R_ModelState *state) {
    if (!state_ok(state) || !strip_ok(vertices, count))
        return fail(MOTECH_ERR_INVALID, "a ribbon needs a state and at least three finite vertices");
    R_MaterialSpec spec;
    if (!R_MaterialFromHandle(material, &spec))
        return fail(MOTECH_ERR_NOT_FOUND, "the ribbon material is not registered");
    R_Material surface = {.texture_index = spec.texture,
                          .wrap_u = spec.state.sampler.wrap_u,
                          .wrap_v = spec.state.sampler.wrap_v,
                          .filter = spec.state.sampler.filter,
                          .alpha_mode = R_ALPHA_OPAQUE,
                          .alpha_cutoff = spec.state.alpha_cutoff};
    if (state->play.rate > 0.0f && !R_TexturesHeld(state->play.images, 3))
        return fail(MOTECH_ERR_NOT_FOUND, "the ribbon plays a texture the registry does not hold");
    pthread_mutex_lock(&lock);
    if (frame_unseen) {
        pthread_mutex_unlock(&lock);
        return MOTECH_OK;
    }
    if (state->play.rate > 0.0f && texture_interp)
        R_MaterialPlay(&surface, &state->play);
    R_Vertex *copy = nullptr;
    uint32_t *indices = nullptr;
    uint32_t index_count = 0;
    float identity[16];
    Pose pose;
    R_MatrixIdentity(identity);
    int status = pose_for(state->owner, R_INTERP_RIBBON, 0, identity, &pose);
    if (status == MOTECH_OK && !strip_copy(vertices, count, false, &copy, &indices, &index_count))
        status = fail(MOTECH_ERR_NOMEM, "no memory for the ribbon");
    if (status == MOTECH_OK) {
        for (uint32_t i = 0; i < count; ++i)
            place(pose.curr, copy[i].position, copy[i].position);
        const DrawArgs args = {.vertices = copy, .normals = nullptr, .indices = indices, .vertex_count = count,
                               .index_count = index_count, .material = &surface, .base = &spec.state, .sky = false,
                               .state = state};
        status = submit(&args);
    }
    pthread_mutex_unlock(&lock);
    return status;
}

/**
 * Tints a sky from the atmosphere's horizon colour to its top colour by how high each vertex stands.
 *
 * @param vertices Sky vertices around the eye.
 * @param count Number of vertices.
 */
static void sky_tint(R_Vertex *vertices, uint32_t count) {
    R_Rig rig;
    if (R_LightsMode() != R_LIGHT_MODE_DYNAMIC || !R_RigSnapshot(&rig))
        return;
    for (uint32_t i = 0; i < count; ++i) {
        const float *p = vertices[i].position;
        const float length = sqrtf(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
        const float up = length > 1e-6f ? fminf(fmaxf(p[1] / length, 0.0f), 1.0f) : 0.0f;
        for (int k = 0; k < 3; ++k)
            vertices[i].color[k] *= rig.sky_horizon[k] + (rig.sky_top[k] - rig.sky_horizon[k]) * up;
    }
}

/**
 * Draws a native sky fan with a registered sky texture. The sky keeps the rotation of the view and none of its
 * translation, and writes no depth, so draw it before the world.
 *
 * @param fan Vertex array forming the sky as a triangle fan around vertex 0.
 * @param count Number of vertices, at least 3.
 * @param texture Registered sky texture handle, or R_TEXTURE_NONE for a flat sky.
 * @param state Draw state and fog.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad argument or a refused pass, MOTECH_ERR_NOT_FOUND without a view, or
 *         MOTECH_ERR_NOMEM.
 */
int R_SkyDraw(const R_Vertex *fan, uint32_t count, R_TextureHandle texture, const R_ModelState *state) {
    if (!state_ok(state) || !strip_ok(fan, count))
        return fail(MOTECH_ERR_INVALID, "a sky needs a state and at least three finite vertices");
    const R_Material surface = {.texture_index = texture,
                                .wrap_u = R_WRAP_REPEAT,
                                .wrap_v = R_WRAP_CLAMP,
                                .filter = R_FILTER_LINEAR,
                                .alpha_mode = R_ALPHA_OPAQUE,
                                .alpha_cutoff = 0.0f};
    const R_DrawState base = R_DrawStateFromMaterial(&surface);
    pthread_mutex_lock(&lock);
    if (frame_unseen) {
        pthread_mutex_unlock(&lock);
        return MOTECH_OK;
    }
    R_Vertex *copy = nullptr;
    uint32_t *indices = nullptr;
    uint32_t index_count = 0;
    int status = MOTECH_OK;
    if (!strip_copy(fan, count, true, &copy, &indices, &index_count))
        status = fail(MOTECH_ERR_NOMEM, "no memory for the sky");
    if (status == MOTECH_OK) {
        sky_tint(copy, count);
        const DrawArgs args = {.vertices = copy, .normals = nullptr, .indices = indices, .vertex_count = count,
                               .index_count = index_count, .material = &surface, .base = &base, .sky = true,
                               .state = state};
        status = submit(&args);
    }
    pthread_mutex_unlock(&lock);
    return status;
}

/**
 * Finds the part of a live model. The caller holds the lock.
 *
 * @param handle Registered model.
 * @param part Index of the part.
 * @param model Receives the model.
 * @return The part, or nullptr for an unknown model or part.
 */
static const ModelPart *static_part(R_ModelHandle handle, uint32_t part, const Model **model) {
    *model = model_at(handle);
    return *model && part < (*model)->part_count ? &(*model)->parts[part] : nullptr;
}

/**
 * Gives the light of the level that a build of the static mesh goes by: the one a frame draws with. The caller holds the
 * lock.
 *
 * @return The light, or nullptr.
 */
static const R_LevelLight *level_now(void) {
    R_LightFrame lf;
    memset(&lf, 0, sizeof lf);
    R_LightsSnapshot(&lf);
    return lf.mode == R_LIGHT_MODE_DYNAMIC ? R_LevelLightGet() : nullptr;
}

int R_ModelStaticCheck(R_ModelHandle model, uint32_t part, const float world[16], const R_ModelState *look) {
    const bool drawn = state_ok(look) && variation_ok(look);
    if (!drawn || !world || !all_finite(world, 16))
        return fail(MOTECH_ERR_INVALID, "a still prop needs a state, a known texture variation and a finite world matrix");
    pthread_mutex_lock(&lock);
    const Model *m = nullptr;
    const ModelPart *p = static_part(model, part, &m);
    int status = MOTECH_OK;
    if (!m)
        status = fail(MOTECH_ERR_NOT_FOUND, "the model handle is not registered");
    else if (!p || p->bones || p->index_count < 3u)
        status = fail(MOTECH_ERR_INVALID, "a still prop needs a part of the model with faces and no bones");
    else if (!vertex_light_ok(m, look))
        status = fail(MOTECH_ERR_INVALID, "the vertex light does not cover the lit vertices of the model");
    pthread_mutex_unlock(&lock);
    return status;
}

void R_ModelStaticFree(R_ModelStaticMesh *mesh) {
    if (!mesh)
        return;
    free(mesh->vertices);
    free(mesh->indices);
    *mesh = (R_ModelStaticMesh){0};
}

/**
 * Writes the vertices and the triangles of a static mesh.
 *
 * @param p Its part.
 * @param world Matrix that places it.
 * @param places Where each corner lies in the baked images, or nullptr for a part that is not baked.
 * @param out Mesh whose arrays have room for its counts.
 */
static void static_fill(const ModelPart *p, const float world[16], const float (*places)[2], R_ModelStaticMesh *out) {
    for (uint32_t v = 0; v < out->vertex_count; ++v) {
        /* A vertex of a wall can have two places in the images, so a baked part has one for each corner. */
        const uint32_t from = places ? p->indices[v] : v;
        const R_Vertex *source = &p->vertices[from];
        MoTechSceneVertex *to = &out->vertices[v];
        float position[3], normal[3];
        R_WeldPlace(world, source->position, position);
        turn(world, p->mirrored && out->mirrored ? p->mirrored[from] : p->normals[from], normal);
        *to = (MoTechSceneVertex){.position = {position[0], position[1], position[2]},
                                  .normal = {normal[0], normal[1], normal[2]},
                                  .u = source->uv[0],
                                  .v = source->uv[1]};
        memcpy(to->color, source->color, sizeof to->color);
        if (places) {
            to->color[0] = places[v][0];
            to->color[1] = places[v][1];
        }
    }
    for (uint32_t i = 0; i < out->index_count; ++i)
        out->indices[i] = places ? i : p->indices[i];
}

int R_ModelStaticBuild(R_ModelHandle model, uint32_t part, const float world[16], const R_ModelState *look,
                       R_ModelStaticMesh *out) {
    *out = (R_ModelStaticMesh){0};
    pthread_mutex_lock(&lock);
    const Model *m = nullptr;
    const ModelPart *p = static_part(model, part, &m);
    if (!p) {
        pthread_mutex_unlock(&lock);
        return fail(MOTECH_ERR_NOT_FOUND, "the part of a still prop is gone");
    }
    const R_LevelLight *level = level_now();
    /* A self lit surface takes nothing from the bake and its colour is its light, so no place in the images goes there. */
    const Pack_LightPiece *piece = mix_shaded(look->mix) ? baked_piece(m, look, level) : nullptr;
    const float (*places)[2] = nullptr;
    int status = MOTECH_OK;
    if (piece) {
        if (p->first_index > piece->corner_count || p->index_count > piece->corner_count - p->first_index)
            status = fail(MOTECH_ERR_INVALID, "a part lies outside its piece of the bake");
        else
            places = (const float (*)[2])level->bake.corners + piece->first_corner + p->first_index;
    }
    if (status == MOTECH_OK) {
        const bool mirrored = mirrors(world);
        *out = (R_ModelStaticMesh){.vertex_count = places ? p->index_count : p->vertex_count,
                                   .index_count = p->index_count,
                                   .mirrored = mirrored,
                                   .inward = p->mirrored && mirrored,
                                   .baked = places != nullptr};
        out->vertices = malloc((size_t)out->vertex_count * sizeof *out->vertices);
        out->indices = malloc((size_t)out->index_count * sizeof *out->indices);
        if (out->vertices && out->indices) {
            static_fill(p, world, places, out);
        } else {
            R_ModelStaticFree(out);
            status = fail(MOTECH_ERR_NOMEM, "no memory for the static mesh of a prop");
        }
    }
    pthread_mutex_unlock(&lock);
    return status;
}

int R_ModelStaticColors(R_ModelHandle model, uint32_t part, const float world[16], const R_ModelState *state, float *rgba,
                        uint32_t count) {
    pthread_mutex_lock(&lock);
    const Model *m = nullptr;
    const ModelPart *p = static_part(model, part, &m);
    int status = MOTECH_OK;
    if (!p) {
        status = fail(MOTECH_ERR_NOT_FOUND, "the part of a still prop is gone");
    } else if (count != p->vertex_count || !vertex_light_ok(m, state)) {
        status = fail(MOTECH_ERR_INVALID, "the light of a still prop does not cover its vertices");
    } else {
        lights_fill();
        const R_Material material = material_shown(m, p->material, state);
        const DrawKind kind = draw_kind(m, p, &material, state);
        for (uint32_t v = 0; v < count; ++v) {
            float *color = rgba + (size_t)v * 4u;
            memcpy(color, p->vertices[v].color, 4u * sizeof *color);
            if (!kind.painted)
                vertex_shade(p, v, world, state, color);
        }
    }
    pthread_mutex_unlock(&lock);
    return status;
}

/**
 * Turns the faces of a range to the side that they are lit on, as the shader turns its normals (R_Pass.rig_inward).
 *
 * @param d The range.
 * @return The box around them.
 */
static MoTechLightBox static_faces(const R_ModelStaticDraw *d) {
    const MoTechLightBox *at = &d->faces;
    if (!d->inward)
        return *at;
    return (MoTechLightBox){.low = {-at->high.x, -at->high.y, -at->high.z}, .high = {-at->low.x, -at->low.y, -at->low.z}};
}

/**
 * Records the pass of one range. The caller holds the lock.
 *
 * @param d The range.
 * @param m Its model.
 * @param p Its part.
 * @return As R_ModelStaticSubmit.
 */
static int static_pass(const R_ModelStaticDraw *d, const Model *m, const ModelPart *p) {
    static const R_LightState none = {0};
    const R_ModelState *state = d->state;
    lights_fill();
    const R_Material material = material_shown(m, p->material, state);
    const DrawKind kind = draw_kind(m, p, &material, state);
    view_world_keep(state);
    /* The two far corners of the box stand for the vertices, since a body and its light need no more than its bounds. */
    const R_Vertex corners[2] = {{.position = {d->box.low.x, d->box.low.y, d->box.low.z}},
                                 {.position = {d->box.high.x, d->box.high.y, d->box.high.z}}};
    BodyUse use = {0};
    const int noted = body_use(state, &kind, corners, 2u, &use);
    if (noted != MOTECH_OK)
        return noted;
    DrawArgs args = {.world_mesh = d->mesh,
                     .first_index = d->first_index,
                     .box = d->box,
                     .faces = static_faces(d),
                     .caster = use.caster,
                     .own_light = use.own_light,
                     .vertex_count = d->vertex_count,
                     .index_count = d->index_count,
                     .material = &material,
                     .base = &m->states[p->material],
                     .state = state,
                     .inward = d->inward,
                     .mirrored = d->mirrored,
                     .body = draw_bodily(state, &kind) && !elevated_draws,
                     .lit = kind.lit,
                     .baked = kind.linear && d->baked};
    if (kind.linear && !d->baked) {
        args.body_light = body_light_of(corners, 2u, use.body, &none);
        if (!args.body_light)
            return fail(MOTECH_ERR_NOMEM, "no memory for the light of a draw");
    }
    return submit(&args);
}

int R_ModelStaticSubmit(const R_ModelStaticDraw *draw) {
    pthread_mutex_lock(&lock);
    const Model *m = nullptr;
    const ModelPart *p = static_part(draw->model, draw->part, &m);
    int status = MOTECH_OK;
    if (!p)
        status = fail(MOTECH_ERR_NOT_FOUND, "the part of a still prop is gone");
    else if (!frame_unseen)
        status = static_pass(draw, m, p);
    pthread_mutex_unlock(&lock);
    return status;
}

uint64_t R_ModelLevelStamp(void) {
    pthread_mutex_lock(&lock);
    const R_LevelLight *level = level_now();
    const uint64_t stamp = level ? level->serial : 0u;
    pthread_mutex_unlock(&lock);
    return stamp;
}

uint64_t R_ModelShadeStamp(void) {
    pthread_mutex_lock(&lock);
    lights_fill();
    const uint64_t rig = frame_lights.set.rig_on ? 2u : 0u;
    const uint64_t relief = frame_lights.relief ? 4u : 0u;
    const uint64_t stamp = 1u | rig | relief;
    pthread_mutex_unlock(&lock);
    return stamp;
}

bool R_ModelFrameSkips(void) {
    pthread_mutex_lock(&lock);
    const bool skips = frame_unseen;
    pthread_mutex_unlock(&lock);
    return skips;
}

int R_ModelViewClip(float clip[16]) {
    pthread_mutex_lock(&lock);
    const View *view = active_player >= 0 ? view_of(active_player) : nullptr;
    if (view)
        memcpy(clip, view->clip, sizeof view->clip);
    pthread_mutex_unlock(&lock);
    return view ? MOTECH_OK : fail(MOTECH_ERR_NOT_FOUND, "no view was set before the draw");
}

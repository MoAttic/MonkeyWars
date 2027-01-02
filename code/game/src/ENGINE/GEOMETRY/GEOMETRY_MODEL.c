/**
 * @module Model registry: Pack_ModelLoad on Sys_Jobs and R_ModelRegister at load, so a draw reads nothing from the pack,
 * then R_ModelDraw per part.
 */
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "CAMERA/CAMERA_VIEW.H"
#include "COMMON/MODEL_RENDER.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "LIGHTING/LIT_MODEL.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "RENDER/GEOMETRY_PART_LIGHT.H"
#include "PORT/GAME_FAIL.H"

/* Whether the loaded level has distance fog. The level loader sets it from the level flags. */
extern int g_geometryFogEffectEnabled;

/* Game frames since the start. The animated textures step by it. */
extern uint32_t g_gameLoopFrameCount;

extern R_ModelState g_selectPreviewState;
extern Shared_ParticleLighting g_playerModelLighting[];
#include "assets/pack_model.h"
#include "motech/status.h"
#include "qcommon/com_rng.h"
#include "qcommon/com_threads.h"
#include "qcommon/com_tritree.h"
#include "renderer/r_interp.h"
#include "renderer/r_model.h"
#include "sys/sys_crash.h"
#include "sys/sys_jobs.h"
#include "qcommon/com_opaque.h"

/** Unpacks one packed matrix record into 16 floats. Defined by the matrix code of the game. */
extern void Graphu64_UnpackFixedMatrix(float *matrix, void *record);

/** Bytes of one packed matrix record. */
enum { GEOMETRY_MATRIX_RECORD_BYTES = 64 };

/** The last random image of a flickering material: the step it began and the game frame that shows it. */
typedef struct GeometryFlicker {
    uint8_t step;
    uint32_t frame;
    uint32_t image;
} GeometryFlicker;

/** One model of the registry. */
typedef struct GeometryEntry {
    uint32_t key;
    uint32_t object;
    uint32_t variant;
    bool loaded;
    Pack_Model pack;
    Geometry_Solid solid; /* pack for the sweeps */
    GeometryFlicker *flicker; /* one for each material of pack */
    R_ModelHandle handle;
    void *hitboxes;
    uint32_t hitbox_bytes;
    void *attachments;
    uint32_t attachment_bytes;
    bool watched; /* Geometry_ModelLook gave its handle away */
    uint8_t sweeps[2]; /* as in GeometryOpenModel */
} GeometryEntry;

/** One load job: the object and variant to read and where the result goes. */
typedef struct GeometryLoadJob {
    uint32_t object;
    uint32_t variant;
    Pack_Model model;
    Geometry_Solid solid;
    int status;
} GeometryLoadJob;

static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
static GeometryEntry **s_entries;
static size_t s_count;
static size_t s_capacity;
static GeometryEntry **s_slots; /* the entries by key, open addressing, at most half full */
static size_t s_slot_count;     /* a power of two */
static MoTechVfs *s_vfs;
static void (*s_released)(void);

void Geometry_ModelsWatch(void (*released)(void)) {
    s_released = released;
}

/**
 * Binds the virtual file system that Pack_ModelLoad reads models from.
 * @param vfs Mounted MoTech virtual file system.
 */
void Geometry_ModelsBind(MoTechVfs *vfs) {
    if (vfs == NULL)
        G_Fatal("Geometry_ModelsBind: no virtual file system");
    s_vfs = vfs;
}

/**
 * Returns the bound virtual file system.
 * @return The bound file system. Stops the game when none was bound.
 */
MoTechVfs *Geometry_ModelsVfs(void) {
    if (s_vfs == NULL)
        G_Fatal("Geometry_ModelsVfs: the virtual file system was never bound");
    return s_vfs;
}

/**
 * Finds the slot of a key: the one that holds its entry, or the empty one it goes to. The table has slots and the caller
 * holds the lock.
 * @param key Cartridge source key.
 * @return The slot.
 */
static GeometryEntry **slot_of(uint32_t key) {
    size_t at = ((size_t)key * 2654435769u >> 7u) & (s_slot_count - 1u);
    while (s_slots[at] != NULL && s_slots[at]->key != key)
        at = (at + 1u) & (s_slot_count - 1u);
    return &s_slots[at];
}

/**
 * Finds the entry of a key. The caller holds the lock.
 * @param key Cartridge source key.
 * @return The entry or null.
 */
static GeometryEntry *find_entry(uint32_t key) {
    return s_slot_count == 0 ? NULL : *slot_of(key);
}

/**
 * Puts every entry into a table of slots with room for one more. The caller holds the lock.
 * @return True, or false when memory ran out.
 */
static bool slots_grow(void) {
    if ((s_count + 1u) * 2u <= s_slot_count)
        return true;
    const size_t grown = s_slot_count ? s_slot_count * 2u : 128u;
    GeometryEntry **slots = (GeometryEntry **)calloc(grown, sizeof *slots);
    if (slots == NULL)
        return false;
    free((void *)s_slots);
    s_slots = slots;
    s_slot_count = grown;
    for (size_t i = 0; i < s_count; ++i)
        *slot_of(s_entries[i]->key) = s_entries[i];
    return true;
}

/**
 * Tells the registry which object index a cache source key names.
 * @param key Cartridge source key the cache requests the model by.
 * @param object_index Portable 0 based object index in root group 0.
 */
void Geometry_ModelKeyRegisterVariant(uint32_t key, uint32_t object_index, uint32_t variant_index) {
    pthread_mutex_lock(&s_lock);
    GeometryEntry *entry = find_entry(key);
    if (entry != NULL) {
        const uint32_t known_obj = entry->object;
        const uint32_t known_var = entry->variant;
        pthread_mutex_unlock(&s_lock);
        if (known_obj != object_index || known_var != variant_index)
            G_Fatal("Geometry_ModelKeyRegisterVariant: key %u names object %u:%u and object %u:%u", key, known_obj,
                    known_var, object_index, variant_index);
        return;
    }
    if (s_count == s_capacity) {
        const size_t grown = s_capacity ? s_capacity * 2u : 64u;
        GeometryEntry **moved = (GeometryEntry **)realloc((void *)s_entries, grown * sizeof *moved);
        if (moved == NULL) {
            pthread_mutex_unlock(&s_lock);
            G_Fatal("Geometry_ModelKeyRegisterVariant: out of memory");
        }
        s_entries = moved;
        s_capacity = grown;
    }
    entry = calloc(1, sizeof *entry);
    if (entry == NULL || !slots_grow()) {
        pthread_mutex_unlock(&s_lock);
        G_Fatal("Geometry_ModelKeyRegisterVariant: out of memory");
    }
    entry->key = key;
    entry->object = object_index;
    entry->variant = variant_index;
    s_entries[s_count++] = entry;
    *slot_of(key) = entry;
    pthread_mutex_unlock(&s_lock);
}

void Geometry_ModelKeyRegister(uint32_t key, uint32_t object_index) {
    Geometry_ModelKeyRegisterVariant(key, object_index, 0u);
}

/**
 * Notes which sweeps of a draw have a part of a model.
 * @param entry Entry whose pack is there.
 */
static void sweeps_note(GeometryEntry *entry) {
    entry->sweeps[0] = entry->sweeps[1] = 0;
    for (uint32_t part = 0; part < entry->pack.part_count; ++part)
        for (int solid = 0; solid < 2; ++solid)
            entry->sweeps[solid] |= (uint8_t)(1u << (uint32_t)Geometry_PartSweep(entry->pack.parts[part].flags, solid != 0));
}

void Geometry_SolidFree(Geometry_Solid *solid) {
    for (uint32_t part = 0; solid->trees != NULL && part < solid->model->part_count; ++part)
        Com_TriTreeFree(&solid->trees[part]);
    free(solid->trees);
    *solid = (Geometry_Solid){0};
}

Geometry_Solid Geometry_SolidMake(const Pack_Model *model) {
    Com_TriTree *trees = calloc((size_t)model->part_count + 1u, sizeof *trees);
    bool made = trees != NULL;
    Geometry_Solid solid = {.model = model, .trees = trees};
    for (uint32_t part = 0; made && part < model->part_count; ++part) {
        const Pack_ModelPart *of = &model->parts[part];
        Com_TriMesh mesh = {0};
        if (of->index_count != 0)
            mesh = (Com_TriMesh){.positions = model->vertices->position,
                                 .stride = sizeof *model->vertices,
                                 .indices = model->indices + of->first_index,
                                 .triangles = of->index_count / 3u};
        made = Com_TriTreeBuild(&solid.trees[part], &mesh);
        if (made)
            Com_TriTreeReach(solid.reach, &solid.trees[part]);
    }
    if (!made)
        /* invariant: the boxes take under 100 bytes a triangle, and that little memory is always there */
        G_Fatal("Geometry_SolidMake: out of memory for %u parts", model->part_count);
    return solid;
}

/** Gives a loaded pack and its solid mesh to an entry. The caller holds the lock. */
static void entry_take(GeometryEntry *entry, const Pack_Model *pack, const Geometry_Solid *solid) {
    entry->pack = *pack;
    entry->solid = *solid;
    entry->solid.model = &entry->pack; /* the pack has moved into the entry */
}

/**
 * Sys_Jobs body: reads one model from the pack.
 * @param context A GeometryLoadJob.
 */
static void load_run(void *context) {
    GeometryLoadJob *job = context;
    job->status = Pack_ModelLoadVariant(Geometry_ModelsVfs(), job->object, job->variant, &job->model);
    if (job->status == MOTECH_OK)
        job->solid = Geometry_SolidMake(&job->model);
}

/**
 * Loads the model of a registered key through Pack_ModelLoadVariant as one Sys_Jobs job, waits for it and registers it
 * with the renderer, which reads its images. A level loads many models in one tick, so each one is reported to the hang
 * watchdog as progress.
 * @param key Cartridge source key.
 */
void Geometry_ModelLoad(uint32_t key) {
    pthread_mutex_lock(&s_lock);
    GeometryEntry *entry = find_entry(key);
    if (entry == NULL) {
        pthread_mutex_unlock(&s_lock);
        G_Fatal("Geometry_ModelLoad: model key %u has no registered object index", key);
    }
    if (entry->loaded) {
        pthread_mutex_unlock(&s_lock);
        return;
    }
    const uint32_t object = entry->object;
    const uint32_t variant = entry->variant;
    pthread_mutex_unlock(&s_lock);

    GeometryLoadJob job = {.object = object, .variant = variant};
    Sys_JobFence fence = {0};
    Sys_Jobs *jobs = Com_ThreadsJobs();
    if (jobs == NULL)
        G_Fatal("Geometry_ModelLoad: the shared worker pool is absent");
    Sys_JobsSubmitOrRun(jobs, load_run, &job, &fence);
    Sys_JobsWait(jobs, &fence);
    if (job.status != MOTECH_OK)
        G_Fatal("Geometry_ModelLoad: models/%04u (variant %u) failed with status %d", object, variant, job.status);
    const R_ModelHandle handle = R_ModelRegister(&job.model);
    if (handle == R_MODEL_INVALID)
        G_Fatal("Geometry_ModelLoad: the renderer refused models/%04u (variant %u)", object, variant);
    Sys_CrashProgress();

    pthread_mutex_lock(&s_lock);
    if (entry->loaded) {
        pthread_mutex_unlock(&s_lock);
        R_ModelRelease(handle);
        Geometry_SolidFree(&job.solid);
        Pack_ModelFree(&job.model);
        return;
    }
    entry->handle = handle;
    entry->flicker = calloc(job.model.material_count, sizeof *entry->flicker);
    if (entry->flicker == NULL)
        G_Fatal("Geometry_ModelLoad: out of memory for %u materials", job.model.material_count);
    entry_take(entry, &job.model, &job.solid);
    sweeps_note(entry);
    entry->loaded = true;
    pthread_mutex_unlock(&s_lock);
}

void Geometry_ModelAdopt(uint32_t key, R_ModelHandle handle, Pack_Model *model) {
    if (key < GEOMETRY_PACK_KEY || model == NULL || Geometry_ModelHeld(key))
        G_Fatal("Geometry_ModelAdopt: key %u takes no model", key);
    Geometry_ModelKeyRegister(key, key); /* a pack model has no object index, its key stands for it */
    if (handle == R_MODEL_INVALID)
        G_Fatal("Geometry_ModelAdopt: the renderer refused the model of key %u", key);
    GeometryFlicker *flicker = calloc(model->material_count, sizeof *flicker);
    if (flicker == NULL)
        G_Fatal("Geometry_ModelAdopt: out of memory for %u materials", model->material_count);
    const Geometry_Solid solid = Geometry_SolidMake(model);
    pthread_mutex_lock(&s_lock);
    GeometryEntry *entry = find_entry(key);
    entry->handle = handle;
    entry->flicker = flicker;
    entry_take(entry, model, &solid);
    sweeps_note(entry);
    entry->loaded = true;
    pthread_mutex_unlock(&s_lock);
    *model = (Pack_Model){0};
}

void Geometry_ModelDrop(uint32_t key) {
    pthread_mutex_lock(&s_lock);
    GeometryEntry *entry = find_entry(key);
    if (entry != NULL && entry->loaded) {
        if (entry->watched && s_released != NULL)
            s_released();
        entry->watched = false;
        R_ModelRelease(entry->handle);
        entry->handle = R_MODEL_INVALID;
        Geometry_SolidFree(&entry->solid);
        Pack_ModelFree(&entry->pack);
        entry->pack = (Pack_Model){0};
        free(entry->flicker);
        entry->flicker = NULL;
        entry->loaded = false;
    }
    pthread_mutex_unlock(&s_lock);
}

bool Geometry_ModelHeld(uint32_t key) {
    pthread_mutex_lock(&s_lock);
    const GeometryEntry *entry = find_entry(key);
    const bool held = entry != NULL && entry->loaded;
    pthread_mutex_unlock(&s_lock);
    return held;
}

/**
 * Releases every loaded model and its renderer handle.
 */
void Geometry_ModelsRelease(void) {
    if (s_released != NULL)
        s_released();
    pthread_mutex_lock(&s_lock);
    for (size_t i = 0; i < s_count; ++i) {
        GeometryEntry *entry = s_entries[i];
        if (entry->handle != R_MODEL_INVALID)
            R_ModelRelease(entry->handle);
        if (entry->loaded) {
            Geometry_SolidFree(&entry->solid);
            Pack_ModelFree(&entry->pack);
        }
        free(entry->flicker);
        free(entry->hitboxes);
        free(entry->attachments);
        free(entry);
    }
    free((void *)s_entries);
    free((void *)s_slots);
    s_entries = NULL;
    s_slots = NULL;
    s_slot_count = 0;
    s_count = 0;
    s_capacity = 0;
    pthread_mutex_unlock(&s_lock);
    R_ModelImagesForget(); /* the pack may be remounted with other images behind the same paths */
}

/**
 * Finds a loaded entry and stops the game when there is none.
 * @param key Cartridge source key.
 * @return The loaded entry.
 */
static GeometryEntry *loaded_entry(uint32_t key) {
    pthread_mutex_lock(&s_lock);
    GeometryEntry *entry = find_entry(key);
    const bool loaded = entry != NULL && entry->loaded;
    pthread_mutex_unlock(&s_lock);
    if (!loaded)
        G_Fatal("Geometry: model key %u is not loaded", key);
    return entry;
}

/**
 * Returns how many parts a loaded model has.
 * @param key Cartridge source key of a loaded model.
 * @return Part count.
 */
uint32_t Geometry_ModelPartCount(uint32_t key) {
    return loaded_entry(key)->pack.part_count;
}

const Pack_Model *Geometry_ModelPack(uint32_t key) {
    return &loaded_entry(key)->pack;
}

const Geometry_Solid *Geometry_ModelSolid(uint32_t key) {
    return &loaded_entry(key)->solid;
}

/**
 * Returns the flag word of one part.
 * @param key Cartridge source key of a loaded model.
 * @param part Part index.
 * @return Flag word of the part.
 */
uint32_t Geometry_ModelPartFlags(uint32_t key, uint32_t part) {
    const GeometryEntry *entry = loaded_entry(key);
    if (part >= entry->pack.part_count)
        G_Fatal("Geometry: model key %u has no part %u", key, part);
    return entry->pack.parts[part].flags;
}

/** A hit-box table starts with the byte stride and the count of its parts. A part is one BoxContactTransform. */
enum { HITBOX_HEADER_BYTES = 8, HITBOX_PART_BYTES = 112 };

bool Geometry_HitboxTableFits(const void *data, uint32_t bytes);

/**
 * Tells whether every part a hit-box table names lies inside the table.
 * @param data Table bytes.
 * @param bytes Length of the table.
 * @return True when a walk over the parts stays inside the table.
 */
bool Geometry_HitboxTableFits(const void *data, uint32_t bytes) {
    if (data == NULL || bytes < HITBOX_HEADER_BYTES)
        return false;
    int32_t header[2];
    memcpy(header, data, sizeof header);
    const int32_t stride = header[0], count = header[1];
    if (count == 0)
        return true;
    if (stride < 0 || count < 0)
        return false;
    return HITBOX_HEADER_BYTES + (uint64_t)(count - 1) * (uint64_t)stride + HITBOX_PART_BYTES <= bytes;
}

void Geometry_ModelHitboxesSet(uint32_t key, const void *data, uint32_t bytes) {
    if (data == NULL || bytes == 0)
        return;
    if (!Geometry_HitboxTableFits(data, bytes))
        G_Fatal("Geometry_ModelHitboxesSet: the hit boxes of model key %u run past their %u bytes", key, bytes);
    GeometryEntry *entry = loaded_entry(key);
    void *copy = malloc(bytes);
    if (copy == NULL)
        G_Fatal("Geometry_ModelHitboxesSet: out of memory for %u bytes", bytes);
    memcpy(copy, data, bytes);
    pthread_mutex_lock(&s_lock);
    free(entry->hitboxes);
    entry->hitboxes = copy;
    entry->hitbox_bytes = bytes;
    pthread_mutex_unlock(&s_lock);
}

void *Geometry_ModelHitboxes(uint32_t key) {
    return loaded_entry(key)->hitboxes;
}

void Geometry_ModelAttachmentsSet(uint32_t key, const void *data, uint32_t bytes) {
    if (data == NULL || bytes == 0)
        return;
    GeometryEntry *entry = loaded_entry(key);
    void *copy = malloc(bytes);
    if (copy == NULL)
        G_Fatal("Geometry_ModelAttachmentsSet: out of memory for %u bytes", bytes);
    memcpy(copy, data, bytes);
    pthread_mutex_lock(&s_lock);
    free(entry->attachments);
    entry->attachments = copy;
    entry->attachment_bytes = bytes;
    pthread_mutex_unlock(&s_lock);
}

void *Geometry_ModelAttachments(uint32_t key) {
    return loaded_entry(key)->attachments;
}

/**
 * Fills the light state of one part of a draw (RENDER/GEOMETRY_PART_LIGHT.H). A G_LIGHTING part of a draw with no light
 * record is lit by the level's own light, the ambient and directional colours the level loaded and the direction it set. A
 * preview takes the light behind it from its record too.
 * @param flags Material flag word of the part.
 * @param lights Light record or null for the level's light.
 * @param preview True for a draw of a preview.
 * @param out Light state to fill.
 */
static void part_light_state(uint32_t flags, const uint8_t *lights, bool preview, R_LightState *out) {
    uint8_t scene[24] = {0};
    const bool rim = preview && lights != NULL;
    if (lights == NULL) {
        memcpy(scene, g_playerModelLighting[0].ambient, 3);
        memcpy(scene + 8, g_playerModelLighting[0].diffuse, 3);
        memcpy(scene + 16, g_sceneLightDirection, 3);
        lights = scene;
    }
    Geometry_PartLightState(flags, lights, out);
    if (rim)
        Geometry_PartRim(lights, out);
}

/**
 * Picks the image a flickering material shows. The first game frame that draws a new step shows a random image, which the
 * local sprite stream draws so the match stream never moves. The later frames of the step show the image the step counts.
 * @param material Material of the part.
 * @param flicker What the material showed last.
 * @return The number of the image.
 */
static int32_t flicker_image(const R_MaterialDef *material, GeometryFlicker *flicker) {
    if (material->image_count < 2)
        return 0;
    const uint8_t step = (uint8_t)(g_gameLoopFrameCount / material->frame_ticks);
    if (flicker->step != step) {
        flicker->step = step;
        flicker->frame = g_gameLoopFrameCount;
        if (motech_rng_range_u32(Com_RngLocal(COM_RNG_SPRITE), 0, material->image_count, &flicker->image) != MOTECH_OK)
            G_Fatal("Geometry: the flicker draw refused %u images", material->image_count);
    }
    return (int32_t)(flicker->frame == g_gameLoopFrameCount ? flicker->image : step % material->image_count);
}

/**
 * Finds the look of a part from its material and the tint of the moment.
 * @param pack Loaded model.
 * @param part Part of the model.
 * @param look Receives the look.
 * @return False when the part faded out and is not drawn.
 */
static bool part_look(const Pack_Model *pack, const Pack_ModelPart *part, GeometryLook *look) {
    const R_MaterialDef *material = &pack->materials[part->material];
    GeometrySurface surface = {.flags = part->flags, .textured = material->image_count != 0};
    memcpy(surface.prim, material->prim, sizeof surface.prim);
    memcpy(surface.env, material->env, sizeof surface.env);
    GeometryTint tint;
    Geometry_TintCurrent(&tint);
    const GeometryLookResult result = Geometry_PartLook(&surface, &tint, look);
    if (result == GEOMETRY_LOOK_REFUSED)
        G_Fatal("Geometry: a model draw names fill %d", tint.fill);
    return result == GEOMETRY_LOOK_DRAW;
}

/** What the draws show now, or 0. */
static uint64_t s_pose_owner;
/** Whether that is a model of a menu or a notice, which takes no light of the level. */
static bool s_owner_preview;

void Geometry_PoseOwner(const void *owner) {
    s_pose_owner = (uint64_t)(uintptr_t)owner;
    s_owner_preview = false;
}

void Geometry_PoseNameGet(GeometryPoseName *name) {
    *name = (GeometryPoseName){.owner = s_pose_owner, .preview = s_owner_preview, .solid = g_selectPreviewState.solid};
}

void Geometry_PoseNameSet(const GeometryPoseName *name) {
    s_pose_owner = name->owner;
    s_owner_preview = name->preview;
}

/** Whether what the draws show now is held by the eye, and then that eye and the tag of its poses. */
static bool s_held;
static float s_held_eye[16];
static uint64_t s_held_tag;

void Geometry_HeldEye(const float eye[16], uint64_t tag) {
    s_held = eye != NULL;
    if (s_held)
        memcpy(s_held_eye, eye, sizeof s_held_eye);
    s_held_tag = tag;
}

/** How far what the draws show now moved since the frame before. */
static float s_step[3];

void Geometry_StepSet(const float step[3]) {
    for (int k = 0; k < 3; ++k)
        s_step[k] = step != NULL ? step[k] : 0.0f;
}

void Geometry_StepGet(float step[3]) { memcpy(step, s_step, sizeof s_step); }

/** The way the images the draws name now turned. */
static R_ImagePlay s_play;

void Geometry_PlaySet(const R_ImagePlay *play) { s_play = play != NULL ? *play : (R_ImagePlay){0}; }

/** How far over its records the thing is shown now. */
static float s_lift;

void Geometry_LiftSet(float lift) { s_lift = lift; }

void Geometry_PreviewOwner(const void *owner) {
    s_pose_owner = (uint64_t)(uintptr_t)owner;
    s_owner_preview = owner != NULL;
}

/**
 * Gives the key the poses of one model of the owner are published under: an owner may wear several models at once.
 * @param key Cartridge source key of the model.
 * @return The key, never 0.
 */
static uint64_t pose_key(uint32_t key) { return (s_pose_owner ^ (key * UINT64_C(0x9E3779B97F4A7C15))) | 1u; }

/**
 * Fills where a part is seen from: a portrait keeps its own target, any other draw takes the active view.
 * @param state Model state to fill.
 */
static void view_state(R_ModelState *state) {
    if (g_selectPreviewState.preview) {
        /* A portrait draws in the whole target, cut to its bay. Its parts keep one depth: the caller cleared it once. */
        state->scissor = g_selectPreviewState.scissor;
        state->overlay = g_selectPreviewState.overlay;
        state->slides = g_selectPreviewState.slides;
        state->preview = true; /* a bay over a paused match takes no light of the level behind it */
        return;
    }
    state->preview = s_owner_preview;
    const CameraViewState *active = Camera_ActiveViewState();
    if (active == NULL)
        return;
    state->view = active->viewport;
    state->scissor = active->scissor;
    /* A level without fog, a menu backdrop and a preview draw unfogged. The renderer's fog level then decides
     * whether the distance fog shows, and the view's screen and underwater tints are not part of it. */
    if (g_geometryFogEffectEnabled != 0)
        state->fog = active->fog;
}

/**
 * Fills the draw state of one part: its view, colours, pose identity and light.
 * @param entry Loaded model.
 * @param key Cartridge source key of the model.
 * @param part Part index.
 * @param draw Placement, lighting and colours.
 * @param look Look of the part.
 * @param state Zeroed model state to fill.
 */
static void part_draw_state(GeometryEntry *entry, uint32_t key, uint32_t part, const GeometryDraw *draw,
                            const GeometryLook *look, R_ModelState *state) {
    const Pack_Model *pack = &entry->pack;
    const uint32_t material = pack->parts[part].material;
    view_state(state);
    state->mix = look->mix;
    state->fill = look->fill;
    memcpy(state->prim, look->prim, sizeof state->prim);
    memcpy(state->env, look->env, sizeof state->env);
    state->zbuffer = draw->zbuffer;
    state->solid = draw->solid;
    state->owner = s_pose_owner != 0 ? pose_key(key) : 0;
    if (state->owner == 0)
        memcpy(state->step, s_step, sizeof state->step);
    /* All parts of a preview are one body, whatever each draw names, so they shade each other. */
    state->caster = s_owner_preview ? s_pose_owner : draw->caster;
    state->bake = draw->bake;
    state->pickup = draw->pickup;
    state->level = draw->level;
    state->variation = draw->variation == GEOMETRY_VARIATION_FLICKER
                           ? flicker_image(&pack->materials[material], &entry->flicker[material])
                           : draw->variation;
    state->play = s_play;
    state->clock = g_gameLoopFrameCount;
    state->blend = draw->blend_forced ? draw->blend : (R_BlendMode)pack->materials[material].blend_mode;
    part_light_state(pack->parts[part].flags, draw->lights, s_owner_preview, &state->lights);
    if (draw->lit == NULL)
        return;
    if (draw->lit->model != key)
        G_Fatal("Geometry: the light of model key %u was given to model key %u", draw->lit->model, key);
    state->vertex_light = (const uint8_t (*)[3])LitModel_Colors(draw->lit);
    state->vertex_light_count = draw->lit->count;
}

/** What Geometry_ModelLook reads of the moment but for the fill and its alpha. */
typedef struct LookMoment {
    R_ImagePlay play;
    float fill_color[3];
    uint8_t ambient[3], diffuse[3], direction[3];
    uint8_t color[3], alpha;
    bool monochrome, color_override, alpha_override;
} LookMoment;

uint32_t Geometry_LookStamp(void) {
    static LookMoment last;
    static uint32_t stamp;
    LookMoment now;
    GeometryTint tint;
    memset(&now, 0, sizeof now); /* its padding is compared too */
    Geometry_TintCurrent(&tint);
    now.play = s_play;
    memcpy(now.fill_color, tint.fill_color, sizeof now.fill_color);
    memcpy(now.ambient, g_playerModelLighting[0].ambient, sizeof now.ambient);
    memcpy(now.diffuse, g_playerModelLighting[0].diffuse, sizeof now.diffuse);
    memcpy(now.direction, g_sceneLightDirection, sizeof now.direction);
    memcpy(now.color, tint.color, sizeof now.color);
    now.alpha = tint.alpha;
    now.monochrome = tint.monochrome;
    now.color_override = tint.color_override;
    now.alpha_override = tint.alpha_override;
    if (stamp == 0 || memcmp(&now, &last, sizeof now) != 0) {
        memcpy(&last, &now, sizeof last);
        stamp = stamp == UINT32_MAX ? 1u : stamp + 1u;
    }
    return stamp;
}

bool Geometry_ModelLook(uint32_t key, uint32_t part, struct LitModel *lit, int32_t variation, uint32_t bake,
                        uint32_t *handle, R_ModelState *look) {
    GeometryEntry *entry = loaded_entry(key);
    const Pack_Model *pack = &entry->pack;
    if (part >= pack->part_count)
        /* invariant: a caller counts its parts with Geometry_ModelPartCount */
        G_Fatal("Geometry: model key %u has no part %u", key, part);
    GeometryLook of_part;
    if (!part_look(pack, &pack->parts[part], &of_part))
        return false;
    GeometryDraw draw = {.lit = lit, .variation = variation, .level = true, .bake = bake};
    Geometry_BlendCurrent(&draw);
    *look = (R_ModelState){0};
    part_draw_state(entry, key, part, &draw, &of_part, look);
    *handle = entry->handle;
    entry->watched = true;
    return true;
}

/** One unpacked bone matrix. */
typedef float BoneMatrix[16];

/**
 * Gives the scratch for the bone matrices of a draw, grown to hold the wanted count.
 * @param wanted Matrices needed.
 * @return The scratch.
 */
static BoneMatrix *bone_scratch(uint32_t wanted) {
    static BoneMatrix *bones;
    static uint32_t capacity;
    if (wanted <= capacity)
        return bones;
    BoneMatrix *grown = realloc(bones, (size_t)wanted * sizeof *grown);
    if (grown == NULL)
        G_Fatal("Geometry: out of memory for %u bone matrices", wanted);
    bones = grown;
    capacity = wanted;
    return bones;
}

/**
 * Unpacks the bone matrices of a draw and publishes each as a pose of the owner.
 * @param draw Placement of the part.
 * @param owner Pose key of the model, 0 for none.
 * @param wanted Matrices to unpack.
 * @param bones Receives the matrices.
 */
static void pose_bones(const GeometryDraw *draw, uint64_t owner, uint32_t wanted, BoneMatrix *bones) {
    /* A cut names the thing, and its poses are published under a key for each of its models. */
    if (owner != 0 && R_InterpGlobalOwnerCut(s_pose_owner))
        R_InterpGlobalCutOwner(owner);
    for (uint32_t i = 0; i < wanted; ++i) {
        const uint8_t *record = (const uint8_t *)draw->matrix + (size_t)i * GEOMETRY_MATRIX_RECORD_BYTES;
        Graphu64_UnpackFixedMatrix(bones[i], Com_Opaque(record));
        bones[i][13] += s_lift;
        if (owner == 0)
            continue;
        if (s_held)
            R_InterpGlobalRecordHeld(owner, i, s_held_tag + wanted * UINT64_C(0x9E3779B97F4A7C15), s_held_eye, bones[i]);
        else
            R_InterpGlobalRecord(owner, R_INTERP_ACTOR_BONE, i, wanted, (uintptr_t)record, bones[i], R_INTERP_FLAG_NONE);
    }
}

void Geometry_ModelOpen(uint32_t key, GeometryOpenModel *open) {
    GeometryEntry *entry = loaded_entry(key);
    *open = (GeometryOpenModel){.entry = entry, .pack = &entry->pack, .sweeps = {entry->sweeps[0], entry->sweeps[1]}};
}

int Geometry_ModelDrawPart(GeometryOpenModel *open, uint32_t part, const GeometryDraw *draw) {
    GeometryEntry *entry = open->entry;
    const Pack_Model *pack = &entry->pack;
    if (part >= pack->part_count)
        G_Fatal("Geometry: model key %u has no part %u", entry->key, part);
    GeometryLook look;
    if (draw->look != NULL)
        look = *draw->look;
    else if (!part_look(pack, &pack->parts[part], &look))
        return MOTECH_OK;

    R_ModelState state = {0};
    part_draw_state(entry, entry->key, part, draw, &look, &state);
    const uint32_t wanted = draw->bones && pack->bone_count != 0 ? pack->bone_count : 1u;
    if (open->bones == NULL) {
        open->bones = bone_scratch(wanted);
        pose_bones(draw, state.owner, wanted, open->bones);
    }
    return R_ModelDraw(entry->handle, part, (const float (*)[16])open->bones, wanted, &state);
}

/**
 * Reads the key out of the model block of a cache resource.
 * @param pack Resource bytes of the model.
 * @return The key.
 */
uint32_t Geometry_ModelBlockKey(const void *pack) {
    uint32_t words[2];
    memcpy(words, pack, sizeof words);
    if (words[0] != GEOMETRY_MODEL_BLOCK_MAGIC)
        G_Fatal("Geometry: a model resource holds no model block, magic %08x", words[0]);
    return words[1];
}

/**
 * Writes the model block into resource bytes.
 * @param pack Destination of at least GEOMETRY_MODEL_BLOCK_BYTES bytes.
 * @param key Cartridge source key.
 */
void Geometry_ModelBlockWrite(void *pack, uint32_t key) {
    const uint32_t words[2] = {GEOMETRY_MODEL_BLOCK_MAGIC, key};
    memcpy(pack, words, sizeof words);
}

void Geometry_LevelWallsAdd(uint32_t key, const void *matrix, uint32_t bake) {
    float world[16];
    Graphu64_UnpackFixedMatrix(world, Com_Opaque(matrix));
    const int status = R_ModelWallsAdd(loaded_entry(key)->handle, world, bake);
    if (status != MOTECH_OK)
        G_Fatal("Geometry: the walls of model key %u were refused, status %d", key, status);
}

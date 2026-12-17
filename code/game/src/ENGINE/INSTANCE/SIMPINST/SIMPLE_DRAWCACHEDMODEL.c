#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/MODEL_RENDER.H"
#include "include_asm.h"
#include "SCENE/SIMPLE_INSTANCE_RECORD.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/PROPGEOMETRY.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/FRUSTUM.H"
#include "gbi.h"
#include "TYPES.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "GAME/BUILDDIRECTIONMATRIX.H"
#include "SYSTEM/TEXTLOAD_RESETTEXTURECACHE.H"

#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/BALLISTICPARAMS.H"
#include "COMMON/WORLD.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
void *Scene_GetActorDefinition(void *world, s32 index);
#if __SIZEOF_POINTER__ > 4
typedef struct SimpleInstanceOut {
    s8 kind;
    u8 pad1[3];
    u16 type;
    u8 pad6[2];
    CVector3 position;
    N64cGuestPtr region;
    N64cGuestPtr variation;
    u8 pad1C[0x50 - 0x1C];
    s32 owner;
    s32 f54;
    s32 f58;
    s32 f5C;
    u8 pad60[0x174 - 0x60];
    f32 rotY;
    u8 pad178[4];
    CVector3 boxMin;
    CVector3 boxMax;
    f32 f194;
    s32 f198;
    u16 flags;
    u16 id;
    s32 f1A0;
    s32 f1A4;
    Shared_ParticleLighting light;
    s32 visBits;
    s32 f1C4;
} SimpleInstanceOut;
#else
#line 27
typedef struct SimpleInstanceOut {
    s8 kind;
    u8 pad1[3];
    u16 type;
    u8 pad6[2];
    CVector3 position;
    void *region;
    void *variation;
    u8 pad1C[0x50 - 0x1C];
    s32 owner;
    s32 f54;
    s32 f58;
    s32 f5C;
    u8 pad60[0x174 - 0x60];
    f32 rotY;
    u8 pad178[4];
    CVector3 boxMin;
    CVector3 boxMax;
    f32 f194;
    s32 f198;
    u16 flags;
    u16 id;
    s32 f1A0;
    s32 f1A4;
    Shared_ParticleLighting light;
    s32 visBits;
    s32 f1C4;
} SimpleInstanceOut;
#endif
void Simple_InitSimpleInstance(SimpleInstanceOut *inst, CROMSimpleInstance *rec, s32 owner, char *segments) {
    CVector3 v;
    inst->kind = 3;
    inst->type = rec->type;
    inst->visBits = rec->visBits;
    inst->position = rec->position;
    inst->position.y = inst->position.y + 10.24f;
    inst->rotY = rec->rotY * (3.1415927f / 127.0f);
    inst->f194 = 0.35f;
    inst->f198 = 0;
    inst->boxMin.x = rec->position.x - rec->maxRadius;
    inst->boxMin.y = rec->position.y - rec->maxRadius;
    inst->boxMin.z = rec->position.z - rec->maxRadius;
    inst->boxMax.x = rec->position.x + rec->maxRadius;
    inst->boxMax.y = rec->position.y + rec->maxRadius;
    inst->boxMax.z = rec->position.z + rec->maxRadius;
    inst->owner = owner;
    inst->f54 = -1;
    inst->f58 = 0;
    inst->f5C = 0;
    if (rec->variation == 0xFFFF) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(inst->variation, &g_defaultEffectDefinition);
#else
#line 76
        inst->variation = &g_defaultEffectDefinition;
#endif
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(inst->variation, Scene_GetActorDefinition(&g_world, rec->variation));
#else
#line 78
        inst->variation = Scene_GetActorDefinition(&g_world, rec->variation);
#endif
    }
    if (rec->region == 0xFFFF) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(inst->region, 0);
#else
#line 81
        inst->region = 0;
#endif
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(inst->region, segments + (rec->region << 5));
#else
#line 83
        inst->region = segments + (rec->region << 5);
#endif
    }
    inst->flags = rec->flags | 2;
    inst->f1A0 = 0;
    inst->f1A4 = 0;
    inst->id = rec->id;
    v.x = inst->position.x;
    v.y = inst->position.y + Gobjinst_GetActorHeight(inst) * 0.5f;
    v.z = inst->position.z;
    inst->light = g_playerModelLighting[0];
    inst->f1C4 = 0;
}

/* Draws a static object through its cached display list, building the cache on first use: emits a branch placeholder, loads the object's model, builds its rotation (the shared g_staticObjectSharedAngle angle for type 8), scale and position raised by its height offset into the current matrix slot, draws the model with its material through Geometry_DrawModelResource and Simpinst_SpawnModelEffect unless the type is 12, ends the list, patches the placeholder to skip past it and calls the cached list. The display list writes match only as block-scoped initialisers taking g_displayListCursor_SimpleDrawcachedmodel++. */












extern void **Simpinst_RequestModelVariant(StaticObject *, s32);
extern void ScaleMatrixLocal(MatrixF *, f32, f32, f32);
extern s32 Graphu64_LimitVectorLength(CVector3 *, f32);
extern void TranslateMatrix(void *, f32, f32, f32);
extern void SwapMatrixUpForward(MatrixF *);
extern void Graphu64_ConvertMatrixToFixed(void *, void *);

extern void Simpinst_SpawnModelEffect(StaticObject *, void **);
#if RAGE_NATIVE_SETTINGS
#include "gfx/n64c_lights.h"
#include "gfx/n64c_particle_lights.h"
#include "renderer/r_interp.h"
extern int InstHdr_GetActorType(void *prop);
#endif

void Simple_DrawCachedModel(StaticObject *obj) {
    MatrixF matrix;
    void **resource;
    Gfx *branch;

#if RAGE_NATIVE_SETTINGS
    {
#if __SIZEOF_POINTER__ > 4
        const s32 *obj_type = GUEST_GET(obj->type, const s32 *);
#else
        const s32 *obj_type = obj->type;
#endif
        if (obj_type != 0 && *obj_type == 8) {
            const N64cParticleLight *pl = n64c_pickup_light((unsigned)InstHdr_GetActorType(obj));
            if (pl != 0) {
                n64c_lights_add_ex(obj->position.x, obj->position.y + obj->height, obj->position.z,
                                   pl->radius, pl->tint[0], pl->tint[1], pl->tint[2], pl->intensity,
                                   pl->falloff, pl->wrap, pl->spec_scale, pl->flags);
            }
        }
    }
#endif

    Geometry_InvalidateMaterialKeys();
    TextLoad_ResetTextureCache();
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(obj->cached)!= 0) {
#else
#line 125
    if (obj->cached != 0) {
#endif
#line 126
#if RAGE_NATIVE_SETTINGS
        R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)obj, R_INTERP_SIMPLE, 0,
                                        (uint64_t)(uint32_t)obj->model,
                                        (uintptr_t)obj->matrices[g_lightingBufferIndex],
                                        obj->matrices[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
#endif
#if __SIZEOF_POINTER__ > 4
        gSPDisplayList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ((unsigned int)GUEST_GET_WORD(obj->cached)));
#else
#line 126
        gSPDisplayList(g_displayListCursor++, (unsigned int)obj->cached);
#endif
#line 127
        return;
    }
    resource = Simpinst_RequestModelVariant(obj, obj->model);
    if (resource == 0) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(obj->cached, GUEST_GET(g_displayListCursor, Gfx *));
#else
#line 133
    obj->cached = g_displayListCursor;
#endif
#line 134
#if __SIZEOF_POINTER__ > 4
    gSPBranchList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0);
#else
#line 134
    gSPBranchList(g_displayListCursor++, 0);
#endif
#if __SIZEOF_POINTER__ > 4
    if (*GUEST_GET(obj->type, s32 *) == 8) {
#else
#line 135
    if (*obj->type == 8) {
#endif
#line 136
        BuildYawMatrix(&matrix, g_world.elapsed);
    } else {
        BuildYawMatrix(&matrix, obj->angle);
    }
    ScaleMatrixLocal(&matrix, obj->scale, obj->scale, obj->scale);
    Graphu64_LimitVectorLength(&obj->position, 20000.0f);
    TranslateMatrix(&matrix, obj->position.x, obj->position.y + obj->height, obj->position.z);
    SwapMatrixUpForward(&matrix);
    Graphu64_ConvertMatrixToFixed(&matrix, obj->matrices[g_lightingBufferIndex]);
#if RAGE_NATIVE_SETTINGS
    R_InterpGlobalRecord((uint64_t)(uintptr_t)obj, R_INTERP_SIMPLE, 0, (uint64_t)(uint32_t)obj->model,
                         (uintptr_t)obj->matrices[g_lightingBufferIndex], (const float *)&matrix, R_INTERP_FLAG_NONE);
#endif
#if __SIZEOF_POINTER__ > 4
    if (*GUEST_GET(obj->type, s32 *) != 12) {
#else
#line 145
    if (*obj->type != 12) {
#endif
#line 146
        Geometry_DrawModelResource(resource, obj->matrices[g_lightingBufferIndex], 0, obj->lights, 0, obj->material);
        Simpinst_SpawnModelEffect(obj, resource);
    }
#if __SIZEOF_POINTER__ > 4
    gSPEndDisplayList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 149
    gSPEndDisplayList(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
    gSPBranchList(((Gfx *)n64c_guest_postinc(&(obj->cached), (long)sizeof(Gfx))), GUEST_WORD(unsigned int, GUEST_GET(g_displayListCursor, Gfx *)));
    gSPDisplayList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ((unsigned int)GUEST_GET_WORD(obj->cached)));
#else
#line 150
    gSPBranchList(obj->cached++, (unsigned int)g_displayListCursor);
    gSPDisplayList(g_displayListCursor++, (unsigned int)obj->cached);
#endif
#line 152
    Cache_UnlockResource(0, resource);
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_INSTANCE_SIMPINST_SIMPLE_DRAWCACHEDMODEL_C.H")
#include "../../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_INSTANCE_SIMPINST_SIMPLE_DRAWCACHEDMODEL_C.H"
#endif
#endif
/* end of guest layout checks */

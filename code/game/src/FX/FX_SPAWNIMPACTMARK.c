#include "PORT/STORAGE_VIEW.H"
#include "COMMON/VECTOR4F.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OBJRECAT18V6.H"
#include "TYPES.H"
#include "COMMON/BALLISTICPARAMS.H"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/S1.H"
#include "COMMON/TRIGGER_AND_FLOAT_VALUE_OPERATIONS.H"
#include "SYSTEM/TIMED_EFFECT_AND_ITEM_MENU_VIEWS.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "SYSTEM/LIST.H"
#include "LISTS/LISTS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "SYSTEM/FX_SPAWNIMPACTMARK.H"
#include "include_asm.h"

/* 802A6AC0.CPP */
void Fx_AccumulateEffectComponents(EffectColorContribution *contribution) {
    if (contribution->alpha != 0.0f) {
        g_menuModelFillColor[0] += contribution->red;
        g_menuModelFillColor[1] += contribution->green;
        g_menuModelFillColor[2] += contribution->blue;
        g_menuModelFillColor[3] += contribution->alpha;
    }
    g_menuModelFillColor[4] += contribution->auxiliaryAlpha;
}

extern float g_effectContributionInitialScale;
#define g_effectContributionInitialScale STORAGE_VIEW(g_effectContributionInitialScale, f32 [2])

void Fx_ClampScalarRange(f32 *scalarPointer) {
    f32 maximum;
    f32 contributionScale;

    contributionScale = *scalarPointer;
    if (*scalarPointer < 0.0f) {
        *scalarPointer = 0.0f;
    } else {
        maximum = g_effectContributionInitialScale[1];
        if (maximum < contributionScale) {
            *scalarPointer = maximum;
        }
    }
}

void Fx_AddTimedCallback(void *owner, void (*callback)(void *), void *data, s32 remainingCalls, f32 interval) {
    RibbonWorld *world = owner;
    TimedEffect *timer = Lists_MoveHeadToInactiveList(&world->timerLists);
    if (timer) {
        timer->callback = callback;
        timer->data = data;
        timer->remainingTime = 0;
        timer->interval = interval;
        timer->remainingCalls = remainingCalls;
    }
}

void PitchMatrixLocal(void *, f32);
extern void TranslateMatrix(void *, f32, f32, f32);
void ScaleMatrixLocal(void *, f32, f32, f32);
extern void Graphu64_ConvertMatrixToFixed(void *, void *);

Particle *Fx_SpawnImpactMark(RibbonWorld *scene, CVector3 position, CVector3 normal, s32 surface, s32 owner) {
    f32 matrix[16];
    CQuatern rotation;
    Particle *node;
    IntrusiveList *list;

    rotation = Graphu64_BuildDirectionQuaternion(&normal.x);
    if (g_particleQuadDisplayListState != 0) return 0;
    g_particleQuadDisplayListState = 1;
    list = &scene->cells[surface];
    node = ((Particle *)(scene->recordList.head));
#line 77
    if (node != 0) {
        List_RemoveIntrusive(&scene->recordList, node);
    } else {
        node = ((Particle *)(list->head));
#line 81
        if (node == 0) goto done;
        List_RemoveIntrusive(list, node);
    }
    List_AppendIntrusive(list, node);
    if (node != 0) {
        node->owner = owner;
        MatrixFromQuaternion(&rotation.x, matrix);
        PitchMatrixLocal(matrix, 1.5707965f);
        Graphu64_NormalizeVec3(&normal);
        Graphu64_ScaleVector(&normal, &normal, 2.048f);
        Graphu64_AddVec3(&position, &position, &normal);
        TranslateMatrix((char *)matrix, position.x, position.y, position.z);
        ScaleMatrixLocal(matrix, g_impactMarkScaleConstants[0], 1.0f, g_impactMarkScaleConstants[0]);
        Graphu64_ConvertMatrixToFixed(matrix, &node->transform.matrix);
    }
done:
    return node;
}

/* 802A6AC0_2.CPP */
extern s32 Linked_UpdateRibbonLifetime(void *owner, ItemMenuRenderNode *state);

extern float g_frameElapsedTime;

extern void Textload_LocateTextureResource(s32 *resourceOutput, s32 sectionIndex);

extern void Particle_EncodeRenderLayer(void *actor, s32 *resource);

typedef struct Image Image;

extern s32 g_lightingBufferIndex;

extern void Graphu64_ConvertMatrixToFloat(f32 *, void *);

extern void Graphu64_ClampMatrixToFixedRange(f32 *matrixComponents);

extern void Graphu64_GetMatrixTranslation(void *, void *);

extern void Graphu64_GetMatrixScale(void *matrix, f32 *scaleOutput);



extern void Linked_UpdateLinkedNodeTransforms(void *owner);

extern void Linked_UpdateRibbonMatrices(void *, void *);

extern void Linked_DrawTexturedRibbon(void *, void *, void *);

extern void Fx_DrawColoredRibbon(void *, void *, void *);

extern void Linked_AppendRibbonSegment(void *ribbonOwner, void *attachmentState, f32 *local);

void Fx_RecycleOwnerParticles(RibbonWorld *particlePool, s32 ownerId) {
    s32 count;
    s32 offset;
    void **slot;
    Particle *node;
    Particle *next;

    if (particlePool->recordList.count != 100) {
        count = 0;
        offset = 38112;
        do {
            node = ((Particle *)(particlePool->cells[count].head));
            if (node != 0) {
                do {
                    next = ((Particle *)(node->next));
                    if (node->owner == ownerId) {
                        List_RemoveIntrusive(&particlePool->cells[count], node);
                        List_AppendIntrusive(&particlePool->recordList, node);
                    }
                    node = next;
                } while (node != 0);
            }
#line 156
            count += 1;
            offset += 20;
        } while (count < 10);
    }
}

void Fx_UpdateAttachedEffects(RibbonWorld *owner) {
    ItemMenuRenderNode *state;
    ItemMenuRenderNode *next;
    u8 *object;

    state = ((ItemMenuRenderNode *)(owner->lists.inactive.head));
#line 168
    if (state != 0) {
        do {
            next = ((ItemMenuRenderNode *)(state->next));
#line 171
            if (Linked_UpdateRibbonLifetime(owner, state) == 0) {
#line 172
                object = ((u8 *)(state->object));
#line 173
                if (object != 0) {
                    if (state->flags & 1) {
                        if (object[315] != 0) {
                            object[315]--;
                        }
                    }
                    if (state->flags & 2) {
                        object = ((u8 *)(state->object));
#line 181
                        if (object[473] != 0) {
                            object[473]--;
                        }
                    }
                }
                ((state->object) = (void *)(0));
#line 187
                if (state->value < ((struct EffectBoneNode *)(state->node))->value) {
#line 188
                    state->value = ((struct EffectBoneNode *)(state->node))->value;
#line 189
                }
                Lists_MoveNodeToActiveList((struct Lists18 *)&owner->lists, (ListLink *)state);
            }
            state = next;
        } while (state != 0);
    }
}

void Fx_UpdateTimedCallbacks(void *owner) {
    RibbonWorld *world = owner;
    TimedEffect *timer = world->timerLists.inactive.head;
    while (timer) {
        TimedEffect *next = timer->next;
        timer->remainingTime -= g_frameElapsedTime;
        if (timer->remainingTime <= 0) {
            timer->remainingTime += timer->interval;
            if (timer->remainingTime < 0) timer->remainingTime = 0;
            timer->callback(timer);
            if (--timer->remainingCalls <= 0)
                Lists_MoveNodeToActiveList((struct Lists18 *)&world->timerLists, timer);
        }
        timer = next;
    }
}

void Fx_ResolveEntryResource(void *unused, void *itemEntry, void *actor) {
    CItem *entry = itemEntry;
    s32 resourceId;
    s32 *p;

    resourceId = entry->updateCallbackOrTextureId;
    if (resourceId != -1) {
        p = &entry->imageFrameOrTextureHandle;
        Textload_LocateTextureResource(p, resourceId);
        if (actor != 0) {
            Particle_EncodeRenderLayer(actor, p);
        }
    }
}

void Fx_DetachEffectObject(AttachedEffectDetachState *state) {
    u8 *object;

    object = ((u8 *)(state->object));
#line 252
    if (object != 0) {
        if (state->flags & 1) {
            if (object[315] != 0) {
                object[315]--;
            }
        }
        if (state->flags & 2) {
            object = ((u8 *)(state->object));
#line 260
            if (object[473] != 0) {
                object[473]--;
            }
        }
    }
    ((state->object) = (void *)(0));
#line 266
    if (state->value < ((struct EffectBoneNode *)(state->node))->value) {
#line 267
        state->value = ((struct EffectBoneNode *)(state->node))->value;
#line 268
    }
}

/* Fills a sprite descriptor from an image: its pixel data and format, its two palette or data words, its scaled width and height, and when a second image is given the texture extents from its size shifts and the derived scale and step. */

void Fx_ConfigureSpriteImage(Image *image, Image *texture, Sprite *sprite) {
    f32 scale;
    s32 height;
    f32 *unit;

    ((sprite->data) = (((struct ImageHeader *)(image->header))->data));
#line 279
    sprite->format = ((struct ImageHeader *)(image->header))->format;
#line 280
    if (image->flags & 2) {
        sprite->primaryData = image->primaryData;
        sprite->secondaryData = image->secondaryData;
    } else {
        sprite->primaryData = image->primaryData;
        sprite->secondaryData = image->primaryData;
    }
    scale = g_impactMarkScaleConstants[1];
    sprite->width = ((struct ImageHeader *)(image->header))->width * scale;
#line 289
    sprite->height = ((struct ImageHeader *)(image->header))->height * scale;
#line 290
    if (texture != 0) {
        sprite->extentX = 1 << (((struct ImageHeader *)(texture->header))->widthShift + 5);
#line 292
        sprite->extentX = sprite->extentX * ((struct ImageHeader *)(image->header))->scale - g_spriteExtentAndUnitConstants;
#line 293
        height = 1 << (((struct ImageHeader *)(texture->header))->heightShift + 5);
#line 294
        unit = &g_spriteExtentAndUnitConstants + 1;
        sprite->step = *unit / ((f32)sprite->format - *unit);
        sprite->extentY = height;
    }
}

void Fx_UpdateChildTransform(Node44 *parentNode, void *childNode) {
    f32 local[16];
    f32 scale;
    void *entry;
    Matrix *dst;
    Matrix *src;

    entry = ((void *)(((ChildB4 *)childNode)->attachedEntity));
#line 308
    if (entry != 0) {
        if (entry == (void *)-1) {
            ((ChildB4 *)childNode)->mat[g_lightingBufferIndex] = ((ChildB4 *)childNode)->mat[g_lightingBufferIndex ^ 1];
            ((((ChildB4 *)childNode)->attachedEntity) = (void *)(0));
#line 312
        } else {
            Graphu64_ConvertMatrixToFloat(local, &((struct EffectActor *)entry)->u60.matrices[g_lightingBufferIndex]);
#line 314
            scale = g_childTransformDefaultScale;
            if (((struct EffectEntry *)(((ParticleEffect *)entry)->entry))->rangeModeFlag != 0) {
#line 316
                scale = g_childTransformAlternateScale;
            }
            ScaleMatrixLocal(local, scale, scale, scale);
            Graphu64_ClampMatrixToFixedRange(local);
            Graphu64_GetMatrixTranslation((char *)local, &((ChildB4 *)childNode)->pos[0]);
            if (parentNode->flags & 4) {
                Graphu64_GetMatrixScale(local, &((ChildB4 *)childNode)->rot[0]);
            } else {
                Graphu64_ConvertMatrixToFixed(local, (PackedMatrixWords *)(&((struct Node438C *)childNode)->matrices[g_lightingBufferIndex]));
            }
        }
        ((ChildB4 *)childNode)->remainingLifetime = ((DefC *)(parentNode->definition))->segmentLifetime;
#line 328
    }
}

void Fx_UpdateNodeFractions(void *ribbonState) {
    StateSmpUpdateRibbonLifetime *state = ribbonState;
    f32 accum;
    f32 delta;
    ChildB4 *node;

    if (state->amount > 0.0f) {
        accum = 0.0f;
        node = ((ChildB4 *)(state->nodes));
#line 340
        if (node != 0) {
            do {
                node->fraction = accum / state->amount;
                delta = node->length;
                node = ((ChildB4 *)(node->next));
#line 345
                accum += delta;
            } while (node != 0);
        }
    }
}

void Fx_DrawEffectGeometry(s32 pool, void *ribbon, s32 camera) {
    ItemMenuRenderNode *state = ribbon;
    if (state->flags & 8) {
        Linked_UpdateLinkedNodeTransforms(ribbon);
    }
    if (state->flags & 4) {
        Linked_UpdateRibbonMatrices(ribbon, ((void *)(camera)));
#line 358
    }
    if (state->vertexCount >= 2) {
        if (state->renderMode >= 0) {
            Linked_DrawTexturedRibbon(((void *)(pool)), ribbon, ((void *)(camera)));
            return;
        }
        Fx_DrawColoredRibbon(((void *)(pool)), ribbon, ((void *)(camera)));
    }
}

void Fx_AppendAttachedTransform(void *ribbonOwner, void *attachmentState, void *particle, s32 sourceMatrix) {
    ItemMenuRenderNode *state = attachmentState;
    f32 local[16];
    Shared_Particle *entry;
    f32 scale;

    entry = ((Shared_Particle *)(state->object));
#line 375
    if (entry == particle && state->value > 0.0f) {
        Graphu64_ConvertMatrixToFloat(local, ((void *)(sourceMatrix)));
        scale = g_attachedTransformDefaultScale;
        if (((struct Shared_ParticleDesc *)(entry->desc))->renderModel != 0) {
#line 379
            scale = g_attachedTransformModelScale;
        }
        ScaleMatrixLocal(local, scale, scale, scale);
        Graphu64_ClampMatrixToFixedRange(local);
        Linked_AppendRibbonSegment(ribbonOwner, state, local);
    }
}

void *Fx_FindAttachedEffect(RibbonWorld *owner, s32 particleAddress, s32 contextId) {
    ItemMenuRenderNode *node;

    node = ((ItemMenuRenderNode *)(owner->lists.inactive.head));
#line 391
    if (node != 0) {
        do {
            if (((s32)((uintptr_t)(node->object))) == particleAddress) {
#line 394
                if (node->contextId == contextId) {
                    return node;
                }
            }
            node = ((ItemMenuRenderNode *)(node->next));
#line 399
        } while (node != 0);
    }
    return 0;
}

void Fx_DrawEffectPasses(void *pool, void *camera) {
    ItemMenuRenderNode *node;

    node = ((ItemMenuRenderNode *)(((RibbonWorld *)pool)->lists.inactive.head));
#line 408
    while (node != 0) {
        if (node->renderMode < 0) {
            if (node->flags & 8) {
                Linked_UpdateLinkedNodeTransforms(node);
            }
            if (node->flags & 4) {
                Linked_UpdateRibbonMatrices(node, camera);
            }
            if (node->vertexCount >= 2) {
                if (node->renderMode >= 0) {
                    Linked_DrawTexturedRibbon(pool, node, camera);
                } else {
                    Fx_DrawColoredRibbon(pool, node, camera);
#line 421
                }
            }
        }
        node = ((ItemMenuRenderNode *)(node->next));
#line 425
    }

    node = ((ItemMenuRenderNode *)(((RibbonWorld *)pool)->lists.inactive.head));
#line 428
    while (node != 0) {
        if (node->renderMode > 0) {
            if (node->flags & 8) {
                Linked_UpdateLinkedNodeTransforms(node);
            }
            if (node->flags & 4) {
                Linked_UpdateRibbonMatrices(node, camera);
            }
            if (node->vertexCount >= 2) {
                if (node->renderMode >= 0) {
                    Linked_DrawTexturedRibbon(pool, node, camera);
                } else {
                    Fx_DrawColoredRibbon(pool, node, camera);
#line 441
                }
            }
        }
        node = ((ItemMenuRenderNode *)(node->next));
#line 445
    }
}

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

void Fx_AddTimedCallback(s32 ownerAddress, s32 callbackContextAddress, s32 callbackAddress, s32 remainingCalls, f32 interval) {
    void *node;

#if __SIZEOF_POINTER__ > 4
    node = Lists_MoveHeadToInactiveList(&(GUEST_PTR(ownerAddress, struct AttachedEffectPoolView *))->attachedEffectLists);
#else
#line 51
    node = Lists_MoveHeadToInactiveList(&((struct AttachedEffectPoolView *)ownerAddress)->attachedEffectLists);
#endif
#line 52
    if (node != 0) {
        ((TimedEffectCallbackView *)(node))->callback = callbackContextAddress;
        ((TimedEffectCallbackView *)(node))->callbackData = callbackAddress;
        ((TimedEffectCallbackView *)(node))->countdown = 0;
        ((TimedEffectCallbackView *)(node))->interval = interval;
        ((TimedEffectCallbackView *)(node))->remainingCalls = remainingCalls;
    }
}

void PitchMatrixLocal(void *, f32);
extern void TranslateMatrix(void *, f32, f32, f32);
void ScaleMatrixLocal(void *, f32, f32, f32);
extern void Graphu64_ConvertMatrixToFixed(void *, void *);

Particle *Fx_SpawnImpactMark(ParticleQuadPoolScene *scene, CVector3 position, CVector3 normal, s32 surface, s32 owner) {
    f32 matrix[16];
    CQuatern rotation;
    Particle *node;
    IntrusiveList *list;

    rotation = Graphu64_BuildDirectionQuaternion(&normal.x);
    if (g_particleQuadDisplayListState != 0) return 0;
    g_particleQuadDisplayListState = 1;
    list = &scene->lists[surface];
#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(scene->free.head, Particle *);
#else
#line 76
    node = scene->free.head;
#endif
#line 77
    if (node != 0) {
        List_RemoveIntrusive(&scene->free, node);
    } else {
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(list->head, Particle *);
#else
#line 80
        node = list->head;
#endif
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
extern s32 Linked_UpdateRibbonLifetime(s32 owner, ItemMenuRenderNode *state);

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

void Fx_RecycleOwnerParticles(ParticleQuadPoolScene *particlePool, s32 ownerId) {
    s32 count;
    s32 offset;
    void **slot;
    Particle *node;
    Particle *next;

    if (particlePool->free.count != 100) {
        count = 0;
        offset = 38112;
        do {
#if __SIZEOF_POINTER__ > 4
            node = GUEST_GET(particlePool->lists[count].head, Particle *);
            if (node != 0) {
                do {
                    next = GUEST_GET(node->next, Particle *);
                    if (node->owner == ownerId) {
                        List_RemoveIntrusive(&particlePool->lists[count], node);
                        List_AppendIntrusive(&particlePool->free, node);
                    }
                    node = next;
                } while (node != 0);
            }
#else
#line 144
            slot = &particlePool->lists[count].head;
            node = *slot;
            if (node != 0) {
                do {
                    next = node->next;
                    if (node->owner == ownerId) {
                        List_RemoveIntrusive(slot, node);
                        List_AppendIntrusive(&particlePool->free, node);
                    }
                    node = next;
                } while (node != 0);
            }
#endif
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

#if __SIZEOF_POINTER__ > 4
    state = GUEST_GET(owner->lists.inactive.head, ItemMenuRenderNode *);
#else
#line 167
    state = owner->lists.inactive.head;
#endif
#line 168
    if (state != 0) {
        do {
#if __SIZEOF_POINTER__ > 4
            next = GUEST_GET(state->next, ItemMenuRenderNode *);
#else
#line 170
            next = state->next;
#endif
#line 171
#if __SIZEOF_POINTER__ > 4
            if (Linked_UpdateRibbonLifetime(GUEST_WORD(s32, owner), state) == 0) {
#else
#line 171
            if (Linked_UpdateRibbonLifetime((s32)owner, state) == 0) {
#endif
#line 172
#if __SIZEOF_POINTER__ > 4
                object = GUEST_GET(state->object, u8 *);
#else
#line 172
                object = state->object;
#endif
#line 173
                if (object != 0) {
                    if (state->flags & 1) {
                        if (object[315] != 0) {
                            object[315]--;
                        }
                    }
                    if (state->flags & 2) {
#if __SIZEOF_POINTER__ > 4
                        object = GUEST_GET(state->object, u8 *);
#else
#line 180
                        object = state->object;
#endif
#line 181
                        if (object[473] != 0) {
                            object[473]--;
                        }
                    }
                }
#if __SIZEOF_POINTER__ > 4
                GUEST_SET_WORD(state->object, 0);
#else
#line 186
                state->object = 0;
#endif
#line 187
#if __SIZEOF_POINTER__ > 4
                if (state->value < GUEST_GET(state->node, struct EffectBoneNode *)->value) {
#else
#line 187
                if (state->value < state->node->value) {
#endif
#line 188
#if __SIZEOF_POINTER__ > 4
                    state->value = GUEST_GET(state->node, struct EffectBoneNode *)->value;
#else
#line 188
                    state->value = state->node->value;
#endif
#line 189
                }
                Lists_MoveNodeToActiveList((struct Lists18 *)&owner->lists, (ListLink *)state);
            }
            state = next;
        } while (state != 0);
    }
}

void Fx_UpdateTimedCallbacks(void *owner)
{
  void *node;
  char *callbackNodeAddress;
  void *next;
  f32 value;
  s32 count;
#if __SIZEOF_POINTER__ > 4
  node = GUEST_GET(((AttachedEffectPoolView *)(owner))->activeAttachedEffects, void *);
#else
#line 204
  node = ((AttachedEffectPoolView *)(owner))->activeAttachedEffects;
#endif
#line 205
  if (node != 0)
  {
    do
    {
      value = (((AttachedEffectTimerView *)(node))->remainingTime = (((AttachedEffectTimerView *)(node))->remainingTime) - g_frameElapsedTime);
#if __SIZEOF_POINTER__ > 4
      next = GUEST_GET(((AttachedEffectTimerView *)(node))->next, void *);
#else
#line 210
      next = ((AttachedEffectTimerView *)(node))->next;
#endif
#line 211
      if (value <= 0.0f)
      {
        value += ((AttachedEffectTimerView *)(node))->interval;
        ((AttachedEffectTimerView *)(node))->remainingTime = value;
        if (value < 0.0f)
        {
          ((AttachedEffectTimerView *)(node))->remainingTime = 0.0f;
        }
#if __SIZEOF_POINTER__ > 4
        (GUEST_GET_CB(((struct EffectCallbackEntryView *) ((char *) node))->callback, void (*)(void *)))(node);
#else
#line 219
        (((struct EffectCallbackEntryView *) ((char *) node))->callback)(node);
#endif
#line 220
        count = (((struct AnimationResourceHandleView *) (callbackNodeAddress = (char *) node))->resourceHandle) - 1;
        ((AttachedEffectTimerView *)(node))->remainingCalls = count;
        if (count <= 0)
        {
          Lists_MoveNodeToActiveList((struct Lists18 *)&((AttachedEffectPoolView *)(owner))->attachedEffectLists, node);
        }
      }
      node = next;
    }
    while (node != 0);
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

#if __SIZEOF_POINTER__ > 4
    object = GUEST_GET(state->object, u8 *);
#else
#line 251
    object = state->object;
#endif
#line 252
    if (object != 0) {
        if (state->flags & 1) {
            if (object[315] != 0) {
                object[315]--;
            }
        }
        if (state->flags & 2) {
#if __SIZEOF_POINTER__ > 4
            object = GUEST_GET(state->object, u8 *);
#else
#line 259
            object = state->object;
#endif
#line 260
            if (object[473] != 0) {
                object[473]--;
            }
        }
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(state->object, 0);
#else
#line 265
    state->object = 0;
#endif
#line 266
#if __SIZEOF_POINTER__ > 4
    if (state->value < GUEST_GET(state->node, struct EffectBoneNode *)->value) {
#else
#line 266
    if (state->value < state->node->value) {
#endif
#line 267
#if __SIZEOF_POINTER__ > 4
        state->value = GUEST_GET(state->node, struct EffectBoneNode *)->value;
#else
#line 267
        state->value = state->node->value;
#endif
#line 268
    }
}

/* Fills a sprite descriptor from an image: its pixel data and format, its two palette or data words, its scaled width and height, and when a second image is given the texture extents from its size shifts and the derived scale and step. */

void Fx_ConfigureSpriteImage(Image *image, Image *texture, Sprite *sprite) {
    f32 scale;
    s32 height;
    f32 *unit;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(sprite->data, GUEST_GET(image->header, struct ImageHeader *)->data);
#else
#line 278
    sprite->data = image->header->data;
#endif
#line 279
#if __SIZEOF_POINTER__ > 4
    sprite->format = GUEST_GET(image->header, struct ImageHeader *)->format;
#else
#line 279
    sprite->format = image->header->format;
#endif
#line 280
    if (image->flags & 2) {
        sprite->primaryData = image->primaryData;
        sprite->secondaryData = image->secondaryData;
    } else {
        sprite->primaryData = image->primaryData;
        sprite->secondaryData = image->primaryData;
    }
    scale = g_impactMarkScaleConstants[1];
#if __SIZEOF_POINTER__ > 4
    sprite->width = GUEST_GET(image->header, struct ImageHeader *)->width * scale;
#else
#line 288
    sprite->width = image->header->width * scale;
#endif
#line 289
#if __SIZEOF_POINTER__ > 4
    sprite->height = GUEST_GET(image->header, struct ImageHeader *)->height * scale;
#else
#line 289
    sprite->height = image->header->height * scale;
#endif
#line 290
    if (texture != 0) {
#if __SIZEOF_POINTER__ > 4
        sprite->extentX = 1 << (GUEST_GET(texture->header, struct ImageHeader *)->widthShift + 5);
#else
#line 291
        sprite->extentX = 1 << (texture->header->widthShift + 5);
#endif
#line 292
#if __SIZEOF_POINTER__ > 4
        sprite->extentX = sprite->extentX * GUEST_GET(image->header, struct ImageHeader *)->scale - g_spriteExtentAndUnitConstants;
#else
#line 292
        sprite->extentX = sprite->extentX * image->header->scale - g_spriteExtentAndUnitConstants;
#endif
#line 293
#if __SIZEOF_POINTER__ > 4
        height = 1 << (GUEST_GET(texture->header, struct ImageHeader *)->heightShift + 5);
#else
#line 293
        height = 1 << (texture->header->heightShift + 5);
#endif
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

#if __SIZEOF_POINTER__ > 4
    entry = GUEST_GET(((ChildB4 *)childNode)->attachedEntity, void *);
#else
#line 307
    entry = ((ChildB4 *)childNode)->attachedEntity;
#endif
#line 308
    if (entry != 0) {
        if (entry == (void *)-1) {
            ((ChildB4 *)childNode)->mat[g_lightingBufferIndex] = ((ChildB4 *)childNode)->mat[g_lightingBufferIndex ^ 1];
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(((ChildB4 *)childNode)->attachedEntity, 0);
#else
#line 311
            ((ChildB4 *)childNode)->attachedEntity = 0;
#endif
#line 312
        } else {
            Graphu64_ConvertMatrixToFloat(local, &((struct EffectActor *)entry)->u60.matrices[g_lightingBufferIndex]);
#line 314
            scale = g_childTransformDefaultScale;
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(((ParticleEffect *)entry)->entry, struct EffectEntry *)->rangeModeFlag != 0) {
#else
#line 315
            if (((ParticleEffect *)entry)->entry->rangeModeFlag != 0) {
#endif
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
#if __SIZEOF_POINTER__ > 4
        ((ChildB4 *)childNode)->remainingLifetime = GUEST_GET(parentNode->definition, DefC *)->segmentLifetime;
#else
#line 327
        ((ChildB4 *)childNode)->remainingLifetime = parentNode->definition->segmentLifetime;
#endif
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
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(state->nodes, ChildB4 *);
#else
#line 339
        node = (ChildB4 *)state->nodes;
#endif
#line 340
        if (node != 0) {
            do {
                node->fraction = accum / state->amount;
                delta = node->length;
#if __SIZEOF_POINTER__ > 4
                node = GUEST_GET(node->next, ChildB4 *);
#else
#line 344
                node = node->next;
#endif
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
        Linked_UpdateRibbonMatrices(ribbon, GUEST_PTR(camera, void *));
#line 358
    }
    if (state->vertexCount >= 2) {
        if (state->renderMode >= 0) {
            Linked_DrawTexturedRibbon(GUEST_PTR(pool, void *), ribbon, GUEST_PTR(camera, void *));
            return;
        }
        Fx_DrawColoredRibbon(GUEST_PTR(pool, void *), ribbon, GUEST_PTR(camera, void *));
    }
}

void Fx_AppendAttachedTransform(void *ribbonOwner, void *attachmentState, void *particle, s32 sourceMatrix) {
    ItemMenuRenderNode *state = attachmentState;
    f32 local[16];
    Shared_Particle *entry;
    f32 scale;

#if __SIZEOF_POINTER__ > 4
    entry = GUEST_GET(state->object, Shared_Particle *);
#else
#line 374
    entry = state->object;
#endif
#line 375
    if (entry == particle && state->value > 0.0f) {
        Graphu64_ConvertMatrixToFloat(local, GUEST_PTR(sourceMatrix, void *));
        scale = g_attachedTransformDefaultScale;
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(entry->desc, struct Shared_ParticleDesc *)->renderModel != 0) {
#else
#line 378
        if (entry->desc->renderModel != 0) {
#endif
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

#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(owner->lists.inactive.head, ItemMenuRenderNode *);
#else
#line 390
    node = owner->lists.inactive.head;
#endif
#line 391
    if (node != 0) {
        do {
#if __SIZEOF_POINTER__ > 4
            if (((s32)GUEST_GET_WORD(node->object)) == particleAddress) {
#else
#line 393
            if ((s32)node->object == particleAddress) {
#endif
#line 394
                if (node->contextId == contextId) {
                    return node;
                }
            }
#if __SIZEOF_POINTER__ > 4
            node = GUEST_GET(node->next, ItemMenuRenderNode *);
#else
#line 398
            node = node->next;
#endif
#line 399
        } while (node != 0);
    }
    return 0;
}

void Fx_DrawEffectPasses(void *pool, void *camera) {
    ItemMenuRenderNode *node;

#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(((RibbonWorld *)pool)->lists.inactive.head, ItemMenuRenderNode *);
#else
#line 407
    node = ((RibbonWorld *)pool)->lists.inactive.head;
#endif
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
#if __SIZEOF_POINTER__ > 4
                    Linked_DrawTexturedRibbon(pool, node, camera);
                } else {
                    Fx_DrawColoredRibbon(pool, node, camera);
#else
#line 418
                    Linked_DrawTexturedRibbon(pool, node, camera);
                } else {
                    Fx_DrawColoredRibbon(pool, node, camera);
#endif
#line 421
                }
            }
        }
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(node->next, ItemMenuRenderNode *);
#else
#line 424
        node = node->next;
#endif
#line 425
    }

#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(((RibbonWorld *)pool)->lists.inactive.head, ItemMenuRenderNode *);
#else
#line 427
    node = ((RibbonWorld *)pool)->lists.inactive.head;
#endif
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
#if __SIZEOF_POINTER__ > 4
                    Linked_DrawTexturedRibbon(pool, node, camera);
                } else {
                    Fx_DrawColoredRibbon(pool, node, camera);
#else
#line 438
                    Linked_DrawTexturedRibbon(pool, node, camera);
                } else {
                    Fx_DrawColoredRibbon(pool, node, camera);
#endif
#line 441
                }
            }
        }
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(node->next, ItemMenuRenderNode *);
#else
#line 444
        node = node->next;
#endif
#line 445
    }
}

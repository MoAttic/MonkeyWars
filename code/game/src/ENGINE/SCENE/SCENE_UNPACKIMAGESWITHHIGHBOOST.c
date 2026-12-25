#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "COMMON/WORLDRECAT1B6A4.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/WORLDSORTENTRY.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "TYPES.H"
#include "COMMON/SCENE_SECTOR_OPERATIONS.H"
#include "TYPES.H"
#include "RENDER/GETPACKSECTION.H"
#include "WORLD/SCENE_UNPACKIMAGESWITHHIGHBOOST.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAMEPLAY_REACTION_RULES.H"

/* Collects platform actors, records the special actor and selects one of three random states. */

extern void *g_sceneSpecialModelBd6Actor;
void Scene_CollectSecondarySpecialActors(Shared_World *scene) {
 s32 count=0,i=9,offset=36;LevelActor *actor=((LevelActor *)(scene->actors));
#line 25
 ((g_sceneSpecialModelBd6Actor) = (0));
 do {g_sceneSpecialActorTables.platformActors[i] = 0;i--;offset-=4;} while(i>=0);
 i=0;
 if(scene->actorCount>0)do {
  if((((ActorDefinitionModelRecord *)(actor->definition)))->kind==3) {if((((ActorDefinitionModelRecord *)(actor->definition)))->modelIndex==3030){if(scene->actorCount)((LevelActor *)ptr_set_ret(&g_sceneSpecialModelBd6Actor, (void *)(actor)));else ((LevelActor *)ptr_set_ret(&g_sceneSpecialModelBd6Actor, (void *)(actor)));}}
#line 30
  else if((((ActorDefinitionModelRecord *)(actor->definition)))->kind==10) {if(actor->type==1614)((LevelActor *)ptr_set_ret((void **)&g_sceneSpecialActorTables.platformActors[count++], (void *)(actor)));}
#line 31
  if(count>=10)return;
  actor++;

 }while(++i<scene->actorCount);
 MatchRules_DrawFragTagSkin(&g_gameSettings.counters);
}

extern void OnScreen_GetImageEntry(void *table, s32 index, void **out, u8 *tag);

/* Remaps every 4-bit pixel of every image in each of the 256 entries of a table through the given
   nibble table. An entry holds its images row by row, each a width and height pair and then its pixels. */
static void remapImageTable(void *table, const u8 *remap) {
    for (s32 i = 0; i < 256; i++) {
        void *data;
        u8 tag;
        OnScreen_GetImageEntry(table, i, &data, &tag);
        if (data == 0) {
            continue;
        }
        const ImageSet *set = data;
        struct IntPair *image = (struct IntPair *)((ImageSet *)data + 1);
        for (s32 row = 0; row < set->rows; row++) {
            for (s32 column = 0; column < set->columns; column++) {
                const u32 bytes = ((u32)image->first * (u32)image->second) >> 1u;
                u8 *pixel = (u8 *)(image + 1);
                for (u32 n = 0; n < bytes; n++, pixel++) {
                    const u32 value = *pixel;
                    *pixel = (u8)(((u32)remap[value >> 4u] << 4u) | (u32)remap[value & 0xFu]);
                }
                image = (struct IntPair *)((u8 *)image + bytes) + 1;
            }
        }
    }
}

void Scene_RemapFourBitImagePixels(void *unused0, void *table, u8 *remap) {
    (void)unused0;
    remapImageTable(table, remap);
}

/* Remaps the images of a resource through the nibble table g_imageLowBoostNibbleRemap, once the resource has been loaded. */

extern s32 Ppdecom_UnpackResource(void *resource, s32 flags);

void Scene_UnpackImagesWithLowBoost(void *unused0, void **resource) {
    (void)unused0;
    if (Ppdecom_UnpackResource((void *)resource, 0) != 0) {
        remapImageTable(*resource, g_imageLowBoostNibbleRemap);
    }
}

/* Remaps the images of a resource through the nibble table g_imageHighBoostNibbleRemap, once the resource has been loaded. */

void Scene_UnpackImagesWithHighBoost(void *unused0, void **resource) {
    (void)unused0;
    if (Ppdecom_UnpackResource((void *)resource, 0) != 0) {
        remapImageTable(*resource, g_imageHighBoostNibbleRemap);
    }
}

/* ROM-grounded data: src/g_scene_TestNearbyActiveActorConstantWords_SceneUnpackimageswithhighboost.c */
const float g_scene_TestNearbyActiveActorConstantWords[1] = {
    6553600.0f,
};

s32 Scene_TestSectorSectionTwoEntries(Shared_World *world)
{
    for (s32 i = 0; i < world->sectorCount; i++) {
        void **resource = (void **)world->sectors[i].resource;
#line 254
        const struct IntPair *section = GetPackSection(*resource, 2);
#line 255
        if (section->second != 0) {
            return 1;
        }
    }
    return 0;
}

/** Return an indexed record from the table at object offset 0xAC. */
void *Scene_GetStridedActorRecord(struct Shared_World *object, int index) {
    char *base = ((char *)(object->actorRecords));
#line 277
    int stride = *(int *)base;
    return base + (index * stride + 8);
}

extern void Graphu64_SubtractVectors(CVector3 *difference, CVector3 *leftVector, CVector3 *rightVector);

/* Reports whether rightVector is within range of actor, using its type and state to pick the check. */

s32 Scene_ClassifyNearbySpecialActor(SharedPlayer *player, CVector3 *rightVector) {
    CVector3 delta;
    u16 type;

    if (player->actor.kind == 1 && *((char *)(player->actor.definition)) == 7) {
#line 314
        Graphu64_SubtractVectors(&delta, &player->actor.position0, rightVector);
        delta.y = 0;
        if (262144.0f < delta.x * delta.x + delta.z * delta.z) {
            return 0;
        }
        return 0xFF;
    }
    if (*((char *)(player->actor.definition)) != 1) {
#line 322
        return 0;
    }
    type = player->actor.type;
    if (type == 1102 || type == 1107 || type == 1105 || type == 1104 ||
        type == 1108 || type == 1109 || type == 1110) {
        return 0xFF;
    }
    return 0;
}

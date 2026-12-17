#include "PORT/STORAGE_VIEW.H"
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
#include "n64c_guest_os.h"
#include "RENDER/SETN64_GETPACKSECTION.H"
#include "WORLD/SCENE_UNPACKIMAGESWITHHIGHBOOST.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"

/* Collects platform actors, records the special actor and selects one of three random states. */

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_sceneSpecialActorTables[];
#else
#line 20
extern unsigned char g_sceneSpecialActorTables[];
#define g_sceneSpecialActorTables STORAGE_VIEW(g_sceneSpecialActorTables, LevelActor *[])
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_sceneSpecialModelBd6Actor;
#else
#line 21
extern LevelActor *g_sceneSpecialModelBd6Actor;
#endif
extern s32 XPlus_NextRandomInteger(void);
void Scene_CollectSecondarySpecialActors(LevelActorArrayView *scene) {
#if __SIZEOF_POINTER__ > 4
 s32 count=0,i=9,offset=36;LevelActor *actor=GUEST_GET(scene->actors, LevelActor *);
#else
#line 24
 s32 count=0,i=9,offset=36;LevelActor *actor=scene->actors;
#endif
#line 25
#if __SIZEOF_POINTER__ > 4
 GUEST_SET(g_sceneSpecialModelBd6Actor, 0);
#else
#line 25
 g_sceneSpecialModelBd6Actor=0;
#endif
#if __SIZEOF_POINTER__ > 4
 do {GUEST_SET_WORD(*(N64cGuestPtr *)((char *)g_sceneSpecialActorTables+offset), 0);i--;offset-=4;} while(i>=0);
#else
#line 27
 do {*(LevelActor **)((char *)g_sceneSpecialActorTables+offset)=0;i--;offset-=4;} while(i>=0);
#endif
 i=0;
 if(scene->count>0)do {
#if __SIZEOF_POINTER__ > 4
  if((GUEST_GET(actor->definition, struct Def *))->type==3) {if((GUEST_GET(actor->definition, struct Def *))->id==3030){if(scene->count)((LevelActor *)n64c_guest_set_ret(&g_sceneSpecialModelBd6Actor, (void *)(actor)));else ((LevelActor *)n64c_guest_set_ret(&g_sceneSpecialModelBd6Actor, (void *)(actor)));}}
#else
#line 29
  if(((struct Def *)actor->definition)->type==3) {if(((struct Def *)actor->definition)->id==3030){if(scene->count)g_sceneSpecialModelBd6Actor=actor;else g_sceneSpecialModelBd6Actor=actor;}}
#endif
#line 30
#if __SIZEOF_POINTER__ > 4
  else if((GUEST_GET(actor->definition, struct Def *))->type==10) {if(actor->type==1614)((LevelActor *)n64c_guest_set_ret(&g_sceneSpecialActorTables[count++], (void *)(actor)));}
#else
#line 30
  else if(((struct Def *)actor->definition)->type==10) {if(actor->type==1614)g_sceneSpecialActorTables[count++]=actor;}
#endif
#line 31
  if(count>=10)return;
  actor++;

 }while(++i<scene->count);
 g_gameSettings.counters.m_nFragTagSkin=XPlus_NextRandomInteger()%3;
}

/* Remaps every 4-bit pixel of every image in each of the 256 entries of a table through the given
   nibble table. */

extern void OnScreen_GetImageEntry(void *table, s32 index, void **out, u8 *tag);

void Scene_RemapFourBitImagePixels(void *unused0, void *table, u8 *remap) {
    s32 i;
    void *data;
    u8 tag;
    ImageSet *set;
    struct IntPair *image;
    s32 rows;
    s32 columns;
    u32 count;
    u8 *pixel;
    s32 hi;
    s32 lo;
    s32 end;
    s32 width;
    s32 height;

    i = 0;
    end = -1;
    for (; i < 256; i++) {
        end = -1;
        OnScreen_GetImageEntry(table, i, &data, &tag);
        rows = data == 0;
        if (rows) {
            continue;
        }
        set = data;
        rows = set->rows;
        rows--;
        image = (struct IntPair *)(set + 1);
        while (1) {
            if (rows == end) {
                break;
            }
            columns = set->columns;
            columns--;
            for (; columns != end; columns--) {
                width = image->first;
                height = image->second;
                count = (u32)(width * height) >> 1;
                pixel = (u8 *)(image + 1);
                while (count--) {
                    hi = *pixel >> 4;
                    lo = *pixel & 0xF;
                    hi = remap[hi];
                    lo = remap[lo];
                    *pixel = (hi << 4) | lo;
                    pixel++;
                }
                image = (struct IntPair *)((u8 *)image + ((u32)(width * height) >> 1));
                image++;
            }
            rows--;
        }
    }
}

/* Remaps every 4-bit pixel of every image in each of the 256 entries of a resource through the nibble table g_imageLowBoostNibbleRemap, once the resource has been loaded by Ppdecom_UnpackResource_SceneUnpackimageswithhighboost. */

extern s32 Ppdecom_UnpackResource(void *resource, s32 flags);

void Scene_UnpackImagesWithLowBoost(void *unused0, void **resource) {
    s32 i;
    void *data;
    u8 tag;
    void *table;
    u8 *remap;
    ImageSet *set;
    struct IntPair *image;
    s32 rows;
    s32 columns;
    u32 count;
    u8 *pixel;
    s32 hi;
    s32 lo;
    s32 end;
    s32 width;
    s32 height;

    end = Ppdecom_UnpackResource(resource, 0) == 0;
    if (end) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    table = GUEST_GET(*(N64cGuestPtr *)resource, void *);
#else
#line 125
    table = *resource;
#endif
    remap = g_imageLowBoostNibbleRemap;
    do {
        for (i = 0; i < 256; i++) {
            end = -1;
            OnScreen_GetImageEntry(table, i, &data, &tag);
            if (data == 0) {
                continue;
            }
            set = data;
            rows = set->rows;
            rows--;
            image = (struct IntPair *)(set + 1);
            while (1) {
                if (rows == end) {
                    break;
                }
                columns = set->columns;
                columns--;
                for (; columns != end; columns--) {
                    width = image->first;
                    height = image->second;
                    count = (u32)(width * height) >> 1;
                    pixel = (u8 *)(image + 1);
                    while (count--) {
                        hi = *pixel >> 4;
                        lo = *pixel & 0xF;
                        hi = remap[hi];
                        lo = remap[lo];
                        *pixel = (hi << 4) | lo;
                        pixel++;
                    }
                    image = (struct IntPair *)((u8 *)image + ((u32)(width * height) >> 1));
                    image++;
                }
                rows--;
            }
        }
    } while (0);
}

/* Remaps every 4-bit pixel of every image in each of the 256 entries of a resource through the nibble table g_imageHighBoostNibbleRemap, once the resource has been loaded by Ppdecom_UnpackResource_SceneUnpackimageswithhighboost. Adapted from Scene_UnpackImagesWithLowBoost with the nibble table changed to g_imageHighBoostNibbleRemap. */

void Scene_UnpackImagesWithHighBoost(void *unused0, void **resource) {
    s32 i;
    void *data;
    u8 tag;
    void *table;
    u8 *remap;
    ImageSet *set;
    struct IntPair *image;
    s32 rows;
    s32 columns;
    u32 count;
    u8 *pixel;
    s32 hi;
    s32 lo;
    s32 end;
    s32 width;
    s32 height;

    end = Ppdecom_UnpackResource(resource, 0) == 0;
    if (end) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    table = GUEST_GET(*(N64cGuestPtr *)resource, void *);
#else
#line 190
    table = *resource;
#endif
    remap = g_imageHighBoostNibbleRemap;
    do {
        for (i = 0; i < 256; i++) {
            end = -1;
            OnScreen_GetImageEntry(table, i, &data, &tag);
            if (data == 0) {
                continue;
            }
            set = data;
            rows = set->rows;
            rows--;
            image = (struct IntPair *)(set + 1);
            while (1) {
                if (rows == end) {
                    break;
                }
                columns = set->columns;
                columns--;
                for (; columns != end; columns--) {
                    width = image->first;
                    height = image->second;
                    count = (u32)(width * height) >> 1;
                    pixel = (u8 *)(image + 1);
                    while (count--) {
                        hi = *pixel >> 4;
                        lo = *pixel & 0xF;
                        hi = remap[hi];
                        lo = remap[lo];
                        *pixel = (hi << 4) | lo;
                        pixel++;
                    }
                    image = (struct IntPair *)((u8 *)image + ((u32)(width * height) >> 1));
                    image++;
                }
                rows--;
            }
        }
    } while (0);
}

/* ROM-grounded data: src/g_scene_TestNearbyActiveActorConstantWords_SceneUnpackimageswithhighboost.c */
const float g_scene_TestNearbyActiveActorConstantWords[1] = {
    6553600.0f,
};

s32 Scene_TestSectorSectionTwoEntries(Shared_World *world)
{
  Shared_World *elem;
  s32 i;
  void *field;
  char *unusedPointer1;
  void *ret;
  s32 count;
  count = world->sectorCount;
  if (count <= 0)
  {
    return 0;
  }
  i = 0;
  elem = world;
  do
  {
#if __SIZEOF_POINTER__ > 4
    field = GUEST_GET(world->sectors[i].resource, void *);
#else
#line 253
    field = world->sectors[i].resource;
#endif
#line 254
    ret = SetN64_GetPackSection(GUEST_PTR(*((s32 *) field), void *), 2);
#line 255
    if ((((struct IntPair *)ret)->second) != 0)
    {
      if (world || i)
      {
        return 1;
      }
      else
      {
        return 1;
      }
    }
    count = world->sectorCount;
    i += 1;

  }
  while (i < count);
  return 0;
}

/** Return an indexed record from the table at object offset 0xAC. */
void *Scene_GetStridedActorRecord(struct Shared_World *object, int index) {
#if __SIZEOF_POINTER__ > 4
    char *base = GUEST_GET(object->actorRecords, char *);
#else
#line 276
    char *base = (char *)object->actorRecords;
#endif
#line 277
    int stride = *(int *)base;
    return base + (index * stride + 8);
}

extern void Graphu64_SubtractVectors(CVector3 *difference, CVector3 *leftVector, CVector3 *rightVector);

s32 Scene_TestNearbyActiveActor(struct SceneNearestActorView *actor, CVector3 *rightVector) {
    CVector3 vector;
    f32 magnitude;
    u16 type;

    Graphu64_SubtractVectors(&vector, &actor->x, rightVector);
    magnitude = (vector.x * vector.x) + (vector.y * vector.y) + (vector.z * vector.z);
#if __SIZEOF_POINTER__ > 4
    if (*GUEST_GET(actor->kind, s32 *) != 1) {
#else
#line 290
    if (*actor->kind != 1) {
#endif
#line 291
        return 0;
    }
    type = actor->team;
    if (type == 1102 || type == 1107 || type == 1105 || type == 1104 ||
        type == 1108 || type == 1109 || type == 1110) {
        return 0;
    }
    if (actor->active == 0) {
        return 0;
    }
    if (actor->state == 61) {
        return 0;
    }
    return magnitude <= g_sceneImageVectorTolerance;
}

/* Reports whether rightVector is within range of actor, using its type and state to pick the check. */

s32 Scene_ClassifyNearbySpecialActor(NearbySpecialActorView *player, CVector3 *rightVector) {
    CVector3 delta;
    u16 type;

#if __SIZEOF_POINTER__ > 4
    if (player->kind == 1 && *GUEST_GET(player->definition, char *) == 7) {
#else
#line 313
    if (player->kind == 1 && *player->definition == 7) {
#endif
#line 314
        Graphu64_SubtractVectors(&delta, &((Player *)(player))->pos, rightVector);
        delta.y = 0;
        if (262144.0f < delta.x * delta.x + delta.z * delta.z) {
            return 0;
        }
        return 0xFF;
    }
#if __SIZEOF_POINTER__ > 4
    if (*GUEST_GET(player->definition, char *) != 1) {
#else
#line 321
    if (*player->definition != 1) {
#endif
#line 322
        return 0;
    }
    type = player->modelId;
    if (type == 1102 || type == 1107 || type == 1105 || type == 1104 ||
        type == 1108 || type == 1109 || type == 1110) {
        return 0xFF;
    }
    return 0;
}
#if defined(VERSION_EU_X)
unsigned int func_8028E860_de_padding_8F66C[1] = {
    0x00000000,
};
#endif

#if defined(VERSION_EU)
unsigned int k_SceneUnpackimageswithhighboostEncodedWordsBlock1[3] = {
    0x24E7FFFF, 0x0065102B, 0x50400004,
};
#endif

#if defined(VERSION_DE)
float k_SceneUnpackimageswithhighboostEncodedWords[3] = {
    1.0e-06f, 1.0e-06f, 1.0e-06f,
};
#endif

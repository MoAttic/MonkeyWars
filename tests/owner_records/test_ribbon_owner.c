/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Which particles share a ribbon: linked particles (flag 0x10000) of one type and one owner draw one ribbon, whatever spawn
 * count they were made with, and any other particle has a ribbon of its own. The owner is compared as a whole pointer. The
 * real function runs, the lists and the segment pool are recorded here. */
#include "COMMON/WORLD.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "LISTS/LISTS.H"
#include "RENDER/RIBBON_SHAPES.H"
#include "RENDER/ANIMATION_FRAME_AND_RIBBON_VIEWS.H"
#include "PORT/GAME_FAIL.H"
#include "qcommon/com_rng.h"
#include "test_check.h"

#include <setjmp.h>
#include <stdint.h>
#include <string.h>

enum { LINKED = 0x10000, TYPE_SHOT = 40, TYPE_SPARK = 41, RIBBON = 6, SEGMENTS = 8 };

extern void Fx_AttachActorRibbon(RibbonWorld *world, Shared_Particle *actor, s32 resourceId);
extern s32 Fx_SelectAnimationFrame(ItemMenuRenderNode *state, AnimationFrameDefinition *definition, s32 *frameCount);

/* The ribbon record of the pack: a life of two seconds, no texture and the first two shapes. */
static struct {
    f32 life;
    char reserved4[0xC];
    s16 texture;
    char reserved12[0xD];
    u8 first, second;
} definition = {.life = 2.0f, .texture = -1, .first = 0, .second = 1};
_Static_assert(sizeof definition == 36, "ribbon pack record");

Shared_World g_world;
static const RibbonCorner corners[2];
const RibbonCorner *const g_ribbonBlendResourceTable[RIBBON_SHAPES] = {&corners[0], &corners[1], [RIBBON_SHAPES - 1] = &corners[1]};

static RibbonWorld world;
static RibbonSegment segments[SEGMENTS];
static int ribbons, segmentCount;

ListLink *Lists_MoveHeadToInactiveList(Lists18 *lists)
{
    Test_Check((void *)lists == (void *)&world.lists, "the ribbon comes from the ribbon world");
    ItemMenuRenderNode *node = &world.shapes[ribbons++];
    node->next = world.lists.inactive.head;
    world.lists.inactive.head = node;
    return (ListLink *)node;
}
void Lists_ClearHeader(ListHeader *list) { (void)list; }
void *Scene_GetLinkedResourceSection(void *scene, s32 index)
{
    Test_Check(scene == (void *)&g_world && index == RIBBON, "the ribbon definition is the one asked for");
    return &definition;
}
void Textload_LocateTextureResource(void *resource, s32 section)
{
    (void)resource;
    (void)section;
    Test_Check(false, "this ribbon has no texture");
}
s32 Particle_TexturePalette(const Shared_Particle *actor)
{
    (void)actor;
    Test_Check(false, "this ribbon has no palette");
    return 0;
}
void Graphu64_IdentityMatrix(void *matrix) { memset(matrix, 0, 16 * sizeof(f32)); }
void *Fx_AppendRibbonSegment(void *owner, void *ribbon, void *local)
{
    (void)ribbon;
    (void)local;
    Test_Check(owner == (void *)&world && segmentCount < SEGMENTS, "the segment comes from the ribbon world");
    return &segments[segmentCount++];
}

static jmp_buf fatal;

_Noreturn void G_Fatal(const char *format, ...)
{
    (void)format;
    longjmp(fatal, 1);
}

MoTechRng *Com_RngLocal(Com_RngModule module) { (void)module; return 0; }
int motech_rng_range_u32(MoTechRng *rng, uint32_t low, uint32_t high, uint32_t *value)
{
    (void)rng;
    (void)high;
    *value = low;
    return MOTECH_OK;
}

/** Tells whether attaching a ribbon to a particle stops the game. */
static bool attach_stops_the_game(Shared_Particle *particle)
{
    if (setjmp(fatal) != 0) return true;
    Fx_AttachActorRibbon(&world, particle, RIBBON);
    return false;
}

/** Tells whether a frame pick over a count stops the game. */
static bool pick_stops_the_game(s32 count)
{
    static ItemMenuRenderNode state;
    static AnimationFrameDefinition looping = {.mode = 2};
    if (setjmp(fatal) != 0) return true;
    Fx_SelectAnimationFrame(&state, &looping, &count);
    return false;
}

/** A record that names a shape past the table, and a pick with no frame, stop the game before they are read. */
static void check_refusals(void)
{
    static Shared_Particle particle;
    static struct EffectEntry single;

    Fx_AttachActorRibbon(&world, 0, RIBBON);
    Fx_AttachActorRibbon(0, &particle, RIBBON);
    Fx_AttachActorRibbon(&world, &particle, RIBBON); /* no effect entry */
    Test_Check(particle.activeSwooshes == 0, "a missing world, particle or entry attaches nothing");

    particle.desc = &single;
    definition.first = RIBBON_SHAPES;
    Test_Check(attach_stops_the_game(&particle), "a first shape past the table");
    definition.first = 0;
    definition.second = 255;
    Test_Check(attach_stops_the_game(&particle), "a second shape past the table");
    definition.second = 1;
    Test_Check(pick_stops_the_game(0), "no frame to pick from");
    Test_Check(pick_stops_the_game(-4), "a negative frame count");
    Test_Check(!pick_stops_the_game(1), "one frame is enough to pick from");

    definition.first = definition.second = RIBBON_SHAPES - 1;
    Test_Check(!attach_stops_the_game(&particle), "the last shape of the table is taken");
}

static ItemMenuRenderNode *attach(Shared_Particle *particle, struct EffectEntry *entry, u16 type, void *owner, s32 *spawnCount)
{
    memset(particle, 0, sizeof *particle);
    particle->desc = entry;
    particle->inst.type = type;
    particle->owner = owner;
    particle->ownerId = spawnCount;
    Fx_AttachActorRibbon(&world, particle, RIBBON);
    Test_Check(particle->activeSwooshes == 1, "the particle holds one ribbon");
    return world.lists.inactive.head;
}

int main(void)
{
    static Shared_Particle first, second, other, typed, alone, twin;
    static struct EffectEntry linked, single;
    s32 counts[2] = {0, 0};
    /* A 64-bit build gives both owners the same low 32 bits. A 32-bit pointer has no more bits, so they differ there. */
#if UINTPTR_MAX > UINT32_MAX
    void *owner = (void *)(uintptr_t)UINT64_C(0x100001000);
    void *otherOwner = (void *)(uintptr_t)UINT64_C(0x200001000);
#else
    void *owner = (void *)(uintptr_t)UINT32_C(0x10001000);
    void *otherOwner = (void *)(uintptr_t)UINT32_C(0x20001000);
#endif

    linked.flags = LINKED;
    ItemMenuRenderNode *ribbon = attach(&first, &linked, TYPE_SHOT, owner, &counts[0]);
    Test_Check(ribbons == 1 && ribbon->object == owner && ribbon->contextId == TYPE_SHOT,
               "a linked particle's ribbon belongs to the owner and the type");
    Test_Check(segments[0].attachedEntity == &first, "its first segment follows the particle");

    attach(&second, &linked, TYPE_SHOT, owner, &counts[1]);
    Test_Check(ribbons == 1, "the owner's next shot joins the ribbon, with another spawn count too");
    Test_Check(segmentCount == 2 && segments[1].attachedEntity == &second, "as its own segment");

    ribbon = attach(&other, &linked, TYPE_SHOT, otherOwner, &counts[0]);
    Test_Check(ribbons == 2 && ribbon->object == otherOwner, "another owner has its own ribbon, with the same spawn count");

    ribbon = attach(&typed, &linked, TYPE_SPARK, owner, &counts[0]);
    Test_Check(ribbons == 3 && ribbon->contextId == TYPE_SPARK, "another type of the owner has its own ribbon");

    ribbon = attach(&alone, &single, TYPE_SHOT, owner, &counts[0]);
    Test_Check(ribbons == 4 && ribbon->object == &alone && ribbon->contextId == -1,
               "a particle that is not linked owns its ribbon");
    ribbon = attach(&twin, &single, TYPE_SHOT, owner, &counts[0]);
    Test_Check(ribbons == 5 && ribbon->object == &twin, "and shares it with no other");
    Test_Check(segmentCount == 4, "only linked particles start with a segment");
    check_refusals();
    puts("ribbon_owner: ok");
    return 0;
}

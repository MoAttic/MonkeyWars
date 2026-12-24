/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A shot that leaves a ribbon draws it between two shapes of the shape table: each shape is real data of its own size, and
 * the trail starts at the first shape and ends at the second. A ribbon without a texture lets go of its shot when the shot
 * is gone, a segment taken from the pool follows no shot, and an effect may name the first record of its pack. */
#include "RENDER/ANIMATION_FRAME_AND_RIBBON_VIEWS.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RENDER/LINKED_BUILDCOLOREDRIBBONVERTICES.H"
#include "RENDER/RIBBON_SHAPES.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "test_check.h"

#include <math.h>
#include <string.h>

extern void Hud_InitializeWorldActorPools(RibbonWorld *world);
extern void *Lists_MoveHeadToInactiveList(struct Lists18 *lists);
extern void *Fx_AppendRibbonSegment(void *effectSystem, void *ribbon, void *local);
extern void Fx_DetachParticleSwooshes(RibbonWorld *effectWorld, Shared_Particle *detachedEntity);

enum { LINE = 0, PENTAGON = 2, PENTAGON_POINT = 3, UNIT_LINE = 4, CORNERS = 6 };

static const int corners[RIBBON_SHAPES] = {2, 2, CORNERS, CORNERS, 2, 2};

static void test_shapes(void)
{
    for (int shape = 0; shape < RIBBON_SHAPES; ++shape) {
        const RibbonCorner *corner = g_ribbonBlendResourceTable[shape];
        const float radius = shape == LINE || shape == PENTAGON ? 5.0f : shape == UNIT_LINE ? 1.0f : 0.0f;
        for (int i = 0; i < corners[shape]; ++i) {
            Test_Check(fabsf(hypotf(corner[i].position.x, corner[i].position.y) - radius) < 0.001f, "each corner lies on its shape");
            Test_Check(corner[i].position.z == 0.0f && corner[i].unused[0] == 0.0f, "a shape is flat");
        }
    }
    const RibbonCorner *pentagon = g_ribbonBlendResourceTable[PENTAGON];
    Test_Check(pentagon[0].position.x == pentagon[CORNERS - 1].position.x, "the pentagon closes");
}

/** Builds one row of a trail that eases from the pentagon to its point, at a share of its life. */
static void build(Vtx *row, f32 share)
{
    static struct {
        struct CROMSwoosh_t record;
        struct Blend more[CORNERS];
    } swoosh;
    static struct Blend blends[CORNERS];
    ItemMenuRenderNode ribbon;
    RibbonSegment segment;
    Morph morph;

    memset(&ribbon, 0, sizeof ribbon);
    memset(&segment, 0, sizeof segment);
    memset(&morph, 0, sizeof morph);
    for (int i = 0; i < CORNERS; ++i) blends[i].first = blends[i].second = (u16)i;
    swoosh.record.total = 1.0f;
    ribbon.node = &swoosh.record;
    ribbon.value = 1.0f;
    segment.value = share;
    morph.count = CORNERS;
    morph.blends = blends;
    morph.first = g_ribbonBlendResourceTable[PENTAGON];
    morph.second = g_ribbonBlendResourceTable[PENTAGON_POINT];
    morph.firstFrame = morph.secondFrame = 2.0f;
    Fx_BuildColoredRibbonVertices(&ribbon, &segment, row, &morph);
}

static void test_trail(void)
{
    Vtx row[CORNERS];
    build(row, 1.0f);
    Test_Check(row[0].x == 10 && row[0].y == 0, "a new row has the first corner of the first shape");
    Test_Check(row[1].x == 3 && row[1].y == 9 && row[4].y == -9, "and its other corners");
    build(row, 0.0f);
    for (int i = 0; i < CORNERS; ++i) Test_Check(row[i].x == 0 && row[i].y == 0, "an old row has shrunk to the second shape");
}

static void test_let_go(void)
{
    static RibbonWorld world;
    static Shared_Particle shot;
    static struct CROMSwoosh_t swoosh;
    float place[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {5, 6, 7, 1}};

    Hud_InitializeWorldActorPools(&world);
    for (int i = 0; i < 96; ++i) world.actors[i].attachedEntity = (Shared_Particle *)-1;
    ItemMenuRenderNode *ribbon = Lists_MoveHeadToInactiveList((struct Lists18 *)&world.lists);
    ribbon->node = &swoosh;
    ribbon->object = &shot;
    ribbon->flags = 2;
    ribbon->renderMode = -1;
    ribbon->cachedFrame = -1;
    shot.activeSwooshes = 1;
    for (int i = 0; i < 96; ++i) {
        const RibbonSegment *segment = Fx_AppendRibbonSegment(&world, ribbon, place);
        Test_Check(segment && segment == ribbon->tail && ribbon->vertexCount == i + 1, "the ribbon grows by one segment");
        Test_Check(segment->attachedEntity == 0, "a new segment follows no shot");
        Test_Check(segment->position.x == 5.0f && segment->position.z == 7.0f, "it lies where the shot is");
    }
    Test_Check(Fx_AppendRibbonSegment(&world, ribbon, place) == 0, "the pool ends");
    Test_Check(ribbon->flags == 2 && ribbon->renderMode == -1, "the pool stays out of the ribbon");
    Fx_DetachParticleSwooshes(&world, &shot);
    Test_Check(shot.activeSwooshes == 0 && ribbon->object == 0, "the ribbon lets go of its shot");
}

static void test_first_record(void)
{
    struct { u32 count, start, end; char records[8]; } pack = {1, 12, 20, "first"};
    Test_Check(strcmp(Effect_PackRef(&pack, 0), "first") == 0, "offset 0 is the first record");
    Test_Check(strcmp(Effect_PackRef(&pack, 2), "rst") == 0, "another offset counts from it");
}

int main(void)
{
    test_let_go();
    test_first_record();
    test_shapes();
    test_trail();
    puts("bot_shot_trail: ok");
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* motech:cartridge-boundary the lens of the scene is the 320 by 240 one of the game */
#include "tiny/tiny_scene.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "renderer/r_draw.h"
#include "tiny/tiny_light.h"

/** What the scene holds. */
enum { CRATES = 16, FIGHTERS = 8, PARTS = 7, PUFFS = 12, SPARKS = 32, BARS = 24, WEAPON_PARTS = 2 };
/** The design surface of the lens and of the HUD. */
enum { LENS_WIDTH = 320, LENS_HEIGHT = 240 };
enum { TEXTURE_SIDE = 64, TEXEL_BYTES = 4 };

/** The meshes that stay and the two that are written for each frame. */
typedef enum {
    MESH_FLOOR,
    MESH_WALL,
    MESH_PILLAR,
    MESH_FENCE,
    MESH_BOX,
    MESH_BALL,
    MESH_PUFF,
    MESH_SPARK,
    MESHES
} MeshId;
/** The materials, each with a texture of its own. */
typedef enum {
    LOOK_TILE,
    LOOK_BRICK,
    LOOK_STONE,
    LOOK_FENCE,
    LOOK_CRATE,
    LOOK_FIGHTER,
    LOOK_PUFF,
    LOOK_SPARK,
    LOOK_HUD,
    LOOKS
} LookId;

/** The measures of the arena, in units of the scene. */
static constexpr float HALF_ARENA = 1600.0f, WALL_TOP = 700.0f, EYE_HEIGHT = 170.0f,
                       EYE_RING = 1150.0f;
/** The lens: the nearest and the farthest distance and one over the tangent of half the height. */
static constexpr float NEAREST = 10.0f, FARTHEST = 6000.0f, FOCAL = 1.6f;
/** The distances where the haze starts and where it is whole. */
static constexpr float HAZE_NEAR = 900.0f, HAZE_FAR = 5200.0f;
static constexpr float FULL_TURN = 6.2831853f;
static constexpr float SKY[4] = {0.16f, 0.20f, 0.28f, 1.0f};

/** The draws of a frame at most: the four still meshes, every body, both clouds, the clear, the
 * weapon and the HUD. */
enum { STILL = 4, DRAWS = STILL + CRATES + FIGHTERS * PARTS + 2 + 1 + WEAPON_PARTS + 1 };

/** A triangle list with room for a fixed number of corners. */
typedef struct Mesh {
    R_Vertex *vertices;
    float (*normals)[3]; /* of a mesh that a lit scene lights, else nullptr */
    uint32_t *indices;
    size_t vertex_count, vertex_room;
    size_t index_count, index_room;
} Mesh;

/** A point or a direction. */
typedef struct Place {
    float x, y, z;
} Place;

/** A rectangle from its upper left corner along two edges, cut into equal quads. */
typedef struct Face {
    Place corner, across, down;
    uint32_t columns, rows;
    float repeat_across, repeat_down; /* how often the texture lies along each edge */
} Face;

struct TinyScene {
    Mesh meshes[MESHES];
    R_MaterialHandle looks[LOOKS];
    R_Draw draws[DRAWS];
    const R_Draw *order[DRAWS];
    size_t count;
    void *hud;
    size_t hud_bytes;
    float view[16], lens[16];
    R_FogState haze;
    uint32_t texture_filter;
    TinyLight *light; /* nullptr for a scene without lights */
    MoTechVec3 eye, feet[FIGHTERS];
    R_Build build;
    R_CommandList list;
};

/** How a texture looks: its tone, its seams and which texels show. */
typedef enum { SHAPE_SOLID, SHAPE_ROUND, SHAPE_LATTICE } Shape;
typedef struct Look {
    uint8_t red, green, blue;
    uint8_t seam; /* texels between two dark seams, 0 for none */
    Shape shape;
    uint32_t blend;
    uint32_t alpha_compare;
    bool solid; /* tests and writes the depth */
    bool flat;  /* lies on the screen, with no depth */
} Look;

static const Look looks[LOOKS] = {
    [LOOK_TILE] = {150, 140, 120, 32, SHAPE_SOLID, R_BLEND_NONE, R_ALPHA_COMPARE_NONE, true, false},
    [LOOK_BRICK] = {160, 96, 72, 16, SHAPE_SOLID, R_BLEND_NONE, R_ALPHA_COMPARE_NONE, true, false},
    [LOOK_STONE] = {130, 134, 140, 32, SHAPE_SOLID, R_BLEND_NONE, R_ALPHA_COMPARE_NONE, true,
                    false},
    [LOOK_FENCE] = {190, 190, 170, 0, SHAPE_LATTICE, R_BLEND_NONE, R_ALPHA_COMPARE_THRESHOLD, true,
                    false},
    [LOOK_CRATE] = {170, 128, 64, 16, SHAPE_SOLID, R_BLEND_NONE, R_ALPHA_COMPARE_NONE, true, false},
    [LOOK_FIGHTER] = {200, 170, 140, 0, SHAPE_SOLID, R_BLEND_NONE, R_ALPHA_COMPARE_NONE, true,
                      false},
    [LOOK_PUFF] = {170, 170, 176, 0, SHAPE_ROUND, R_BLEND_ALPHA, R_ALPHA_COMPARE_NONE, false,
                   false},
    [LOOK_SPARK] = {255, 220, 150, 0, SHAPE_ROUND, R_BLEND_ADDITIVE, R_ALPHA_COMPARE_NONE, false,
                    false},
    [LOOK_HUD] = {220, 220, 230, 8, SHAPE_SOLID, R_BLEND_ALPHA, R_ALPHA_COMPARE_NONE, false, true},
};

/** A number from 0 to 1 that only depends on its seed. */
static float noise(uint32_t seed) {
    uint32_t mixed = seed * 2654435761u;
    mixed ^= mixed >> 15u;
    mixed *= 2246822519u;
    mixed ^= mixed >> 13u;
    return (float)(mixed & 0xFFFFu) / 65535.0f;
}

/** How much of a texel shows, 0 to 255. */
static uint8_t texel_alpha(Shape shape, uint32_t x, uint32_t y) {
    enum { LATTICE = 16, WIRE = 3 };
    if (shape == SHAPE_SOLID)
        return UINT8_MAX;
    if (shape == SHAPE_LATTICE)
        return (x + y) % LATTICE < WIRE || (x + TEXTURE_SIDE - y) % LATTICE < WIRE ? UINT8_MAX : 0;
    const float middle = (float)(TEXTURE_SIDE - 1) * 0.5f;
    const float across = ((float)x - middle) / middle;
    const float down = ((float)y - middle) / middle;
    const float left = fmaxf(1.0f - (across * across + down * down), 0.0f);
    return (uint8_t)(left * (float)UINT8_MAX);
}

/** True for a texel of a dark seam, which runs along every so many rows and columns. */
static bool on_seam(uint8_t every, uint32_t x, uint32_t y) {
    if (every == 0)
        return false;
    return x % every == 0 || y % every == 0;
}

/** Draws the texture of a look and registers it. */
static R_TextureHandle make_texture(const Look *look) {
    uint8_t texels[TEXTURE_SIDE * TEXTURE_SIDE * TEXEL_BYTES];
    const uint8_t tone[3] = {look->red, look->green, look->blue};
    for (uint32_t y = 0; y < TEXTURE_SIDE; y++)
        for (uint32_t x = 0; x < TEXTURE_SIDE; x++) {
            const bool seam = on_seam(look->seam, x, y);
            const float light = seam ? 0.45f : 0.8f + 0.2f * noise(y * TEXTURE_SIDE + x);
            uint8_t *texel = &texels[(y * TEXTURE_SIDE + x) * TEXEL_BYTES];
            for (size_t c = 0; c < 3u; c++)
                texel[c] = (uint8_t)((float)tone[c] * light);
            texel[3] = texel_alpha(look->shape, x, y);
        }
    return R_RegisterTexture(TEXTURE_SIDE, TEXTURE_SIDE, texels);
}

/** Registers the texture and the material of a look. */
static R_MaterialHandle make_material(const Look *look) {
    const R_TextureHandle texture = make_texture(look);
    if (texture == R_TEXTURE_NONE)
        return R_MATERIAL_NONE;
    R_MaterialSpec spec = R_MaterialDefault(texture);
    spec.state.sampler.filter = R_FILTER_LINEAR;
    spec.state.blend_mode = look->blend;
    spec.state.alpha_compare = look->alpha_compare;
    spec.state.alpha_cutoff = look->alpha_compare == R_ALPHA_COMPARE_NONE ? 0.0f : 0.5f;
    spec.state.cull_mode = look->solid && look->shape == SHAPE_SOLID ? R_CULL_BACK : R_CULL_NONE;
    spec.state.depth_test = !look->flat;
    spec.state.depth_write = look->solid;
    return R_RegisterMaterial(&spec);
}

/** Gives a mesh room for a number of grids of columns by rows quads. */
static bool make_mesh(Mesh *mesh, size_t grids, uint32_t columns, uint32_t rows) {
    mesh->vertex_room = grids * (columns + 1u) * (rows + 1u);
    mesh->index_room = grids * columns * rows * 6u;
    mesh->vertices = calloc(mesh->vertex_room, sizeof *mesh->vertices);
    mesh->indices = calloc(mesh->index_room, sizeof *mesh->indices);
    return mesh->vertices != nullptr && mesh->indices != nullptr;
}

/** Adds a corner. The rooms of make_mesh hold all that the scene adds. */
static void add_corner(Mesh *mesh, Place at, const float uv[2], const float color[4]) {
    if (mesh->vertex_count == mesh->vertex_room)
        abort();
    R_Vertex *out = &mesh->vertices[mesh->vertex_count++];
    *out = (R_Vertex){.position = {at.x, at.y, at.z}, .uv = {uv[0], uv[1]}};
    memcpy(out->color, color, sizeof out->color);
}

/** Joins the last corners, which lie row by row, into quads whose front goes against the clock. */
static void join_grid(Mesh *mesh, uint32_t columns, uint32_t rows) {
    const uint32_t line = columns + 1u;
    const uint32_t first = (uint32_t)mesh->vertex_count - line * (rows + 1u);
    for (uint32_t quad = 0; quad < columns * rows; quad++) {
        const uint32_t a = first + quad / columns * line + quad % columns;
        const uint32_t corners[6] = {a, a + line, a + line + 1u, a, a + line + 1u, a + 1u};
        if (mesh->index_count + 6u > mesh->index_room)
            abort();
        memcpy(&mesh->indices[mesh->index_count], corners, sizeof corners);
        mesh->index_count += 6u;
    }
}

/** The point of a face at a share of both its edges. */
static Place on_face(const Face *face, float across, float down) {
    return (Place){face->corner.x + face->across.x * across + face->down.x * down,
                   face->corner.y + face->across.y * across + face->down.y * down,
                   face->corner.z + face->across.z * across + face->down.z * down};
}

/** Adds a face. Its light varies from corner to corner, as a baked light does. */
static void add_face(Mesh *mesh, const Face *face, const float color[4]) {
    for (uint32_t row = 0; row <= face->rows; row++)
        for (uint32_t column = 0; column <= face->columns; column++) {
            const float across = (float)column / (float)face->columns;
            const float down = (float)row / (float)face->rows;
            const float light = 0.75f + 0.25f * noise(row * 97u + column * 31u);
            const float lit[4] = {color[0] * light, color[1] * light, color[2] * light, color[3]};
            add_corner(mesh, on_face(face, across, down),
                       (float[2]){across * face->repeat_across, down * face->repeat_down}, lit);
        }
    join_grid(mesh, face->columns, face->rows);
}

/** Adds a round body of radius 1 from y 1 down to y -1: a ball, or a post with straight sides. */
static void add_round(Mesh *mesh, uint32_t columns, uint32_t rows, bool ball) {
    for (uint32_t row = 0; row <= rows; row++)
        for (uint32_t column = 0; column <= columns; column++) {
            const float down = (float)row / (float)rows;
            const float across = (float)column / (float)columns;
            const float y = ball ? cosf(down * FULL_TURN * 0.5f) : 1.0f - 2.0f * down;
            const float radius = ball ? sinf(down * FULL_TURN * 0.5f) : 1.0f;
            const float x = sinf(across * FULL_TURN) * radius;
            const float light = 0.65f + 0.2f * y + 0.15f * x;
            add_corner(mesh, (Place){x, y, cosf(across * FULL_TURN) * radius},
                       (float[2]){across * 4.0f, down * 2.0f},
                       (float[4]){light, light, light, 1.0f});
        }
    join_grid(mesh, columns, rows);
}

/** Adds a box of half a side of 1. */
static void add_box(Mesh *mesh) {
    static const struct {
        Place corner, across, down;
        float light;
    } sides[6] = {
        {{-1, 1, 1}, {2, 0, 0}, {0, -2, 0}, 0.9f},  {{1, 1, -1}, {-2, 0, 0}, {0, -2, 0}, 0.6f},
        {{1, 1, 1}, {0, 0, -2}, {0, -2, 0}, 0.75f}, {{-1, 1, -1}, {0, 0, 2}, {0, -2, 0}, 0.7f},
        {{-1, 1, -1}, {2, 0, 0}, {0, 0, 2}, 1.0f},  {{-1, -1, 1}, {2, 0, 0}, {0, 0, -2}, 0.4f},
    };
    for (size_t i = 0; i < 6u; i++) {
        const Face face = {sides[i].corner, sides[i].across, sides[i].down, 2, 2, 1.0f, 1.0f};
        add_face(mesh, &face, (float[4]){sides[i].light, sides[i].light, sides[i].light, 1.0f});
    }
}

/** Adds the four walls, which face the middle. */
static void add_walls(Mesh *mesh) {
    static constexpr float SIDE = 2.0f * HALF_ARENA;
    const Face walls[4] = {
        {{-HALF_ARENA, WALL_TOP, -HALF_ARENA}, {SIDE, 0, 0}, {0, -WALL_TOP, 0}, 24, 6, 16.0f, 4.0f},
        {{HALF_ARENA, WALL_TOP, HALF_ARENA}, {-SIDE, 0, 0}, {0, -WALL_TOP, 0}, 24, 6, 16.0f, 4.0f},
        {{-HALF_ARENA, WALL_TOP, HALF_ARENA}, {0, 0, -SIDE}, {0, -WALL_TOP, 0}, 24, 6, 16.0f, 4.0f},
        {{HALF_ARENA, WALL_TOP, -HALF_ARENA}, {0, 0, SIDE}, {0, -WALL_TOP, 0}, 24, 6, 16.0f, 4.0f},
    };
    static const float light[4] = {0.9f, 0.7f, 0.8f, 0.75f};
    for (size_t i = 0; i < 4u; i++)
        add_face(mesh, &walls[i], (float[4]){light[i], light[i], light[i], 1.0f});
}

/** Moves the corners from a place in a mesh on: each axis is scaled and then moved. */
static void move_corners(Mesh *mesh, size_t from, Place scale, Place to) {
    for (size_t i = from; i < mesh->vertex_count; i++) {
        float *p = mesh->vertices[i].position;
        p[0] = p[0] * scale.x + to.x;
        p[1] = p[1] * scale.y + to.y;
        p[2] = p[2] * scale.z + to.z;
    }
}

/** A place on a ring around the middle. */
static Place on_ring(float share, float radius, float height) {
    return (Place){sinf(share * FULL_TURN) * radius, height, cosf(share * FULL_TURN) * radius};
}

enum { PILLARS = 8, FENCES = 4 };

/** Adds the posts of the arena. */
static void add_pillars(Mesh *mesh) {
    for (uint32_t i = 0; i < PILLARS; i++) {
        const size_t from = mesh->vertex_count;
        add_round(mesh, 12, 6, false);
        move_corners(mesh, from, (Place){70.0f, WALL_TOP * 0.5f, 70.0f},
                     on_ring(((float)i + 0.5f) / (float)PILLARS, 820.0f, WALL_TOP * 0.5f));
    }
}

/** Adds the fences, whose texture is cut out between the wires. */
static void add_fences(Mesh *mesh) {
    for (uint32_t i = 0; i < FENCES; i++) {
        const Place at = on_ring((float)i / (float)FENCES, 520.0f, 200.0f);
        const Face face = {
            {at.x - 200.0f, at.y, at.z}, {400.0f, 0, 0}, {0, -200.0f, 0}, 4, 2, 6.0f, 3.0f};
        add_face(mesh, &face, (float[4]){1.0f, 1.0f, 1.0f, 1.0f});
    }
}

/** Makes every mesh that stays. */
static bool make_meshes(TinyScene *scene) {
    Mesh *m = scene->meshes;
    static const struct {
        size_t grids;
        uint32_t columns, rows;
    } rooms[MESHES] = {
        [MESH_FLOOR] = {1, 24, 24},       [MESH_WALL] = {4, 24, 6},
        [MESH_PILLAR] = {PILLARS, 12, 6}, [MESH_FENCE] = {FENCES, 4, 2},
        [MESH_BOX] = {6, 2, 2},           [MESH_BALL] = {1, 10, 6},
        [MESH_PUFF] = {PUFFS, 1, 1},      [MESH_SPARK] = {SPARKS, 1, 1},
    };
    for (size_t i = 0; i < MESHES; i++)
        if (!make_mesh(&m[i], rooms[i].grids, rooms[i].columns, rooms[i].rows))
            return false;
    const Face floor = {{-HALF_ARENA, 0, -HALF_ARENA},
                        {2.0f * HALF_ARENA, 0, 0},
                        {0, 0, 2.0f * HALF_ARENA},
                        24,
                        24,
                        16.0f,
                        16.0f};
    add_face(&m[MESH_FLOOR], &floor, (float[4]){1.0f, 1.0f, 1.0f, 1.0f});
    add_walls(&m[MESH_WALL]);
    add_pillars(&m[MESH_PILLAR]);
    add_fences(&m[MESH_FENCE]);
    add_box(&m[MESH_BOX]);
    add_round(&m[MESH_BALL], 10, 6, true);
    return true;
}

/** The depth, 0 to 1, that the lens gives a distance. The fog of the game counts in it. */
static float depth_at(float distance) {
    return FARTHEST * (distance - NEAREST) / ((FARTHEST - NEAREST) * distance);
}

/** Sets the lens of the game's 4:3 picture, which the renderer widens, and the haze. */
static void set_lens(TinyScene *scene) {
    float *m = scene->lens;
    m[0] = FOCAL * (float)LENS_HEIGHT / (float)LENS_WIDTH;
    m[5] = FOCAL;
    m[10] = -(FARTHEST + NEAREST) / (FARTHEST - NEAREST);
    m[11] = -1.0f;
    m[14] = -2.0f * FARTHEST * NEAREST / (FARTHEST - NEAREST);
    scene->haze = (R_FogState){.enabled = true,
                               .mode = R_FOG_LINEAR_DEPTH,
                               .mix = R_FOG_MIX_COLOR,
                               .near_plane = depth_at(HAZE_NEAR),
                               .far_plane = depth_at(HAZE_FAR)};
    memcpy(scene->haze.color, SKY, sizeof scene->haze.color);
}

/** Gives the meshes of a lit scene their normals. The arena gets its place in the baked images in
 * the red and green of its corners, where a level with a light profile has it. */
static bool light_meshes(TinyScene *scene) {
    for (MeshId id = MESH_FLOOR; id <= MESH_BALL; id++) {
        Mesh *mesh = &scene->meshes[id];
        mesh->normals =
            Tiny_LightNormals(mesh->vertices, mesh->vertex_count, mesh->indices, mesh->index_count);
        if (mesh->normals == nullptr)
            return false;
        for (size_t i = 0; id <= MESH_FENCE && i < mesh->vertex_count; i++) {
            R_Vertex *at = &mesh->vertices[i];
            at->color[0] = at->uv[0] / 16.0f;
            at->color[1] = at->uv[1] / 16.0f;
        }
    }
    scene->light = Tiny_LightCreate();
    return scene->light != nullptr;
}

/** Fills an empty scene. */
static bool fill_scene(TinyScene *scene, const TinySceneSpec *spec) {
    scene->texture_filter = spec->texture_filter;
    for (size_t i = 0; i < LOOKS; i++) {
        scene->looks[i] = make_material(&looks[i]);
        if (scene->looks[i] == R_MATERIAL_NONE)
            return false;
    }
    set_lens(scene);
    scene->hud_bytes = R_DrawQuadsBytes(BARS);
    scene->hud = aligned_alloc(16, scene->hud_bytes);
    if (scene->hud == nullptr || !R_FogSetLevel(spec->fog_level))
        return false;
    if (!make_meshes(scene))
        return false;
    return !spec->lit || light_meshes(scene);
}

TinyScene *Tiny_SceneCreate(const TinySceneSpec *spec) {
    TinyScene *scene = calloc(1, sizeof *scene);
    if (scene == nullptr)
        return nullptr;
    if (!fill_scene(scene, spec)) {
        Tiny_SceneDestroy(scene);
        return nullptr;
    }
    return scene;
}

void Tiny_SceneDestroy(TinyScene *scene) {
    if (scene == nullptr)
        return;
    R_Free(&scene->list);
    R_BuildRelease(&scene->build);
    for (size_t i = 0; i < MESHES; i++) {
        free(scene->meshes[i].vertices);
        free(scene->meshes[i].normals);
        free(scene->meshes[i].indices);
    }
    free(scene->hud);
    Tiny_LightDestroy(scene->light);
    free(scene);
    R_RegistryClear();
}

/** Starts the next draw of the frame: a mesh with a material at the origin. */
static R_Draw *add_draw(TinyScene *scene, MeshId mesh, LookId look) {
    R_Draw *draw = &scene->draws[scene->count];
    scene->order[scene->count++] = draw;
    const Mesh *from = &scene->meshes[mesh];
    R_DrawInit(draw);
    memcpy(draw->view, scene->view, sizeof draw->view);
    memcpy(draw->projection, scene->lens, sizeof draw->projection);
    draw->vertices = from->vertices;
    draw->vertex_count = from->vertex_count;
    draw->indices = from->indices;
    draw->index_count = from->index_count;
    draw->material = scene->looks[look];
    draw->fog = scene->haze;
    draw->ref_width = (float)LENS_WIDTH;
    draw->ref_height = (float)LENS_HEIGHT;
    draw->normals = from->normals;
    draw->lit = from->normals != nullptr;
    return draw;
}

/** Writes the matrix of a body: scaled, pitched, turned around the upright axis and moved. */
static void place_body(float out[16], Place at, Place scale, float turn, float pitch) {
    const float s = sinf(turn);
    const float c = cosf(turn);
    const float ps = sinf(pitch);
    const float pc = cosf(pitch);
    const float matrix[16] = {c * scale.x,
                              0.0f,
                              -s * scale.x,
                              0.0f,
                              s * ps * scale.y,
                              pc * scale.y,
                              c * ps * scale.y,
                              0.0f,
                              s * pc * scale.z,
                              -ps * scale.z,
                              c * pc * scale.z,
                              0.0f,
                              at.x,
                              at.y,
                              at.z,
                              1.0f};
    memcpy(out, matrix, sizeof matrix);
}

/** Puts the eye on its ring. It looks across the middle and sways. */
static void set_view(TinyScene *scene, uint32_t frame) {
    const float share = (float)frame / 900.0f;
    const Place eye = on_ring(share, EYE_RING, EYE_HEIGHT);
    scene->eye = (MoTechVec3){eye.x, eye.y, eye.z};
    const float turn = share * FULL_TURN + 0.35f * sinf((float)frame * 0.02f);
    const float s = sinf(turn);
    const float c = cosf(turn);
    const float matrix[16] = {c,
                              0.0f,
                              s,
                              0.0f,
                              0.0f,
                              1.0f,
                              0.0f,
                              0.0f,
                              -s,
                              0.0f,
                              c,
                              0.0f,
                              -(c * eye.x - s * eye.z),
                              -eye.y,
                              -(s * eye.x + c * eye.z),
                              1.0f};
    memcpy(scene->view, matrix, sizeof matrix);
}

/** Adds the crates. */
static void add_crates(TinyScene *scene) {
    for (uint32_t i = 0; i < CRATES; i++) {
        const float side = 45.0f + 30.0f * noise(i);
        const Place at = on_ring(noise(i + 100u), 250.0f + 1100.0f * noise(i + 200u), side);
        place_body(add_draw(scene, MESH_BOX, LOOK_CRATE)->model, at, (Place){side, side, side},
                   noise(i + 300u) * 3.0f, 0.0f);
    }
}

/** Adds a fighter that runs on a ring: each part is a draw of its own, as the bones of the game
 * are. */
static void add_fighter(TinyScene *scene, uint32_t number, uint32_t frame) {
    static const struct {
        Place at, scale;
        float swing;
    } parts[PARTS] = {
        {{0, 120, 0}, {26, 38, 18}, 0.0f}, {{0, 176, 0}, {16, 20, 17}, 0.0f},
        {{0, 80, 0}, {22, 16, 16}, 0.0f},  {{-34, 120, 0}, {8, 36, 9}, 0.8f},
        {{34, 120, 0}, {8, 36, 9}, -0.8f}, {{-13, 38, 0}, {10, 40, 11}, -0.7f},
        {{13, 38, 0}, {10, 40, 11}, 0.7f},
    };
    const float share = ((float)number + (float)frame * 0.008f) / (float)FIGHTERS;
    const float radius = number % 2u == 0 ? 380.0f : 680.0f;
    const Place feet = on_ring(share, radius, 0.0f);
    scene->feet[number] = (MoTechVec3){feet.x, 100.0f, feet.z};
    const float turn = share * FULL_TURN + FULL_TURN * 0.25f;
    const float stride = sinf((float)frame * 0.2f + (float)number);
    for (size_t i = 0; i < PARTS; i++) {
        const Place at = {feet.x + cosf(turn) * parts[i].at.x, parts[i].at.y,
                          feet.z - sinf(turn) * parts[i].at.x};
        R_Draw *draw = add_draw(scene, MESH_BALL, LOOK_FIGHTER);
        draw->body = draw->lit;
        place_body(draw->model, at, parts[i].scale, turn, parts[i].swing * stride);
    }
}

/** Adds a square that faces the eye. */
static void add_sprite(Mesh *mesh, const float view[16], Place at, float half,
                       const float color[4]) {
    const Place right = {view[0] * half, view[4] * half, view[8] * half};
    const Place up = {view[1] * half, view[5] * half, view[9] * half};
    const Face face = {{at.x - right.x + up.x, at.y - right.y + up.y, at.z - right.z + up.z},
                       {2.0f * right.x, 2.0f * right.y, 2.0f * right.z},
                       {-2.0f * up.x, -2.0f * up.y, -2.0f * up.z},
                       1,
                       1,
                       1.0f,
                       1.0f};
    add_face(mesh, &face, color);
}

/** Adds the smoke and the sparks, which rise and start again. */
static void add_clouds(TinyScene *scene, uint32_t frame) {
    Mesh *puffs = &scene->meshes[MESH_PUFF];
    Mesh *sparks = &scene->meshes[MESH_SPARK];
    puffs->vertex_count = puffs->index_count = 0;
    sparks->vertex_count = sparks->index_count = 0;
    for (uint32_t i = 0; i < PUFFS; i++) {
        const float age = (float)((frame + i * 17u) % 120u) / 120.0f;
        const Place at = on_ring(noise(i + 400u), 600.0f * noise(i + 500u), 60.0f + 260.0f * age);
        add_sprite(puffs, scene->view, at, 50.0f + 90.0f * age,
                   (float[4]){1.0f, 1.0f, 1.0f, 0.7f * (1.0f - age)});
    }
    for (uint32_t i = 0; i < SPARKS; i++) {
        const float age = (float)((frame * 2u + i * 11u) % 90u) / 90.0f;
        const Place at =
            on_ring(noise(i + 600u), 200.0f + 700.0f * noise(i + 700u), 40.0f + 300.0f * age);
        add_sprite(sparks, scene->view, at, 14.0f, (float[4]){1.0f, 0.9f, 0.7f, 1.0f - age});
    }
    add_draw(scene, MESH_PUFF, LOOK_PUFF);
    add_draw(scene, MESH_SPARK, LOOK_SPARK)->fog.mix = R_FOG_MIX_TO_BLACK;
}

/** Adds the weapon in the hand over a cleared depth, so no wall cuts it. */
static void add_weapon(TinyScene *scene, uint32_t frame) {
    const float sway = sinf((float)frame * 0.1f) * 1.5f;
    add_draw(scene, MESH_BOX, LOOK_STONE)->depth_clear = true;
    static const struct {
        Place at, scale;
    } parts[WEAPON_PARTS] = {{{26, -24, -70}, {6, 8, 30}}, {{26, -18, -108}, {3, 3, 24}}};
    for (size_t i = 0; i < WEAPON_PARTS; i++) {
        R_Draw *draw = add_draw(scene, MESH_BOX, LOOK_STONE);
        const Place at = {parts[i].at.x, parts[i].at.y + sway, parts[i].at.z};
        R_MatrixIdentity(draw->view);
        place_body(draw->model, at, parts[i].scale, 0.1f, 0.0f);
        draw->weapon = true;
        draw->weapon_pass = draw->lit;
        draw->fog.enabled = false;
    }
}

/** Adds the HUD: two rows of bars, of which the lower one fills. */
static bool add_hud(TinyScene *scene, uint32_t frame) {
    enum { ROW = BARS / 2 };
    R_DrawQuad quads[BARS];
    for (uint32_t i = 0; i < BARS; i++) {
        const bool lower = i >= ROW;
        const float fill = lower && i - ROW > frame / 30u % ROW ? 0.3f : 0.85f;
        quads[i] = (R_DrawQuad){.x = 16.0f + 14.0f * (float)(i % ROW),
                                .y = lower ? 210.0f : 14.0f,
                                .width = 12.0f,
                                .height = 12.0f,
                                .src_width = 16.0f,
                                .src_height = 16.0f,
                                .color = {fill, 1.0f, fill, 0.8f}};
    }
    scene->order[scene->count++] =
        R_DrawFromQuadsInto(scene->hud, quads, BARS, scene->looks[LOOK_HUD], (float)LENS_WIDTH,
                            (float)LENS_HEIGHT, nullptr);
    return scene->order[scene->count - 1u] != nullptr;
}

const R_CommandList *Tiny_SceneFrame(TinyScene *scene, uint32_t frame, uint32_t width,
                                     uint32_t height) {
    scene->count = 0;
    set_view(scene, frame);
    add_draw(scene, MESH_FLOOR, LOOK_TILE);
    add_draw(scene, MESH_WALL, LOOK_BRICK);
    add_draw(scene, MESH_PILLAR, LOOK_STONE);
    add_crates(scene);
    for (uint32_t i = 0; i < FIGHTERS; i++)
        add_fighter(scene, i, frame);
    add_draw(scene, MESH_FENCE, LOOK_FENCE);
    add_clouds(scene, frame);
    add_weapon(scene, frame);
    if (!add_hud(scene, frame))
        return nullptr;
    const TinyLightFrame lit = {.number = frame,
                                .eye = scene->eye,
                                .casters = scene->feet,
                                .caster_count = FIGHTERS,
                                .passes_of_a_caster = PARTS};
    if (scene->light != nullptr) {
        const R_LightSet *set = Tiny_LightFrameSet(scene->light, &lit);
        if (set == nullptr)
            return nullptr;
        R_BuildSetLights(&scene->build, set);
    }
    R_BeginKeep(&scene->list, SKY);
    const bool built = R_BuildPasses(&scene->list, &scene->build, scene->order, scene->count, width,
                                     height, SKY, scene->texture_filter);
    if (!built)
        return nullptr;
    if (scene->light != nullptr)
        Tiny_LightPasses(scene->light, &scene->list, &lit);
    return &scene->list;
}

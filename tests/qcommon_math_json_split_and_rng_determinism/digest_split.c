/* SPDX-License-Identifier: GPL-3.0-or-later */
/* com_split.c over the real viewport and surface units, and the player seats of com_seat.h. */
#include <limits.h>
#include <math.h>

#include "qcommon/com_split.h"
#include "suite.h"

static const float base_aspect = 4.0f / 3.0f;

static void check_rect(const Com_ViewRect *rect, float width, float height) {
    Test_Check(rect->left >= 0 && rect->top >= 0 && rect->width > 0 && rect->height > 0 &&
                   rect->left + rect->width <= width + 0.01f &&
                   rect->top + rect->height <= height + 0.01f,
               "a view stands inside its surface");
}

static bool apart(const Com_ViewRect *a, const Com_ViewRect *b) {
    return a->left + a->width <= b->left + 0.01f || b->left + b->width <= a->left + 0.01f ||
           a->top + a->height <= b->top + 0.01f || b->top + b->height <= a->top + 0.01f;
}

static void digest_target(Digest *digest, const Com_SurfaceTarget *target) {
    Digest_Int(digest, target->bound);
    Digest_Int(digest, target->surface);
    Digest_Int(digest, (int)target->kind);
    Digest_Float(digest, target->rect.left);
    Digest_Float(digest, target->rect.top);
    Digest_Float(digest, target->rect.width);
    Digest_Float(digest, target->rect.height);
    Digest_Float(digest, target->rect.aspect);
    Digest_Float(digest, target->projection_aspect);
}

/* The columns of one, three and four views at each resolution of the scenario. Two views follow the
 * layout. The grid is the one whose cells lie nearest 4:3, so four views on a wide surface take
 * three columns and leave two cells empty. */
static const int grid_columns[SPLIT_VARIANTS][4] = {
    {1, 0, 2, 3}, {1, 0, 2, 3}, {1, 0, 1, 1}, {1, 0, 2, 2}};

/* Every view in its cell. A short last row is moved by none, half or all of its empty cells. */
static void check_places(const Com_SurfaceTarget *targets, int players, int layout, int placement,
                         int variant, float width, float height) {
    int columns = grid_columns[variant][players - 1];
    if (players == 2)
        columns = layout == COM_SPLIT_LAYOUT_COLUMNS ? 2 : 1;
    const int rows = (players + columns - 1) / columns;
    const int empty = columns * rows - players;
    const float cell_width = width / (float)columns, cell_height = height / (float)rows;
    for (int view = 0; view < players; ++view) {
        const int row = view / columns, column = view % columns;
        const float shift = row == rows - 1 ? (float)(empty * placement) / 2 : 0;
        const Com_ViewRect *rect = &targets[view].rect;
        Test_Check(rect->width == cell_width && rect->height == cell_height,
                   "a view takes one cell of the grid");
        Test_Check(fabsf(rect->left - ((float)column + shift) * cell_width) < 0.01f &&
                       fabsf(rect->top - (float)row * cell_height) < 0.01f,
                   "a view stands where it was placed");
    }
}

static void layouts(Digest *digest, int variant, float width, float height) {
    static const Com_SplitSeatSurface shared[COM_SEAT_MAX] = {{0, 0, 0}};
    static const int ports[COM_SEAT_MAX] = {0, 1, 2, 3, 4, 5, 6, 7};
    for (int players = 1; players <= 4; ++players) {
        for (int layout = 0; layout < COM_SPLIT_LAYOUT_COUNT; ++layout) {
            for (int placement = 0; placement < COM_SPLIT_PLACE_COUNT; ++placement) {
                Com_ViewportSpec spec = {.width = width,
                                         .height = height,
                                         .ideal_cell_aspect = base_aspect,
                                         .count = players};
                unsigned char cells[COM_VIEWPORT_MAX_CELLS];
                Suite_Fill(cells, sizeof cells);
                Test_Check(Com_SplitApplyLayout(layout, players, &spec) == COM_SPLIT_OK &&
                               Com_SplitApplyPlacement(placement, &spec, cells) == COM_SPLIT_OK,
                           "the layout and placement apply");
                Com_SplitRoute route;
                Suite_Fill(&route, sizeof route);
                Test_Check(Com_SplitRouteViews(&route, spec, shared, ports, players, width, height,
                                               base_aspect) == COM_SPLIT_OK &&
                               route.views == players && route.shared == players,
                           "every view is routed");
                Com_SurfaceTarget targets[4];
                Suite_Fill(targets, sizeof targets);
                for (int view = 0; view < players; ++view) {
                    Test_Check(Com_SplitTarget(&route, view, &targets[view]) == COM_SPLIT_OK,
                               "a routed view has a target");
                    check_rect(&targets[view].rect, width, height);
                    for (int other = 0; other < view; ++other)
                        Test_Check(apart(&targets[view].rect, &targets[other].rect),
                                   "views do not overlap");
                    Digest_Int(digest, route.seat_of[view]);
                    digest_target(digest, &targets[view]);
                }
                check_places(targets, players, layout, placement, variant, width, height);
            }
        }
    }
}

/* Eight views, every second seat with a window of its own. */
static void dedicated(Digest *digest, float width, float height) {
    Com_SplitSeatSurface surfaces[COM_SEAT_MAX];
    int ports[COM_SEAT_MAX];
    for (int seat = 0; seat < COM_SEAT_MAX; ++seat) {
        surfaces[seat] = seat % 2 ? (Com_SplitSeatSurface){seat, height, width}
                                  : (Com_SplitSeatSurface){0, 0, 0};
        ports[seat] = COM_SEAT_MAX - 1 - seat;
    }
    const Com_ViewportSpec spec = {.ideal_cell_aspect = base_aspect};
    Com_SplitRoute route;
    Suite_Fill(&route, sizeof route);
    Test_Check(Com_SplitRouteViews(&route, spec, surfaces, ports, COM_SEAT_MAX, width, height,
                                   base_aspect) == COM_SPLIT_OK &&
                   route.shared == COM_SEAT_MAX / 2,
               "eight views route to five surfaces");
    for (int view = 0; view < COM_SEAT_MAX; ++view) {
        Com_SurfaceTarget target;
        Suite_Fill(&target, sizeof target);
        Test_Check(Com_SplitTarget(&route, view, &target) == COM_SPLIT_OK, "a target");
        const bool own = ports[view] % 2;
        Test_Check(target.kind == (own ? COM_SURFACE_DEDICATED : COM_SURFACE_SHARED),
                   "a seat with a window takes it");
        check_rect(&target.rect, own ? height : width, own ? width : height);
        digest_target(digest, &target);
    }
    Com_SurfaceTarget target;
    Suite_Fill(&target, sizeof target);
    Test_Check(Com_SplitTarget(&route, -1, &target) == COM_SPLIT_ERR_RANGE &&
                   Com_SplitTarget(&route, COM_SEAT_MAX, &target) == COM_SPLIT_ERR_RANGE &&
                   Com_SplitTarget(NULL, 0, &target) == COM_SPLIT_ERR_RANGE &&
                   Suite_Untouched(&target, sizeof target),
               "a view outside the routing has no target");
    static const int bad_ports[2] = {-1, COM_SEAT_MAX};
    for (int i = 0; i < 2; ++i)
        Test_Check(Com_SplitRouteViews(&route, spec, surfaces, &bad_ports[i], 1, width, height,
                                       base_aspect) == COM_SPLIT_ERR_RANGE,
                   "a port outside the seats is refused");
    Test_Check(Com_SplitRouteViews(&route, spec, surfaces, ports, 0, width, height, base_aspect) ==
                       COM_SPLIT_ERR_RANGE &&
                   Com_SplitRouteViews(&route, spec, surfaces, ports, COM_SEAT_MAX + 1, width,
                                       height, base_aspect) == COM_SPLIT_ERR_RANGE &&
                   Com_SplitRouteViews(&route, spec, surfaces, &ports[1], 1, 0, height,
                                       base_aspect) == COM_SPLIT_ERR_SURFACE,
               "a count or surface outside the contract is refused");
}

static void helpers(Digest *digest, float width, float height) {
    Com_ViewportSpec spec = {0};
    unsigned char cells[COM_VIEWPORT_MAX_CELLS];
    Test_Check(Com_SplitApplyLayout(-1, 2, &spec) == COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyLayout(COM_SPLIT_LAYOUT_COUNT, 2, &spec) == COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyLayout(0, 2, NULL) == COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyPlacement(-1, &spec, cells) == COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyPlacement(COM_SPLIT_PLACE_COUNT, &spec, cells) ==
                       COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyPlacement(0, &spec, cells) == COM_SPLIT_ERR_SURFACE,
               "values that name no layout are refused");

    Test_Check(Com_SplitAspect(width, height) == width / height &&
                   Com_SplitAspect(0, height) == 0 && Com_SplitAspect(width, -1) == 0 &&
                   Com_SplitAspect(NAN, height) == 0,
               "the aspect of a surface");

    Com_ViewportSafe out;
    Suite_Fill(&out, sizeof out);
    Test_Check(Com_SplitClamp(-10, -20, width + 40, height + 40, width, height, &out) &&
                   out.left == 0 && out.top == 0 && out.right == width && out.bottom == height,
               "a view larger than the surface is clamped to it");
    Digest_Bytes(digest, &out, sizeof out);
    Test_Check(!Com_SplitClamp(width, 0, 1, 1, width, height, &out) &&
                   !Com_SplitClamp(-1, 0, 1, 1, width, height, &out) &&
                   !Com_SplitClamp(0, 0, 0, 1, width, height, &out) &&
                   !Com_SplitClamp(NAN, 0, 1, 1, width, height, &out) &&
                   !Com_SplitClamp(0, 0, 1, 1, width, height, NULL),
               "a view with no area");

    float matrix[16] = {0};
    float forward[3];
    Suite_Fill(forward, sizeof forward);
    Test_Check(!Com_SplitForward(matrix, forward) && Suite_Untouched(forward, sizeof forward),
               "a matrix with no direction");
    matrix[2] = -width;
    matrix[10] = -height;
    Test_Check(Com_SplitForward(matrix, forward) &&
                   fabsf(forward[0] * forward[0] + forward[2] * forward[2] - 1) < 1.0e-5f,
               "a unit forward");
    Digest_Bytes(digest, forward, sizeof forward);

    Test_Check(Com_SplitViewMayWriteSeat(true, 4) && Com_SplitViewMayWriteSeat(false, 0) &&
                   !Com_SplitViewMayWriteSeat(false, 1),
               "an ownerless view leaves a playing seat alone");
}

uint64_t Scenario_Split(int variant) {
    static const float sizes[SPLIT_VARIANTS][2] = {
        {20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
    const float width = sizes[variant][0], height = sizes[variant][1];
    Digest digest = Digest_Start();
    layouts(&digest, variant, width, height);
    dedicated(&digest, width, height);
    helpers(&digest, width, height);
    return digest.value;
}

/* The port of an owner, worked out from the free ports in order. */
static int expected_port(const int *devices, int owner, int seats) {
    if (devices[owner] >= 0 && devices[owner] < seats)
        return devices[owner];
    int ahead = 0;
    for (int i = 0; i < owner; ++i)
        ahead += devices[i] < 0 || devices[i] >= seats;
    for (int port = 0; port < seats; ++port) {
        bool held = false;
        for (int i = 0; i < 4; ++i)
            held = held || devices[i] == port;
        if (!held && ahead-- == 0)
            return port;
    }
    return 0;
}

/* Every list of four owners over the devices -1 to 4. */
static void ports(Digest *digest, int seats) {
    for (int code = 0; code < 6 * 6 * 6 * 6; ++code) {
        const int devices[4] = {code % 6 - 1, code / 6 % 6 - 1, code / 36 % 6 - 1, code / 216 - 1};
        for (int owner = 0; owner < 4; ++owner) {
            const int port = Com_SplitPortOf(devices, 4, owner, seats);
            Test_Check(port == expected_port(devices, owner, seats), "the port of an owner");
            Digest_Int(digest, port);
        }
    }
    const int devices[1] = {INT_MIN};
    Test_Check(
        Com_SplitPortOf(devices, 1, 0, seats) == 0 && Com_SplitPortOf(NULL, 1, 0, seats) == 0 &&
            Com_SplitPortOf(devices, 0, 0, seats) == 0 &&
            Com_SplitPortOf(devices, 1, -1, seats) == 0 &&
            Com_SplitPortOf(devices, 1, 1, seats) == 0 && Com_SplitPortOf(devices, 1, 0, 0) == 0 &&
            Com_SplitPortOf(devices, 1, 0, COM_SEAT_MAX + 1) == 0,
        "a list outside the contract holds port 0");
}

static void digest_table(Digest *digest, const Com_SeatTable *table) {
    Digest_Int(digest, table->count);
    for (int i = 0; i < table->count; ++i) {
        const Com_Seat *seat = Com_SeatGet(table, i);
        Test_Check(seat != NULL, "a seat of the table");
        Digest_Int(digest, seat->index);
        Digest_Int(digest, seat->input_device);
        Digest_Int(digest, seat->pak_slot);
        Digest_Int(digest, seat->fov_degrees);
        Digest_Int(digest, seat->invert_y);
        Digest_Int(digest, (int)seat->hud_layout);
        Digest_Bytes(digest, seat->profile, sizeof seat->profile);
    }
}

static void table_edges(Digest *digest, int count) {
    Com_SeatTable table;
    Suite_Fill(&table, sizeof table);
    Test_Check(Com_SeatTableInit(&table, 0) == COM_SEAT_ERR_RANGE &&
                   Com_SeatTableInit(&table, COM_SEAT_MAX + 1) == COM_SEAT_ERR_RANGE &&
                   Com_SeatTableInit(NULL, 1) == COM_SEAT_ERR_RANGE &&
                   Suite_Untouched(&table, sizeof table),
               "a refused table is not written");
    Test_Check(Com_SeatTableInit(&table, count) == COM_SEAT_OK, "a table");
    digest_table(digest, &table);

    const int last = count - 1;
    Test_Check(!Com_SeatGet(&table, -1) && !Com_SeatGet(&table, count) && !Com_SeatGet(NULL, 0),
               "no seat outside the table");
    Test_Check(Com_SeatBindDevice(&table, 0, 9) == COM_SEAT_OK &&
                   Com_SeatBindDevice(&table, 0, 9) == COM_SEAT_OK &&
                   Com_SeatBindDevice(&table, last, 9) ==
                       (last ? COM_SEAT_ERR_DUPLICATE : COM_SEAT_OK) &&
                   Com_SeatBindDevice(&table, 0, -2) == COM_SEAT_ERR_RANGE &&
                   Com_SeatBindDevice(&table, count, 1) == COM_SEAT_ERR_RANGE,
               "a device is held by one seat");
    Test_Check(Com_SeatSetPakSlot(&table, 0, COM_SEAT_MAX - 1) ==
                       (count == COM_SEAT_MAX ? COM_SEAT_ERR_DUPLICATE : COM_SEAT_OK) &&
                   Com_SeatSetPakSlot(&table, 0, COM_SEAT_MAX) == COM_SEAT_ERR_RANGE &&
                   Com_SeatSetPakSlot(&table, 0, -1) == COM_SEAT_ERR_RANGE,
               "a pak slot is held by one seat");
    Test_Check(Com_SeatSetFov(&table, last, 179) == COM_SEAT_OK &&
                   Com_SeatSetFov(&table, last, 180) == COM_SEAT_ERR_INVALID &&
                   Com_SeatSetFov(&table, last, -1) == COM_SEAT_ERR_INVALID &&
                   Com_SeatFov(&table, last) == 179 && Com_SeatFov(&table, count) == 0,
               "the field of view and its range");
    Test_Check(Com_SeatSetInvertY(&table, last, true) == COM_SEAT_OK &&
                   Com_SeatSetHudLayout(&table, last, COM_HUD_LAYOUT_CORNERS) == COM_SEAT_OK &&
                   Com_SeatSetHudLayout(&table, last, COM_HUD_LAYOUT_COUNT) == COM_SEAT_ERR_INVALID,
               "invert and HUD layout");
    char name[COM_SEAT_PROFILE_BYTES + 1];
    memset(name, 'n', sizeof name);
    name[COM_SEAT_PROFILE_BYTES] = '\0';
    Test_Check(Com_SeatSetProfile(&table, last, name) == COM_SEAT_ERR_INVALID &&
                   Com_SeatSetProfile(&table, last, NULL) == COM_SEAT_ERR_INVALID,
               "a name with no room for its end");
    name[COM_SEAT_PROFILE_BYTES - 1] = '\0';
    Test_Check(Com_SeatSetProfile(&table, last, name) == COM_SEAT_OK &&
                   Com_SeatSetProfile(&table, 0, "") == COM_SEAT_OK,
               "the longest and the empty name");
    digest_table(digest, &table);

    char cvar[8];
    Suite_Fill(cvar, sizeof cvar);
    Test_Check(Com_SeatPakCvar(&table, last, cvar, 7) == COM_SEAT_ERR_RANGE &&
                   Com_SeatPakCvar(&table, last, cvar, sizeof cvar) == COM_SEAT_OK &&
                   strncmp(cvar, "in_pak", 6) == 0 &&
                   Com_SeatPakCvar(&table, count, cvar, sizeof cvar) == COM_SEAT_ERR_RANGE &&
                   Com_PakCvarName(0, NULL, 8) == COM_SEAT_ERR_RANGE &&
                   Com_PakCvarName(0, cvar, 0) == COM_SEAT_ERR_RANGE,
               "the pak cvar name and its room");
}

uint64_t Scenario_Seats(int variant) {
    static const int counts[SEAT_VARIANTS] = {1, 2, 4, COM_SEAT_MAX};
    Digest digest = Digest_Start();
    ports(&digest, variant + 1);
    table_edges(&digest, counts[variant]);
    return digest.value;
}

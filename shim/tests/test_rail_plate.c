/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The metal plate patches over the left rail (code/ui/n64c_rail_plate.c): the prompt cap in the C-UP socket, the slot 4 box
 * and outline masks, the bust scissor clamp, and the pause pages that take the Pause Bay's rails. */
#include "test_check.h"
#include "ui/n64c_prompt_marks.h"
#include "ui/n64c_rail_plate.h"
#include "ui/n64c_screens.h"

#include <math.h>
#include <string.h>

static int near_f(float a, float b, float tol) { return fabsf(a - b) <= tol; }

static int rect_overlap(const float a[4], const float b[4]) {
    return a[0] < b[2] && b[0] < a[2] && a[1] < b[3] && b[1] < a[3];
}

/* The socket shows the option prompt of the device that plays the menu, never a fixed N64 C-UP image. */
static void test_socket_prompt_follows_the_device(void) {
    N64cSteelCap cap, a_cap;
    const N64cInputFamily families[] = {N64C_INPUT_FAMILY_KBM, N64C_INPUT_FAMILY_XBOX, N64C_INPUT_FAMILY_SWITCH,
                                        N64C_INPUT_FAMILY_PS4, N64C_INPUT_FAMILY_N64};
    for (size_t i = 0; i < sizeof families / sizeof *families; ++i) {
        n64c_rail_plate_socket_cap(families[i], &cap);
        n64c_steel_cap_for_prompt(families[i], N64C_RAIL_SOCKET_GLYPH, &a_cap);
        Test_Check(!strcmp(cap.icon, a_cap.icon) && !strcmp(cap.code, a_cap.code),
                   "the socket cap is the family's cap for the option prompt");
        Test_Check(cap.icon[0] ? n64c_steel_icon_exists(cap.icon) : cap.code[0] != 0,
                   "the socket cap is a pack icon or a blank cap with a code");
        if (families[i] == N64C_INPUT_FAMILY_N64)
            Test_Check(!strcmp(cap.icon, "n64_c_up"), "an N64 pad keeps its own C-UP cap");
        else
            Test_Check(strcmp(cap.icon, "n64_c_up") != 0, "another device never shows the N64 C-UP cap");
    }
    /* The Controller Pak page names its confirm button the same way: a pad other than the N64 one never shows the N64 A. */
    for (size_t i = 0; i < sizeof families / sizeof *families; ++i) {
        n64c_steel_cap_for_prompt(families[i], N64C_PROMPT_CONFIRM, &a_cap);
        if (families[i] != N64C_INPUT_FAMILY_N64)
            Test_Check(strcmp(a_cap.icon, "n64_a") != 0, "the Pak load prompt is not the N64 A on another device");
    }
    {
        N64cPromptMark mark;
        Test_Check(n64c_prompt_mark_find(n64c_prompt_mark_sets, "us-rev1", 0, 817, &mark) &&
                       mark.glyph == N64C_PROMPT_CONFIRM && mark.to > mark.from && mark.word_to > mark.word_from,
                   "the Pak load string marks the A of PRESS THE A BUTTON as a confirm prompt with its button word");
    }
}

static void test_cap_fits_the_socket(void) {
    const int widths[] = {13, 16, 24, 48};
    for (int rail = N64C_RAIL_LEFT; rail <= N64C_RAIL_RIGHT; ++rail) {
        float disc[3];
        n64c_rail_plate_socket_disc(rail, disc);
        for (size_t i = 0; i < sizeof widths / sizeof *widths; ++i) {
            float r[4];
            n64c_rail_plate_cap_rect(rail, widths[i], N64C_STEEL_CAP_H, r);
            /* All four corners of the cap lie inside the disc, so the baked ring never shows round the cap. */
            for (int c = 0; c < 4; ++c) {
                const float dx = r[(c & 1) * 2] - disc[0], dy = r[1 + (c >> 1) * 2] - disc[1];
                Test_Check(sqrtf(dx * dx + dy * dy) <= disc[2] - 1.0f, "the cap lies inside the chrome disc");
            }
            Test_Check(near_f((r[2] - r[0]) / (r[3] - r[1]), (float)widths[i] / (float)N64C_STEEL_CAP_H, 0.01f),
                       "the cap keeps its aspect");
            Test_Check(near_f((r[0] + r[2]) * 0.5f, disc[0], 0.01f) && near_f((r[1] + r[3]) * 0.5f, disc[1], 0.01f),
                       "the cap is centred in the socket");
        }
    }
}

/* The disc is the dark recessed chrome of the socket surround and stays inside the socket's bounds. */
static void test_socket_disc_matches_the_surround(void) {
    enum { S = N64C_RAIL_PLATE_TEX };
    uint8_t disc[S * S * 4], plate[S * S * 4];
    double face = 0.0, light = 0.0;
    int faces = 0;
    n64c_rail_plate_disc_rgba(disc, S);
    n64c_rail_plate_rgba(plate, S);
    Test_Check(disc[3] == 0 && disc[(S * S - 1) * 4 + 3] == 0, "the disc is clear at its corners");
    Test_Check(disc[((S / 2) * S + S / 2) * 4 + 3] == 255, "the disc is opaque at its centre");
    for (int y = S / 3; y < 2 * S / 3; ++y)
        for (int x = S / 3; x < 2 * S / 3; ++x) {
            face += disc[(y * S + x) * 4];
            light += plate[(y * S + x) * 4];
            ++faces;
        }
    face /= faces;
    light /= faces;
    Test_Check(face < light - 25.0 && face > 80.0 && face < 115.0,
               "the disc face is the darker recessed chrome, not the bright plate");
    Test_Check(disc[((S / 2) * S + 3) * 4] < face - 15.0, "the disc closes with a darker rim");
    /* The disc stays inside its bounds, and a patch is no taller than the ring it covers. */
    N64cRailPatch p[N64C_RAIL_PLATE_PATCH_MAX];
    Test_Check(n64c_rail_plate_patches(N64C_RAIL_OWNER_PLAYER_STATS, p, N64C_RAIL_PLATE_PATCH_MAX) == 1,
               "Player Stats has one socket");
    Test_Check(p[0].rect[3] - p[0].rect[1] <= 19.5f && p[0].rect[2] - p[0].rect[0] <= 19.5f,
               "the socket patch is no taller or wider than the baked ring");
}

/* Player Stats masks the socket alone, the Trial Catalog the socket, the slot 4 box and the outline, no other page any. */
static void test_masks_and_slot4_suppression(void) {
    N64cRailPatch p[N64C_RAIL_PLATE_PATCH_MAX];
    static const float bust[4] = {14.85f, 11.35f, 50.0f, 92.1f};
    static const float slots123[4] = {53.0f, 10.9f, 82.5f, 63.7f}; /* the four weapon slots with their bevels */
    int owners[] = {0, 3, 15, 19, 22, 29, 20001};
    Test_Check(n64c_rail_plate_patches(N64C_RAIL_OWNER_CHARACTER_SELECT, p, N64C_RAIL_PLATE_PATCH_MAX) == 2 &&
                   p[0].kind == N64C_RAIL_PATCH_SOCKET && p[1].kind == N64C_RAIL_PATCH_SOCKET &&
                   p[0].rail == N64C_RAIL_LEFT && p[1].rail == N64C_RAIL_RIGHT &&
                   n64c_rail_plate_patches(N64C_RAIL_OWNER_WEAPON_LOADOUT, p, N64C_RAIL_PLATE_PATCH_MAX) == 2,
               "Character Select masks the socket of each rail");
    Test_Check(n64c_rail_plate_patches(N64C_RAIL_OWNER_PLAYER_STATS, p, N64C_RAIL_PLATE_PATCH_MAX) == 1 &&
                   p[0].kind == N64C_RAIL_PATCH_SOCKET,
               "Player Stats masks only the socket");
    for (size_t i = 0; i < sizeof owners / sizeof *owners; ++i)
        Test_Check(n64c_rail_plate_patches(owners[i], p, N64C_RAIL_PLATE_PATCH_MAX) == 0 &&
                       !n64c_rail_plate_has_socket(owners[i]),
                   "no other page is patched, the Controller Pak and the Pause Bay keep their art");
    const int n = n64c_rail_plate_patches(N64C_RAIL_OWNER_TRIAL_CATALOG, p, N64C_RAIL_PLATE_PATCH_MAX);
    Test_Check(n == 5, "Trial Catalog takes the socket, the slot 4 box and three outline sides");
    int seen_slot4 = 0, seen_left = 0;
    for (int i = 0; i < n; ++i) {
        Test_Check(p[i].rect[0] >= 0.0f && p[i].rect[1] >= 0.0f && p[i].rect[2] <= (float)N64C_RAIL_ART_W &&
                       p[i].rect[3] <= (float)N64C_RAIL_ART_H && p[i].rect[2] > p[i].rect[0] &&
                       p[i].rect[3] > p[i].rect[1],
                   "every patch lies inside the rail art");
        Test_Check(!rect_overlap(p[i].rect, bust), "no patch cuts the recessed bezel of the 3D bust");
        if (p[i].kind != N64C_RAIL_PATCH_SOCKET)
            Test_Check(!rect_overlap(p[i].rect, slots123), "no patch cuts the bevel of an active weapon slot");
        if (p[i].kind == N64C_RAIL_PATCH_SLOT4_BOX) {
            seen_slot4 = 1;
            Test_Check(p[i].rect[1] >= 63.7f && p[i].rect[3] >= 92.4f,
                       "the slot 4 mask starts under slot 4 and runs down the empty box");
        }
        if (p[i].rect[2] < 14.0f)
            seen_left = 1;
    }
    Test_Check(seen_slot4 && !seen_left, "the empty box is masked and the dark chrome edge on the left is left alone");
}

/* The empty space under the weapon slots is the dark recessed bay, one flat fill, and no patch is a light plate there. */
static void test_slot4_is_the_dark_bay(void) {
    uint32_t rgb = 0;
    Test_Check(n64c_rail_plate_fill_rgb(N64C_RAIL_PATCH_SLOT4_BOX, &rgb) && rgb == 0x141518u,
               "the slot 4 box is filled with the dark bay colour 141518");
    Test_Check(!n64c_rail_plate_fill_rgb(N64C_RAIL_PATCH_SOCKET, &rgb) &&
                   !n64c_rail_plate_fill_rgb(N64C_RAIL_PATCH_OUTLINE_TOP, &rgb),
               "the sockets and the outline strips are not the bay fill");
    {
        const int r = (int)(rgb >> 16 & 0xffu), g = (int)(rgb >> 8 & 0xffu), b = (int)(rgb & 0xffu);
        Test_Check(r < 40 && g < 40 && b < 40, "the bay fill is dark: no light grey rectangle is left behind the bust");
    }
    N64cRailPatch p[N64C_RAIL_PLATE_PATCH_MAX];
    const int n = n64c_rail_plate_patches(N64C_RAIL_OWNER_TRIAL_CATALOG, p, N64C_RAIL_PLATE_PATCH_MAX);
    int fills = 0;
    for (int i = 0; i < n; ++i)
        fills += n64c_rail_plate_fill_rgb(p[i].kind, NULL);
    Test_Check(fills == 1, "the Trial Catalog has exactly one bay fill");
}

static void test_plate_tiles_are_seamless(void) {
    N64cRailPatch p[N64C_RAIL_PLATE_PATCH_MAX];
    const int n = n64c_rail_plate_patches(N64C_RAIL_OWNER_TRIAL_CATALOG, p, N64C_RAIL_PLATE_PATCH_MAX);
    for (int i = 0; i < n; ++i) {
        N64cRailPlateQuad q[N64C_RAIL_PLATE_TILE_MAX];
        const int t = n64c_rail_plate_tiles(p[i].rect, q, N64C_RAIL_PLATE_TILE_MAX);
        float area = 0.0f;
        Test_Check(t > 0 && t < N64C_RAIL_PLATE_TILE_MAX, "a patch takes some tiles and fits the tile budget");
        for (int k = 0; k < t; ++k) {
            area += (q[k].rect[2] - q[k].rect[0]) * (q[k].rect[3] - q[k].rect[1]);
            Test_Check(q[k].uv[0] >= 0.0f && q[k].uv[2] <= 1.0001f && q[k].uv[1] >= 0.0f && q[k].uv[3] <= 1.0001f &&
                           q[k].uv[2] > q[k].uv[0] && q[k].uv[3] > q[k].uv[1],
                       "tile UVs stay in the texture");
            /* One grid for every patch: a tile's UV is its place in the grid, so the same art point shows the same texel. */
            Test_Check(near_f(q[k].uv[0] * (float)N64C_RAIL_PLATE_TILE,
                              fmodf(q[k].rect[0], (float)N64C_RAIL_PLATE_TILE), 0.001f) ||
                           near_f(q[k].uv[0], 0.0f, 0.001f),
                       "tile UVs follow the shared grid");
        }
        Test_Check(near_f(area, (p[i].rect[2] - p[i].rect[0]) * (p[i].rect[3] - p[i].rect[1]), 0.05f),
                   "the tiles cover the patch exactly once");
    }
    /* The texture continues across its own edges and holds the rail's grey. */
    {
        enum { S = N64C_RAIL_PLATE_TEX };
        uint8_t px[S * S * 4];
        double seam = 0.0, inner = 0.0, mean = 0.0;
        n64c_rail_plate_rgba(px, S);
        for (int y = 0; y < S; ++y) {
            seam += fabs((double)px[(y * S) * 4] - (double)px[(y * S + S - 1) * 4]);
            inner += fabs((double)px[(y * S + S / 2) * 4] - (double)px[(y * S + S / 2 - 1) * 4]);
        }
        for (int x = 0; x < S; ++x) {
            seam += fabs((double)px[x * 4] - (double)px[((S - 1) * S + x) * 4]);
            inner += fabs((double)px[((S / 2) * S + x) * 4] - (double)px[((S / 2 - 1) * S + x) * 4]);
        }
        for (int i = 0; i < S * S; ++i)
            mean += px[i * 4 + 1];
        mean /= (double)(S * S);
        Test_Check(px[3] == 255, "the plate is opaque");
        Test_Check(seam <= inner * 2.0 + 16.0, "the plate's edges continue into each other with no seam");
        Test_Check(mean > 128.0 && mean < 144.0, "the plate is the rail's mid grey");
    }
}

static void test_bust_scissor_stays_inside_the_bezel(void) {
    const float shapes[][4] = {{0, 0, 458, 994}, {77, 43, 535, 1037}, {0, 0, 100, 217}, {10, 20, 4010, 8720}};
    for (size_t i = 0; i < sizeof shapes / sizeof *shapes; ++i) {
        float limit[4], bezel[4], out[4];
        static const float bezel_art[4] = {14.85f, 11.35f, 50.0f, 92.1f};
        n64c_rail_plate_bust_limit(shapes[i], limit);
        n64c_rail_plate_to_pixels(shapes[i], bezel_art, bezel);
        Test_Check(limit[0] > bezel[0] && limit[1] > bezel[1] && limit[2] < bezel[2] && limit[3] < bezel[3],
                   "the limit lies strictly inside the inner bezel");
        /* A scissor that spills over the bezel and past the rail is cut back to the limit. */
        const float spill[4] = {bezel[0] - 30.0f, bezel[1] - 30.0f, bezel[2] + 30.0f, bezel[3] + 30.0f};
        Test_Check(n64c_rail_plate_clamp_scissor(spill, limit, out) && near_f(out[0], limit[0], 1e-3f) &&
                       near_f(out[1], limit[1], 1e-3f) && near_f(out[2], limit[2], 1e-3f) &&
                       near_f(out[3], limit[3], 1e-3f),
                   "a spilling scissor is cut to the limit");
        /* A scissor already inside the limit is left as it is. */
        const float inside[4] = {limit[0] + 2.0f, limit[1] + 2.0f, limit[2] - 2.0f, limit[3] - 2.0f};
        Test_Check(n64c_rail_plate_clamp_scissor(inside, limit, out) && memcmp(out, inside, sizeof out) == 0,
                   "a scissor inside the limit is unchanged");
        /* A scissor outside it leaves nothing. */
        const float away[4] = {bezel[2] + 5.0f, bezel[1], bezel[2] + 50.0f, bezel[3]};
        Test_Check(!n64c_rail_plate_clamp_scissor(away, limit, out) && !(out[2] > out[0]),
                   "a scissor outside the bezel is empty");
    }
}

/* What a pause session opens over the Pause Bay takes its rails, the Trial Catalog's family. */
static void test_pause_family_is_cohesive(void) {
    const N64cScreen *confirm = n64c_screen_find(31), *page = n64c_screen_find(14), *native = n64c_screen_find(20001),
                     *bay = n64c_screen_find(22), *pak = n64c_screen_find(29), *root = n64c_screen_find(1);
    Test_Check(confirm && page && native && bay && pak && root, "the pause screens are registered");
    Test_Check(n64c_screen_pause_bay_container(confirm, N64C_SCREEN_CONTAINER_NONE, 1, 1) ==
                   N64C_SCREEN_CONTAINER_SPLIT_RAIL,
               "a confirmation over the Pause Bay takes its rails");
    Test_Check(n64c_screen_pause_bay_container(page, N64C_SCREEN_CONTAINER_NONE, 1, 1) ==
                   N64C_SCREEN_CONTAINER_SPLIT_RAIL,
               "a cartridge page the pause opens over the bay takes its rails");
    Test_Check(n64c_screen_pause_bay_container(native, N64C_SCREEN_CONTAINER_NONE, 1, 1) == N64C_SCREEN_CONTAINER_NONE,
               "a native options page keeps its own solid page");
    Test_Check(n64c_screen_pause_bay_container(confirm, N64C_SCREEN_CONTAINER_NONE, 1, 0) == N64C_SCREEN_CONTAINER_NONE &&
                   n64c_screen_pause_bay_container(page, N64C_SCREEN_CONTAINER_NONE, 0, 1) == N64C_SCREEN_CONTAINER_NONE,
               "nothing takes the rails without an open bay in a pause session");
    Test_Check(n64c_screen_pause_bay_container(root, N64C_SCREEN_CONTAINER_NONE, 1, 1) == N64C_SCREEN_CONTAINER_NONE,
               "the pause root is not a console page");
    Test_Check(n64c_screen_pause_bay_container(bay, bay->container, 1, 1) == bay->container &&
                   bay->container == N64C_SCREEN_CONTAINER_SPLIT_RAIL,
               "the Pause Bay itself is a split rail page");
    Test_Check(n64c_screen_pause_bay_container(pak, pak->container, 1, 1) == N64C_SCREEN_CONTAINER_NINE_PAGE,
               "a page with a container keeps it");
}

int main(void) {
    test_socket_prompt_follows_the_device();
    test_cap_fits_the_socket();
    test_socket_disc_matches_the_surround();
    test_masks_and_slot4_suppression();
    test_slot4_is_the_dark_bay();
    test_plate_tiles_are_seamless();
    test_bust_scissor_stays_inside_the_bezel();
    test_pause_family_is_cohesive();
    return 0;
}

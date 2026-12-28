/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The menu code refuses ports and keyframe inputs out of range, a menu cursor with nowhere to go
 * stays put, and a box measures without overflow at unusual target sizes. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/CACHE_ALLOCATERESOURCE.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/TEXTLAYERMETRICS.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "MENU/OPTION_AND_TEXT_LAYER_VIEWS.H"
#include "test_check.h"

#include <math.h>
#include <string.h>

extern float g_menuTextDefaultScale;
extern s32 g_hudReferenceViewportWidth;
extern s32 g_hudReferenceViewportHeight;
extern void Menu_MoveMenuCursor(MenuBuildState *menu, u8 dir);
extern void Menu_MeasureMenuText(MenuBuildEntry *text, CItemInfo *metrics);
extern s32 Note_GetStatus(s32 index);
extern s32 Note_IsChannelReady(s32 index);
extern CVector3 Track_EvaluateCameraSpline(SplineNode *nodes, s32 count, f32 w);
extern u32 Menu_TestBit(u8 *bits, s32 index);
extern void Menu_AssignBit(u8 *bits, s32 n, s32 set);

static int confirm_nothing(struct MenuBuildEntry *entry, struct MenuBuildState *menu, struct MessageList *list) {
    (void)entry, (void)menu, (void)list;
    return 0;
}

/** A cursor moves to the next entry it may rest on, and stays where it is when the menu has none. */
static void check_cursor(void) {
    static MenuBuildItem item;
    static MenuBuildEntry entries[3];
    static MenuBuildState menu;

    item.confirm = confirm_nothing;
    menu.entries = entries;
    menu.count = 3;
    for (int i = 0; i < 3; i++) {
        entries[i] = (MenuBuildEntry){.definition = &item, .alpha = 1};
    }
    menu.selected = 0;
    Menu_MoveMenuCursor(&menu, 19);
    Test_Check(menu.selected == 0, "a menu with nothing to rest on keeps its cursor");

    entries[2].flags = 0x1800000u;
    Menu_MoveMenuCursor(&menu, 19);
    Test_Check(menu.selected == 2, "the cursor passes the entry it may not rest on");

    entries[2].alpha = 0; /* a step of zero on an entry that is no longer one to rest on */
    entries[2].flags = 0;
    Menu_MoveMenuCursor(&menu, 19);
    Test_Check(menu.selected == 2, "a step that goes nowhere ends");

    menu.count = 0;
    menu.selected = 0;
    Menu_MoveMenuCursor(&menu, 19);
    Test_Check(menu.selected == 0, "an empty menu has no cursor to move");
}

static void check_ports(void) {
    Test_Check(Note_GetStatus(4) == -2 && Note_GetStatus(-1) == -2 && !Note_IsChannelReady(4), "a port out of range");
}

static void check_tracks(void) {
    SplineNode nodes[2] = {{.p = {1.0f, 2.0f, 3.0f}, .w = 0.0f}, {.p = {4.0f, 5.0f, 6.0f}, .s = 1.0f, .w = 1.0f}};
    CVector3 point = Track_EvaluateCameraSpline(nodes, 2, NAN);
    Test_Check(point.x == 1.0f && point.y == 2.0f && point.z == 3.0f, "a time that is no number takes the first node");
    point = Track_EvaluateCameraSpline(nodes, 2, INFINITY);
    Test_Check(point.x == 4.0f, "a time past the path takes the last node");
    point = Track_EvaluateCameraSpline(nodes, -1, 0.5f);
    Test_Check(point.x == 0.0f && point.y == 0.0f && point.z == 0.0f, "a path of no nodes is the origin");

    u8 bits[2] = {0, 0};
    Menu_AssignBit(bits, 9, 1);
    Menu_AssignBit(bits, -1, 1);
    Test_Check(bits[0] == 0 && bits[1] == 2 && Menu_TestBit(bits, 9) == 2 && Menu_TestBit(bits, -1) == 0,
               "a bit before the map is not touched");
}

/** A box item covers its share of the view at any target size, and a target or view with no size stays defined. */
static void check_measure(void) {
    static GameplayCamera camera;
    static MenuBuildState menu;
    static struct TextBoundsRecord23 box = {.width = 142, .height = 111};
    static const s32 targets[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}};
    MenuBuildEntry entry = {.type = 3, .resource = (intptr_t)&box, .menu = &menu, .x = 142, .y = 111};
    CItemInfo metrics;

    menu.owner = &camera.messageList;
    g_menuTextDefaultScale = 1.0f;
    for (size_t i = 0; i < sizeof targets / sizeof targets[0]; i++) {
        g_hudReferenceViewportWidth = targets[i][0];
        g_hudReferenceViewportHeight = targets[i][1];
        camera.viewWidth = (f32)targets[i][0];
        camera.viewHeight = (f32)targets[i][1];
        memset(&metrics, 0, sizeof metrics);
        Menu_MeasureMenuText(&entry, &metrics);
        Test_Check(metrics.width == 142 && metrics.height == 111, "the box keeps its size on the reference");
        Test_Check(metrics.left == targets[i][0] / 2 && metrics.right == metrics.left + 142, "the box starts at its place");
        Test_Check(metrics.m_Top == targets[i][1] / 2 && metrics.m_Bottom == metrics.m_Top + 111, "and ends below it");
    }

    g_hudReferenceViewportWidth = 0;
    camera.viewWidth = NAN;
    camera.viewHeight = INFINITY;
    memset(&metrics, 0, sizeof metrics);
    Menu_MeasureMenuText(&entry, &metrics);
    Test_Check(metrics.width == 0, "a view that is no number has no width");
}

int main(void) {
    check_cursor();
    check_ports();
    check_tracks();
    check_measure();
    puts("menu_bounds: ok");
    return 0;
}

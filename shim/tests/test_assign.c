/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Device registry and player assignment (native_assign.h): pure table logic, no SDL.
 * Keyboard and mouse and gamepads are peer devices with identical assignment, exclusivity, swap, unplug/replug,
 * match-lock, and store rules. */
#include "../../code/input/native_assign.h"
#include <stdio.h>
#include <string.h>

static int failures, checks;
#define CHECK(x) do { ++checks; if (!(x)) { printf("FAIL %s:%d: %s\n", __func__, __LINE__, #x); ++failures; } } while (0)
#define KBM NATIVE_ASSIGN_KBM
#define BIT(p) (1u << (p))

static int own(const NativeAssign *a, const char *id) { return native_assign_owner(a, id); }

/* The numbers PLAYER offers for one input, as a mask with bit p for player p. */
static unsigned offered(const NativeAssign *a, const char *id)
{
    int out[NATIVE_ASSIGN_PLAYERS] = {0};
    const int count = native_assign_choices(a, id, out);
    unsigned mask = 0;
    for (int i = 0; i < count; ++i) mask |= BIT(out[i]);
    return mask;
}

/* Exclusivity (at most one device per player, KBM and pads alike) and density (1 up to k with no gap). */
static void rules_hold(const NativeAssign *a)
{
    unsigned used = 0;
    for (int i = 0; i < NATIVE_ASSIGN_DEVICES; ++i) {
        const NativeAssignDevice *d = &a->dev[i];
        if (!d->id[0] || !d->connected || !d->owner) continue;
        CHECK(d->owner >= 1 && d->owner <= NATIVE_ASSIGN_PLAYERS);
        CHECK(!(used & BIT(d->owner))); /* every player holds at most one device */
        used |= BIT(d->owner);
    }
    int k = 0;
    while (used & BIT(k + 1)) ++k;
    CHECK(used == (BIT(k + 1) - BIT(1))); /* 1 up to k with no gap */
}

/* Init and import start with KBM disconnected and owner 0 (never assumed default). */
static void init_starts_disconnected(void)
{
    NativeAssign a;
    native_assign_init(&a);
    CHECK(a.auto_mode == 1);
    CHECK(a.dev[0].connected == 0 && a.dev[0].owner == 0);
    CHECK(own(&a, KBM) == 0 && native_assign_kbm_port(&a) == -1);
    CHECK(offered(&a, KBM) == 0);
    CHECK(!native_assign_plug(&a, KBM, 1) && !native_assign_set(&a, KBM, 1));
    CHECK(a.dev[0].connected == 0 && a.dev[0].owner == 0);
    rules_hold(&a);

    /* Import with stored KBM player still keeps KBM disconnected until detected. */
    NativeAssignStore store;
    memset(&store, 0, sizeof store);
    store.auto_assign = 0;
    store.kbm_player = 1;
    native_assign_import(&a, &store);
    CHECK(a.dev[0].connected == 0 && a.dev[0].owner == 0 && native_assign_kbm_port(&a) == -1);
    native_assign_set_kbm_present(&a, 1);
    CHECK(a.dev[0].connected == 1 && a.dev[0].owner == 1 && native_assign_kbm_port(&a) == 0);
    rules_hold(&a);
}

static void ids_distinct(void)
{
    NativeAssign a;
    native_assign_init(&a);
    char one[NATIVE_ASSIGN_ID_MAX], two[NATIVE_ASSIGN_ID_MAX], three[NATIVE_ASSIGN_ID_MAX];
    native_assign_pad_id(&a, "03000000aa", one, sizeof one);
    CHECK(!strcmp(one, "pad:03000000aa:1"));
    native_assign_connect(&a, one);
    native_assign_pad_id(&a, "03000000aa", two, sizeof two);
    CHECK(!strcmp(two, "pad:03000000aa:2")); /* an identical pad stays distinct */
    native_assign_connect(&a, two);
    native_assign_pad_id(&a, "03000000bb", three, sizeof three);
    CHECK(!strcmp(three, "pad:03000000bb:1"));
    native_assign_disconnect(&a, one);
    native_assign_pad_id(&a, "03000000aa", one, sizeof one);
    CHECK(!strcmp(one, "pad:03000000aa:1")); /* the first one returns as itself */

    /* A table full of one guid still leaves a free number, the one after the last connected pad. */
    NativeAssign full;
    char id[NATIVE_ASSIGN_ID_MAX];
    native_assign_init(&full);
    for (int k = 1; k <= NATIVE_ASSIGN_PADS; ++k) {
        native_assign_pad_id(&full, "03000000cc", id, sizeof id);
        CHECK(native_assign_connect(&full, id) >= 0);
    }
    native_assign_pad_id(&full, "03000000cc", id, sizeof id);
    CHECK(!strcmp(id, "pad:03000000cc:17"));
}

/* R1: auto mode assigns detected devices (KBM and gamepads as peers) sequentially to players 1 through 4. */
static void r1_default(void)
{
    /* KBM detected first, then pads A, B, C, D: KBM=1, A=2, B=3, C=4, D=0 (5th device starts off). */
    NativeAssign a;
    native_assign_init(&a);
    native_assign_set_kbm_present(&a, 1);
    CHECK(a.auto_mode && own(&a, KBM) == 1 && native_assign_kbm_port(&a) == 0);
    CHECK(native_assign_port_present(&a, 0) && !native_assign_port_present(&a, 1));
    CHECK(native_assign_connect(&a, "pad:A:1") == 1);
    CHECK(own(&a, KBM) == 1 && own(&a, "pad:A:1") == 2); /* peer assignment: KBM=1, Pad A=2 */
    CHECK(native_assign_port_present(&a, 0) && native_assign_port_present(&a, 1) && !native_assign_port_present(&a, 2));
    CHECK(native_assign_connect(&a, "pad:B:1") == 2);
    CHECK(own(&a, "pad:B:1") == 3 && native_assign_port_present(&a, 2) && !native_assign_port_present(&a, 3));
    rules_hold(&a);
    native_assign_connect(&a, "pad:C:1");
    native_assign_connect(&a, "pad:D:1");
    CHECK(own(&a, KBM) == 1 && own(&a, "pad:A:1") == 2 && own(&a, "pad:B:1") == 3 && own(&a, "pad:C:1") == 4 &&
          own(&a, "pad:D:1") == 0);
    CHECK(native_assign_port_present(&a, 3));
    /* nothing is written for the default */
    NativeAssignStore store;
    native_assign_export(&a, &store);
    CHECK(store.auto_assign == 1 && store.kbm_player == NATIVE_ASSIGN_UNSET && store.pad_count == 0);
    /* KBM disconnects: A, B, C, D compact and promote to 1, 2, 3, 4 identically to unplugging any gamepad */
    native_assign_set_kbm_present(&a, 0);
    CHECK(own(&a, KBM) == 0 && own(&a, "pad:A:1") == 1 && own(&a, "pad:B:1") == 2 && own(&a, "pad:C:1") == 3 &&
          own(&a, "pad:D:1") == 4);
    rules_hold(&a);
    /* first pad leaves: B, C, D shift sequentially to 1, 2, 3 */
    CHECK(native_assign_disconnect(&a, "pad:A:1") && !native_assign_disconnect(&a, "pad:A:1"));
    CHECK(own(&a, "pad:B:1") == 1 && own(&a, "pad:C:1") == 2 && own(&a, "pad:D:1") == 3);
    rules_hold(&a);

    /* KBM undetected + 2 pads: pads take 1 and 2, KBM holds no player and offers nothing. */
    NativeAssign n;
    native_assign_init(&n);
    CHECK(own(&n, KBM) == 0 && native_assign_kbm_port(&n) == -1);
    native_assign_connect(&n, "pad:A:1");
    CHECK(own(&n, "pad:A:1") == 1 && native_assign_port_present(&n, 0) && !native_assign_port_present(&n, 1));
    native_assign_connect(&n, "pad:B:1");
    CHECK(own(&n, "pad:A:1") == 1 && own(&n, "pad:B:1") == 2);
    CHECK(offered(&n, KBM) == 0);
    CHECK(offered(&n, "pad:A:1") == (BIT(1) | BIT(2)) && offered(&n, "pad:B:1") == (BIT(1) | BIT(2)));
    CHECK(!native_assign_plug(&n, KBM, 1) && own(&n, KBM) == 0);
    rules_hold(&n);
    /* KBM hotplugged AFTER 2 pads: behaves identically to plugging in a 3rd gamepad (takes Player 3). */
    native_assign_set_kbm_present(&n, 1);
    CHECK(own(&n, "pad:A:1") == 1 && own(&n, "pad:B:1") == 2 && own(&n, KBM) == 3);
    CHECK(native_assign_kbm_port(&n) == 2 && native_assign_port_present(&n, 2));
    rules_hold(&n);
}

/* R2: every player holds at most one device (KBM and gamepads never share a player). */
static void r2_one_device_per_player(void)
{
    NativeAssign a;
    NativeAssignStore store;
    memset(&store, 0, sizeof store);
    store.kbm_player = 1;
    store.pad_count = 4;
    snprintf(store.pad[0].id, NATIVE_ASSIGN_ID_MAX, "pad:A:1");
    snprintf(store.pad[1].id, NATIVE_ASSIGN_ID_MAX, "pad:B:1");
    snprintf(store.pad[2].id, NATIVE_ASSIGN_ID_MAX, "pad:C:1");
    snprintf(store.pad[3].id, NATIVE_ASSIGN_ID_MAX, "pad:D:1");
    store.pad[0].player = store.pad[1].player = store.pad[2].player = store.pad[3].player = 1;
    native_assign_import(&a, &store);
    native_assign_set_kbm_present(&a, 1);
    native_assign_connect(&a, "pad:A:1");
    native_assign_connect(&a, "pad:B:1");
    native_assign_connect(&a, "pad:C:1");
    native_assign_connect(&a, "pad:D:1");
    CHECK(own(&a, KBM) == 1 && own(&a, "pad:A:1") == 2 && own(&a, "pad:B:1") == 3 && own(&a, "pad:C:1") == 4 &&
          own(&a, "pad:D:1") == 0);
    rules_hold(&a);
}

/* R3: the players in use are always 1 up to k. */
static void r3_no_gap(void)
{
    NativeAssign a;
    NativeAssignStore store;
    memset(&store, 0, sizeof store);
    store.kbm_player = 1;
    store.pad_count = 2;
    snprintf(store.pad[0].id, NATIVE_ASSIGN_ID_MAX, "pad:A:1");
    snprintf(store.pad[1].id, NATIVE_ASSIGN_ID_MAX, "pad:B:1");
    store.pad[0].player = 4;
    store.pad[1].player = 2;
    native_assign_import(&a, &store);
    native_assign_set_kbm_present(&a, 1);
    native_assign_connect(&a, "pad:A:1");
    native_assign_connect(&a, "pad:B:1");
    /* stored 1 (KBM), 2 (B), 4 (A): compacted to 1, 2, 3 */
    CHECK(own(&a, KBM) == 1 && own(&a, "pad:B:1") == 2 && own(&a, "pad:A:1") == 3);
    rules_hold(&a);
    /* a lone stored 3 with KBM turned off still starts at 1 */
    memset(&store, 0, sizeof store);
    store.kbm_player = 0;
    store.pad_count = 1;
    snprintf(store.pad[0].id, NATIVE_ASSIGN_ID_MAX, "pad:A:1");
    store.pad[0].player = 3;
    native_assign_import(&a, &store);
    native_assign_set_kbm_present(&a, 1);
    native_assign_connect(&a, "pad:A:1");
    CHECK(own(&a, KBM) == 0 && own(&a, "pad:A:1") == 1);
    rules_hold(&a);
    /* a lone stored KBM=3 with no pads starts at 1 */
    memset(&store, 0, sizeof store);
    store.kbm_player = 3;
    native_assign_import(&a, &store);
    native_assign_set_kbm_present(&a, 1);
    CHECK(own(&a, KBM) == 1);
    rules_hold(&a);
}

/* R4: what PLAYER offers (identical for KBM and gamepads). */
static void r4_choices(void)
{
    NativeAssign a;
    int out[NATIVE_ASSIGN_PLAYERS];
    native_assign_init(&a);
    native_assign_set_kbm_present(&a, 1);
    native_assign_connect(&a, "pad:A:1");
    /* KBM=1, Pad A=2: both offer 1 and 2 (moving either to 3 leaves a gap) */
    CHECK(own(&a, KBM) == 1 && own(&a, "pad:A:1") == 2);
    CHECK(offered(&a, KBM) == (BIT(1) | BIT(2)) && offered(&a, "pad:A:1") == (BIT(1) | BIT(2)));
    CHECK(native_assign_choices(&a, "pad:A:1", out) == 2 && out[0] == 1 && out[1] == 2);
    CHECK(native_assign_choices(&a, KBM, out) == 2 && out[0] == 1 && out[1] == 2);
    CHECK(native_assign_choices(&a, "pad:ghost:1", out) == 0);
    /* two pads and no KBM offer 1 and 2 */
    NativeAssign n;
    native_assign_init(&n);
    native_assign_connect(&n, "pad:A:1");
    native_assign_connect(&n, "pad:B:1");
    CHECK(offered(&n, "pad:A:1") == (BIT(1) | BIT(2)) && offered(&n, "pad:B:1") == (BIT(1) | BIT(2)));
    /* add KBM and pad C -> 4 active devices, every device offers 1 to 4 */
    native_assign_set_kbm_present(&n, 1);
    native_assign_connect(&n, "pad:C:1");
    CHECK(own(&n, "pad:A:1") == 1 && own(&n, "pad:B:1") == 2 && own(&n, KBM) == 3 && own(&n, "pad:C:1") == 4);
    CHECK(offered(&n, KBM) == (BIT(1) | BIT(2) | BIT(3) | BIT(4)));
    CHECK(offered(&n, "pad:A:1") == (BIT(1) | BIT(2) | BIT(3) | BIT(4)));
    CHECK(offered(&n, "pad:C:1") == (BIT(1) | BIT(2) | BIT(3) | BIT(4)));
    /* KBM turned off with 2 pads on 1 and 2: KBM (off) offers only 3, identical to an off pad */
    NativeAssign k;
    native_assign_init(&k);
    native_assign_set_kbm_present(&k, 1);
    native_assign_connect(&k, "pad:A:1");
    native_assign_connect(&k, "pad:B:1");
    CHECK(native_assign_plug(&k, KBM, 0));
    CHECK(own(&k, KBM) == 0 && own(&k, "pad:A:1") == 1 && own(&k, "pad:B:1") == 2);
    CHECK(offered(&k, KBM) == BIT(3));
    CHECK(offered(&k, "pad:A:1") == (BIT(1) | BIT(2)) && offered(&k, "pad:B:1") == (BIT(1) | BIT(2)));
    /* a newly connected pad in manual mode is also off and offers only 3 */
    native_assign_connect(&k, "pad:C:1");
    CHECK(own(&k, "pad:C:1") == 0 && offered(&k, "pad:C:1") == BIT(3));
    /* a refused number changes nothing */
    CHECK(!native_assign_set(&k, "pad:A:1", 3) && own(&k, "pad:A:1") == 1);
    CHECK(!native_assign_set(&k, KBM, 1) && own(&k, KBM) == 0);
    rules_hold(&k);
}

/* R5: any two active devices (KBM or gamepad) swap when assigned to each other's player. */
static void r5_swap(void)
{
    NativeAssign a;
    native_assign_init(&a);
    native_assign_set_kbm_present(&a, 1);
    native_assign_connect(&a, "pad:A:1");
    native_assign_connect(&a, "pad:B:1");
    CHECK(own(&a, KBM) == 1 && own(&a, "pad:A:1") == 2 && own(&a, "pad:B:1") == 3);
    /* KBM moves to 2 -> swaps with Pad A */
    CHECK(native_assign_set(&a, KBM, 2));
    CHECK(own(&a, KBM) == 2 && own(&a, "pad:A:1") == 1 && own(&a, "pad:B:1") == 3 && !a.auto_mode);
    rules_hold(&a);
    /* Pad B moves to 2 -> swaps with KBM */
    CHECK(native_assign_set(&a, "pad:B:1", 2));
    CHECK(own(&a, "pad:B:1") == 2 && own(&a, KBM) == 3 && own(&a, "pad:A:1") == 1);
    rules_hold(&a);
    /* Pad A moves to 3 -> swaps with KBM */
    CHECK(native_assign_set(&a, "pad:A:1", 3));
    CHECK(own(&a, "pad:A:1") == 3 && own(&a, KBM) == 1 && own(&a, "pad:B:1") == 2);
    rules_hold(&a);
    /* numbers not offered are refused */
    CHECK(!native_assign_set(&a, "pad:A:1", 4) && !native_assign_set(&a, KBM, 4) &&
          !native_assign_set(&a, KBM, 5) && !native_assign_set(&a, KBM, -1));
    CHECK(!native_assign_set(&a, "pad:ghost:1", 1));
    CHECK(own(&a, KBM) == 1 && own(&a, "pad:B:1") == 2 && own(&a, "pad:A:1") == 3);
}

/* R6: turning ON takes the lowest free player (identical for KBM and gamepads). */
static void r6_turn_on(void)
{
    NativeAssign a;
    native_assign_init(&a);
    native_assign_set_kbm_present(&a, 1);
    native_assign_connect(&a, "pad:A:1");
    native_assign_connect(&a, "pad:B:1");
    CHECK(own(&a, KBM) == 1 && own(&a, "pad:A:1") == 2 && own(&a, "pad:B:1") == 3);
    CHECK(native_assign_plug(&a, "pad:B:1", 0) && own(&a, "pad:B:1") == 0);
    CHECK(!a.auto_mode);
    CHECK(native_assign_plug(&a, "pad:B:1", 1) && own(&a, "pad:B:1") == 3); /* lowest free player */
    CHECK(native_assign_plug(&a, "pad:B:1", 1) && own(&a, "pad:B:1") == 3); /* already on: nothing moves */
    /* Turn KBM off -> A=1, B=2; turning KBM back on takes lowest free player (3), never steals 1! */
    CHECK(native_assign_plug(&a, KBM, 0));
    CHECK(own(&a, KBM) == 0 && own(&a, "pad:A:1") == 1 && own(&a, "pad:B:1") == 2);
    CHECK(native_assign_plug(&a, KBM, 1) && own(&a, KBM) == 3);
    CHECK(!native_assign_plug(&a, "pad:ghost:1", 1));
    rules_hold(&a);
}

/* R7: turning OFF leaves the player and every higher player moves down (identical for KBM and gamepads). */
static void r7_turn_off(void)
{
    NativeAssign a;
    native_assign_init(&a);
    native_assign_set_kbm_present(&a, 1);
    native_assign_connect(&a, "pad:A:1");
    native_assign_connect(&a, "pad:B:1");
    CHECK(own(&a, KBM) == 1 && own(&a, "pad:A:1") == 2 && own(&a, "pad:B:1") == 3);
    /* Turn KBM off: A moves to 1, B moves to 2 */
    CHECK(native_assign_plug(&a, KBM, 0));
    CHECK(own(&a, KBM) == 0 && own(&a, "pad:A:1") == 1 && own(&a, "pad:B:1") == 2);
    rules_hold(&a);
    /* Turn KBM back on -> takes 3; turn A off via set(0) -> B moves to 1, KBM moves to 2 */
    CHECK(native_assign_plug(&a, KBM, 1) && own(&a, KBM) == 3);
    CHECK(native_assign_set(&a, "pad:A:1", 0));
    CHECK(own(&a, "pad:A:1") == 0 && own(&a, "pad:B:1") == 1 && own(&a, KBM) == 2);
    /* down to one input: Player 1 is never unplugged, so the last input playing stays on player 1 */
    CHECK(native_assign_plug(&a, "pad:B:1", 0));
    CHECK(own(&a, KBM) == 1);
    CHECK(!native_assign_plug(&a, KBM, 0) && !native_assign_set(&a, KBM, 0));
    CHECK(own(&a, "pad:A:1") == 0 && own(&a, "pad:B:1") == 0 && own(&a, KBM) == 1);
    rules_hold(&a);
}

/* R8: unplugging and replugging (identical for KBM and gamepads). */
static void r8_cable(void)
{
    NativeAssign a;
    native_assign_init(&a);
    native_assign_set_kbm_present(&a, 1);
    native_assign_connect(&a, "pad:A:1");
    native_assign_connect(&a, "pad:B:1");
    /* Freeze current layout (KBM=1, A=2, B=3) via an edit */
    CHECK(native_assign_set(&a, "pad:B:1", 3));
    CHECK(!a.auto_mode && own(&a, KBM) == 1 && own(&a, "pad:A:1") == 2 && own(&a, "pad:B:1") == 3);
    /* A leaves in menus: B moves down to 2, A's stored choice stays */
    CHECK(native_assign_disconnect(&a, "pad:A:1"));
    CHECK(own(&a, KBM) == 1 && own(&a, "pad:A:1") == 0 && own(&a, "pad:B:1") == 2 && native_assign_find(&a, "pad:A:1") > 0);
    rules_hold(&a);
    /* A returns to stored player 2, B returns to 3 */
    native_assign_connect(&a, "pad:A:1");
    CHECK(own(&a, KBM) == 1 && own(&a, "pad:A:1") == 2 && own(&a, "pad:B:1") == 3);
    rules_hold(&a);
    /* KBM leaves in menus: A moves down to 1, B to 2; KBM returns -> KBM=1, A=2, B=3 */
    native_assign_set_kbm_present(&a, 0);
    CHECK(own(&a, KBM) == 0 && own(&a, "pad:A:1") == 1 && own(&a, "pad:B:1") == 2);
    rules_hold(&a);
    native_assign_set_kbm_present(&a, 1);
    CHECK(own(&a, KBM) == 1 && own(&a, "pad:A:1") == 2 && own(&a, "pad:B:1") == 3);
    rules_hold(&a);
    /* a new pad with no stored choice stays off when configured and another device is on */
    native_assign_disconnect(&a, "pad:A:1");
    native_assign_connect(&a, "pad:X:1");
    CHECK(own(&a, "pad:X:1") == 0);
    rules_hold(&a);
    /* an unknown pad that is unplugged leaves no trace; a chosen one stays */
    NativeAssign u;
    native_assign_init(&u);
    native_assign_connect(&u, "pad:A:1");
    native_assign_connect(&u, "pad:N:1");
    CHECK(native_assign_disconnect(&u, "pad:N:1") && native_assign_find(&u, "pad:N:1") < 0);
    CHECK(native_assign_disconnect(&u, "pad:A:1") && native_assign_find(&u, "pad:A:1") < 0);
    native_assign_connect(&u, "pad:A:1");
    CHECK(!native_assign_plug(&u, "pad:A:1", 0) && own(&u, "pad:A:1") == 1); /* Player 1 is never unplugged */
    CHECK(native_assign_set(&u, "pad:A:1", 1)); /* chosen: player 1 */
    CHECK(native_assign_disconnect(&u, "pad:A:1") && native_assign_find(&u, "pad:A:1") > 0);
    /* a new device (pad or KBM) when every remembered device is off takes player 1 */
    native_assign_connect(&u, "pad:N:1");
    CHECK(own(&u, "pad:N:1") == 1);
    native_assign_disconnect(&u, "pad:N:1");
    native_assign_set_kbm_present(&u, 1);
    CHECK(own(&u, KBM) == 1);
    rules_hold(&u);
}

/* R8, inside a match: the roster is fixed, returning devices reclaim their seats, new devices wait. */
static void r8_match_roster(void)
{
    NativeAssign a;
    native_assign_init(&a);
    native_assign_connect(&a, "pad:A:1");
    native_assign_connect(&a, "pad:B:1");
    CHECK(native_assign_set(&a, "pad:B:1", 2));
    native_assign_lock(&a, 1);
    CHECK(native_assign_port_present(&a, 1) && !native_assign_port_present(&a, 2));
    /* read only inside a match */
    CHECK(!native_assign_set(&a, "pad:A:1", 2) && !native_assign_plug(&a, "pad:A:1", 0) && !native_assign_auto(&a));
    CHECK(offered(&a, "pad:A:1") == 0);
    /* unplug mid match: port reads absent and choice is kept */
    native_assign_disconnect(&a, "pad:B:1");
    CHECK(!native_assign_port_present(&a, 1) && native_assign_find(&a, "pad:B:1") > 0);
    native_assign_disconnect(&a, "pad:B:1"); /* gone twice: nothing changes */
    CHECK(!native_assign_port_present(&a, 1));
    native_assign_connect(&a, "pad:B:1");
    CHECK(native_assign_port_present(&a, 1) && own(&a, "pad:B:1") == 2);
    /* a new pad does not join the running match */
    native_assign_connect(&a, "pad:N:1");
    CHECK(own(&a, "pad:N:1") == 0 && !native_assign_port_present(&a, 2));
    native_assign_lock(&a, 0);
    CHECK(own(&a, "pad:N:1") == 0); /* two pads are plugged in already in manual mode, so it stays off */
    rules_hold(&a);
    /* a known pad for a port that was empty at the start waits for next match */
    NativeAssign e;
    native_assign_init(&e);
    native_assign_connect(&e, "pad:A:1");
    native_assign_connect(&e, "pad:B:1");
    CHECK(native_assign_set(&e, "pad:B:1", 2));
    native_assign_disconnect(&e, "pad:B:1");
    native_assign_lock(&e, 1);
    native_assign_connect(&e, "pad:B:1");
    CHECK(own(&e, "pad:B:1") == 2 && !native_assign_port_present(&e, 1));
    native_assign_lock(&e, 0);
    CHECK(native_assign_port_present(&e, 1));
}

/* Inside a match KBM follows the exact same drop-out/return/wait rules as any gamepad. */
static void r8_kbm_returns_in_match(void)
{
    NativeAssign a;
    native_assign_init(&a);
    native_assign_set_kbm_present(&a, 1);
    native_assign_lock(&a, 1);
    CHECK(native_assign_kbm_port(&a) == 0);
    native_assign_set_kbm_present(&a, 0);
    CHECK(native_assign_kbm_port(&a) == -1);
    native_assign_set_kbm_present(&a, 1);
    CHECK(native_assign_kbm_port(&a) == 0 && own(&a, KBM) == 1);
    native_assign_lock(&a, 0);
    CHECK(native_assign_kbm_port(&a) == 0);
    rules_hold(&a);

    /* zero devices at match start: KBM arriving mid-match claims player 1 (same as a gamepad arriving with empty P1) */
    NativeAssign b;
    native_assign_init(&b);
    native_assign_lock(&b, 1);
    native_assign_set_kbm_present(&b, 1);
    CHECK(native_assign_kbm_port(&b) == 0);
    native_assign_lock(&b, 0);
    rules_hold(&b);

    NativeAssign bp;
    native_assign_init(&bp);
    native_assign_lock(&bp, 1);
    native_assign_connect(&bp, "pad:A:1");
    CHECK(own(&bp, "pad:A:1") == 1);
    native_assign_lock(&bp, 0);
    rules_hold(&bp);

    /* absent at start while a pad plays player 1: KBM waits for the next match, then takes player 2 on unlock */
    NativeAssign c;
    native_assign_init(&c);
    native_assign_connect(&c, "pad:A:1");
    native_assign_lock(&c, 1);
    native_assign_set_kbm_present(&c, 1);
    CHECK(native_assign_kbm_port(&c) == -1 && own(&c, "pad:A:1") == 1);
    native_assign_lock(&c, 0);
    CHECK(own(&c, "pad:A:1") == 1 && own(&c, KBM) == 2 && native_assign_kbm_port(&c) == 1);
    rules_hold(&c);

    /* Pad A drops out mid-match: KBM arriving does not steal Pad A's reserved P1 seat */
    NativeAssign r;
    native_assign_init(&r);
    native_assign_connect(&r, "pad:A:1");
    native_assign_lock(&r, 1);
    native_assign_disconnect(&r, "pad:A:1");
    native_assign_set_kbm_present(&r, 1);
    CHECK(own(&r, KBM) == 0);
    native_assign_connect(&r, "pad:A:1");
    CHECK(own(&r, "pad:A:1") == 1 && own(&r, KBM) == 0);
    native_assign_lock(&r, 0);
    CHECK(own(&r, "pad:A:1") == 1 && own(&r, KBM) == 2);
    rules_hold(&r);

    /* KBM explicitly turned off before the match stays off when it reconnects mid-match */
    NativeAssign d;
    native_assign_init(&d);
    native_assign_set_kbm_present(&d, 1);
    native_assign_connect(&d, "pad:A:1"); /* Player 1 is never unplugged: a pad moves down to play it */
    CHECK(native_assign_plug(&d, KBM, 0) && native_assign_kbm_port(&d) == -1 && own(&d, "pad:A:1") == 1);
    native_assign_lock(&d, 1);
    native_assign_set_kbm_present(&d, 0);
    native_assign_set_kbm_present(&d, 1);
    CHECK(native_assign_kbm_port(&d) == -1);
}

/* R9: at most 4 active players across KBM and gamepads combined. */
static void r9_five_devices(void)
{
    NativeAssign a;
    native_assign_init(&a);
    const char *ids[5] = {"pad:A:1", "pad:B:1", "pad:C:1", "pad:D:1", "pad:E:1"};
    for (int i = 0; i < 5; ++i) native_assign_connect(&a, ids[i]);
    CHECK(own(&a, ids[0]) == 1 && own(&a, ids[1]) == 2 && own(&a, ids[2]) == 3 && own(&a, ids[3]) == 4);
    CHECK(!native_assign_plug(&a, ids[4], 1)); /* a fifth plugged in pad is refused */
    CHECK(own(&a, ids[4]) == 0 && offered(&a, ids[4]) == 0);
    CHECK(!native_assign_set(&a, ids[4], 2) && own(&a, ids[2]) == 3);
    /* KBM detected while 4 pads are active is also refused turning on (identical to 5th pad) */
    native_assign_set_kbm_present(&a, 1);
    CHECK(own(&a, KBM) == 0 && offered(&a, KBM) == 0 && !native_assign_plug(&a, KBM, 1));
    rules_hold(&a);

    /* the fifth device in a file with stored choices is OFF as well */
    NativeAssign b;
    NativeAssignStore store;
    memset(&store, 0, sizeof store);
    store.kbm_player = NATIVE_ASSIGN_UNSET;
    store.pad_count = 5;
    for (int i = 0; i < 5; ++i) {
        snprintf(store.pad[i].id, NATIVE_ASSIGN_ID_MAX, "%s", ids[i]);
        store.pad[i].player = 1;
    }
    native_assign_import(&b, &store);
    for (int i = 0; i < 5; ++i) native_assign_connect(&b, ids[i]);
    CHECK(own(&b, ids[0]) == 1 && own(&b, ids[3]) == 4 && own(&b, ids[4]) == 0);
    rules_hold(&b);
}

/* The store: schema 2 with no new member. 0 is OFF, 1 to 4 is ON, no entry follows the default. */
static void store_round_trip(void)
{
    NativeAssign a, b;
    NativeAssignStore store, again;
    native_assign_init(&a);
    native_assign_set_kbm_present(&a, 1);
    native_assign_connect(&a, "pad:A:1");
    native_assign_connect(&a, "pad:B:1");
    /* KBM=1, A=2, B=3 -> swap KBM to 2 (A becomes 1, KBM=2, B=3), then swap B to 1 (B=1, KBM=2, A=3) */
    CHECK(native_assign_set(&a, KBM, 2));
    CHECK(native_assign_set(&a, "pad:B:1", 1));
    CHECK(own(&a, "pad:B:1") == 1 && own(&a, KBM) == 2 && own(&a, "pad:A:1") == 3);
    native_assign_export(&a, &store);
    CHECK(!store.auto_assign && store.kbm_player == 2 && store.pad_count == 2);
    native_assign_import(&b, &store);
    CHECK(!b.auto_mode && own(&b, KBM) == 0 && own(&b, "pad:A:1") == 0);
    native_assign_connect(&b, "pad:B:1");
    native_assign_connect(&b, "pad:A:1");
    native_assign_set_kbm_present(&b, 1);
    CHECK(own(&b, "pad:B:1") == 1 && own(&b, KBM) == 2 && own(&b, "pad:A:1") == 3);
    native_assign_export(&b, &again);
    CHECK(!memcmp(&store, &again, sizeof store));
    /* OFF stays 0 through the round trip, it is not "no choice" */
    native_assign_plug(&b, "pad:A:1", 0);
    native_assign_export(&b, &store);
    int found = 0;
    for (int i = 0; i < store.pad_count; ++i)
        if (!strcmp(store.pad[i].id, "pad:A:1")) {
            found = 1;
            CHECK(store.pad[i].player == 0);
        }
    CHECK(found);
    native_assign_import(&a, &store);
    native_assign_connect(&a, "pad:A:1");
    CHECK(own(&a, "pad:A:1") == 0 && a.dev[native_assign_find(&a, "pad:A:1")].stored == 0);
    /* an out of range stored value reads as no choice */
    store.pad[0].player = 9;
    native_assign_import(&b, &store);
    CHECK(b.dev[1].stored == NATIVE_ASSIGN_UNSET);
    /* a file with auto_assign true loads into the peer default */
    memset(&store, 0, sizeof store);
    store.auto_assign = 1;
    store.kbm_player = NATIVE_ASSIGN_UNSET;
    native_assign_import(&a, &store);
    native_assign_set_kbm_present(&a, 1);
    native_assign_connect(&a, "pad:A:1");
    native_assign_connect(&a, "pad:B:1");
    CHECK(a.auto_mode && own(&a, KBM) == 1 && own(&a, "pad:A:1") == 2 && own(&a, "pad:B:1") == 3);
    /* auto_assign true means nothing was ever chosen, so stale entries do not count */
    store.pad_count = 1;
    snprintf(store.pad[0].id, NATIVE_ASSIGN_ID_MAX, "pad:B:1");
    store.pad[0].player = 1;
    native_assign_import(&a, &store);
    native_assign_connect(&a, "pad:A:1");
    native_assign_connect(&a, "pad:B:1");
    CHECK(own(&a, "pad:A:1") == 1 && own(&a, "pad:B:1") == 2);
    /* auto assign forgets every choice */
    native_assign_set_kbm_present(&a, 1);
    native_assign_plug(&a, "pad:B:1", 0);
    CHECK(!a.auto_mode && native_assign_auto(&a) && a.auto_mode);
    CHECK(own(&a, "pad:A:1") == 1 && own(&a, "pad:B:1") == 2 && own(&a, KBM) == 3);
    native_assign_export(&a, &store);
    CHECK(store.auto_assign == 1 && store.pad_count == 0 && store.kbm_player == NATIVE_ASSIGN_UNSET);
    /* the table never exceeds 16 pads: the 17th forgets the oldest remembered one */
    native_assign_init(&a);
    for (int i = 0; i < NATIVE_ASSIGN_PADS; ++i) {
        char id[32];
        snprintf(id, sizeof id, "pad:%02d:1", i);
        native_assign_connect(&a, id);
        CHECK(native_assign_set(&a, id, 1)); /* a remembered choice (player 1 is never turned off) */
        native_assign_disconnect(&a, id);
    }
    CHECK(native_assign_connect(&a, "pad:new:1") > 0 && native_assign_find(&a, "pad:00:1") < 0 && native_assign_find(&a, "pad:01:1") > 0);
    CHECK(native_assign_connect(&a, "") < 0);
}

/* Select Players is player first. The contiguous rule over all 16 plugged in and unplugged
 * combinations of PLAYER 1 to PLAYER 4: PLAYER N can be chosen only while PLAYER N - 1 is plugged in, PLAYER 1 always,
 * and PLAYER 1's PLUGGED IN never turns. */
static void player_first_contiguous_rule(void)
{
    for (unsigned plugged = 0; plugged < 16; ++plugged) {
        for (int player = 1; player <= 4; ++player) {
            const int want = player == 1 || (plugged & (1u << (player - 2))) != 0;
            CHECK(native_assign_player_selectable(plugged, player) == want);
            CHECK(native_assign_player_toggleable(plugged, player) == (player != 1 && want));
        }
        CHECK(!native_assign_player_selectable(plugged, 0) && !native_assign_player_selectable(plugged, 5));
        CHECK(!native_assign_player_toggleable(plugged, 0) && !native_assign_player_toggleable(plugged, 5));
    }

    /* The table: every combination of P2..P4 reached from four connected pads keeps the rule, and the plugged mask always
     * holds player 1, with an input or with none. */
    NativeAssign empty;
    native_assign_init(&empty);
    CHECK(native_assign_plugged_players(&empty) == 0x1 && native_assign_player_device(&empty, 1) == -1);
    CHECK(!native_assign_player_plug(&empty, 1, 0)); /* Player 1 is never unplugged, even with no input */
    CHECK(native_assign_player_plug(&empty, 1, 1));  /* and is already plugged in */
    CHECK(!native_assign_player_plug(&empty, 2, 1)); /* no spare input */

    for (unsigned higher = 0; higher < 8; ++higher) {
        NativeAssign a;
        native_assign_init(&a);
        const char *ids[4] = {"pad:A:1", "pad:B:1", "pad:C:1", "pad:D:1"};
        for (int i = 0; i < 4; ++i) native_assign_connect(&a, ids[i]);
        CHECK(native_assign_plugged_players(&a) == 0xF);
        /* unplug from the top down until only the asked players 2..4 are plugged in, where the rule allows it */
        for (int player = 4; player >= 2; --player) {
            const int keep = (higher >> (player - 2)) & 1;
            const unsigned before = native_assign_plugged_players(&a);
            if (keep && native_assign_player_selectable(before, player)) continue;
            CHECK(native_assign_player_plug(&a, player, 0));
        }
        const unsigned plugged = native_assign_plugged_players(&a);
        CHECK(plugged & 1u);
        for (int player = 2; player <= 4; ++player) /* contiguous: no plugged in player above an unplugged one */
            if (plugged & (1u << (player - 1))) CHECK(plugged & (1u << (player - 2)));
        CHECK(!native_assign_player_plug(&a, 1, 0) && native_assign_player_device(&a, 1) >= 0);
        /* a player that cannot be chosen is refused both ways */
        for (int player = 2; player <= 4; ++player)
            if (!native_assign_player_selectable(plugged, player)) {
                NativeAssign before = a;
                CHECK(!native_assign_player_plug(&a, player, 1) && !native_assign_player_give(&a, player, ids[3]));
                CHECK(!memcmp(&before, &a, sizeof a));
            }
        rules_hold(&a);
    }

    /* Plug in and hand over: PLAYER 2 takes the oldest spare input, INPUT swaps or hands over, and the players stay
     * contiguous whatever is asked. */
    NativeAssign a;
    native_assign_init(&a);
    native_assign_connect(&a, "pad:A:1");
    native_assign_connect(&a, "pad:B:1");
    native_assign_connect(&a, "pad:C:1");
    CHECK(native_assign_player_plug(&a, 3, 0) && native_assign_player_plug(&a, 2, 0));
    CHECK(own(&a, "pad:A:1") == 1 && own(&a, "pad:B:1") == 0 && own(&a, "pad:C:1") == 0);
    CHECK(!native_assign_player_plug(&a, 3, 1)); /* PLAYER 3 waits for PLAYER 2 */
    CHECK(native_assign_player_plug(&a, 2, 1) && own(&a, "pad:B:1") == 2); /* the oldest spare */
    CHECK(native_assign_player_give(&a, 1, "pad:B:1") && own(&a, "pad:B:1") == 1 && own(&a, "pad:A:1") == 2); /* swap */
    CHECK(native_assign_player_give(&a, 2, "pad:C:1") && own(&a, "pad:C:1") == 2 && own(&a, "pad:A:1") == 0); /* hand over */
    CHECK(native_assign_player_give(&a, 3, "pad:A:1") && own(&a, "pad:A:1") == 3); /* PLAYER 3 plugged in by its INPUT */
    CHECK(!native_assign_player_give(&a, 1, "pad:ghost:1"));
    CHECK(native_assign_player_plug(&a, 2, 0)); /* higher players move down */
    CHECK(own(&a, "pad:C:1") == 0 && own(&a, "pad:A:1") == 2 && own(&a, "pad:B:1") == 1);
    rules_hold(&a);
    native_assign_lock(&a, 1);
    CHECK(!native_assign_player_plug(&a, 3, 1) && !native_assign_player_give(&a, 1, "pad:A:1"));
    native_assign_lock(&a, 0);
}

int main(void)
{
    init_starts_disconnected();
    ids_distinct();
    r1_default();
    r2_one_device_per_player();
    r3_no_gap();
    r4_choices();
    r5_swap();
    r6_turn_on();
    r7_turn_off();
    r8_cable();
    r8_match_roster();
    r8_kbm_returns_in_match();
    r9_five_devices();
    store_round_trip();
    player_first_contiguous_rule();
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}

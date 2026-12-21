/* SPDX-License-Identifier: GPL-3.0-or-later */
/* PAKInterface_PulseIdlePanelLabels writes one pulse alpha byte into the two label widgets of one panel window, reached
   through 4 byte guest words on the 64 bit build. Each panel's own phase word drives its own pulse, and the other panels
   and widgets stay as they were. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/ENTRYRECAT6C.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "FRONTEND/PAKMENU.H"
#include "FRONTEND/PAKINTERFACE_PULSEIDLEPANELLABELS.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

enum { PANELS = 4, GUEST_BASE = 0x1000, FIRST_ID = 706, SECOND_ID = 707 };
#define PANEL_BYTES 2920L

static struct {
    union {
        struct PakMenuController controller;
        char bytes[PANELS * PANEL_BYTES];
    } menu;
    struct ResourceSmpFlickerCreateFlickerWidget widget[PANELS][2];
} arena;

float g_pakPanelPulseUnsignedThreshold[2];
float g_pakPanelPulsePhaseScale[2];
__typeof__(g_pakProfileScreenState) g_pakProfileScreenState;

static int lookups;
static int lookup_id[8];
static void *lookup_window[8];

void *guest_pointer(unsigned int word) {
    if (word == 0) return 0;
    assert(word >= GUEST_BASE && word - GUEST_BASE < sizeof arena);
    return (char *)&arena + (word - GUEST_BASE);
}

static unsigned int word_of(const void *host) {
    return (unsigned int)((__UINTPTR_TYPE__)host - (__UINTPTR_TYPE__)&arena) + GUEST_BASE;
}

float Math_Cosf(float x) { return cosf(x); }

struct ResourceSmpFlickerCreateFlickerWidget *Node_FindWidgetByResourceId(void *window, s32 id) {
    const int panel = (int)(((char *)window - (char *)arena.widget) / (long)sizeof arena.widget[0]);
    assert(lookups < 8);
    lookup_id[lookups] = id;
    lookup_window[lookups++] = window;
    assert(panel >= 0 && panel < PANELS && (id == FIRST_ID || id == SECOND_ID));
    return &arena.widget[panel][id - FIRST_ID];
}

static void set_up(void) {
    int panel;
    memset(&arena, 0, sizeof arena);
    lookups = 0;
    g_pakProfileScreenState.gword = GUEST_BASE;
    g_pakPanelPulsePhaseScale[0] = 0.5f;
    g_pakPanelPulsePhaseScale[1] = 100.0f;
    g_pakPanelPulseUnsignedThreshold[0] = 120.0f;
    for (panel = 0; panel < PANELS; ++panel) {
        struct EntryPAKInterfacePulseIdlePanelLabels *entry =
            (struct EntryPAKInterfacePulseIdlePanelLabels *)(arena.menu.bytes + panel * PANEL_BYTES);
        entry->window.gword = word_of(arena.widget[panel]);
    }
}

static unsigned char expected_alpha(int panel, int phase) {
    const float pulse = cosf((float)panel + (float)phase * g_pakPanelPulsePhaseScale[0]) * g_pakPanelPulsePhaseScale[1] +
                        g_pakPanelPulseUnsignedThreshold[0];
    return pulse < 0.0f ? (unsigned char)(unsigned)(int)pulse : (unsigned char)(unsigned)pulse;
}

static void set_phase(int panel, int phase) {
    arena.menu.controller.selected[panel] = phase;
}

static void test_each_panel_pulses_its_own_widgets(void) {
    int panel;
    set_up();
    _Static_assert(sizeof(PakProfilePanelState) == PANEL_BYTES, "panel record size");
    for (panel = 0; panel < PANELS; ++panel) set_phase(panel, 3 * panel + 1);
    for (panel = 0; panel < PANELS; ++panel) {
        int other;
        const unsigned char want = expected_alpha(panel, 3 * panel + 1);
        PAKInterface_PulseIdlePanelLabels(panel);
        assert(arena.widget[panel][0].value == want && arena.widget[panel][1].value == want);
        for (other = 0; other < PANELS; ++other)
            if (other > panel) assert(arena.widget[other][0].value == 0 && arena.widget[other][1].value == 0);
    }
}

static void test_widget_ids_and_order(void) {
    set_up();
    set_phase(2, 5);
    PAKInterface_PulseIdlePanelLabels(2);
    assert(lookups == 2);
    assert(lookup_id[0] == FIRST_ID && lookup_id[1] == SECOND_ID);
    assert(lookup_window[0] == arena.widget[2] && lookup_window[1] == arena.widget[2]);
}

/* A pulse below zero wraps through the signed integer and the widget keeps its low byte. */
static void test_negative_pulse_wraps_to_a_byte(void) {
    set_up();
    g_pakPanelPulseUnsignedThreshold[0] = -300.0f;
    g_pakPanelPulsePhaseScale[1] = 10.0f;
    PAKInterface_PulseIdlePanelLabels(0);
    assert(arena.widget[0][0].value == expected_alpha(0, 0));
    assert(arena.widget[0][0].value == (unsigned char)(unsigned)(int)(cosf(0.0f) * 10.0f - 300.0f));
    assert(arena.widget[0][1].value == arena.widget[0][0].value);
}

/* A pulse past 255 keeps its low byte too. */
static void test_large_pulse_keeps_low_byte(void) {
    set_up();
    g_pakPanelPulseUnsignedThreshold[0] = 400.0f;
    set_phase(1, 0);
    PAKInterface_PulseIdlePanelLabels(1);
    assert(arena.widget[1][0].value == expected_alpha(1, 0));
}

int main(void) {
    test_each_panel_pulses_its_own_widgets();
    test_widget_ids_and_order();
    test_negative_pulse_wraps_to_a_byte();
    test_large_pulse_keeps_low_byte();
    puts("pak_pulse_labels: ok");
    return 0;
}

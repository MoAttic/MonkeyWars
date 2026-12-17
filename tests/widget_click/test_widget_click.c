/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A mouse click steps a widget. A slider clamps at its last item, as the cartridge's step does: one click past 100
   percent used to jump a volume or a brightness bar to 0, because the wrap sat inside the shared slider step that a
   held right arrow also calls. A numeric widget comes round to its first value on a click, so a pointer with one button
   reaches every value, and its cartridge step keeps the wrap flag the widget declares. The widgets are the real
   sources. Only the sound, the event mark and the numeric value setter are faked. */
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/RECORD.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "MENU/SCROLL.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern void SmpSlider_IncrementSliderItem(struct Scroll *scroll);
extern void N64Eng_IncrementNumericWidget(void *widget);
extern void N64Eng_ClickNumericWidget(void *widget);
extern s32 SmpSlider_DispatchSliderEvent(void *widget, s32 event, s32 a, s32 b, s32 c);
extern s32 N64Eng_DispatchNumericWidgetEvent(void *target, s32 event, s32 code, s32 value, s32 repeat);

#define GUEST_BASE 0x80100000u
enum { EVENT_CLICK = 1, SLIDER_ITEMS = 128 };

static struct {
    struct Scroll scroll;
    s16 ticks; /* the bar the scroll positions: its halfword at 0x18 */
    char bar_pad[0x40];
} arena;

void *n64c_guest_pointer(unsigned int word) {
    if (word < GUEST_BASE || word - GUEST_BASE >= sizeof arena) return 0;
    return (char *)&arena + (word - GUEST_BASE);
}

unsigned int n64c_guest_word(const void *host) {
    if (host == 0) return 0;
    if ((const char *)host >= (const char *)&arena && (const char *)host < (const char *)&arena + sizeof arena)
        return (unsigned int)((const char *)host - (const char *)&arena) + GUEST_BASE;
    return 0;
}

/* Empty handler tables: a click never reaches them, and any other event finds no handler. */
ResidentEventHandlerEntry g_sliderWidgetEventTable[1];
ResidentEventHandlerEntry g_numericWidgetEventTable[1];
void (*n64c_callback_resolve(unsigned int token))(void) {
    (void)token;
    return 0;
}

static int sounds, marks, numeric_sets;

s32 SoundElement_PlayFlatSound(s32 id) {
    (void)id;
    sounds++;
    return 0;
}
void MarkMenuEventHandled(void) { marks++; }
void N64Eng_SetNumericWidgetValue(void *widget, s32 value) {
    ((RecordN64EngCreateNumericWidget *)widget)->value = value; /* the real setter stores it and redraws the text */
    numeric_sets++;
}

static void slider_at(s32 item) {
    memset(&arena, 0, sizeof arena);
    arena.scroll.count = SLIDER_ITEMS;
    arena.scroll.length = 64;
    arena.scroll.item = item;
    GUEST_SET(arena.scroll.bar, (char *)&arena + offsetof(__typeof__(arena), ticks) - 0x18);
}

static void test_a_slider_step_clamps_at_its_last_item(void) {
    slider_at(SLIDER_ITEMS - 1);
    SmpSlider_IncrementSliderItem(&arena.scroll);
    assert(arena.scroll.item == SLIDER_ITEMS);
    SmpSlider_IncrementSliderItem(&arena.scroll); /* held right past 100 percent stays at 100 percent */
    assert(arena.scroll.item == SLIDER_ITEMS);
}

static void test_a_click_on_a_full_slider_does_not_wrap(void) {
    slider_at(SLIDER_ITEMS);
    marks = 0;
    assert(SmpSlider_DispatchSliderEvent(&arena.scroll, EVENT_CLICK, 0, 0, 0) == 0);
    assert(marks == 1 && arena.scroll.item == SLIDER_ITEMS);
    slider_at(3);
    SmpSlider_DispatchSliderEvent(&arena.scroll, EVENT_CLICK, 0, 0, 0);
    assert(arena.scroll.item == 4);
}

static RecordN64EngCreateNumericWidget numeric_at(s32 value, s32 wrap) {
    RecordN64EngCreateNumericWidget widget;
    memset(&widget, 0, sizeof widget);
    widget.minimumValue = 1;
    widget.maximumValue = 8;
    widget.value = value;
    widget.wrapEnabled = wrap;
    return widget;
}

static void test_a_numeric_step_keeps_the_wrap_it_declares(void) {
    RecordN64EngCreateNumericWidget fixed = numeric_at(8, 0), wrapping = numeric_at(8, 1);
    N64Eng_IncrementNumericWidget(&fixed);
    assert(fixed.value == 8);
    N64Eng_IncrementNumericWidget(&wrapping);
    assert(wrapping.value == 1);
}

static void test_a_click_on_a_numeric_comes_round_to_the_first_value(void) {
    RecordN64EngCreateNumericWidget fixed = numeric_at(8, 0), middle = numeric_at(4, 0);
    sounds = marks = numeric_sets = 0;
    assert(N64Eng_DispatchNumericWidgetEvent(&fixed, EVENT_CLICK, 0, 0, 0) == 0);
    assert(fixed.value == 1 && marks == 1 && sounds == 1 && numeric_sets == 1);
    N64Eng_ClickNumericWidget(&middle);
    assert(middle.value == 5);
}

int main(void) {
    test_a_slider_step_clamps_at_its_last_item();
    test_a_click_on_a_full_slider_does_not_wrap();
    test_a_numeric_step_keeps_the_wrap_it_declares();
    test_a_click_on_a_numeric_comes_round_to_the_first_value();
    puts("widget click: passed");
    return 0;
}

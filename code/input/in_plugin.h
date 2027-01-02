/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Input plugin contract mapping SDL events, Controller Pak storage, and rumble to MoTech.
 */
#ifndef IN_PLUGIN_H
#define IN_PLUGIN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "motech/input.h"
#include "motech/plugin.h"
#include "motech/pointer.h"

#ifdef __cplusplus
extern "C" {
#endif

#define IN_CODE_PAD(player, button) (0x10000u | (((uint32_t)(player) & 0xFFu) << 8u) | ((uint32_t)(button) & 0xFFu))

/**
 * Builds the MoTech Input plugin descriptor backed by SDL3 input polling. The binds are the ones the config holds: the
 * owner of the engine runs IN_KeymapFactory and config.cfg before.
 * @return Plugin descriptor ready for motech_engine_register_plugin.
 */
MoTechPluginInfo IN_Plugin(void);

/**
 * Returns the MoTech Input API table.
 * @return Pointer to the static MoTechInputApi table.
 */
const MoTechInputApi *IN_InputApi(void);

/**
 * Triggers Rumble Pak haptic feedback for the given player slot.
 * @param player Zero based player index.
 * @param strength Normalized rumble strength from 0.0 to 1.0.
 * @param milliseconds Rumble duration in milliseconds.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int IN_Rumble(int player, float strength, uint32_t milliseconds);

/**
 * Gives the menu actions one seat holds, from the snapshot the plugin takes as it polls. The pad of the seat holds an action
 * by the pad keys bound to it, a scripted pad by its d-pad, A and B, and the keyboard and mouse binds count for the first
 * seat.
 * @param seat Zero based seat, or IN_MENU_SEAT_SPARE for the pads no player holds.
 * @return Bit n is set while the seat holds the IN_MenuTarget n, 0 for a seat out of range.
 */
uint32_t IN_MenuHeld(int seat);

/**
 * Consumes the latched rising-edge menu action bits of one seat (indexed by IN_MenuTarget) recorded during input polling
 * before config bindings can swallow them. Survives zero-tick high-FPS render frames until drained by the game tick.
 * @param seat Zero based seat.
 * @return Bitmask of the IN_MenuTarget actions the seat pressed since its last consume, 0 for a seat out of range.
 */
uint32_t IN_ConsumeMenuEdges(int seat);

/**
 * Consumes a latched left mouse button press recorded during input polling.
 * @return True if a left click occurred since the last consume.
 */
bool IN_ConsumePointerPress(void);

/**
 * Tells whether the primary mouse button, or a confirm of any seat, went down since the last consume or clear. It takes
 * nothing, so an open menu still reads the same press.
 * @return True when one did.
 */
bool IN_ConfirmPressed(void);

/**
 * Consumes a latched press of Start on a pad no player holds, which pauses a match.
 * @return True if one occurred since the last consume.
 */
bool IN_ConsumeSpareStart(void);

/**
 * Consumes a latched mouse motion flag recorded during input polling.
 * @return True if pointer motion occurred since the last consume.
 */
bool IN_ConsumePointerMove(void);

/**
 * Consumes a latched press of any keyboard, mouse, or gamepad button recorded during input polling. A button bound to console
 * commands alone does not count.
 * @return True if any button press occurred since the last consume.
 */
bool IN_ConsumeAnyButtonPress(void);

/** Most pointer events one drain holds between two ticks. */
enum { IN_POINTER_QUEUE = 64 };

/**
 * Hands out the pointer events recorded during input polling, oldest first, and removes them from the queue.
 * A move, a primary press, a primary release, a wheel notch and a secondary press (a back event) each make one event.
 * The point is the pointer in window units when the event was polled. A wheel up notch is wheel 1 and a down notch is
 * wheel minus 1. Serials start at 1, only grow and are never reused, not even after IN_ClearMenuInputs, so a consumer
 * of motech_pointer_step sees every serial once. Consecutive moves fold into the newest one.
 * @param out Receives the events.
 * @param capacity Room in out, in events.
 * @return The number of events written. Events that do not fit stay queued for the next call.
 */
size_t IN_DrainPointerEvents(MoTechPointerEvent *out, size_t capacity);

union SDL_Event;

/**
 * Lets finger taps press rows through the menu pointer, or shuts that again. Only the support screen turns it on, so every
 * other menu stays without touch. Shutting it forgets a tap in progress.
 * @param on True while the support screen is the top menu.
 */
void IN_TapMenu(bool on);

/**
 * Takes one finger of a tap on the support screen. A finger that goes down queues a primary press at its point and the same
 * finger coming up queues the release there, so a row is pressed only when both lie on it. One finger taps at a time.
 * @param finger Finger id.
 * @param point Position in window units.
 * @param kind MOTECH_POINTER_PRESS when the finger goes down and MOTECH_POINTER_RELEASE when it comes up.
 * @return True when taps are on, whether or not this finger queued an event.
 */
bool IN_TapFinger(uint64_t finger, MoTechPointerPoint point, MoTechPointerEventKind kind);

/**
 * Takes one SDL event when it is a finger event and taps are on. A canceled finger comes up off the window, on no row.
 * @param event The event as SDL delivered it.
 * @return True for a finger event while taps are on, false for any other event.
 */
bool IN_TapEvent(const union SDL_Event *event);

/** What a key types into a text entry. */
typedef enum IN_TypedKey { IN_TYPED_CHAR, IN_TYPED_BACKSPACE, IN_TYPED_CONFIRM, IN_TYPED_CANCEL } IN_TypedKey;

/**
 * Takes a key a player pressed while a text entry may be up.
 * @param key What the key types.
 * @param ch The character of the pressed key in the player's keyboard layout for IN_TYPED_CHAR, else 0.
 * @return True when the entry took the key. A taken key reaches no bind.
 */
typedef bool (*IN_TypingFn)(IN_TypedKey key, int ch);

/**
 * Sets who takes typed keys. Each key press is offered before it reaches its binds, unless the console is open.
 * @param take The taker, or nullptr for none.
 */
void IN_TypingSet(IN_TypingFn take);

/**
 * Clears all latched menu edges, pointer flags, queued pointer events and any-button flags (e.g. when console opens or
 * menus close).
 */
void IN_ClearMenuInputs(void);

#ifdef __cplusplus
}
#endif

#endif

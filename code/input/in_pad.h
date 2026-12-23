/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The game and menu readers over the MoTech input map.
 *
 * Every pad read of the game goes through IN_Map. IN_PadRead composes the cartridge pad word, the stick and the
 * look input of one player from the actions and axes of the map. The menu readers give the shared menu actions.
 */
#ifndef IN_PAD_H
#define IN_PAD_H

#include <stdint.h>

#include "in_actions.h"
#include "in_look.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The cartridge pad word. */
enum {
    IN_PAD_A = 0x8000, IN_PAD_B = 0x4000, IN_PAD_Z = 0x2000, IN_PAD_START = 0x1000,
    IN_PAD_UP = 0x0800, IN_PAD_DOWN = 0x0400, IN_PAD_LEFT = 0x0200, IN_PAD_RIGHT = 0x0100,
    IN_PAD_L = 0x0020, IN_PAD_R = 0x0010,
    IN_PAD_CUP = 0x0008, IN_PAD_CDOWN = 0x0004, IN_PAD_CLEFT = 0x0002, IN_PAD_CRIGHT = 0x0001,
    IN_STICK_MAX = 80
};

/** One player's input for one game tick. */
typedef struct IN_PadFrame {
    uint16_t buttons; /* the cartridge pad word */
    int8_t stick_x;   /* -80 to 80, right is positive */
    int8_t stick_y;   /* -80 to 80, up is positive */
    bool connected;   /* a gamepad is plugged in for the player, or the player is the keyboard player */
} IN_PadFrame;

/** The weapon wheel input the simulation takes once per edge. */
enum { IN_WEAPON_PORTS = 4 };

/* The cartridge's controller records, in the layout the game's controller code reads. */
enum { IN_CONT_NO_CONTROLLER = 0x08, IN_CONT_CARD_ON = 0x01, IN_CONT_CARD_PULL = 0x02, IN_CONT_TYPE_STANDARD = 0x0005 };

/** One pad read result of the cartridge: the pad word, the stick and the error byte. */
typedef struct IN_ContPad {
    uint16_t button;
    int8_t stick_x;
    int8_t stick_y;
    uint8_t errno_;
} IN_ContPad;

/** One controller status of the cartridge: the type, the accessory state and the error byte. */
typedef struct IN_ContStatus {
    uint16_t type;
    uint8_t status;
    uint8_t errno_;
} IN_ContStatus;

/**
 * Reads the four players for one game tick in the cartridge's record layout.
 * @param pads Receives one record per player. A player without a controller gets IN_CONT_NO_CONTROLLER in errno_.
 */
void IN_PadReadAll(IN_ContPad pads[IN_PLAYERS]);

/**
 * Gives the controller status of the four players in the cartridge's record layout.
 * @param status Receives one record per player: the type, whether a card or a rumble motor answers, and the error byte.
 */
void IN_PadStatusAll(IN_ContStatus status[IN_PLAYERS]);

/**
 * Gives the presence bit pattern of the four players.
 * @return Bit n is set when player n has a controller.
 */
uint8_t IN_PadPresence(void);

/**
 * Reads the input of one player for one game tick.
 * @param player Zero based player.
 * @param frame Receives the pad word, the stick and the presence.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a bad player, MOTECH_ERR_CONTRACT before the plugin was built.
 */
int IN_PadRead(int player, IN_PadFrame *frame);

/**
 * Tests an action of a player.
 * @param player Zero based player.
 * @param target An IN_Target value below IN_ACT_BUTTON_COUNT.
 * @return True while the action is held.
 */
bool IN_ActionDown(int player, int target);

/**
 * Tests a menu action.
 * @param target An IN_MenuTarget value.
 * @return True while the action is held.
 */
bool IN_MenuDown(int target);

/**
 * Tests a press edge of a menu action.
 * @param target An IN_MenuTarget value.
 * @return True when the action went down in the last polled frame.
 */
bool IN_MenuPressed(int target);

/**
 * Reads the wheel of the mouse.
 * @return The notches of the last polled frame, up is positive.
 */
int IN_WheelNotches(void);

/** The pad bits each player holds at one moment. */
typedef struct IN_PadDown {
    uint16_t down[IN_PLAYERS];
} IN_PadDown;

/**
 * Samples the pad bits each player holds right now, before the raw buttons of an event are applied.
 * @param snapshot Receives the held bits of the four players.
 */
void IN_PadSnapshot(IN_PadDown *snapshot);

/**
 * Latches the pad bits that went down between a snapshot and now. The next IN_PadRead of the player delivers each once.
 * @param before The snapshot taken before the event was applied.
 */
void IN_PadLatch(const IN_PadDown *before);

/**
 * Drops every latched pad edge.
 */
void IN_PadClearPending(void);

/**
 * Tells the readers that a new frame of events began.
 */
void IN_PadBeginFrame(void);

/**
 * Tells the readers that the events of the frame were all fed. The mouse motion of the frame is kept for the ticks.
 */
void IN_PadEndFrame(void);

/**
 * Records a number key press for the weapon wheel of the keyboard player.
 * @param number 1 to 10, where 10 is the zero key.
 */
void IN_PadNumberKey(int number);

#ifdef __cplusplus
}
#endif

#endif

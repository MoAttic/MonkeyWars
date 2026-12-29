/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The input of the dedicated server: four empty controller ports, no card and no motor. The
 * players of a match are bots, or fighters whose input arrives over the network.
 */
#include <string.h>

#include "game/src/ENGINE/CONTPAD/weapon_select.h"
#include "input/in_look.h"
#include "input/in_pad.h"
#include "input/in_pfs.h"
#include "input/in_plugin.h"
#include "motech/input.h"
#include "motech/plugin.h"
#include "motech/status.h"

/**
 * Tells that no event waits.
 *
 * @param self Not read.
 * @param event Not written.
 * @return 0.
 */
static int api_poll(void *self, MoTechInputEvent *event) {
    return 0;
}

static const MoTechInputApi null_api = {.poll = api_poll};

/**
 * Describes the null input to the engine.
 *
 * @return The descriptor for motech_engine_register_plugin.
 */
MoTechPluginInfo IN_Plugin(void) {
    return (MoTechPluginInfo){.table = MOTECH_TABLE_HEADER(MoTechPluginInfo),
                              .kind = MOTECH_PLUGIN_INPUT,
                              .api_size = sizeof null_api,
                              .name = "monkeywars.input.null",
                              .api = &null_api};
}

/**
 * Reads four ports with no controller.
 *
 * @param pads Receives one record a port.
 */
void IN_PadReadAll(IN_ContPad pads[IN_PLAYERS]) {
    for (int player = 0; player < IN_PLAYERS; ++player)
        pads[player] = (IN_ContPad){.errno_ = IN_CONT_NO_CONTROLLER};
}

/**
 * Gives the state of four ports with no controller.
 *
 * @param status Receives one record a port.
 */
void IN_PadStatusAll(IN_ContStatus status[IN_PLAYERS]) {
    for (int player = 0; player < IN_PLAYERS; ++player)
        status[player] = (IN_ContStatus){.errno_ = IN_CONT_NO_CONTROLLER};
}

/**
 * Tells that no port has a controller.
 *
 * @return 0.
 */
uint8_t IN_PadPresence(void) {
    return 0;
}

/**
 * Reads the weapon wheel of a port, which nobody turns.
 *
 * @param port Not read.
 * @return A wheel at rest.
 */
WeaponWheelInput IN_TakeWeaponInput(int port) {
    return (WeaponWheelInput){0};
}

/**
 * Tells that a port has no motor.
 *
 * @param player Not read.
 * @param strength Not read.
 * @param milliseconds Not read.
 * @return MOTECH_ERR_NOT_FOUND.
 */
int IN_Rumble(int player, float strength, uint32_t milliseconds) {
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Reads the look and move levels of a player.
 *
 * @param player Not read.
 * @return Levels at rest.
 */
IN_ModernInput IN_ModernInputRead(int player) {
    return (IN_ModernInput){0};
}

/**
 * Takes a turn of a view.
 *
 * @param player Not read.
 * @param angles Not read.
 * @param stick Not read.
 */
void IN_LookStage(int player, NativeMouseLook angles, NativeMouseLook stick) {
}

/**
 * Gives the stick's part of the turn staged for a view.
 *
 * @param player Not read.
 * @return No turn.
 */
NativeMouseLook IN_LookStagedStick(int player) {
    return (NativeMouseLook){0};
}

/**
 * Takes how far a stick turned a view.
 *
 * @param player Not read.
 * @param step Not read.
 */
void IN_LookViewStepSet(int player, NativeMouseLook step) {
}

/**
 * Gives how far a stick turned a view.
 *
 * @param player Not read.
 * @return No turn.
 */
NativeMouseLook IN_LookViewStep(int player) {
    return (NativeMouseLook){0};
}

/**
 * Gives the turn staged for a view.
 *
 * @param player Not read.
 * @return No turn.
 */
NativeMouseLook IN_LookTakeStep(int player) {
    return (NativeMouseLook){0};
}

/**
 * Takes back a turn the game could not use.
 *
 * @param player Not read.
 * @param mouse Not read.
 */
void IN_LookDeferMouse(int player, NativeMouseLook mouse) {
}

/**
 * Takes the end of a built frame.
 */
void IN_LookFrameBuilt(void) {
}

/**
 * Takes the room a view has left to turn.
 *
 * @param player Not read.
 * @param room Not read.
 */
void IN_LookViewTurned(int player, IN_LookRoom room) {
}

/**
 * Gives the turn a built frame lacks, which is none.
 *
 * @param offset Receives no turn.
 * @return 0.
 */
int IN_LookLatePrimary(NativeMouseLook *offset) {
    if (offset)
        *offset = (NativeMouseLook){0};
    return 0;
}

/**
 * Gives the damping of the marker spring.
 *
 * @return 1, the undamped spring.
 */
float IN_TurnSpringScaleNow(void) {
    return 1.0f;
}

/**
 * Takes the control scheme of a player.
 *
 * @param player Not read.
 * @param scheme Not read.
 * @return 0, the normal scheme.
 */
int IN_LookScheme(int player, int scheme) {
    return 0;
}

/**
 * Looks for a card.
 *
 * @param player Not read.
 * @return PFS_ERR_NOPACK, the answer of an empty slot.
 */
int32_t IN_PfsInit(int player) {
    return PFS_ERR_NOPACK;
}

/**
 * Reads a note of a card.
 *
 * @param player Not read.
 * @param file_no Not read.
 * @param state Not written.
 * @return PFS_ERR_NOPACK, the answer of an empty slot.
 */
int32_t IN_PfsFileState(int player, int file_no, IN_PfsState *state) {
    return PFS_ERR_NOPACK;
}

/**
 * Counts the free bytes of a card.
 *
 * @param player Not read.
 * @param bytes_not_used Not written.
 * @return PFS_ERR_NOPACK, the answer of an empty slot.
 */
int32_t IN_PfsFreeBytes(int player, int32_t *bytes_not_used) {
    return PFS_ERR_NOPACK;
}

/**
 * Deletes a note of a card.
 *
 * @param player Not read.
 * @param company_code Not read.
 * @param game_code Not read.
 * @param game_name Not read.
 * @param ext_name Not read.
 * @return PFS_ERR_NOPACK, the answer of an empty slot.
 */
int32_t IN_PfsDeleteFile(int player, uint16_t company_code, uint32_t game_code,
                         const uint8_t *game_name, const uint8_t *ext_name) {
    return PFS_ERR_NOPACK;
}

/**
 * Makes a note on a card.
 *
 * @param player Not read.
 * @param company_code Not read.
 * @param game_code Not read.
 * @param game_name Not read.
 * @param ext_name Not read.
 * @param nbytes Not read.
 * @param file_no Not written.
 * @return PFS_ERR_NOPACK, the answer of an empty slot.
 */
int32_t IN_PfsAllocateFile(int player, uint16_t company_code, uint32_t game_code,
                           const uint8_t *game_name, const uint8_t *ext_name, int nbytes,
                           int32_t *file_no) {
    return PFS_ERR_NOPACK;
}

/**
 * Reads or writes a note of a card.
 *
 * @param player Not read.
 * @param file_no Not read.
 * @param write Not read.
 * @param offset Not read.
 * @param nbytes Not read.
 * @param buffer Not read.
 * @return PFS_ERR_NOPACK, the answer of an empty slot.
 */
/* NOLINTNEXTLINE(bugprone-easily-swappable-parameters): the seam takes the game's own signature. */
int32_t IN_PfsReadWriteFile(int player, int32_t file_no, uint8_t write, int offset, int nbytes,
                            uint8_t *buffer) {
    return PFS_ERR_NOPACK;
}

/**
 * Checks the id of a card.
 *
 * @param player Not read.
 * @return PFS_ERR_NOPACK, the answer of an empty slot.
 */
int32_t IN_PfsCheckId(int player) {
    return PFS_ERR_NOPACK;
}

/**
 * Looks for a motor.
 *
 * @param player Not read.
 * @return PFS_ERR_NOPACK, the answer of an empty slot.
 */
int32_t IN_PfsMotorProbe(int player) {
    return PFS_ERR_NOPACK;
}

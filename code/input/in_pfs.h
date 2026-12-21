/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak file system and the Rumble Pak probe over the card store of a player.
 *
 * Files are chains of 256 byte pages named by the index table. A note names a file by company code, game code, game
 * name and extension. The card is the user's save: nothing is invented, and a slot with no card answers the code
 * the hardware answers for an empty slot.
 */
#ifndef IN_PFS_H
#define IN_PFS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PFS_ERR_NOPACK 1
#define PFS_ERR_NEW_PACK 2
#define PFS_ERR_INCONSISTENT 3
#define PFS_ERR_CONTRFAIL 4
#define PFS_ERR_INVALID 5
#define PFS_ERR_BAD_DATA 6
#define PFS_ERR_DATA_FULL 7
#define PFS_ERR_DIR_FULL 8
#define PFS_ERR_EXIST 9
#define PFS_ERR_ID_FATAL 10
#define PFS_ERR_DEVICE 11

/** The state of one note. */
typedef struct IN_PfsState {
    uint32_t file_size;
    uint32_t game_code;
    uint16_t company_code;
    char ext_name[4];
    char game_name[16];
} IN_PfsState;

/**
 * Tests whether a card answers in the slot.
 * @param player Zero based player.
 * @return 0 when a card answers, PFS_ERR_NOPACK when not.
 */
int32_t IN_PfsStatus(int player);

/**
 * Checks and repairs the file system of the card and makes it usable for the other calls.
 * @param player Zero based player.
 * @return 0, or a PFS_ERR code.
 */
int32_t IN_PfsInit(int player);

/**
 * Reads the state of one note.
 * @param player Zero based player.
 * @param file_no Note number, 0 to 15.
 * @param state Receives the state.
 * @return 0, or a PFS_ERR code.
 */
int32_t IN_PfsFileState(int player, int file_no, IN_PfsState *state);

/**
 * Counts the free bytes of the card.
 * @param player Zero based player.
 * @param bytes_not_used Receives the free bytes.
 * @return 0, or a PFS_ERR code.
 */
int32_t IN_PfsFreeBytes(int player, int32_t *bytes_not_used);

/**
 * Finds a note by its name.
 * @param player Zero based player.
 * @param company_code Company code of the note.
 * @param game_code Game code of the note.
 * @param game_name 16 byte name, or nullptr for four zero bytes of name.
 * @param ext_name 4 byte extension, or nullptr for zeros.
 * @param file_no Receives the note number.
 * @return 0, or a PFS_ERR code.
 */
int32_t IN_PfsFindFile(int player, uint16_t company_code, uint32_t game_code, const uint8_t *game_name,
                       const uint8_t *ext_name, int32_t *file_no);

/**
 * Deletes a note and frees its pages.
 * @param player Zero based player.
 * @param company_code Company code of the note.
 * @param game_code Game code of the note.
 * @param game_name 16 byte name.
 * @param ext_name 4 byte extension.
 * @return 0, or a PFS_ERR code.
 */
int32_t IN_PfsDeleteFile(int player, uint16_t company_code, uint32_t game_code, const uint8_t *game_name,
                         const uint8_t *ext_name);

/**
 * Creates a note of a given size.
 * @param player Zero based player.
 * @param company_code Company code of the note.
 * @param game_code Game code of the note.
 * @param game_name 16 byte name.
 * @param ext_name 4 byte extension.
 * @param nbytes Size in bytes, a multiple of 32.
 * @param file_no Receives the note number.
 * @return 0, or a PFS_ERR code.
 */
int32_t IN_PfsAllocateFile(int player, uint16_t company_code, uint32_t game_code, const uint8_t *game_name,
                           const uint8_t *ext_name, int nbytes, int32_t *file_no);

/**
 * Reads or writes whole 32 byte blocks of a note.
 * @param player Zero based player.
 * @param file_no Note number.
 * @param write Zero reads, nonzero writes.
 * @param offset Byte offset in the note, a multiple of 32.
 * @param nbytes Number of bytes, a multiple of 32.
 * @param buffer Source or destination.
 * @return 0, or a PFS_ERR code.
 */
int32_t IN_PfsReadWriteFile(int player, int32_t file_no, uint8_t write, int offset, int nbytes, uint8_t *buffer);

/**
 * Checks the id area of the card.
 * @param player Zero based player.
 * @return 0, or a PFS_ERR code.
 */
int32_t IN_PfsCheckId(int player);

/**
 * Probes the accessory of a slot for a Rumble Pak.
 * @param player Zero based player.
 * @return 0 when the controller has a rumble motor, PFS_ERR_NOPACK for no controller, PFS_ERR_DEVICE for no motor.
 */
int32_t IN_PfsMotorProbe(int player);

/**
 * Starts or stops the rumble motor of a slot at full strength.
 * @param player Zero based player.
 * @param on Nonzero starts, zero stops.
 * @return 0, or a PFS_ERR code.
 */
int32_t IN_PfsMotor(int player, int on);

#ifdef __cplusplus
}
#endif

#endif

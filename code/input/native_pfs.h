/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Controller Pak file system and Rumble Pak surface. Written from the public libultra API documentation. The card
 * is the image the port configures (native_cpak.h); with none in the slot every operation reports what the hardware
 * reports then. */
#ifndef NATIVE_PFS_H
#define NATIVE_PFS_H
#include <stdint.h>
#include "../../shim/n64c_os.h"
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
#define PFS_INITIALIZED 1
/* The handle the game keeps per slot. 0x68 bytes on both 32-bit and 64-bit builds. */
typedef struct OSPfs {
    int32_t status;
#if __SIZEOF_POINTER__ > 4
    uint32_t queue;
#else
    OSMesgQueue *queue;
#endif
    int32_t channel;
    uint8_t id[32];
    uint8_t label[32];
    int32_t version;
    int32_t dir_size;
    int32_t inode_table;
    int32_t minode_table;
    int32_t dir_table;
    int32_t inode_start_page;
    uint8_t banks;
    uint8_t activebank;
} OSPfs;
typedef struct OSPfsState {
    uint32_t file_size;
    uint32_t game_code;
    uint16_t company_code;
    char ext_name[4];
    char game_name[16];
} OSPfsState;
int32_t osPfsInitPak(OSMesgQueue *mq, OSPfs *pfs, int channel);
/* Is anything in the slot: 0 when a Pak answers, PFS_ERR_NOPACK when not. */
int32_t __osPfsGetStatus(OSMesgQueue *mq, int channel);
int32_t osPfsFileState(OSPfs *pfs, int file_no, OSPfsState *state);
int32_t osPfsFreeBlocks(OSPfs *pfs, int32_t *bytes_not_used);
int32_t osPfsReadWriteFile(OSPfs *pfs, int32_t file_no, uint8_t flag, int offset, int nbytes, uint8_t *buffer);
int32_t osPfsDeleteFile(OSPfs *pfs, uint16_t company_code, uint32_t game_code, uint8_t *game_name, uint8_t *ext_name);
int32_t osPfsAllocateFile(OSPfs *pfs, uint16_t company_code, uint32_t game_code, uint8_t *game_name, uint8_t *ext_name, int nbytes,
                      int32_t *file_no);
int32_t osPfsFindFile(OSPfs *pfs, uint16_t company_code, uint32_t game_code, uint8_t *game_name, uint8_t *ext_name, int32_t *file_no);
/* Validate the id area of the Pak, repair it when it is damaged and load the file system layout into the handle. */
int32_t native_pfs_check_id(OSPfs *pfs);
#if __SIZEOF_POINTER__ > 4
void native_pfs_set_queue(OSPfs *pfs, OSMesgQueue *mq);
#endif
/* Rumble Pak. native_motor_start and native_motor_stop are the public macros over one access routine; they are functions here. */
int32_t native_motor_init(OSMesgQueue *mq, OSPfs *pfs, int channel);
int32_t native_motor_start(OSPfs *pfs);
int32_t native_motor_stop(OSPfs *pfs);
#ifdef __cplusplus
}
#endif
#endif

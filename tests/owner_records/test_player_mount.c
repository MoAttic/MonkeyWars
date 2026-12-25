/* SPDX-License-Identifier: GPL-3.0-or-later */
/* No player starts a match on a mount. The cartridge reads the mount and its kind and stores only a zero mount, so both keep
 * the zero the allocation of the player array gives them. The real allocation runs over memory that held other data. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "test_check.h"

#include <string.h>

enum { PLAYERS = 4, PLAYER_RESOURCE = 35 };

extern void Player_AllocPlayerList(PlayerList *list, int count);

const char s_playersText[8] = "Players";
static void *block;

void **Cache_AllocateResource(int group, int size, int kind, char *name)
{
    (void)group;
    Test_Check(kind == PLAYER_RESOURCE && name == (const char *)s_playersText, "the player array is one resource");
    block = malloc((size_t)size);
    Test_Check(block != nullptr, "test memory");
    memset(block, 0xA5, (size_t)size);
    return &block;
}

int main(void)
{
    /* One seat, the four of a split screen and the eight of a full match. */
    static const int counts[] = {1, PLAYERS, 8};

    for (size_t c = 0; c < sizeof counts / sizeof counts[0]; ++c) {
        PlayerList list = {0};

        Player_AllocPlayerList(&list, counts[c]);
        const SharedPlayer *players = list.players;
        Test_Check(players == block && list.count == counts[c], "the list holds the new array");
        for (int i = 0; i < counts[c]; ++i) {
            Test_Check(players[i].mount == nullptr, "a new player rides nothing");
            Test_Check(players[i].mountKind == 0, "and has no mount kind");
        }
        free(block);
    }
    puts("player_mount: ok");
    return 0;
}

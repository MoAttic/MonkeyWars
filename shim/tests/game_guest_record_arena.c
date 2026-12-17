/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../core/n64c_memory.h"
#undef NDEBUG
#include <assert.h>

extern void test_game_guest_records(unsigned char *ram);
extern int n64c_pi_open(const char *path);

int main(void) {
    N64cMemoryConfig config = {0x400000, 0x1000, 48681812};
    n64c_pi_open("/dev/zero");
    assert(n64c_memory_open(&config));
    test_game_guest_records(n64c_memory_ram(0, config.rdram_bytes));
    n64c_memory_close();
    return 0;
}

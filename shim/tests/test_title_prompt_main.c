/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Arena driver for n64c_test_title_prompt (kept separate from game TYPES.H to avoid n64c_os.h typedef overlap). */
#if __SIZEOF_POINTER__ > 4
#include "../core/n64c_memory.h"
#include <stdio.h>
extern int n64c_pi_open(const char *path);
#endif

extern int test_title_prompt_run(const char *root);

int main(int argc, char **argv)
{
    int rc;
#if __SIZEOF_POINTER__ > 4
    N64cMemoryConfig config = {0x400000, 0x1000, 48681812};
    n64c_pi_open("/dev/zero");
    if (!n64c_memory_open(&config)) {
        fprintf(stderr, "FAIL: guest memory arena opens for pin tokens\n");
        return 1;
    }
#endif
    rc = test_title_prompt_run((argc > 1 && argv[1][0] != '\0') ? argv[1] : 0);
#if __SIZEOF_POINTER__ > 4
    n64c_memory_close();
#endif
    return rc;
}

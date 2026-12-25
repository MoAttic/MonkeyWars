/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Link time wrappers (CMakeLists.txt). The asm labels give the linker the names it looks for. */
#include "packaging/native/inst_png.h"
#include "pwtc.h"

int pwtc_fill = -1;
size_t pwtc_png_extras;

void *pwtc_real_malloc(size_t size) __asm__("__real_malloc");
void *pwtc_wrap_malloc(size_t size) __asm__("__wrap_malloc");
void pwtc_real_png_free(InstPng *png) __asm__("__real_inst_png_free");
void pwtc_wrap_png_free(InstPng *png) __asm__("__wrap_inst_png_free");

void *pwtc_wrap_malloc(size_t size) {
    void *p = pwtc_real_malloc(size);
    if (p && pwtc_fill >= 0)
        memset(p, pwtc_fill, size);
    return p;
}

/* inst_png_free releases rows only, so the rwPd bytes of a decoded file would leak. */
void pwtc_wrap_png_free(InstPng *png) {
    if (png && png->extra) {
        free(png->extra);
        png->extra = NULL;
        ++pwtc_png_extras;
    }
    pwtc_real_png_free(png);
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The original-C boot uses the shared SDL file adapter without starting the engine shell. */
#include "sys/sys_public.h"
#include <stdio.h>
#include <stdlib.h>

void Sys_Log(const char *message) {
    fprintf(stderr, "%s\n", message);
}
void *Sys_Alloc(size_t size) {
    return calloc(1, size);
}
void Sys_Free(void *memory) {
    free(memory);
}

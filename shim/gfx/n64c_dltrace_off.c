/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The display list trace (n64c_dltrace.c) in a build with RAGE_DEBUG_SWITCHES off: no trace is ever open. */
#include "n64c_dltrace.h"

void n64c_dltrace_begin(FILE *out) { (void)out; }
int n64c_dltrace_active(void) { return 0; }
void n64c_dltrace_pause(int delta) { (void)delta; }
void n64c_dltrace_cmd(uint32_t w0, uint32_t w1, uint32_t timg, uint32_t half1, uint32_t half2)
{
    (void)w0; (void)w1; (void)timg; (void)half1; (void)half2;
}
void n64c_dltrace_viewport(const float scale[2], const float trans[2]) { (void)scale; (void)trans; }
void n64c_dltrace_tris(uint32_t w0, int count, const N64cTraceVtx *v, const float *mv)
{
    (void)w0; (void)count; (void)v; (void)mv;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The widget draws placement spans through PORT/RENDER_SPAN.H. This test has no native list reader, so none is wanted. */
_Bool UI_SpansWanted(void) { return 0; }
void R_QueueSpan(const void *at, unsigned int kind, unsigned int data) { (void)at; (void)kind; (void)data; }

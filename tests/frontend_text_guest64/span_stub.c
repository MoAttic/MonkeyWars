/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The widget draws placement spans through PORT/NATIVE_SPAN.H. This test has no native list reader, so none is wanted. */
_Bool n64c_native_spans_wanted(void) { return 0; }
void n64c_native_queue_span(const void *at, unsigned int kind, unsigned int data) { (void)at; (void)kind; (void)data; }

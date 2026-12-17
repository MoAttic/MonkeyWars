/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The shim's clock and retrace count, for fixtures that link trace.c without the shim. */
unsigned long long n64c_clock_peek_ns(void) { return 123; }
unsigned osViGetRetraceCount(void) { return 0; }

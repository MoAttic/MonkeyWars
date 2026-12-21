/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Shared internals of the n64compat adapters. Not for use outside platform/n64compat. */
#ifndef N64C_INTERNAL_H
#define N64C_INTERNAL_H
#include "../n64c_os.h"
/* n64c_sched.c */
void n64c_sched_reset(void);
void n64c_sched_run_idle(void);               /* host: step guest threads until all blocked */
int n64c_sched_alive(void);
uint32_t n64c_sched_waiting(void);
void n64c_event_post(u32 event);              /* non-blocking send to the queue set by osSetEventMesg */
void n64c_clock_advance_to(OSTime t);         /* fire timers due up to t, stepping threads after each */
OSTime n64c_clock_now(void);
void n64c_clock_arm_ai(OSTime t, void (*due)(void)); /* call due once the clock reaches t (one event per audio buffer, never replaced) */
void n64c_clock_arm_si(OSTime t, void (*due)(void)); /* same, one slot: the serial interface's DMA */
void n64c_clock_arm_vi(OSTime t, void (*due)(void)); /* same, one slot: the next VI retrace */
void n64c_clock_schedule(OSTime t, void (*due)(void *), void *arg); /* same, any free slot: an RSP task in flight */
OSTime n64c_clock_now_ns(void);                      /* the virtual clock in nanoseconds */
int n64c_clock_si_armed(void);                       /* a serial interface DMA is running (its completion not yet delivered) */
u32 n64c_int_disable(void);                          /* clear the global interrupt enable bit and return its prior state */
void n64c_int_restore(u32 mask);                     /* set the bit from a prior state, then deliver what came due while it was clear */
void n64c_sched_trace(void (*sink)(const char *line, void *user), void *user);
/* n64c_vi.c */
void n64c_vi_reset(void);
OSTime n64c_vi_next_retrace_time(void);
void n64c_vi_interrupt(void);                 /* deliver the pending VI manager notification */
void n64c_vi_retrace(void);                   /* count, deliver VI message, swap buffer; the clock fires it */
void *n64c_vi_current_fb(void);
/* n64c_pi.c */
int n64c_pi_open(const char *rom_path);
typedef int (*N64cPiReader)(void *context, u32 offset, void *out, u32 bytes);
typedef int (*N64cPiRange)(void *context, size_t index, u32 *offset, u32 *bytes);
void n64c_pi_set_reader(N64cPiReader reader, N64cPiRange range, void *context);
typedef void (*N64cPiOverlay)(u32 offset, void *out, u32 bytes);
void n64c_pi_set_overlay(N64cPiOverlay overlay);
void n64c_pi_set_cart_layout(u32 menu_bytes, u32 audio_table);
u32 n64c_pi_cart_menu_bytes(u32 compiled);
u32 n64c_pi_cart_audio_table(u32 compiled);
int native_pi_read(u32 address,void *destination,u32 bytes);
int n64c_pi_read_from(const char *path,u32 address,void *destination,u32 bytes); /* native_pi_read over another file; the cartridge stays open */
int n64c_pi_read_raw(u32 address,void *destination,u32 bytes); /* the cartridge bytes as stored, no layout conversion */
int n64c_pi_seed_window(void *destination,u32 bytes);
int n64c_pi_dma(u32 address,void *destination,u32 bytes); /* a guest DMA: native_pi_read + run-on layout check */
void n64c_pi_close(void);
/* native_cont.c */
void native_cont_reset(const N64cConfig *cfg);
void n64c_cont_close(void);
#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The FCSR to FPCR mapping (n64c_fpcr.c) against a fake FPCR, on any host. Two cores: one keeps every trap enable written
 * to it, the other reads them back as zero (trapping not implemented). The log is read back from a file stderr points to. */
#include "../core/n64c_fpcr.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stdout,"FAIL:%d:%s\n",__LINE__,#x); exit(1); } } while (0)

#define TRAPS (0x1Full<<8)
static u64 fpcr, kept;
static u64 fake_read(void) { return fpcr; }
static void fake_write(u64 value) { fpcr = value & (~TRAPS | kept); }
static const N64cFpcrPort fake = {fake_read, fake_write};
static const char log_path[] = "n64c_test_fpcr.log";

static u32 control(void)
{
    u32 value = 0xFFFFFFFFu;
    CHECK(n64c_fpcr_get_control(&value) == NULL);
    return value;
}
static u32 set(u32 value)
{
    u32 previous = 0xFFFFFFFFu;
    CHECK(n64c_fpcr_set_control(value, &previous) == NULL);
    return previous;
}
static size_t log_lines(char *text, size_t size)
{
    fflush(stderr);
    FILE *f = fopen(log_path, "r");
    CHECK(f != NULL);
    size_t bytes = fread(text, 1, size - 1, f);
    fclose(f);
    text[bytes] = 0;
    size_t lines = 0;
    for (size_t i = 0; i < bytes; i++) lines += text[i] == '\n';
    return lines;
}

/* A core that keeps the enables: they reach the register, host code runs with them cleared, nothing is logged. */
static void keeping_core(void)
{
    fpcr = 0;
    kept = TRAPS;
    CHECK(set(0) == 0);
    CHECK(set(0x01000800u) == 0);
    CHECK(fpcr == ((1ull << 24) | (1ull << 8))); /* FZ, IOE, round to nearest */
    CHECK(control() == 0x01000800u);
    CHECK(set(0x01000401u) == 0x01000800u); /* toward zero, divide by zero trap */
    CHECK(fpcr == ((1ull << 24) | (3ull << 22) | (1ull << 9)));
    CHECK(control() == 0x01000401u);
    CHECK(set(0x00000f82u) == 0x01000401u); /* plus infinity, every enable, no flush */
    CHECK(fpcr == ((1ull << 22) | TRAPS));
    CHECK(control() == 0x00000f82u);
    CHECK(set(0x3u) == 0x00000f82u); /* minus infinity */
    CHECK(fpcr == (2ull << 22));
    CHECK(set(0x01000c00u) == 0x3u);
    const u32 saved = n64c_fpcr_traps_mask();
    CHECK((fpcr & TRAPS) == 0);
    n64c_fpcr_traps_restore(saved);
    CHECK(control() == 0x01000c00u);
    fpcr |= 1ull << 25; /* default NaN: no FCSR meaning */
    u32 value;
    CHECK(n64c_fpcr_get_control(&value) != NULL);
    fpcr &= ~(1ull << 25);
    CHECK(n64c_fpcr_set_control(0x2000u, &value) != NULL); /* an FCSR bit with no mapping */
}

/* A core that reads the enables back as zero: the guest's word keeps them, each enable is named once, no stop. */
static void dropping_core(void)
{
    char text[1024];
    fpcr = 0;
    kept = 0;
    CHECK(set(0) == 0);
    CHECK(log_lines(text, sizeof text) == 0);
    CHECK(set(0x01000800u) == 0);
    CHECK(fpcr == (1ull << 24)); /* FZ held, IOE dropped */
    CHECK(control() == 0x01000800u);
    CHECK(log_lines(text, sizeof text) == 1);
    CHECK(strstr(text, "invalid") && strstr(text, "0x00000800"));
    CHECK(set(0x01000c01u) == 0x01000800u);
    CHECK(control() == 0x01000c01u);
    CHECK(log_lines(text, sizeof text) == 2); /* divide by zero is new, invalid was named already */
    CHECK(strstr(strchr(text, '\n') + 1, "divide-by-zero") && !strstr(strchr(text, '\n') + 1, "invalid"));
    CHECK(set(0x01000c00u) == 0x01000c01u);
    CHECK(log_lines(text, sizeof text) == 2);
    const u32 saved = n64c_fpcr_traps_mask();
    n64c_fpcr_traps_restore(saved);
    CHECK(control() == 0x01000c00u);
    CHECK(set(0x2u) == 0x01000c00u); /* the dropped enables go with the guest's next word */
    CHECK(control() == 0x2u);
}

int main(void)
{
#if !defined(__aarch64__)
    u32 value;
    n64c_fpcr_port_set(NULL);
    CHECK(n64c_fpcr_get_control(&value) != NULL); /* no FPCR on this host and no port: a named stop, never a guess */
#endif
    CHECK(freopen(log_path, "w", stderr) != NULL);
    n64c_fpcr_port_set(&fake);
    keeping_core();
    dropping_core();
    n64c_fpcr_port_set(NULL);
    remove(log_path);
    printf("fpcr checks=%u\n", checks);
    return 0;
}

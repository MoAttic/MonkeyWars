/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The HUD numbers (health, ammo, lives, score, the countdown) are drawn one sprite a digit by OnScreen_DrawSpriteNumber. The
 * pen of a number moves by the digit's advance, a fraction of a pixel at a split screen scale, so every digit must be handed
 * to the tile grid at its exact pen: a digit placed at the integer part of its pen sits up to a pixel off, and a number
 * looks unevenly spaced. A digit 1 takes 0.7 of an advance, the way the cartridge spaces it. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"

extern void OnScreen_DrawSpriteNumber(s32 value, f32 x, f32 y, f32 size, f32 scaleY, s32 scaled, s32 rightAlign, s32 minDigits, u32 rgba);

#if __SIZEOF_POINTER__ > 4
void *guest_pointer(u32 word)
{
    return (void *)(__UINTPTR_TYPE__)word;
}
#endif

char g_world[1];
s32 Scene_StartWorldEffect(void *world, s32 effect, s32 flags, s32 extra)
{
    (void)world; (void)effect; (void)flags; (void)extra;
    return 0x1000;
}
void Cache_UnlockResource(void *a, void *b) { (void)a; (void)b; }

typedef struct {
    int digit;
    float x, y, size;
} Drawn;
static Drawn drawn[16];
static int count, integer_calls;

void Text_DrawTileGridF(void *handle, s32 index, f32 x, f32 y, f32 sx, f32 sy, s32 scaled, u32 rgba, int language, int code)
{
    if (!handle || sy <= 0 || !scaled || rgba != 0xffffffffu || language != -1 || code != 0)
        return;
    if (count < 16) drawn[count] = (Drawn){index, x, y, sx};
    count++;
}
void Text_DrawTileGrid(void *handle, s32 index, s32 x, s16 y, f32 sx, f32 sy, s32 scaled)
{
    if (handle || index || x || y || sx || sy || scaled)
        integer_calls++;
}

static int failed;
static void check(int ok, const char *what, int value, float scale)
{
    if (!ok) {
        (void)fprintf(stderr, "FAIL: %s (value %d, scale %.4f)\n", what, value, (double)scale);
        failed = 1;
    }
}

static float advance(int digit, float size) { return (digit == 1 ? 0.7f : 1.0f) * (size * 13.0f); }

int main(void)
{
    static const int values[] = {0, 100, 11, 25, 999, 7, 1234};
    /* 1P scale, then split screen scales (two and four players) */
    static const float sizes[] = {1.0f, 0.6667f, 0.5f, 0.4167f};
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        for (size_t v = 0; v < sizeof values / sizeof values[0]; ++v) {
            const int value = values[v];
            int digits[4], n = 0;
            for (int rest = value; rest > 0 || n == 0; rest /= 10) digits[n++] = rest % 10; /* least significant first */
            const float size = sizes[s];
            const float x0 = 23.37f + (float)s * 0.211f, y0 = 17.61f;

            /* left to right: the most significant digit first, each at its exact pen */
            count = 0;
            integer_calls = 0;
            OnScreen_DrawSpriteNumber(value, x0, y0, size, size, 1, 0, 0, 0xffffffffu);
            check(count == n && integer_calls == 0, "every digit goes to the exact tile grid", value, size);
            float pen = x0;
            for (int i = 0; i < n && i < count; ++i) {
                const int digit = digits[n - 1 - i];
                check(drawn[i].digit == digit, "the digits come most significant first", value, size);
                check(fabsf(drawn[i].x - pen) < 1e-3f, "a digit sits at its exact pen", value, size);
                check(fabsf(drawn[i].y - y0) < 1e-3f, "a digit keeps its exact row", value, size);
                pen += advance(digit, size);
            }

            /* right aligned: the least significant digit first, each one advance left of the last */
            count = 0;
            OnScreen_DrawSpriteNumber(value, x0 + 60.0f, y0, size, size, 1, 1, 0, 0xffffffffu);
            check(count == n, "a right aligned number draws every digit", value, size);
            pen = x0 + 60.0f;
            for (int i = 0; i < n && i < count; ++i) {
                const int digit = digits[i];
                pen -= advance(digit, size);
                check(drawn[i].digit == digit, "right aligned digits come least significant first", value, size);
                check(fabsf(drawn[i].x - pen) < 1e-3f, "a right aligned digit sits at its exact pen", value, size);
            }
        }
    }
    count = 0;
    OnScreen_DrawSpriteNumber(-12, 100.25f, 8, 0.5f, 0.5f, 1, 1, 3, 0xffffffffu);
    check(count == 4 && drawn[3].digit == 10 && drawn[2].digit == 0 &&
          fabsf(drawn[3].x - (100.25f - 3.7f * 6.5f)) < 1e-4f, "sign precedes padded digits", -12, 0.5f);
    count = 0;
    OnScreen_DrawSpriteNumber(-11, 0, 8, 0.5f, 0.5f, 0, 0, 0, 0xffffffffu);
    check(count == 3 && drawn[0].digit == 10 && drawn[2].size == 1 &&
          fabsf(drawn[2].x - 22.1f) < 1e-4f, "unscaled pen matches tile", -11, 1);
    count = 0;
    OnScreen_DrawSpriteNumber(1, 0, 8, 1, 1, 1, 0, 5, 0xffffffffu);
    check(count == 0, "invalid padding refused", 1, 1);
    if (!failed) puts("sprite_number: ok");
    return failed;
}

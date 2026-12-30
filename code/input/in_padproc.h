/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Gamepad processing of the Control Options design, section 6: dead zones, response curves, vertical ratio, invert,
 * trigger threshold, stick layout and vibration strength. Pure C and header only, no SDL calls. The values are the
 * integer rows of the Gamepad tab. The input adapter fills one IN_PadTuning per pad from the settings store. */
#ifndef IN_PADPROC_H
#define IN_PADPROC_H
#include <math.h>

#include "in_ranges.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int look_sensitivity;     /* 1..32 */
    int look_vertical_ratio;  /* 25..200 percent */
    int invert_y;             /* 0..1 */
    int look_invert_x;        /* 0..1 */
    int look_curve;           /* 0 linear, 1 precise, 2 dynamic */
    int move_dead_zone;       /* 0..50 percent */
    int move_sensitivity;     /* 1..32 */
    int move_invert_x;        /* 0..1 */
    int move_invert_y;        /* 0..1 */
    int look_dead_zone;       /* 0..50 percent */
    int outer_dead_zone;      /* 0..20 percent */
    int dead_zone_shape;      /* 0 radial, 1 axial */
    int trigger_threshold;    /* 5..95 percent */
    int stick_layout;         /* 0 default, 1 southpaw */
    int vibration;            /* 0..1 */
    int vibration_strength;   /* 0..100 percent */
} IN_PadTuning;

enum { IN_PAD_CURVE_LINEAR, IN_PAD_CURVE_PRECISE, IN_PAD_CURVE_DYNAMIC };
enum { IN_PAD_SHAPE_RADIAL, IN_PAD_SHAPE_AXIAL };

typedef struct { float x, y; } IN_PadVec;

/* The factory settings of the dead zone rows and the trigger threshold row, in percent. */
enum { IN_PAD_FACTORY_DEAD_ZONE = 24, IN_PAD_FACTORY_TRIGGER_THRESHOLD = 50 };

/* The factory values of the design table. */
static inline IN_PadTuning IN_PadprocDefaults(void)
{
    return (IN_PadTuning){16, 100, 0, 0, IN_PAD_CURVE_LINEAR, IN_PAD_FACTORY_DEAD_ZONE, 16, 0, 0,
                           IN_PAD_FACTORY_DEAD_ZONE, 0, IN_PAD_SHAPE_RADIAL, IN_PAD_FACTORY_TRIGGER_THRESHOLD, 0, 1,
                           100};
}

/* Raw SDL axis units. Each row is linear in raw units through zero and its factory setting, which is the raw value the
 * shim used before the settings existed (IN_DEADZONE_FACTORY_RAW and IN_BUTTON_THRESHOLD_FACTORY_RAW, in_ranges.h), so
 * the defaults keep those values and every other setting lies on the same line. */
static inline int IN_PadprocDeadRaw(int percent)
{
    return percent * IN_DEADZONE_FACTORY_RAW / IN_PAD_FACTORY_DEAD_ZONE;
}
static inline int IN_PadprocTriggerRaw(int percent)
{
    return percent * IN_BUTTON_THRESHOLD_FACTORY_RAW / IN_PAD_FACTORY_TRIGGER_THRESHOLD;
}

/* The response curve on a magnitude m in 0..1. PRECISE is m^1.5. DYNAMIC is m^2 up to 0.6, then a straight line to 1. */
static inline float IN_PadprocCurve(float m, int curve)
{
    if (m <= 0.0f) return 0.0f;
    if (m >= 1.0f) return 1.0f;
    switch (curve) {
    case IN_PAD_CURVE_PRECISE: return m * sqrtf(m);
    case IN_PAD_CURVE_DYNAMIC: return m <= 0.6f ? m * m : 0.36f + (m - 0.6f) * 1.6f;
    default: return m;
    }
}

/* One normalized value after the dead zone dead (0..1) and the outer dead zone outer (0..1), as 0..1. The input is
 * clamped to 1 and anything above 1 - outer is full. */
static inline float IN_PadprocRescale(float m, float dead, float outer)
{
    const float top = 1.0f - outer;
    if (m <= dead) return 0.0f;
    if (m >= top || top <= dead) return 1.0f;
    return (m - dead) / (top - dead);
}

/* The dead zone as a fraction of full travel. It comes from the raw value, so the factory setting is
 * IN_DEADZONE_FACTORY_RAW of 32767. */
static inline float IN_PadprocDeadFraction(int percent) { return (float)(IN_PadprocDeadRaw(percent)) / 32767.0f; }

/* A stick through its dead zones and the curve. x and y are -1..1, dead and outer are fractions. Radial works on the
 * vector length so the direction is kept. Axial works on each axis alone. */
static inline IN_PadVec IN_PadprocStick(float x, float y, float dead, float outer, int shape, int curve)
{
    if (shape == IN_PAD_SHAPE_AXIAL) {
        const float ax = fabsf(x), ay = fabsf(y);
        const float vx = IN_PadprocCurve(IN_PadprocRescale(ax > 1.0f ? 1.0f : ax, dead, outer), curve);
        const float vy = IN_PadprocCurve(IN_PadprocRescale(ay > 1.0f ? 1.0f : ay, dead, outer), curve);
        const float signed_x = x < 0 ? -vx : vx;
        return (IN_PadVec){signed_x, y < 0 ? -vy : vy};
    }
    const float length = sqrtf(x * x + y * y);
    if (length <= 0.0f) return (IN_PadVec){0.0f, 0.0f};
    const float m = IN_PadprocCurve(IN_PadprocRescale(length > 1.0f ? 1.0f : length, dead, outer), curve);
    return (IN_PadVec){x / length * m, y / length * m};
}

/* The move stick: dead zones, shape, sensitivity gain (16 = 1.0x, clamped to unit circle), and axis invert. */
static inline IN_PadVec IN_PadprocMove(const IN_PadTuning *t, float x, float y)
{
    IN_PadVec v = IN_PadprocStick(x, y, IN_PadprocDeadFraction(t->move_dead_zone), (float)t->outer_dead_zone / 100.0f,
                                      t->dead_zone_shape, IN_PAD_CURVE_LINEAR);
    if (t->move_sensitivity > 0 && t->move_sensitivity != 16) {
        const float gain = (float)t->move_sensitivity / 16.0f;
        v.x *= gain;
        v.y *= gain;
        const float length = sqrtf(v.x * v.x + v.y * v.y);
        if (length > 1.0f) {
            v.x /= length;
            v.y /= length;
        }
    }
    if (t->move_invert_x) v.x = -v.x;
    if (t->move_invert_y) v.y = -v.y;
    return v;
}

/* The look stick in two steps so the caller can clamp between them. Shape: dead zones, shape and curve. Scale: the
 * vertical ratio and invert on y, up is positive. Look is both. The sensitivity is a gain the caller applies, see
 * IN_PadprocLookGain. */
static inline IN_PadVec IN_PadprocLookShape(const IN_PadTuning *t, float x, float y)
{
    return IN_PadprocStick(x, y, IN_PadprocDeadFraction(t->look_dead_zone), (float)t->outer_dead_zone / 100.0f,
                              t->dead_zone_shape, t->look_curve);
}
static inline IN_PadVec IN_PadprocLookScale(const IN_PadTuning *t, IN_PadVec v)
{
    v.y *= (float)t->look_vertical_ratio / 100.0f;
    if (t->look_invert_x) v.x = -v.x;
    if (t->invert_y) v.y = -v.y;
    return v;
}
static inline IN_PadVec IN_PadprocLook(const IN_PadTuning *t, float x, float y)
{
    return IN_PadprocLookScale(t, IN_PadprocLookShape(t, x, y));
}
static inline float IN_PadprocLookGain(const IN_PadTuning *t) { return (float)t->look_sensitivity; }

/* 0 when vibration is off, else the motor strength 0..1. */
static inline float IN_PadprocRumble(const IN_PadTuning *t)
{
    return t->vibration ? (float)t->vibration_strength / 100.0f : 0.0f;
}

#ifdef __cplusplus
}
#endif
#endif

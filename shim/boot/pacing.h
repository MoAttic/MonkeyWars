/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The frame loop's one pacing model: the VI retrace period and the presentation slots inside it, as pure arithmetic.
 * The guest counts retraces; the wall clock paces them at the NTSC rate 60000/1001 Hz (OS_VI_NTSC_HZ_NUM/DEN), divided
 * by the run's speed. Every wall-clock period in the frame loop comes from here, never from a measured span. The
 * display's refresh enters only as the window's whole-Hz query. */
#ifndef NATIVE_BOOT_PACING_H
#define NATIVE_BOOT_PACING_H
#include "n64c_os.h"
#include <stdint.h>

/* How long the loop sleeps between window event polls while the window is paused or closing and no guest or sim time
 * runs. It is a host responsiveness period. It is not a VI, a tick or a speed multiple, so a change to the guest rate,
 * the tick rate or the run speed never moves it. */
enum { N64C_IDLE_POLL_NS = 16000000 };
static inline uint64_t n64c_idle_poll_due_ns(uint64_t now_ns)
{
    return now_ns+(uint64_t)N64C_IDLE_POLL_NS;
}

/* The guest virtual clock delivers retraces at exactly 60 Hz of guest time (core/n64c_vi.c), while the wall clock
 * paces them at OS_VI_NTSC_HZ_NUM/DEN (60000/1001 Hz). */
enum { N64C_GUEST_VI_HZ = OS_VI_GUEST_HZ };

/* Guest seconds elapsed per wall second at speed 1: 60000 / (60 * 1001) = 1000 / 1001. Audio resamples by this
 * nominal ratio (plus slow device-crystal trim) so the guest clock drives audio without periodic skips or silences. */
static inline double n64c_audio_nominal_ratio(void)
{
    return (double)OS_VI_NTSC_HZ_NUM / ((double)N64C_GUEST_VI_HZ * (double)OS_VI_NTSC_HZ_DEN);
}

/* Wall nanoseconds from the start of the pacing to retrace n at the given speed (speed >= 1), rounded down:
 * n * 1e9 * DEN / (NUM * speed). */
static inline uint64_t n64c_vi_elapsed_ns(uint64_t n,uint32_t speed)
{
    /* n * 1e9 * DEN passes 64 bits after 1.8e7 VIs (about 83 hours of play), so it is divided exactly without 64-bit
     * overflow: whole quotient first, then the remainder's share by binary long division (32-bit targets have no
     * 128-bit integer). */
    const uint64_t a=1000000000ull*OS_VI_NTSC_HZ_DEN;
    const uint64_t d=(uint64_t)OS_VI_NTSC_HZ_NUM*speed;
    uint64_t q=n/d;
    uint64_t rem=n%d;
    uint64_t part=0;
    uint64_t acc=0;
    int bit;
    for(bit=63;bit>=0;bit--)
    {
        part<<=1;
        acc<<=1;
        if((a>>bit)&1u)
            acc+=rem;
        while(acc>=d)
        {
            acc-=d;
            part++;
        }
    }
    return q*a+part;
}

/* The VI rate as a whole number of pictures a second at the given speed (speed >= 1): 60 at speed 1, 59.94 rounded. */
static inline uint32_t n64c_vi_nominal_hz(uint32_t speed)
{
    return (uint32_t)(((uint64_t)OS_VI_NTSC_HZ_NUM*speed+OS_VI_NTSC_HZ_DEN/2)/OS_VI_NTSC_HZ_DEN);
}

/* The rate an unlocked run takes when nothing sets one. Two pictures to every VI is the fewest that adds a picture
 * between two VIs, and a whole multiple of the VI rate keeps the pictures on the VI's phase (follows_vi below). The
 * display's own rate wins when it is higher. */
enum { NATIVE_UNLOCK_PICTURES_PER_VI_MIN=2 };
static inline uint32_t n64c_unlock_default_hz(uint32_t refresh_hz)
{
    const uint32_t least=NATIVE_UNLOCK_PICTURES_PER_VI_MIN*n64c_vi_nominal_hz(1);
    return refresh_hz>least ? refresh_hz : least;
}

/* How many VIs the interpolation of one game frame is spread over: the VIs since the game frame before it, at least 1.
 * A gap of more than N64C_UNLOCK_PERIOD_MAX VIs (under ten game frames a second) is taken as a hitch and not as the game's
 * rate: spreading the next frame over it would crawl. The bound is the port's policy, it is not read from the game. */
enum { N64C_UNLOCK_PERIOD_MAX=6 };
static inline uint32_t n64c_unlock_period(uint32_t vis)
{
    return vis<1 ? 1 : vis>N64C_UNLOCK_PERIOD_MAX ? N64C_UNLOCK_PERIOD_MAX : vis;
}

/* The running cost of drawing one picture: an exponential average with the weight 1/NATIVE_COST_FRAMES, so it follows
 * about the last four draws. The first draw seeds it (average 0). */
enum { NATIVE_COST_FRAMES=4 };
static inline long long n64c_cost_average(long long average,long long took)
{
    return average ? (average*(NATIVE_COST_FRAMES-1)+took)/NATIVE_COST_FRAMES : took;
}

/* Where the unlocked presentation puts its pictures inside one VI: vi_ns is the VI's wall length; the pictures are
 * period_ns apart. At a rate that is a whole multiple of the VI rate (nominal: the rounded VI rate, 60 at speed 1) the
 * pictures divide the VI evenly and keep its phase (follows_vi); any other rate spaces them 1e9/hz apart. */
typedef struct {
    long long vi_ns,period_ns;      /* period_ns is the true period rounded down: the true period is period_num / period_den ns */
    uint64_t period_num,period_den; /* exact period: no rounding drifts the slots, see n64c_slot_next */
    int follows_vi;
} N64cSlotPlan;

/* Returns 0 without a plan when there is no rate (hz 0 is unlimited) or no wall pacing (speed 0). */
static inline int n64c_slot_plan(uint32_t hz,uint32_t speed,N64cSlotPlan *plan)
{
    if (!hz || !speed) return 0;
    const uint64_t nominal=n64c_vi_nominal_hz(speed);
    const uint64_t multiple=hz/nominal;
    plan->vi_ns=(long long)n64c_vi_elapsed_ns(1,speed);
    plan->follows_vi=multiple>0 && hz%nominal==0;
    plan->period_ns=plan->follows_vi ? plan->vi_ns/(long long)multiple : 1000000000ll/hz;
    if (plan->follows_vi) {
        plan->period_num=1000000000ull*OS_VI_NTSC_HZ_DEN;
        plan->period_den=(uint64_t)OS_VI_NTSC_HZ_NUM*speed*multiple;
    } else {
        plan->period_num=1000000000ull;
        plan->period_den=hz;
    }
    return 1;
}

/* The slot after slot_ns: one exact period on, with the fraction of a nanosecond the integer clock cannot hold carried in
 * frac (start it at 0 with the first slot). A period of 1e9/hz truncated to whole nanoseconds runs the slots up to a
 * nanosecond a picture fast, which drifts the slots off the wall clock the tick runs on. This keeps n slots exactly
 * n periods from the first, at every rate. */
static inline long long n64c_slot_next(const N64cSlotPlan *plan,long long slot_ns,uint64_t *frac)
{
    const uint64_t whole=plan->period_num/plan->period_den;
    uint64_t f=*frac+plan->period_num%plan->period_den;
    uint64_t carry=0;
    if (f>=plan->period_den) {
        carry=f/plan->period_den;
        f%=plan->period_den;
    }
    *frac=f;
    return slot_ns+(long long)(whole+carry);
}

/* The wall length of one picture at a whole-Hz rate (a display refresh as the window reads it, or a cap): 1e9/hz.
 * Returns 0 for hz 0 (no rate). */
static inline long long n64c_rate_period_ns(uint32_t hz)
{
    return hz ? 1000000000ll/(long long)hz : 0;
}

/* A rate known in whole Hz stands for any true rate below hz+1: the window's refresh query rounds or truncates (a
 * 59.94 Hz or 60.000 Hz display reads 60, some drivers read 59), and a cap of 60 is met by a 59.94 Hz display. This is
 * the shortest period such a rate stands for: pictures closer together than this outrun the rate. */
static inline long long n64c_rate_period_min_ns(uint32_t hz)
{
    return 1000000000ll/((long long)hz+1);
}

/* One swap that returns inside the shortest period of the cap proves nothing: a queued swap after a stall, or the first
 * ones after the app returns to the front, return at once while the display still paces the rest. The swaps outrun the
 * cap only when this many pairs in a row did (a queue of two or three swaps clears in fewer), and any swap that waited
 * starts the count again. */
enum { N64C_SWAP_OUTRUN_STREAK = 4 };
static inline uint32_t n64c_swap_outrun_streak(uint32_t streak,long long prior_ns,long long after_ns,uint32_t cap_hz)
{
    const int quick=cap_hz && prior_ns>0 && after_ns-prior_ns<n64c_rate_period_min_ns(cap_hz);
    return quick ? streak+1 : 0;
}

/* The display's refresh as the vsync presentation estimates it: the window's whole-Hz refresh query, or one VI at the
 * run's speed (speed >= 1) when the window reads none. It is never measured from the swaps. */
static inline long long n64c_display_period_ns(uint32_t refresh_hz,uint32_t speed)
{
    return refresh_hz ? n64c_rate_period_ns(refresh_hz) : (long long)n64c_vi_elapsed_ns(1,speed);
}

/* A vsync presentation whose swap returns sooner than the cap allows (the driver overrode vsync off, or a queued swap
 * does not wait for the display) is paced on the slots of this rate: the cap held to the display's refresh, the lower
 * of the two, as vsync asks for no more pictures than the display shows. 0 for either is no bound from it. */
static inline uint32_t n64c_vsync_unheld_hz(uint32_t cap_hz,uint32_t refresh_hz)
{
    if (!cap_hz) return refresh_hz;
    if (!refresh_hz) return cap_hz;
    return cap_hz<refresh_hz ? cap_hz : refresh_hz;
}

/* Variable refresh. A VRR display refreshes when a picture arrives, anywhere between its lowest rate and its maximum
 * refresh, so pictures are paced on their own slots and not on refresh steps, and they stay a little under the maximum:
 * a picture that lands at the maximum can wait for the next refresh and leave the VRR window. The margin is the port's
 * policy, in whole Hz, and applies from a refresh of N64C_VRR_MARGIN_MIN_REFRESH_HZ. A lower refresh is not stepped
 * down (3 Hz from 30 would be a tenth of it). Nothing here bounds the refresh itself. */
enum { N64C_VRR_MARGIN_HZ=3, N64C_VRR_MARGIN_MIN_REFRESH_HZ=60 };

/* The highest rate pictures take under VRR for a display of refresh_hz (the window's whole-Hz query, 0 when unknown):
 * the refresh less the margin, or the refresh itself below N64C_VRR_MARGIN_MIN_REFRESH_HZ. 0 is no bound known. */
static inline uint32_t n64c_vrr_ceiling_hz(uint32_t refresh_hz)
{
    return refresh_hz>=N64C_VRR_MARGIN_MIN_REFRESH_HZ ? refresh_hz-N64C_VRR_MARGIN_HZ : refresh_hz;
}

/* The rate VRR pictures are paced at: the cap (0: no cap) held to the ceiling. 0 when neither bounds it. */
static inline uint32_t n64c_vrr_pace_hz(uint32_t cap_hz,uint32_t refresh_hz)
{
    const uint32_t ceiling=n64c_vrr_ceiling_hz(refresh_hz);
    if (!cap_hz) return ceiling;
    if (!ceiling) return cap_hz;
    return cap_hz<ceiling ? cap_hz : ceiling;
}

/* Half a refresh: how far before its slot's end a vsync swap is held so it lands on the refresh nearest the slot. A VRR
 * swap lands when it is issued, so it is held for nothing. */
static inline long long n64c_vsync_snap_ns(int vrr,long long display_ns)
{
    return vrr ? 0 : display_ns/2;
}

/* Whether two completed swaps, prior_ns and after_ns apart on the monotonic clock (prior_ns 0: no earlier swap), show
 * the swap does not wait for the display: closer than the shortest period the whole-Hz cap stands for. Under VRR a
 * swap returns when the picture is taken, at any spacing the pacing chose, so it never shows this. */
static inline int n64c_vsync_swap_unheld(int vrr,uint32_t cap_hz,long long prior_ns,long long after_ns)
{
    if (vrr || !cap_hz || prior_ns<=0) return 0;
    return after_ns-prior_ns<n64c_rate_period_min_ns(cap_hz);
}

/* The wall time a picture drawn now and shown on the slot at slot_ns reaches the display under VRR: the slot, or now
 * when the draw ran past it. The display then refreshes at that time, so this is the picture's actual time. */
static inline long long n64c_vrr_present_ns(long long now_ns,long long slot_ns)
{
    return now_ns>=slot_ns ? now_ns : slot_ns;
}

/* Guest VIs (at the run's speed >= 1) from the simulation's last tick to a wall time ahead_ns later. */
static inline double n64c_lead_vis(uint64_t ahead_ns,uint32_t speed)
{
    return (double)ahead_ns*(double)OS_VI_NTSC_HZ_NUM*(double)speed/(double)(1000000000ull*(uint64_t)OS_VI_NTSC_HZ_DEN);
}

/* The last picture of a game frame shows alpha 1 (the game's own picture, which Fast3D reuses without a replay) when
 * its estimated alpha falls short of 1 by no more than the estimate can be off. The estimate counts lead_hz pictures,
 * whole Hz, toward the frame's end, and a whole-Hz rate stands for any true rate below lead_hz+1 (n64c_rate_period_min_ns):
 * over any span it can be off by 1/(lead_hz+1) of that span. A 60.000 Hz display shows a 59.94 Hz VI 0.1% early,
 * inside the 1/61 a 60 Hz read allows, so a 30 Hz game frame still ends on its own picture. No rate (0) is no snap. */
static inline float n64c_interp_alpha_snap(float alpha,uint32_t lead_hz)
{
    if (alpha>=1.0f) return 1.0f;
    if (!lead_hz) return alpha;
    return (1.0-(double)alpha)*((double)lead_hz+1.0)<=1.0 ? 1.0f : alpha;
}

/* The loop's tick clock is boot/loop_clock.h. These are its bounds: a stall past 250 ms is clamped (a spiral-of-death
 * guard) and one pass runs at most this many ticks. The units of its accumulator are 1 / (1e9 * OS_VI_NTSC_HZ_DEN). */
enum {
    N64C_SIM_MAX_ELAPSED_NS=250000000ull,
    NATIVE_SIM_MAX_STEPS_DEFAULT=8
};

static inline uint64_t n64c_sim_clock_unit(void)
{
    return 1000000000ull*(uint64_t)OS_VI_NTSC_HZ_DEN;
}

/* Interpolation alpha in [0, 1] for a game frame committed at commit_tick spanning period VIs (1..N64C_UNLOCK_PERIOD_MAX),
 * evaluated at continuous simulation time (sim_ticks + sim_alpha + lead_vis). */
static inline float n64c_sim_interp_alpha(uint64_t sim_ticks,double sim_alpha,uint64_t commit_tick,
                                          uint32_t period,double lead_vis)
{
    if (!period) period=1;
    const double whole=sim_ticks>=commit_tick ? (double)(sim_ticks-commit_tick) : 0.0;
    const double progress=(whole+sim_alpha+lead_vis)/(double)period;
    if (progress<=0.0) return 0.0f;
    if (progress>=1.0) return 1.0f;
    return (float)progress;
}

/* Whether a paced unlocked simulation burst should yield to present immediately rather than stacking another
 * unpresented live GPU frame: only after a non-deferred live GPU task ran, more steps remain in this burst,
 * and wall time spent in the burst has already reached one VI period. Fast or deferred ticks never yield. */
static inline int n64c_sim_clock_burst_should_yield(int ran_live_gpu,uint32_t step_index,uint32_t total_steps,
                                                    uint64_t burst_elapsed_ns,uint32_t pace)
{
    if (!ran_live_gpu || !pace || step_index+1>=total_steps) return 0;
    return burst_elapsed_ns>=n64c_vi_elapsed_ns(1,pace) ? 1 : 0;
}
#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The FPS lock and VRR sweep, the pacing counterpart of the aspect ratio and field of view sweeps. Every lock value from 15 to
 * 10000 and unlocked, with VRR off and on, on displays from unknown to 1000 Hz, is run through the pure pacing model
 * (boot/pacing.h) and the loop's tick clock (boot/loop_clock.h):
 *  - the slot interval is positive, constant and as long as its rate says, with no gap to stall a picture;
 *  - a second of slots holds the rate's pictures, whatever the rate;
 *  - the interpolation alpha of a game frame never goes down, stays in [0, 1] and reaches 1 by the frame's end;
 *  - the continuous simulation time (ticks plus alpha) never goes back, and the tick count over the same wall time is the
 *    same at every picture rate and every VRR setting, so the fixed tick simulation is a function of time alone;
 *  - the wall time arithmetic does not overflow (checked against 128 bit arithmetic out to ten billion VIs). */
#include "../boot/loop_clock.h"
#include "../core/n64c_frame_timing.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL:%d:%s (lock %u vrr %d refresh %u)\n",__LINE__,#x,lock,vrr,refresh); exit(1); } } while (0)

enum { NSEC=1000000000, SPEED=1 };
static const uint32_t locks[]={15,30,48,60,90,120,144,240,360,1000,10000,0}; /* 0 is unlocked */
static const uint32_t refreshes[]={0,60,144,240,1000};
#define COUNT(a) (sizeof(a)/sizeof(*(a)))

/* The rate the presentation paces its pictures at for a lock, VRR setting and display: the cap held to the VRR ceiling
 * under VRR, the cap itself without it, and an unlocked run's own default when nothing bounds it. */
static uint32_t pace_hz(uint32_t lock,int vrr,uint32_t refresh)
{
    uint32_t hz=vrr ? n64c_vrr_pace_hz(lock,refresh) : lock;
    if (!hz) hz=n64c_unlock_default_hz(refresh);
    return hz;
}

static void sweep_slots(uint32_t lock,int vrr,uint32_t refresh)
{
    const uint32_t hz=pace_hz(lock,vrr,refresh);
    N64cSlotPlan plan;
    CHECK(hz>0);
    CHECK(n64c_slot_plan(hz,SPEED,&plan));
    CHECK(plan.vi_ns>0 && plan.period_ns>0);
    CHECK(plan.period_ns<=plan.vi_ns || hz<n64c_vi_nominal_hz(SPEED));
    /* The interval is the rate's own: a whole multiple of the VI rate keeps the VI's phase, any other rate is 1e9/hz. */
    if (plan.follows_vi) {
        CHECK(plan.period_ns*(long long)(hz/n64c_vi_nominal_hz(SPEED))<=plan.vi_ns);
        CHECK(plan.period_ns*(long long)(hz/n64c_vi_nominal_hz(SPEED))+hz/n64c_vi_nominal_hz(SPEED)>plan.vi_ns);
    } else {
        CHECK(plan.period_ns==NSEC/(long long)hz);
    }
    /* A second of slots: constant spacing, no gap, and a count the rate accounts for (the NTSC VI is 1000/1001 of 60). */
    long long at=0,gap_max=0,count=0,prior=-1;
    for (; at<NSEC; at+=plan.period_ns,count++) {
        if (prior>=0 && at-prior>gap_max) gap_max=at-prior;
        prior=at;
    }
    CHECK(gap_max<=plan.period_ns);
    CHECK(count>=(long long)hz*1000/1001-1 && count<=(long long)hz+2);
    /* Under VRR a picture drawn late is shown when it is done and never before its slot. */
    CHECK(n64c_vrr_present_ns(at,at-1)==at && n64c_vrr_present_ns(at-1,at)==at);
    CHECK(n64c_vsync_snap_ns(vrr,n64c_display_period_ns(refresh,SPEED))==(vrr ? 0 : n64c_display_period_ns(refresh,SPEED)/2));
    /* VRR never paces above the ceiling, and a lock under it is kept. */
    if (vrr && refresh && lock) CHECK(hz<=(lock<n64c_vrr_ceiling_hz(refresh) ? lock : n64c_vrr_ceiling_hz(refresh)));
}

static void sweep_alpha(uint32_t lock,int vrr,uint32_t refresh)
{
    const uint32_t hz=pace_hz(lock,vrr,refresh);
    N64cSlotPlan plan;
    CHECK(n64c_slot_plan(hz,SPEED,&plan));
    for (uint32_t period=1; period<=N64C_UNLOCK_PERIOD_MAX; period++) {
        float prior=0.0f,prior_snap=0.0f;
        int reached=0;
        for (long long ahead=0; ahead<=(long long)period*plan.vi_ns+plan.period_ns; ahead+=plan.period_ns) {
            const double lead=n64c_lead_vis((uint64_t)ahead,SPEED);
            const float alpha=n64c_sim_interp_alpha(0,0.0,0,period,lead);
            const float snap=n64c_interp_alpha_snap(alpha,hz);
            CHECK(alpha>=0.0f && alpha<=1.0f && snap>=0.0f && snap<=1.0f);
            CHECK(alpha>=prior && snap>=prior_snap);
            CHECK(snap>=alpha);
            prior=alpha;
            prior_snap=snap;
            reached|=snap==1.0f;
        }
        CHECK(reached);
    }
}

/* One tick clock driven by pictures at the rate's own spacing for 2 seconds of wall time, ending exactly on the second. */
static uint64_t run_clock(uint32_t hz,double *time_out)
{
    N64cSlotPlan plan;
    N64cLoopClock clock;
    if (!n64c_slot_plan(hz,SPEED,&plan)) exit(2);
    n64c_loop_clock_init(&clock,SPEED,0);
    uint64_t now=0;
    double prior_time=0.0;
    const uint64_t end=2ull*NSEC;
    while (now<end) {
        now+=(uint64_t)plan.period_ns;
        if (now>end) now=end;
        const N64cLoopStep step=n64c_loop_clock_advance(&clock,now,NATIVE_SIM_MAX_STEPS_DEFAULT);
        const double time=(double)clock.tick.ticks+step.alpha;
        if (step.steps>NATIVE_SIM_MAX_STEPS_DEFAULT || step.dropped_ns || time+1e-9<prior_time) {
            fprintf(stderr,"FAIL: the tick clock stepped %u, dropped %" PRIu64 " ns or went back at %u Hz\n",step.steps,
                    step.dropped_ns,hz);
            exit(3);
        }
        prior_time=time;
    }
    *time_out=prior_time;
    return clock.tick.ticks;
}

static void sweep_ticks(void)
{
    uint64_t ticks_at_end=0;
    double time_at_end=0.0;
    int first=1;
    for (size_t l=0; l<COUNT(locks); l++)
        for (int vrr=0; vrr<2; vrr++)
            for (size_t r=0; r<COUNT(refreshes); r++) {
                const uint32_t lock=locks[l],refresh=refreshes[r];
                double time;
                const uint64_t ticks=run_clock(pace_hz(lock,vrr,refresh),&time);
                if (first) {
                    ticks_at_end=ticks;
                    time_at_end=time;
                    first=0;
                }
                /* The same simulation at every rate: the tick count and the continuous time are a function of wall time. */
                CHECK(ticks==ticks_at_end);
                CHECK(time>time_at_end-1e-6 && time<time_at_end+1e-6);
            }
    /* Two seconds of the NTSC rate: 119.88 ticks. */
    if (ticks_at_end<119 || ticks_at_end>120) {
        fprintf(stderr,"FAIL: %" PRIu64 " ticks in two seconds\n",ticks_at_end);
        exit(1);
    }
}

/* Wall time of n VIs against 128 bit arithmetic, out to ten billion VIs (a year of play is 2e9) at several speeds. */
static void sweep_overflow(void)
{
    const uint32_t lock=0,refresh=0;
    const int vrr=0;
    const uint64_t counts[]={1,60,3600,216000,10000000ull,18000000ull,18400000ull,2000000000ull,10000000000ull};
    const uint32_t speeds[]={1,2,4,8,1000};
    for (size_t c=0; c<COUNT(counts); c++)
        for (size_t s=0; s<COUNT(speeds); s++) {
            const unsigned __int128 want=(unsigned __int128)counts[c]*NSEC*OS_VI_NTSC_HZ_DEN/((unsigned __int128)OS_VI_NTSC_HZ_NUM*speeds[s]);
            CHECK(n64c_vi_elapsed_ns(counts[c],speeds[s])==(uint64_t)want);
        }
    /* A rate past the nanosecond still gives a slot a picture can use, and the zero rate gives none. */
    N64cSlotPlan plan;
    CHECK(n64c_slot_plan(10000,1000,&plan) && plan.period_ns>0);
    CHECK(!n64c_slot_plan(0,SPEED,&plan) && !n64c_slot_plan(10000,0,&plan));
    CHECK(n64c_rate_period_ns(0)==0 && n64c_rate_period_ns(10000)==100000 && n64c_rate_period_min_ns(10000)>0);
}

int main(void)
{
    for (size_t l=0; l<COUNT(locks); l++)
        for (int vrr=0; vrr<2; vrr++)
            for (size_t r=0; r<COUNT(refreshes); r++) {
                sweep_slots(locks[l],vrr,refreshes[r]);
                sweep_alpha(locks[l],vrr,refreshes[r]);
            }
    sweep_ticks();
    sweep_overflow();
    printf("pacing sweep: %zu locks, 2 VRR settings, %zu displays\n",COUNT(locks),COUNT(refreshes));
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The slot arithmetic of the unlocked presentation (boot/pacing.h): the VI period and the picture spacing come from the
 * NTSC rate and the run's speed, never from a measured window. */
#include "../boot/loop_clock.h"
#include "../core/n64c_frame_timing.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL:%d:%s\n",__LINE__,#x);exit(1); } } while (0)
int main(void)
{
    N64cSlotPlan p;
    /* a normal VI: 60000/1001 Hz, 120 Hz is two pictures a VI, 59.94 Hz cap's 60 is one, 90 Hz is not a multiple */
    CHECK(n64c_slot_plan(120,1,&p) && p.vi_ns==16683333 && p.follows_vi && p.period_ns==16683333/2);
    CHECK(n64c_slot_plan(60,1,&p) && p.follows_vi && p.period_ns==16683333);
    CHECK(n64c_slot_plan(90,1,&p) && !p.follows_vi && p.period_ns==1000000000ll/90);
    CHECK(n64c_slot_plan(30,1,&p) && !p.follows_vi && p.period_ns==1000000000ll/30);
    /* faster runs shorten the VI and raise the nominal rate with it */
    CHECK(n64c_slot_plan(240,4,&p) && p.vi_ns==16683333/4 && p.follows_vi && p.period_ns==p.vi_ns);
    /* the window a stale or empty pacing used to be measured from (0 ns, 3 s) is no input: no plan for speed 0, and
     * the model has no division by a measurement left */
    CHECK(!n64c_slot_plan(120,0,&p));
    CHECK(!n64c_slot_plan(0,1,&p));
    CHECK(n64c_slot_plan(120,1000,&p) && p.vi_ns>0 && p.period_ns>0);
    CHECK(n64c_vi_elapsed_ns(60000,1)==1001000000000ull && n64c_vi_elapsed_ns(60000,4)==250250000000ull);
    /* the nominal rate: the NTSC rate rounded, scaled by the speed */
    CHECK(n64c_vi_nominal_hz(1)==60 && n64c_vi_nominal_hz(4)==240);
    /* the default unlock rate: two pictures to a VI, or the display's rate when that is higher */
    CHECK(n64c_unlock_default_hz(0)==120 && n64c_unlock_default_hz(60)==120 && n64c_unlock_default_hz(120)==120);
    CHECK(n64c_unlock_default_hz(121)==121 && n64c_unlock_default_hz(144)==144 && n64c_unlock_default_hz(240)==240);
    /* the interpolation period: the VIs since the last game frame, at least 1, at most the hitch bound */
    CHECK(n64c_unlock_period(0)==1 && n64c_unlock_period(1)==1 && n64c_unlock_period(2)==2);
    CHECK(n64c_unlock_period(N64C_UNLOCK_PERIOD_MAX)==N64C_UNLOCK_PERIOD_MAX &&
          n64c_unlock_period(N64C_UNLOCK_PERIOD_MAX+1)==N64C_UNLOCK_PERIOD_MAX && n64c_unlock_period(4000000000u)==N64C_UNLOCK_PERIOD_MAX);
    /* the retrace wait of the legacy loop is the VI period times the period, from the same definition as the slots: the
     * literal it replaced (16683333 ns a VI) is the one VI rounded down, and it drifted 2 ns over 6 VIs */
    CHECK(n64c_vi_elapsed_ns(1,1)==16683333);
    for (uint32_t period=1;period<=N64C_UNLOCK_PERIOD_MAX;period++)
        for (uint32_t speed=1;speed<=8;speed*=2) {
            const long long old=(long long)period*16683333ll/speed,now=(long long)n64c_vi_elapsed_ns(period,speed);
            CHECK(now>=old && now-old<=2);
        }
    /* the cost average: the first draw seeds it, then each draw moves it a quarter of the way */
    CHECK(n64c_cost_average(0,1000)==1000 && n64c_cost_average(1000,2000)==1250 && n64c_cost_average(1250,250)==1000);
    /* guest seconds per wall second: exact 1000/1001 from OS_VI_NTSC_HZ_NUM / (N64C_GUEST_VI_HZ * OS_VI_NTSC_HZ_DEN) */
    CHECK(N64C_GUEST_VI_HZ==60);
    CHECK(fabs(n64c_audio_nominal_ratio()-1000.0/1001.0)<1e-12);
    /* cinematic frame tick floor matches the gameplay 2-retrace (30 Hz) floor */
    CHECK(N64C_GAMEPLAY_MIN_FRAME_TICKS==2);
    CHECK(n64c_cinema_frame_ticks(0)==2 && n64c_cinema_frame_ticks(1)==2 && n64c_cinema_frame_ticks(2)==2);
    CHECK(n64c_cinema_frame_ticks(3)==3 && n64c_cinema_frame_ticks(4)==4 && n64c_cinema_frame_ticks(9)==9);
    /* fixed-timestep simulation clock: exact NTSC 60000/1001 Hz accumulator, zero drift, spiral-of-death clamp */
    N64cLoopClock sim;
    n64c_loop_clock_init(&sim,1,0);
    n64c_loop_clock_prime(&sim);
    N64cLoopStep st=n64c_loop_clock_advance(&sim,0,NATIVE_SIM_MAX_STEPS_DEFAULT);
    CHECK(st.steps==1 && st.alpha==0.0 && sim.tick.ticks==1);
    st=n64c_loop_clock_advance(&sim,8333333ull,NATIVE_SIM_MAX_STEPS_DEFAULT);
    CHECK(st.steps==0 && st.alpha>0.49 && st.alpha<0.51 && sim.tick.ticks==1);
    st=n64c_loop_clock_advance(&sim,16683334ull,NATIVE_SIM_MAX_STEPS_DEFAULT);
    CHECK(st.steps==1 && st.alpha<0.001 && sim.tick.ticks==2);
    st=n64c_loop_clock_advance(&sim,16683334ull+1000000000ull,NATIVE_SIM_MAX_STEPS_DEFAULT);
    CHECK(st.elapsed_ns==N64C_SIM_MAX_ELAPSED_NS && st.steps==NATIVE_SIM_MAX_STEPS_DEFAULT && st.dropped_ns>750000000ull);
    CHECK(fabsf(n64c_sim_interp_alpha(10,0.5,10,2,0.5)-0.5f)<1e-6f);
    CHECK(fabsf(n64c_sim_interp_alpha(11,0.5,10,2,0.5)-1.0f)<1e-6f);
    /* a whole-Hz rate's picture period, and the shortest period it stands for (any true rate below hz+1) */
    CHECK(n64c_rate_period_ns(0)==0 && n64c_rate_period_ns(60)==16666666 && n64c_rate_period_ns(120)==8333333);
    CHECK(n64c_rate_period_min_ns(60)==1000000000ll/61 && n64c_rate_period_min_ns(59)==n64c_rate_period_ns(60));
    for (uint32_t hz=1;hz<=1000;hz++) CHECK(n64c_rate_period_min_ns(hz)<n64c_rate_period_ns(hz));
    /* a 59.94 Hz display and a 60.000 Hz display both read 60 and both hold a cap of 60: neither swap outruns it */
    CHECK(n64c_vi_elapsed_ns(1,1)>=(uint64_t)n64c_rate_period_min_ns(60) &&
          1000000000ll/60>=n64c_rate_period_min_ns(60));
    /* the display's refresh comes from the window's query, the VI stands in when it reads none */
    CHECK(n64c_display_period_ns(60,1)==16666666 && n64c_display_period_ns(144,1)==1000000000ll/144);
    CHECK(n64c_display_period_ns(0,1)==16683333 && n64c_display_period_ns(0,4)==16683333/4);
    /* a vsync swap that does not wait is paced on the cap held to the refresh, either alone when the other is 0 */
    CHECK(n64c_vsync_unheld_hz(120,60)==60 && n64c_vsync_unheld_hz(60,120)==60 && n64c_vsync_unheld_hz(144,144)==144);
    CHECK(n64c_vsync_unheld_hz(0,60)==60 && n64c_vsync_unheld_hz(120,0)==120 && n64c_vsync_unheld_hz(0,0)==0);
    /* the alpha snap is the whole-Hz bound 1/(hz+1): a 60.000 Hz refresh is 0.1% short of a 59.94 Hz VI, inside 1/61 */
    CHECK((n64c_vi_elapsed_ns(1,1)-(uint64_t)n64c_rate_period_ns(60))*61<=n64c_vi_elapsed_ns(1,1));
    CHECK(n64c_interp_alpha_snap(0.999f,60)==1.0f && n64c_interp_alpha_snap(0.99f,60)==1.0f);
    CHECK(n64c_interp_alpha_snap(0.98f,60)==0.98f && n64c_interp_alpha_snap(0.99f,120)==0.99f);
    CHECK(n64c_interp_alpha_snap(0.995f,120)==1.0f && n64c_interp_alpha_snap(0.995f,240)==0.995f);
    /* interpolation steps between refreshes are never snapped: 90 Hz over a 59.94 Hz frame steps by 2/3 */
    CHECK(n64c_interp_alpha_snap(2.0f/3.0f,90)==2.0f/3.0f && n64c_interp_alpha_snap(0.5f,240)==0.5f);
    /* no rate is no snap, and 1 stays 1 */
    CHECK(n64c_interp_alpha_snap(0.999f,0)==0.999f && n64c_interp_alpha_snap(1.0f,60)==1.0f);
    /* VRR ceiling: a few Hz under the maximum refresh from 60 Hz up, the refresh itself below, nothing when unknown */
    CHECK(N64C_VRR_MARGIN_HZ==3 && N64C_VRR_MARGIN_MIN_REFRESH_HZ==60);
    CHECK(n64c_vrr_ceiling_hz(60)==57 && n64c_vrr_ceiling_hz(120)==117 && n64c_vrr_ceiling_hz(144)==141);
    CHECK(n64c_vrr_ceiling_hz(240)==237 && n64c_vrr_ceiling_hz(360)==357 && n64c_vrr_ceiling_hz(1000)==997);
    CHECK(n64c_vrr_ceiling_hz(59)==59 && n64c_vrr_ceiling_hz(48)==48 && n64c_vrr_ceiling_hz(0)==0);
    for (uint32_t refresh=60;refresh<2000;refresh++) CHECK(n64c_vrr_ceiling_hz(refresh)==refresh-3);
    /* the pace: the cap held to the ceiling; an AUTO cap (the 120 floor or the refresh) cannot reach the maximum */
    CHECK(n64c_vrr_pace_hz(0,144)==141 && n64c_vrr_pace_hz(1000,144)==141 && n64c_vrr_pace_hz(60,144)==60);
    CHECK(n64c_vrr_pace_hz(n64c_unlock_default_hz(144),144)==141 && n64c_vrr_pace_hz(n64c_unlock_default_hz(60),60)==57);
    CHECK(n64c_vrr_pace_hz(n64c_unlock_default_hz(240),240)==237);
    CHECK(n64c_vrr_pace_hz(120,0)==120 && n64c_vrr_pace_hz(0,0)==0 && n64c_vrr_pace_hz(57,60)==57 && n64c_vrr_pace_hz(58,60)==57);
    CHECK(n64c_slot_plan(n64c_vrr_pace_hz(0,144),1,&p) && p.period_ns==1000000000ll/141 && p.period_ns>n64c_rate_period_ns(144));
    /* no half refresh snap under VRR, and the swap is never read as unheld there */
    CHECK(n64c_vsync_snap_ns(0,6944444)==3472222 && n64c_vsync_snap_ns(1,6944444)==0);
    {
        const long long period=n64c_rate_period_ns(141);
        /* two swaps one 141 Hz slot apart or even back to back after a hitch: unheld only off VRR */
        CHECK(n64c_vsync_swap_unheld(0,60,1000000000,1000000000+1000000));
        CHECK(!n64c_vsync_swap_unheld(1,60,1000000000,1000000000+1000000));
        CHECK(!n64c_vsync_swap_unheld(1,141,1000000000,1000000000+period/4));
        CHECK(!n64c_vsync_swap_unheld(0,141,1000000000,1000000000+period));
        /* no earlier swap and no cap are no evidence */
        CHECK(!n64c_vsync_swap_unheld(0,60,0,5) && !n64c_vsync_swap_unheld(0,0,1000,1001));
    }
    /* actual frame timing: a picture drawn late is shown at the actual time, not on a fixed 1/refresh step */
    CHECK(n64c_vrr_present_ns(1000,5000)==5000 && n64c_vrr_present_ns(7000,5000)==7000 && n64c_vrr_present_ns(5000,5000)==5000);
    {
        const uint64_t vi=n64c_vi_elapsed_ns(1,1);
        CHECK(n64c_lead_vis(0,1)==0.0 && fabs(n64c_lead_vis(vi,1)-1.0)<1e-6 && fabs(n64c_lead_vis(vi,4)-4.0)<1e-6);
        CHECK(fabs(n64c_lead_vis(vi/2,1)-0.5)<1e-6);
        /* a 30 Hz game frame (period 2 VIs) committed at tick 10 shown at three actual times: on slot, late, very late */
        const long long slot=n64c_rate_period_ns(141);
        const float on_time=n64c_sim_interp_alpha(10,0.0,10,2,n64c_lead_vis((uint64_t)slot,1));
        const float late=n64c_sim_interp_alpha(10,0.0,10,2,n64c_lead_vis((uint64_t)(slot*3),1));
        const float later=n64c_sim_interp_alpha(10,0.0,10,2,n64c_lead_vis((uint64_t)(slot*9),1));
        CHECK(on_time>0.0f && late>on_time && later>late);
        CHECK(fabs((double)(late-on_time)-(double)(2*slot)/(double)vi/2.0)<1e-4);
        /* consecutive VRR slots step alpha by the slot, not by a refresh of the display */
        const float a0=n64c_sim_interp_alpha(10,0.0,10,2,n64c_lead_vis(0,1));
        const float a1=n64c_sim_interp_alpha(10,0.0,10,2,n64c_lead_vis((uint64_t)slot,1));
        CHECK(fabs((double)(a1-a0)-(double)slot/(double)vi/2.0)<1e-5);
        /* the last picture of the frame reaches 1 and stays there */
        CHECK(n64c_sim_interp_alpha(10,0.0,10,2,n64c_lead_vis(vi*2+1000,1))==1.0f && n64c_sim_interp_alpha(12,0.5,10,2,0.0)==1.0f);
    }
    /* unlocked catch-up yield: never yields on deferred/fast ticks or final step or uncapped pace;
     * yields immediately after a slow non-deferred live GPU frame (>= 1 VI) so 4 unpresented GPU frames
     * never stack in a death spiral, and drop_steps keeps sim.tick.ticks exact. */
    const uint64_t one_vi=n64c_vi_elapsed_ns(1,1);
    CHECK(!n64c_sim_clock_burst_should_yield(0,0,8,one_vi*4,1));
    CHECK(!n64c_sim_clock_burst_should_yield(1,0,8,one_vi-1,1));
    CHECK(!n64c_sim_clock_burst_should_yield(1,7,8,one_vi*4,1));
    CHECK(!n64c_sim_clock_burst_should_yield(1,0,8,one_vi*4,0));
    CHECK(n64c_sim_clock_burst_should_yield(1,0,8,one_vi,1));
    CHECK(n64c_sim_clock_burst_should_yield(1,1,8,one_vi*4,1));
    n64c_loop_clock_init(&sim,1,0);
    st=n64c_loop_clock_advance(&sim,n64c_vi_elapsed_ns(8,1)+1,NATIVE_SIM_MAX_STEPS_DEFAULT);
    CHECK(st.steps==8 && sim.tick.ticks==8);
    n64c_loop_clock_drop_steps(&sim,6);
    CHECK(sim.tick.ticks==2 && sim.tick.accumulator==0);
    /* the idle poll period is a host constant: it carries no VI, tick or speed, and is the same at any wall time */
    {
        const uint64_t idle_ns=(uint64_t)N64C_IDLE_POLL_NS;
        CHECK(n64c_idle_poll_due_ns(0)==idle_ns && n64c_idle_poll_due_ns(1000000000ull-1)==1000000000ull-1+idle_ns);
        CHECK(idle_ns>0 && idle_ns<n64c_vi_elapsed_ns(1,1)*2);
    }
    /* one quick swap pair latches nothing: only a streak of them does, and a swap that waited ends it */
    {
        const long long slot=n64c_rate_period_ns(60);
        uint32_t streak=0;
        CHECK(n64c_swap_outrun_streak(0,0,slot,60)==0); /* no prior swap: no gap to judge */
        CHECK(n64c_swap_outrun_streak(0,slot,slot+slot/4,60)==1);
        for (int i=0;i<N64C_SWAP_OUTRUN_STREAK-1;i++) streak=n64c_swap_outrun_streak(streak,slot,slot+slot/4,60);
        CHECK(streak==N64C_SWAP_OUTRUN_STREAK-1);
        CHECK(n64c_swap_outrun_streak(streak,slot,slot+slot,60)==0);      /* a swap that waited a period */
        CHECK(n64c_swap_outrun_streak(streak,slot,slot+slot/4,0)==0);     /* no cap, no bound to outrun */
        CHECK(n64c_swap_outrun_streak(streak,slot,slot+slot/4,60)==N64C_SWAP_OUTRUN_STREAK);
    }
    printf("pacing: ok\n");
    return 0;
}

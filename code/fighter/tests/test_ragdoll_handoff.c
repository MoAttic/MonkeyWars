/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The handoff from an animation to a ragdoll without any physics: the curve, the height it holds, the velocity it hands over,
 * the throw that breaks it off, the tip of a body that still stands and the refusals. */
#include <math.h>

#include "fighter/ragdoll_handoff.h"
#include "motech/status.h"
#include "test_check.h"

static constexpr float FRAME = 1.0f / 30.0f;
static constexpr float FALL = 9.81f;
static const RagdollHandoffConfig CONFIG = {.hold = 0.4f,
                                            .follow_rate = 15.0f,
                                            .climb_most = 3.0f,
                                            .spin_most = 12.0f,
                                            .drag = 3.0f,
                                            .launch_speed = 1.0f,
                                            .gravity = FALL,
                                            .lean = 3.0f,
                                            .lean_seconds = 4.0f,
                                            .lean_below = 1.0f,
                                            .lies_below = 0.4f};

static bool near(float a, float b, float most) {
    return fabsf(a - b) <= most;
}

static void check_curve(void) {
    Test_Check(RagdollHandoff_Share(1.0f, 0.4f) == 1.0f && RagdollHandoff_Share(0.0f, 0.4f) == 0.0f, "from whole to gone");
    Test_Check(RagdollHandoff_Share(0.61f, 0.4f) == 1.0f, "the animation keeps its strength through the hold");
    Test_Check(near(RagdollHandoff_Share(0.3f, 0.4f), 0.5f, 1e-5f), "half of it is left in the middle of the ease");
    Test_Check(RagdollHandoff_Share(2.0f, 0.4f) == 1.0f && RagdollHandoff_Share(-1.0f, 0.4f) == 0.0f, "never past its ends");
    Test_Check(RagdollHandoff_Grip(1.0f) == 1.0f && near(RagdollHandoff_Grip(0.75f), 0.5f, 1e-6f), "the grip goes sooner");
    Test_Check(RagdollHandoff_Grip(0.5f) == 0.0f && RagdollHandoff_Grip(0.0f) == 0.0f, "and is gone at half the strength");
    float last = 1.0f, steepest = 0.0f;
    enum { STEPS = 600 };
    for (int i = 1; i <= STEPS; ++i) {
        const float share = RagdollHandoff_Share(1.0f - (float)i / STEPS, 0.4f);
        Test_Check(share <= last, "it only falls");
        steepest = fmaxf(steepest, (last - share) * STEPS);
        last = share;
    }
    /* the steepest slope of the cubic is 1.5 over the 0.6 of the ease */
    Test_Check(near(steepest, 2.5f, 0.02f), "its slope is that of the cubic");
    const float into = 1.0f - RagdollHandoff_Share(0.6f - 0.006f, 0.4f), out = RagdollHandoff_Share(0.006f, 0.4f);
    Test_Check(into < 0.001f && out < 0.001f, "it starts and ends level");
}

static RagdollHandoffGoal goal_at(float height) {
    return (RagdollHandoffGoal){.rotation = motech_quat_identity(), .height = height, .grounded = true};
}

static MoTechBodyState body_at(float height) {
    return (MoTechBodyState){.position = {0, height, 0}, .rotation = motech_quat_identity()};
}

static void fall_on(MoTechBodyState *root, const RagdollHandoffKick *kick) {
    root->velocity = motech_vec3_add(root->velocity, kick->velocity);
    root->spin = motech_vec3_add(root->spin, kick->spin);
    root->position = motech_vec3_add(root->position, motech_vec3_scale(root->velocity, FRAME));
    root->position.y -= 0.5f * FALL * FRAME * FRAME;
    root->velocity.y -= FALL * FRAME;
}

/* The body stays up while the animation holds it, then falls ever faster with no jump in its speed. */
static void check_height(void) {
    RagdollHandoff handoff = {0};
    MoTechBodyState root = body_at(1.0f);
    const RagdollHandoffGoal goal = goal_at(1.0f);
    float speed = 0.0f;
    enum { FRAMES = 30 };
    for (int i = 0; i <= FRAMES; ++i) {
        const float share = RagdollHandoff_Share(1.0f - (float)i / FRAMES, CONFIG.hold);
        RagdollHandoffKick kick;
        Test_Check(RagdollHandoff_Step(&handoff, &CONFIG, &goal, &root, share, FRAME, &kick) == MOTECH_OK, "a frame");
        fall_on(&root, &kick);
        const bool held = (float)i <= CONFIG.hold * FRAMES;
        Test_Check(!held || near(root.position.y, 1.0f, 0.002f), "the hold keeps the height");
        if (i > 0) {
            Test_Check(near(root.velocity.y, speed, FALL * FRAME + 0.05f), "it never speeds up more than a free fall");
        }
        speed = root.velocity.y;
    }
    Test_Check(!handoff.flies && root.position.y < 0.9f && root.velocity.y < -1.0f, "and then it falls on its own");
    RagdollHandoffKick last;
    Test_Check(RagdollHandoff_Step(&handoff, &CONFIG, &goal, &root, 0.0f, FRAME, &last) == MOTECH_OK, "the end");
    Test_Check(motech_vec3_length(last.velocity) == 0.0f && motech_vec3_length(last.spin) == 0.0f, "changes nothing more");
}

/* No legs carry this body, so it hangs on the animation alone. Its weight is back by the middle of the ease, and it falls
 * freely from there on. */
static void check_weight(void) {
    RagdollHandoff handoff = {0};
    MoTechBodyState root = body_at(1.0f);
    const RagdollHandoffGoal goal = goal_at(1.0f);
    enum { FRAMES = 30, MIDDLE = 21 };
    float gained = INFINITY; /* the least speed a frame past the middle adds */
    for (int i = 0; i <= FRAMES; ++i) {
        const float share = RagdollHandoff_Share(1.0f - (float)i / FRAMES, CONFIG.hold);
        const float before = root.velocity.y;
        RagdollHandoffKick kick;
        Test_Check(RagdollHandoff_Step(&handoff, &CONFIG, &goal, &root, share, FRAME, &kick) == MOTECH_OK, "a frame");
        fall_on(&root, &kick);
        if (i > MIDDLE) {
            gained = fminf(gained, before - root.velocity.y);
        }
    }
    (void)printf("weight: at %.3f m and %.2f m/s as the animation is gone, %.3f of a free fall past the middle\n",
                 (double)root.position.y, (double)root.velocity.y, (double)(gained / (FALL * FRAME)));
    Test_Check(near(gained, FALL * FRAME, 1e-3f), "it falls freely past the middle of the ease");
    Test_Check(root.position.y < 0.2f, "it hangs in the air no longer than that");
}

/* The body takes the level speed of the animation and keeps it as that lets go. Its own speed stays too. */
static void check_velocity(void) {
    RagdollHandoff handoff = {0};
    MoTechBodyState root = body_at(1.0f);
    RagdollHandoffGoal goal = goal_at(1.0f);
    goal.lead = motech_vec3(1.5f, 9.0f, 0.0f);
    root.velocity = motech_vec3(0.0f, 0.0f, 4.0f);
    RagdollHandoffKick kick;
    Test_Check(RagdollHandoff_Step(&handoff, &CONFIG, &goal, &root, 1.0f, FRAME, &kick) == MOTECH_OK, "a held frame");
    fall_on(&root, &kick);
    Test_Check(near(root.velocity.x, 1.5f, 1e-4f), "it moves as the animation does");
    Test_Check(near(root.velocity.z, 3.6f, 1e-3f), "its own speed is damped by a tenth in a frame");
    Test_Check(near(root.position.y, 1.0f, 0.002f), "the height of the lead is not read");
    Test_Check(RagdollHandoff_Step(&handoff, &CONFIG, &goal, &root, 0.75f, FRAME, &kick) == MOTECH_OK, "half way out");
    fall_on(&root, &kick);
    Test_Check(near(root.velocity.x, 1.5f, 1e-4f), "it keeps the speed it was led with");
    Test_Check(near(root.velocity.z, 3.6f * 0.95f, 1e-3f), "and it brakes half as much");
    goal.lead = motech_vec3(0.0f, 0.0f, 0.0f);
    Test_Check(RagdollHandoff_Step(&handoff, &CONFIG, &goal, &root, 0.5f, FRAME, &kick) == MOTECH_OK, "let go");
    fall_on(&root, &kick);
    Test_Check(near(root.velocity.x, 1.5f, 1e-4f), "an animation that stops then stops nobody");

    root.velocity.x = 0.0f; /* the ground ate what the animation gave */
    goal.lead = motech_vec3(0.0f, 0.0f, 0.0f);
    Test_Check(RagdollHandoff_Step(&handoff, &CONFIG, &goal, &root, 1.0f, FRAME, &kick) == MOTECH_OK, "a stopped frame");
    fall_on(&root, &kick);
    Test_Check(near(root.velocity.x, 0.0f, 1e-4f), "friction never throws it backward");
}

/* The turn leaves with the weight. A body that has its weight back and is still kept upright would sink along its own axis. */
static void check_topple(void) {
    const RagdollHandoffGoal goal = goal_at(1.0f);
    enum { FRAMES = 30 };
    for (int i = 0; i <= FRAMES; ++i) {
        const float share = RagdollHandoff_Share(1.0f - (float)i / FRAMES, CONFIG.hold);
        RagdollHandoff handoff = {0};
        MoTechBodyState root = body_at(1.0f);
        root.rotation = motech_quat(sinf(0.2f), 0.0f, 0.0f, cosf(0.2f));
        root.spin = motech_vec3(2.0f, 0.0f, 0.0f);
        root.velocity = motech_vec3(0.0f, -FALL * FRAME, 0.0f);
        RagdollHandoffKick kick;
        Test_Check(RagdollHandoff_Step(&handoff, &CONFIG, &goal, &root, share, FRAME, &kick) == MOTECH_OK, "a frame");
        const bool carried = kick.velocity.y > 0.0f, turned = motech_vec3_length(kick.spin) > 0.0f;
        Test_Check(carried == turned, "nothing turns a body whose weight it does not carry");
    }
}

static void check_turn(void) {
    RagdollHandoff handoff = {0};
    MoTechBodyState root = body_at(1.0f);
    RagdollHandoffGoal goal = goal_at(1.0f);
    goal.rotation = motech_quat(sinf(0.1f), 0.0f, 0.0f, cosf(0.1f)); /* 0.2 radians about x */
    RagdollHandoffKick kick;
    Test_Check(RagdollHandoff_Step(&handoff, &CONFIG, &goal, &root, 1.0f, FRAME, &kick) == MOTECH_OK, "a small turn");
    Test_Check(near(kick.spin.x, 3.0f, 1e-3f) && near(kick.spin.y, 0.0f, 1e-5f), "it closes the gap at the rate");
    const RagdollHandoffKick once = kick;
    goal.rotation = motech_quat(-goal.rotation.x, 0.0f, 0.0f, -goal.rotation.w);
    Test_Check(RagdollHandoff_Step(&handoff, &CONFIG, &goal, &root, 1.0f, FRAME, &kick) == MOTECH_OK, "the same turn");
    Test_Check(near(kick.spin.x, once.spin.x, 1e-3f), "takes the short way whatever its sign");
    goal.rotation = motech_quat(0.0f, 1.0f, 0.0f, 0.0f);
    Test_Check(RagdollHandoff_Step(&handoff, &CONFIG, &goal, &root, 1.0f, FRAME, &kick) == MOTECH_OK, "half a turn");
    Test_Check(near(motech_vec3_length(kick.spin), CONFIG.spin_most, 1e-3f), "no faster than the most");
}

/* A throw upward and missing ground let the body go at once, and its height is never pulled back. */
static void check_flight(void) {
    const RagdollHandoffGoal goal = goal_at(1.0f);
    RagdollHandoff handoff = {0};
    MoTechBodyState root = body_at(1.0f);
    root.velocity = motech_vec3(8.0f, 5.0f, 0.0f);
    root.spin = motech_vec3(0.0f, 0.0f, 6.0f);
    RagdollHandoffKick kick;
    Test_Check(RagdollHandoff_Step(&handoff, &CONFIG, &goal, &root, 1.0f, FRAME, &kick) == MOTECH_OK, "a throw");
    Test_Check(handoff.flies && motech_vec3_length(kick.velocity) == 0.0f, "keeps its whole velocity");
    Test_Check(motech_vec3_length(kick.spin) == 0.0f, "and tumbles as it was thrown");
    root.velocity = motech_vec3(8.0f, -2.0f, 0.0f);
    Test_Check(RagdollHandoff_Step(&handoff, &CONFIG, &goal, &root, 1.0f, FRAME, &kick) == MOTECH_OK, "its way down");
    Test_Check(handoff.flies && motech_vec3_length(kick.velocity) == 0.0f, "stays free");

    RagdollHandoff over = {0};
    RagdollHandoffGoal hole = goal;
    hole.grounded = false;
    root = body_at(1.0f);
    Test_Check(RagdollHandoff_Step(&over, &CONFIG, &hole, &root, 1.0f, FRAME, &kick) == MOTECH_OK && over.flies,
               "nobody hangs in the air");

    RagdollHandoff climbs = {0};
    root = body_at(0.4f); /* it climbs at the most speed, which is above that of a throw */
    for (int i = 0; i < 12; ++i) {
        Test_Check(RagdollHandoff_Step(&climbs, &CONFIG, &goal, &root, 1.0f, FRAME, &kick) == MOTECH_OK, "a climb");
        fall_on(&root, &kick);
    }
    Test_Check(!climbs.flies && near(root.position.y, 1.0f, 0.03f), "what the animation lifts is no throw");
}

/* A limp body on its feet is tipped to every side once. One that lies, falls or stood through all of it is left alone. */
static void check_tip(void) {
    const RagdollStand stands = {.height = 0.95f, .standing = 1.0f}, lying = {.height = 0.2f, .standing = 1.0f};
    const MoTechVec3 still = {0.0f, 0.0f, 0.0f};
    RagdollHandoff handoff = {0};
    MoTechVec3 kick, whole = still;
    int tipped = 0;
    for (int i = 0; i < 600; ++i) {
        Test_Check(RagdollHandoff_Tip(&handoff, &CONFIG, &stands, still, FRAME, &kick) == MOTECH_OK, "a frame on its feet");
        const float length = motech_vec3_length(kick);
        Test_Check(length == 0.0f || near(length, CONFIG.lean * FRAME, 1e-5f), "a steady tip");
        Test_Check(kick.y == 0.0f, "along the level");
        tipped += length > 0.0f;
        whole = motech_vec3_add(whole, kick);
    }
    Test_Check(tipped >= 120 && tipped <= 121 && handoff.lies, "for its time and no longer, then it may lie propped up");
    Test_Check(motech_vec3_length(whole) < 0.2f, "to every side alike");

    RagdollHandoff falls = {0};
    const MoTechVec3 fast = {0.0f, -1.5f, 0.0f};
    Test_Check(RagdollHandoff_Tip(&falls, &CONFIG, &stands, fast, FRAME, &kick) == MOTECH_OK, "a fall");
    Test_Check(motech_vec3_length(kick) == 0.0f && falls.leaned == 0.0f && !falls.lies, "goes on by itself");
    Test_Check(RagdollHandoff_Tip(&falls, &CONFIG, &lying, still, FRAME, &kick) == MOTECH_OK, "down");
    Test_Check(motech_vec3_length(kick) == 0.0f && falls.lies, "it lies");
    Test_Check(RagdollHandoff_Tip(&falls, &CONFIG, &stands, still, FRAME, &kick) == MOTECH_OK, "thrown up again");
    Test_Check(motech_vec3_length(kick) == 0.0f, "it stays limp");

    RagdollHandoff slid = {0};
    const RagdollStand thrown = {.height = 0.95f, .standing = 1.0f, .way = {0.0f, -0.1f, -2.0f}};
    Test_Check(RagdollHandoff_Tip(&slid, &CONFIG, &thrown, still, FRAME, &kick) == MOTECH_OK, "one that slid");
    Test_Check(near(kick.z, -CONFIG.lean * FRAME, 1e-5f) && near(kick.x, 0.0f, 1e-5f), "falls on along its way");

    const RagdollStand none = {.height = 0.95f};
    RagdollHandoff fresh = {0};
    kick = motech_vec3(7.0f, 7.0f, 7.0f);
    Test_Check(RagdollHandoff_Tip(&fresh, &CONFIG, &none, still, FRAME, &kick) == MOTECH_ERR_INVALID, "no height");
    Test_Check(RagdollHandoff_Tip(&fresh, &CONFIG, &stands, still, -1.0f, &kick) == MOTECH_ERR_INVALID, "time backward");
    Test_Check(RagdollHandoff_Tip(&fresh, &CONFIG, nullptr, still, FRAME, &kick) == MOTECH_ERR_INVALID, "no stand");
    Test_Check(kick.x == 7.0f && fresh.leaned == 0.0f, "a refused tip writes nothing");
}

static void check_refusals(void) {
    const RagdollHandoffGoal goal = goal_at(1.0f);
    const MoTechBodyState root = body_at(1.0f);
    RagdollHandoff handoff = {0};
    RagdollHandoffKick kick = {.velocity = {7, 7, 7}};
    RagdollHandoffConfig whole = CONFIG;
    whole.hold = 1.0f;
    Test_Check(RagdollHandoff_Step(&handoff, &whole, &goal, &root, 1.0f, FRAME, &kick) == MOTECH_ERR_INVALID,
               "a hold with no end");
    Test_Check(RagdollHandoff_Step(&handoff, &CONFIG, &goal, &root, 1.5f, FRAME, &kick) == MOTECH_ERR_INVALID,
               "a share above 1");
    Test_Check(RagdollHandoff_Step(&handoff, &CONFIG, &goal, &root, 1.0f, 0.0f, &kick) == MOTECH_ERR_INVALID, "no time");
    MoTechBodyState lost = root;
    lost.velocity.x = NAN;
    Test_Check(RagdollHandoff_Step(&handoff, &CONFIG, &goal, &lost, 1.0f, FRAME, &kick) == MOTECH_ERR_INVALID, "no number");
    Test_Check(RagdollHandoff_Step(nullptr, &CONFIG, &goal, &root, 1.0f, FRAME, &kick) == MOTECH_ERR_INVALID, "no body");
    Test_Check(kick.velocity.x == 7.0f && handoff.given.y == 0.0f, "a refused frame writes nothing");
}

int main(void) {
    check_curve();
    check_height();
    check_weight();
    check_velocity();
    check_topple();
    check_turn();
    check_flight();
    check_tip();
    check_refusals();
    return 0;
}

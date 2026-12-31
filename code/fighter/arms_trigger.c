/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The steps of the hands of a pack weapon and of its projectiles. See arms_trigger.h.
 */
#include "fighter/arms_trigger.h"

#include <math.h>

static constexpr float DEGREES = 3.14159265358979f / 180.0f;
static constexpr float BOUNCE_KEEP = 0.6f; /* the share of its speed a projectile keeps off a wall */
static constexpr float BOUNCE_LIFT = 0.01f; /* metres off the wall, so the next sweep starts free of it */

/**
 * Tells whether the rounds are there for one shot.
 * @param ammo The ammunition of the weapon.
 * @param mode The mode.
 * @param rounds The rounds in the store, -1 for a weapon that needs none.
 * @return True when they are.
 */
bool Arms_Armed(const Pack_WeaponAmmo *ammo, const Pack_WeaponMode *mode, int32_t rounds) {
    return ammo->store == PACK_AMMO_NONE || rounds >= (int32_t)mode->cost;
}

/**
 * Starts a phase.
 * @param hands The hands.
 * @param phase The phase.
 */
static void begin(ArmsHands *hands, ArmsPhase phase) {
    hands->phase = phase;
    hands->since = 0.0f;
}

/**
 * Winds a weapon up while its trigger is held.
 * @param hands The hands.
 * @param mode The mode.
 * @param seconds The step.
 * @return The cue it starts, 0 for none.
 */
static uint32_t wind(ArmsHands *hands, const Pack_WeaponMode *mode, float seconds) {
    const bool fresh = hands->phase != ARMS_WINDING;
    if (fresh)
        begin(hands, ARMS_WINDING);
    hands->wound = fminf(hands->wound + seconds, mode->windup);
    if (!fresh)
        return 0;
    return mode->trigger == PACK_TRIGGER_SPIN ? ARMS_CUE_SPIN : ARMS_CUE_CHARGE;
}

/**
 * Holds or lets go of a trigger that fires while the weapon is wound up.
 * @param hands The hands.
 * @param mode The mode.
 * @param input The step.
 * @param answer Receives the cues.
 * @return True for a shot.
 */
static bool spin(ArmsHands *hands, const Pack_WeaponMode *mode, const ArmsInput *input, ArmsAnswer *answer) {
    if (input->held) {
        answer->cues |= wind(hands, mode, input->seconds);
        return hands->wait <= 0.0f && hands->wound >= mode->windup;
    }
    hands->wound = fmaxf(hands->wound - input->seconds, 0.0f);
    if (hands->phase == ARMS_WINDING)
        begin(hands, ARMS_READY);
    return false;
}

/**
 * Holds or lets go of a trigger that fires as it is let go.
 * @param hands The hands.
 * @param mode The mode.
 * @param input The step.
 * @param answer Receives the power and the cues.
 * @return True for a shot.
 */
static bool charge(ArmsHands *hands, const Pack_WeaponMode *mode, const ArmsInput *input, ArmsAnswer *answer) {
    if (input->held && hands->wait <= 0.0f) {
        answer->cues |= wind(hands, mode, input->seconds);
        return false;
    }
    if (input->held || hands->phase != ARMS_WINDING)
        return false;
    const float share = hands->wound / mode->windup;
    answer->power = mode->trigger == PACK_TRIGGER_DRAW ? ARMS_DRAW_LEAST + (1.0f - ARMS_DRAW_LEAST) * share : share;
    hands->wound = 0.0f;
    begin(hands, ARMS_READY);
    return true;
}

/**
 * Decides whether the trigger fires a shot now, and winds the weapon up.
 * @param hands The hands.
 * @param mode The mode.
 * @param input The step.
 * @param answer Receives the power and the cues.
 * @return True for a shot.
 */
static bool pull(ArmsHands *hands, const Pack_WeaponMode *mode, const ArmsInput *input, ArmsAnswer *answer) {
    const bool ready = hands->wait <= 0.0f;
    const bool fresh = !hands->held || input->repeat;
    const bool pressed = input->held && fresh;
    switch (mode->trigger) {
    case PACK_TRIGGER_SINGLE:
        return pressed && ready;
    case PACK_TRIGGER_AUTO:
        return input->held && ready;
    case PACK_TRIGGER_SPIN:
        return spin(hands, mode, input, answer);
    case PACK_TRIGGER_CHARGE:
    case PACK_TRIGGER_DRAW:
        return charge(hands, mode, input, answer);
    case PACK_TRIGGER_COUNT:
    default:
        return false;
    }
}

/**
 * Goes on with a reload and fills the magazine at its end.
 * @param hands The hands.
 * @param ammo The ammunition of the weapon.
 * @param input The step.
 * @param answer Receives the loaded rounds.
 */
static void reload(ArmsHands *hands, const Pack_WeaponAmmo *ammo, const ArmsInput *input, ArmsAnswer *answer) {
    hands->reload -= input->seconds;
    if (hands->reload > 0.0f)
        return;
    answer->loaded = input->rounds < (int32_t)ammo->magazine ? input->rounds : (int32_t)ammo->magazine;
    begin(hands, ARMS_READY);
}

/**
 * Chooses the mode of a step.
 * @param hands The hands.
 * @param second What the second button does.
 * @param mode The mode in use.
 * @param armed Whether each mode has the rounds of a shot.
 * @param buttons The buttons.
 * @return The mode, 0 or 1.
 */
static uint32_t choose(const ArmsHands *hands, Pack_SecondButton second, uint32_t mode, const bool armed[PACK_WEAPON_MODES],
                       const ArmsButtons *buttons) {
    if (second == PACK_SECOND_NONE)
        return 0;
    const bool fires = second == PACK_SECOND_FIRE;
    if (fires && hands->phase != ARMS_READY)
        return mode;
    if (buttons->bot && !armed[0] && armed[1])
        return 1; /* a bot has no second button to leave a dry mode with */
    if (fires) {
        if (buttons->primary)
            return 0;
        if (buttons->second)
            return 1;
        return hands->wait > 0.0f ? mode : 0; /* the last shot keeps its mode until the next one may follow */
    }
    const uint32_t next = buttons->pressed ? 1 - mode : mode;
    return next == 1 && !armed[1] ? 0 : next;
}

/**
 * Turns the buttons of a step into the mode and its trigger.
 * @param hands The hands.
 * @param second What the second button does.
 * @param mode The mode in use.
 * @param armed Whether each mode has the rounds of a shot.
 * @param buttons The buttons.
 * @return The mode and its trigger.
 */
ArmsUse Arms_Use(ArmsHands *hands, Pack_SecondButton second, uint32_t mode, const bool armed[PACK_WEAPON_MODES],
                 const ArmsButtons *buttons) {
    const bool fires = second == PACK_SECOND_FIRE;
    ArmsUse use = {.mode = choose(hands, second, mode, armed, buttons)};
    use.refused = !fires && buttons->pressed && use.mode == mode;
    if (use.mode != mode) /* a button that fires is fresh, one that turns leaves the trigger as it was */
        *hands = (ArmsHands){.wait = hands->wait, .held = !fires && hands->held};
    use.held = fires && use.mode == 1 && !buttons->bot ? buttons->second : buttons->primary;
    return use;
}

/**
 * Gives the share of its speed that a projectile leaves with.
 * @param mode The mode.
 * @param power The share of the damage of the shot.
 * @return The share.
 */
float Arms_LaunchShare(const Pack_WeaponMode *mode, float power) {
    return mode->trigger == PACK_TRIGGER_DRAW ? power : 1.0f;
}

/**
 * Steps hands that have no shot ready: they reload when rounds remain and else click on a press.
 * @param hands The hands.
 * @param ammo The ammunition of the weapon.
 * @param stocked Whether rounds for a shot remain.
 * @param pressed Whether the trigger was pressed in this step.
 * @param answer Receives the cues.
 */
static void run_dry(ArmsHands *hands, const Pack_WeaponAmmo *ammo, bool stocked, bool pressed, ArmsAnswer *answer) {
    hands->wound = 0.0f;
    if (hands->phase == ARMS_WINDING)
        begin(hands, ARMS_READY);
    if (stocked && hands->wait <= 0.0f) {
        begin(hands, ARMS_RELOADING);
        hands->reload = ammo->reload_seconds;
        answer->cues |= ARMS_CUE_RELOAD;
    } else if (!stocked && pressed) {
        answer->cues |= ARMS_CUE_EMPTY;
    }
}

/**
 * Steps the hands.
 * @param hands The hands.
 * @param ammo The ammunition of the weapon.
 * @param mode The mode in use.
 * @param input The step.
 * @return What it fires, spends and starts.
 */
ArmsAnswer Arms_Step(ArmsHands *hands, const Pack_WeaponAmmo *ammo, const Pack_WeaponMode *mode, const ArmsInput *input) {
    ArmsAnswer answer = {.power = 1.0f, .rounds = input->rounds, .loaded = input->loaded};
    const bool pressed = input->held && !hands->held;
    const int32_t cost = (int32_t)mode->cost;
    if (input->barred) { /* what was wound up is dropped, so that no shot leaves as the trigger is taken away */
        hands->wound = 0.0f;
        if (hands->phase == ARMS_WINDING)
            begin(hands, ARMS_READY);
    }
    hands->since += input->seconds;
    hands->wait = fmaxf(hands->wait - input->seconds, -input->seconds); /* a late frame keeps the cadence */
    if (hands->phase == ARMS_RELOADING) {
        reload(hands, ammo, input, &answer);
        hands->held = input->held;
        return answer;
    }
    const bool stocked = Arms_Armed(ammo, mode, input->rounds);
    const bool unloaded = ammo->magazine > 0 && input->loaded < cost;
    if (!stocked || unloaded) {
        run_dry(hands, ammo, stocked, pressed, &answer);
        hands->held = input->held;
        return answer;
    }
    answer.fired = pull(hands, mode, input, &answer);
    if (answer.fired) {
        answer.cues |= ARMS_CUE_FIRE;
        hands->wait += mode->interval;
        hands->since = 0.0f;
        if (ammo->store != PACK_AMMO_NONE)
            answer.rounds -= cost;
        if (ammo->magazine > 0)
            answer.loaded -= cost;
    }
    hands->held = input->held;
    return answer;
}

/**
 * Turns a direction by a random part of the spread of a mode.
 * @param way The direction, of unit length.
 * @param spread The half angle of the cone in degrees.
 * @param around A share from 0 to 1 of a full turn about the direction.
 * @param out A share from 0 to 1 of the way from the middle to the rim.
 * @return The direction of the pellet, of unit length.
 */
MoTechVec3 Arms_Spread(MoTechVec3 way, float spread, float around, float out) {
    const float lean = spread * DEGREES * sqrtf(out);
    const MoTechVec3 other = fabsf(way.y) < 0.9f ? motech_vec3(0.0f, 1.0f, 0.0f) : motech_vec3(1.0f, 0.0f, 0.0f);
    const MoTechVec3 side = motech_vec3_normalize(motech_vec3_cross(way, other));
    const MoTechVec3 up = motech_vec3_cross(side, way);
    const float turn = around * 360.0f * DEGREES;
    const MoTechVec3 off = motech_vec3_add(motech_vec3_scale(side, cosf(turn)), motech_vec3_scale(up, sinf(turn)));
    return motech_vec3_normalize(motech_vec3_add(motech_vec3_scale(way, cosf(lean)), motech_vec3_scale(off, sinf(lean))));
}

/**
 * Starts a flight.
 * @param shot The projectile.
 * @param from Where it starts.
 * @param way Its direction, of unit length.
 * @return The flight.
 */
ArmsFlight Arms_Launch(const Pack_Projectile *shot, MoTechVec3 from, MoTechVec3 way) {
    return (ArmsFlight){.place = from, .velocity = motech_vec3_scale(way, shot->speed), .left = shot->life, .bounces = shot->bounces};
}

/**
 * Turns a velocity toward a place, by an angle at most.
 * @param velocity The velocity.
 * @param toward The way to the place.
 * @param most The most it turns, in radians.
 * @return The velocity, as fast as before.
 */
static MoTechVec3 steer(MoTechVec3 velocity, MoTechVec3 toward, float most) {
    const float speed = motech_vec3_length(velocity);
    const MoTechVec3 now = motech_vec3_normalize(velocity), want = motech_vec3_normalize(toward);
    const float angle = acosf(fmaxf(-1.0f, fminf(1.0f, motech_vec3_dot(now, want))));
    if (speed <= 0.0f || motech_vec3_length(want) <= 0.0f)
        return velocity;
    if (angle <= most)
        return motech_vec3_scale(want, speed);
    MoTechVec3 side = motech_vec3_sub(want, motech_vec3_scale(now, motech_vec3_dot(now, want)));
    if (motech_vec3_length(side) < 1e-4f) /* right behind it: any side is as good */
        side = motech_vec3_cross(now, fabsf(now.y) < 0.9f ? motech_vec3(0.0f, 1.0f, 0.0f) : motech_vec3(1.0f, 0.0f, 0.0f));
    side = motech_vec3_normalize(side);
    return motech_vec3_scale(motech_vec3_add(motech_vec3_scale(now, cosf(most)), motech_vec3_scale(side, sinf(most))), speed);
}

/**
 * Steps a flight and leaves the old place in place, so that the caller sweeps from it.
 * @param flight The flight. Its velocity turns toward the target and falls by the gravity.
 * @param shot The projectile.
 * @param target The place it homes on, nullptr for none.
 * @param seconds The step.
 * @return Where it stands after the step when nothing stops it.
 */
MoTechVec3 Arms_Fly(ArmsFlight *flight, const Pack_Projectile *shot, const MoTechVec3 *target, float seconds) {
    flight->left -= seconds;
    if (target)
        flight->velocity = steer(flight->velocity, motech_vec3_sub(*target, flight->place), shot->turn_rate * DEGREES * seconds);
    flight->velocity.y -= shot->gravity * seconds;
    return motech_vec3_add(flight->place, motech_vec3_scale(flight->velocity, seconds));
}

/**
 * Lets a flight bounce off a wall.
 * @param flight The flight.
 * @param at Where it hit.
 * @param normal The normal of the wall, of unit length.
 * @return False when it has no bounce left. The flight then ends there.
 */
bool Arms_Bounce(ArmsFlight *flight, MoTechVec3 at, MoTechVec3 normal) {
    flight->place = at;
    if (flight->bounces == 0)
        return false;
    flight->bounces--;
    const float into = motech_vec3_dot(flight->velocity, normal);
    const MoTechVec3 away = into > 0.0f ? motech_vec3_scale(normal, -1.0f) : normal; /* a wall hit from behind */
    const MoTechVec3 turned = motech_vec3_sub(flight->velocity, motech_vec3_scale(normal, 2.0f * into));
    flight->velocity = motech_vec3_scale(turned, BOUNCE_KEEP);
    flight->place = motech_vec3_add(at, motech_vec3_scale(away, BOUNCE_LIFT));
    return true;
}

/**
 * Finds the point to aim at so that a projectile meets a moving target.
 * @param from The muzzle.
 * @param target Where the target stands.
 * @param velocity How it moves, metres in a second.
 * @param speed The speed of the projectile, 0 for a shot that arrives at once.
 * @param lead The share of the way to aim ahead, from 0 to 1.
 * @return The point.
 */
MoTechVec3 Arms_Lead(MoTechVec3 from, MoTechVec3 target, MoTechVec3 velocity, float speed, float lead) {
    if (speed <= 0.0f)
        return target;
    const float seconds = motech_vec3_length(motech_vec3_sub(target, from)) / speed;
    return motech_vec3_add(target, motech_vec3_scale(velocity, seconds * lead));
}

/**
 * Gives the damage of a splash.
 * @param mode The mode.
 * @param distance Metres from its middle to the body.
 * @return Health points, falling evenly to 0 at the radius.
 */
float Arms_Splash(const Pack_WeaponMode *mode, float distance) {
    if (!(mode->splash_radius > 0.0f) || distance >= mode->splash_radius)
        return 0.0f;
    return mode->splash_damage * (1.0f - fmaxf(distance, 0.0f) / mode->splash_radius);
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The clock of the engine: the monotonic clock less the time that loads took. A level or a model loads inside a
 * tick, and what it starts, such as the camera of a flyover, starts in that tick too. On the plain clock the next picture
 * would run the ticks of the whole load at once and what just began would race ahead. The clock moves once a picture and
 * stands still within it, so a load that is left out never turns it back. Only the thread of the frame loop calls these.
 */
#ifndef SYS_PLAY_CLOCK_H
#define SYS_PLAY_CLOCK_H

/**
 * Reads the clock, as MoTechEngineConfig.clock.
 * @param user Unused.
 * @return Seconds at the start of the picture, 0 before the first. They never go back.
 */
double Sys_PlaySeconds(void *user);

/**
 * Notes that the picture made last loaded something.
 */
void Sys_PlayClockLoaded(void);

/**
 * Begins a picture, before the engine reads the clock for it. After a picture that loaded, one period has passed on the
 * clock. After any other, all the time has, so a slow picture is still caught up.
 * @param period_ns Nanoseconds between two pictures, above 0.
 */
void Sys_PlayClockPicture(double period_ns);

#endif

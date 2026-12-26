#ifndef PORT_CAPTURE_H
#define PORT_CAPTURE_H

/* What the game tells the capture of a comparison run (code/client/cl_capture.h). Without one, Capture_FixedStep answers
 * 0 and the other calls do nothing. */

/* 1 while the run steps in lockstep: the flyover then advances by the frame time and not by the clock, and a tick waits
 * for the resource reads it started. */
int Capture_FixedStep(void);
/* Once per built frame. flyover is 1 while an arena flyover runs and seconds the position of its camera. playing is 1
 * while a match runs with no flyover and no freeze. drawn is 0 for a frame that had nothing to draw. */
void Capture_FrameBuilt(int flyover, float seconds, int playing, int drawn);
/* 1 while the frame just built leaves a still. */
int Capture_StillDue(void);
/* Fills a new player profile (400 bytes) from the badge seed. */
void Capture_SeedProfile(int slot, void *profile);

#endif

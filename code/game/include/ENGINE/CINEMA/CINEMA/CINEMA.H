#ifndef ENGINE_CINEMA_CINEMA_CINEMA_H
#define ENGINE_CINEMA_CINEMA_CINEMA_H
#include "TYPES.H"

struct ScreenRectangle;

void Cinema_AddMessage(const char *goal);
void Cinema_DrawSequenceOverlay(struct ScreenRectangle *view);
s32 Cinema_IsSequenceIdle(void);
#endif

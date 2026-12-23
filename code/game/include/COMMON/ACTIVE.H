#ifndef COMMON_ACTIVE_H
#define COMMON_ACTIVE_H
#include "TYPES.H"
struct Active;
typedef struct Active Active;



extern void Random_StartCaptureTheFlagMatch(void);


extern void Random_StartTeamMatch(void);


struct Active;
struct Active {
    u8 recorded; /* +0x00: nonzero when finishing the level is recorded per save slot */
    char pad1[0x21 - 1];
    u8 score;
    u8 limit;
    u8 other;
    u8 time;
};

extern void Random_StartFragTagMatch(void);

extern void Random_StartIndividualMatch(void);



#if defined(__has_include)
#endif
#endif

#ifndef ENGINE_GREGION_GREGION_SHIFTCOLORHUE_H
#define ENGINE_GREGION_GREGION_SHIFTCOLORHUE_H
#include "TYPES.H"

void Gregion_DarkenColor(unsigned char percent, unsigned char r, unsigned char g, unsigned char b, unsigned char *outR, unsigned char *outG, unsigned char *outB);
void Gregion_ShiftColorHue(u8 hue, u8 red_arg, u8 green_arg, u8 blue_arg, void *red_out, void *green_out, void *blue_out);
#endif

#ifndef PORT_DISABLED_TEXT_H
#define PORT_DISABLED_TEXT_H

/* The ink of a disabled menu line, as the 5-bit red, green and blue the font's brightest pixel is scaled to
 * (RGBA5551 channels, each 0 to 31). The glyph palette keeps the font's own brightness ramp and only changes the
 * hue of its peak, so a tint is the whole of the look. */
typedef struct DisabledTextTint {
    int red;
    int green;
    int blue;
} DisabledTextTint;

/* Warm grey: the Original edition's disabled line. */
#define DISABLED_TEXT_TINT_ORIGINAL ((DisabledTextTint){28, 27, 25})
/* Cool silver: the Enhanced edition's disabled line. */
#define DISABLED_TEXT_TINT_ENHANCED ((DisabledTextTint){28, 30, 31})

#endif

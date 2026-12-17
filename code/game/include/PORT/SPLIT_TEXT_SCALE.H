#ifndef PORT_SPLIT_TEXT_SCALE_H
#define PORT_SPLIT_TEXT_SCALE_H
/* Enhanced edition only (RAGE_NATIVE_SETTINGS). The cartridge sizes HUD text, names and sprite numbers by the
   panel's own width and height ratios (width / 320, height / 240), so a half height or half width panel draws
   its glyphs stretched (measured against the cartridge). One scale for both
   axes keeps the full screen glyph aspect and is never larger than the cartridge's size on either axis. */
static inline float SplitText_Uniform(float sx, float sy)
{
    return sx < sy ? sx : sy;
}
#endif

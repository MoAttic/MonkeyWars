/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pictures of pack weapons on the HUD. A picture loads on its first use and stays. One that does not decode hides
 * its weapon and draws nothing.
 */
#include "ONSCRN/PACK_PICTURE.H"

#include <stdlib.h>

#include "ONSCRN/HUD_DRAW.H"
#include "PORT/GAME_FAIL.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "assets/pack_texture.h"
#include "motech/status.h"

typedef struct Picture {
    s32 number;
    Pack_Image image; /* empty when it did not load */
} Picture;

static Picture *s_pictures;
static size_t s_count, s_room;

/**
 * Finds a picture and loads it on its first use.
 * @param number The picture number.
 * @return The image, empty when it did not load.
 */
static const Pack_Image *image_of(s32 number) {
    for (size_t i = 0; i < s_count; ++i) {
        if (s_pictures[i].number == number)
            return &s_pictures[i].image;
    }
    if (s_count == s_room) {
        const size_t room = s_room == 0 ? 32 : s_room * 2;
        Picture *grown = realloc(s_pictures, room * sizeof *grown);
        if (grown == NULL)
            G_Fatal("Pictures: no memory for %zu pack pictures", room);
        s_pictures = grown;
        s_room = room;
    }
    Picture *picture = &s_pictures[s_count++];
    *picture = (Picture){.number = number};
    const char *path = Pack_ArsenalPicture((int)number);
    const int status = path == NULL ? MOTECH_ERR_NOT_FOUND : Pack_ImageLoad(Geometry_ModelsVfs(), path, &picture->image);
    if (status != MOTECH_OK) {
        picture->image = (Pack_Image){0};
        Pack_ArsenalHide(PACK_WEAPON_FIRST + (int)(number - PACK_PICTURE_FIRST) / PACK_PICTURE_COUNT, "a picture of it does not decode");
    }
    return &picture->image;
}

/**
 * Gives the size a picture is drawn at.
 * @param picture The picture number.
 * @param width Receives the width, 0 for a picture that does not load.
 * @param height Receives the height.
 */
void PackPicture_Size(s32 picture, s32 *width, s32 *height) {
    const Pack_Image *image = image_of(picture);
    const uint32_t longest = image->width > image->height ? image->width : image->height;
    *width = longest == 0 ? 0 : (s32)(image->width * PACK_PICTURE_SIDE / longest);
    *height = longest == 0 ? 0 : (s32)(image->height * PACK_PICTURE_SIDE / longest);
}

/**
 * Draws a picture as OnScreen_DrawSpriteResource draws a sprite.
 * @param picture The picture number.
 * @param x Left edge in reference pixels.
 * @param y Top edge.
 * @param scaleX Scale of the width.
 * @param scaleY Scale of the height.
 * @param rgba Tint, red in the top byte.
 * @return 1, or 0 for a picture that does not load.
 */
s32 PackPicture_Draw(s32 picture, f32 x, f32 y, f32 scaleX, f32 scaleY, u32 rgba) {
    const Pack_Image *image = image_of(picture);
    s32 width = 0, height = 0;
    PackPicture_Size(picture, &width, &height);
    if (width == 0 || height == 0)
        return 0;
    const f32 wide = (f32)width * scaleX * Hud_TextAspectScale(), tall = (f32)height * scaleY;
    Hud_Image(image->rgba, (int)image->width, (int)image->height, x, y, x + wide, y + tall, 0.0f, 0.0f, 1.0f, 1.0f, rgba);
    return 1;
}

/**
 * Releases every loaded picture.
 */
void PackPicture_Shutdown(void) {
    for (size_t i = 0; i < s_count; ++i)
        Pack_ImageFree(&s_pictures[i].image);
    free(s_pictures);
    s_pictures = NULL;
    s_count = s_room = 0;
}

#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include <stddef.h>
#include "TYPES.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/GFX.H"
#include "gbi.h"
#include "GFX/TEXTURE_TILE_TYPES.H"
#include "include_asm.h"

/* Text_DrawTileGrid.CPP */
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 11
extern Gfx *g_displayListCursor;
#endif

void OnScreen_GetImageEntry(OnScreenImageTableView **handle, s32 index, void **out, u8 *tag);
void OnScreen_DrawScaledIntensityTexture(void *pTexture, f32 XPos, f32 YPos, int TextureWidth, int TextureHeight, f32 ScaleX, f32 ScaleY);
void OnScreen_DrawIntensityTexture(void *pTexture, int XPos, int YPos, int TextureWidth, int TextureHeight);
void OnScreen_DrawScaledMaskedImage(void *pTexture, void *pOpacity, float XPos, float YPos, int TextureWidth, int TextureHeight, float ScaleX, float ScaleY);
void OnScreen_DrawTextureWithOpacity(void *pTexture, void *pOpacity, int XPos, int YPos, int TextureWidth, int TextureHeight);

#if RAGE_NATIVE_SETTINGS
void Text_DrawTileGrid(void *handle, s32 index, s32 initialX, s16 initialY, f32 scaleX, f32 scaleY, s32 scaled);
void Text_DrawTileGridF(void *handle, s32 index, f32 initialX, f32 initialY, f32 scaleX, f32 scaleY, s32 scaled) {
    void *resource;
    u8 intensity;
    TextureTileGrid *grid;
    if (!scaled) {
        Text_DrawTileGrid(handle, index, (s32)initialX, (s16)initialY, scaleX, scaleY, 0);
        return;
    }
#if __SIZEOF_POINTER__ > 4
    gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 28
    gDPPipeSync(g_displayListCursor++);
#endif
    if (handle != NULL) {
        OnScreen_GetImageEntry(handle, index, &resource, &intensity);
        grid = resource;
        if (grid != NULL) {
            TextureTileGrid *branchGrid = grid;
            TextureTileBlock *tile = (TextureTileBlock *)branchGrid->blocks;
            u32 width, height = 0;
            f32 x, y = initialY, column, row = (f32)branchGrid->rows, startX = initialX;
            if (intensity != 0) {
                while (row-- != 0.0f) {
                    column = (f32)branchGrid->columns;
                    x = startX;
                    while (column-- != 0.0f) {
                        height = tile->height;
                        width = tile->width;
                        OnScreen_DrawScaledIntensityTexture(tile->pixels, x, y, width, height, scaleX, scaleY);
                        x += (f32)width * scaleX;
                        tile = (TextureTileBlock *)((u8 *)tile + ((width * height >> 1)));
                        tile++;
                    }
                    y += (f32)height * scaleY;
                }
            } else {
                while (row-- != 0.0f) {
                    column = (f32)branchGrid->columns;
                    x = startX;
                    while (column-- != 0.0f) {
                        height = tile->height;
                        width = tile->width;
                        OnScreen_DrawScaledMaskedImage(tile->pixels, tile->pixels + width * height * 2, x, y, width, height, scaleX, scaleY);
                        x += (f32)width * scaleX;
                        tile = (TextureTileBlock *)((u8 *)tile + (width * height * 2 + (width * height >> 1)));
                        tile++;
                    }
                    y += (f32)height * scaleY;
                }
            }
        }
    }
}
#endif
#line 19
void Text_DrawTileGrid(void *handle, s32 index, s32 initialX, s16 initialY, f32 scaleX, f32 scaleY, s32 scaled) {
    void *resource;
    u8 intensity;
    TextureTileGrid *grid;
#if __SIZEOF_POINTER__ > 4
    gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 23
    gDPPipeSync(g_displayListCursor++);
#endif
    if(handle != NULL) {
        OnScreen_GetImageEntry(handle,index,&resource,&intensity);
        grid=resource;
        if(grid != NULL) {
            if(intensity != 0) {
                if(scaled != 0) {
                    TextureTileGrid *branchGrid=grid;
                    TextureTileBlock *tile;
                    u32 width, height;
                    f32 x, y, column, row, startX;
                    y=(f32)initialY;
                    tile=(TextureTileBlock *)branchGrid->blocks;
                    height=0;
                    row=(f32)branchGrid->rows;
                    startX=(f32)(s16)initialX;
                    while(row-- != 0.0f) {
                        column=(f32)branchGrid->columns;
                        x=startX;
                        while(column-- != 0.0f) {
                            height=tile->height;
                            width=tile->width;
                            OnScreen_DrawScaledIntensityTexture(tile->pixels,x,y,width,height,scaleX,scaleY);
                            x+=(f32)width*scaleX;
                            tile=(TextureTileBlock *)((u8 *)tile+((width*height>>1)));
                            tile++;
                        }
                        y+=(f32)height*scaleY;
                    }
                }
                else {
                    TextureTileGrid *branchGrid=grid;
                    TextureTileBlock *tile;
                    u32 width,height;
                    s32 x,column,row;
                    s16 y;
                    y=initialY;
                    tile=(TextureTileBlock *)branchGrid->blocks;
                    height=0;
                    row=branchGrid->rows;
                    row--;
                    while(row != -1) {
                        column=branchGrid->columns;
                        column--;
                        x=(s16)initialX;
                        while(column != -1) {
                            width=tile->width;
                            height=tile->height;
                            OnScreen_DrawIntensityTexture(tile->pixels,x,y,width,height);
                            x+=width;
                            tile=(TextureTileBlock *)((u8 *)tile+((width*height>>1)));
                            tile++;
                            --column;
                        }
                        y=(s16)(y+height);
                        --row;
                    }
                }
            }
            else {
                if(scaled != 0) {
                    TextureTileGrid *branchGrid=grid;
                    TextureTileBlock *tile;
                    u32 width, height;
                    f32 x, y, column, row, startX;
                    y=(f32)initialY;
                    tile=(TextureTileBlock *)branchGrid->blocks;
                    height=0;
                    row=(f32)branchGrid->rows;
                    startX=(f32)(s16)initialX;
                    while(row-- != 0.0f) {
                        column=(f32)branchGrid->columns;
                        x=startX;
                        while(column-- != 0.0f) {
                            height=tile->height;
                            width=tile->width;
                            OnScreen_DrawScaledMaskedImage(tile->pixels,tile->pixels+width*height*2,x,y,width,height,scaleX,scaleY);
                            x+=(f32)width*scaleX;
                            tile=(TextureTileBlock *)((u8 *)tile+(width*height*2+(width*height>>1)));
                            tile++;
                        }
                        y+=(f32)height*scaleY;
                    }
                }
                else {
                    TextureTileGrid *branchGrid=grid;
                    TextureTileBlock *tile;
                    u32 width,height;
                    s32 x,column,row;
                    s16 y;
                    y=initialY;
                    tile=(TextureTileBlock *)branchGrid->blocks;
                    height=0;
                    row=branchGrid->rows;
                    row--;
                    while(row != -1) {
                        column=branchGrid->columns;
                        column--;
                        x=(s16)initialX;
                        while(column != -1) {
                            width=tile->width;
                            height=tile->height;
                            OnScreen_DrawTextureWithOpacity(tile->pixels,tile->pixels+width*height*2,x,y,width,height);
                            x+=width;
                            tile=(TextureTileBlock *)((u8 *)tile+(width*height*2+(width*height>>1)));
                            tile++;
                            --column;
                        }
                        y=(s16)(y+height);
                        --row;
                    }
                }
            }
            Cache_MarkResourceInUse(0,handle);
        }
    }
}

/* 800CB384.CPP */

/* 800CB380.CPP */
/* ROM-grounded data: src/g_OnScreen_DrawStatusBarsConstantWords_TextDrawtilegrid.c */
const float g_OnScreen_DrawStatusBarsConstantWords[1] = {
    0.7f,
};

/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_MODEL_CAPTURE_H
#define R_MODEL_CAPTURE_H
/* The load time model converter. A model pack holds its vertices (section 0: an eight byte header, then 16 byte vertex
 * records: position s16 x3, a flag, texture coordinates s16 x2 in s10.5, then colour or normal bytes x4) and its parts
 * (section 2: one pack per part, whose section 0 is the part's material record and section 1 its packed command bytes).
 * Geometry_ExpandModelCommands turns the packed commands into guest display lists. This module reads the same bytes into
 * one native mesh instead, so the game can submit the model with R_Draw and no display list opcode at run time.
 *
 * The packed commands, as Geometry_ExpandModelCommands reads them (bytes, big end first in each pair):
 *   0x80 set: one triangle, three 5 bit vertex slots in bits 10 to 14, 5 to 9 and 0 to 4 of the pair. A second pair
 *             with 0x80 set right after it is a second triangle.
 *   0x20: a vertex load of n (low 5 bits of the pair, 0 meaning 32) records into the slots from bits 5 to 9. The records
 *         are the model's next ones: the loads of all parts walk section 0 once, in order.
 *   0x40: a bone select, the byte after the tag naming the 64 byte matrix the loads that follow are posed by.
 *   0x60: a texture coordinate change of the slot in the tag's low 5 bits, to the s (high half) and t (low half) of the
 *         four bytes after the tag, in the units the vertex transform leaves (already scaled).
 *   0x00: the end of the part.
 * A vertex is posed by the bone selected when it loads, so one triangle can join vertices of two bones (a skinned seam).
 * The mesh keeps the bone of each vertex, and R_CaptureModelSkin poses the whole mesh on the CPU for a frame's bones.
 *
 * It fails closed: a slot read before any load, a load past the records, or a command that runs off its bytes stops the
 * decode with false. Nothing here has a fixed count. */
#include "renderer/r_draw.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int16_t pos[3];
    int16_t st[2];      /* s10.5 */
    uint8_t color[4];   /* colour, or the normal and alpha of a lit material */
    uint16_t bone;      /* the matrix selected when the vertex loaded, 0 before any */
    uint8_t st_final;   /* 1: st came from a texture coordinate change and is already scaled */
    uint32_t record;    /* the section 0 record the vertex loaded from, so another vertex buffer can stand in */
} R_CaptureModelVertex;

typedef struct {
    const uint8_t *material;  /* the part's material record (section 0 of the part pack), borrowed from the pack */
    size_t material_bytes;
    const uint8_t *list;      /* the part's expanded display list (section 1 of the expanded part pack), when kept */
    uint32_t first_index;     /* the part's triangles are indices [first_index, first_index + index_count) */
    uint32_t index_count;
} R_CaptureModelPart;

typedef struct {
    R_CaptureModelVertex *vertices;
    size_t vertex_count;
    uint32_t *indices;        /* triangle list into vertices */
    size_t index_count;
    R_CaptureModelPart *parts;
    size_t part_count;
    uint32_t bone_count;      /* one more than the highest bone a vertex uses, 0 when none was selected */
    size_t records_used;      /* section 0 records the loads consumed */
} R_CaptureModel;

/* What stopped a decode, for the caller's report. */
typedef enum {
    R_CAPTURE_MODEL_OK = 0,
    R_CAPTURE_MODEL_BAD_PACK,      /* a section offset or count that does not fit the pack */
    R_CAPTURE_MODEL_UNLOADED_SLOT, /* a triangle or texture coordinate change named a slot no load filled */
    R_CAPTURE_MODEL_PAST_RECORDS,  /* a load reached past the last vertex record */
    R_CAPTURE_MODEL_TRUNCATED,     /* a command ran off the end of its bytes */
    R_CAPTURE_MODEL_UNKNOWN_TAG,   /* a tag with none of 0x80, 0x60 set and not the end */
    R_CAPTURE_MODEL_NO_MEMORY
} R_CaptureModelError;

/* A section of a pack ({count, offsets...} in host words, each offset from the pack's start, then a closing offset).
 * pack_bytes bounds the pack. A last section with no closing offset (zero or not past its start) runs to pack_bytes.
 * False when the index or the section does not fit. */
bool R_CaptureModelPackSection(const uint8_t *pack, size_t pack_bytes, uint32_t index, const uint8_t **data, size_t *bytes);

/* Decodes one part's packed commands into the mesh, reading records from *record (advanced past every load). The part's
 * material is not read here. */
R_CaptureModelError R_CaptureModelDecodePart(const uint8_t *commands, size_t command_bytes, const uint8_t *records,
                                      size_t record_count, size_t *record, R_CaptureModel *model);

/* Decodes a whole model pack of pack_bytes (the unpacked pack Geometry_ExpandModelCommands reads, sections 0 and 2) into
 * model, which starts zeroed. On an error model holds nothing. Free with R_CaptureModelFree. */
R_CaptureModelError R_CaptureModelDecode(const uint8_t *pack, size_t pack_bytes, R_CaptureModel *model);
void R_CaptureModelFree(R_CaptureModel *model);

/* A guest matrix record (64 bytes: the 16 integer halves then the 16 fraction halves, as 32 bit host words, two entries a
 * word with the first in the high half) as 16 floats, row major in the guest's row vector convention. */
void R_CaptureModelMatrixFromFixed(const uint8_t record[64], float out[16]);

/* Poses every vertex by its bone: out[i] is the vertex position as a row vector times bones[bone] (16 floats each, row
 * major, row vector convention, the translation in the last row). A vertex whose bone is past bone_count keeps its
 * position. Returns the count written, the model's vertex count. */
size_t R_CaptureModelSkin(const R_CaptureModel *model, const float (*bones)[16], size_t bone_count, float (*out)[3]);

/* The picture of a texture frame the game holds: the four info bytes (format, a byte, log2 width, log2 height), the
 * frame's bytes and the palette's bytes (NULL when the pack holds no such palette), as Textload_LoadTextureFrame finds
 * them. True with a malloc'd RGBA picture of width by height, rows top to bottom, that the caller frees. The boot sets
 * the installer's PNG files (packaging/native/inst_texture_pack.h): no texture format is decoded at run time. */
typedef bool (*R_CaptureTextureLookup)(void *user, const uint8_t info[4], const uint8_t *frame, size_t frame_size,
                                    const uint8_t *palette, size_t palette_size, uint32_t *width, uint32_t *height,
                                    uint8_t **rgba);
/* Sets the lookup the material capture asks for a texture's picture. NULL clears it: then no textured material builds. */
void R_CaptureModelSetTextureLookup(R_CaptureTextureLookup lookup, void *user);

/* The texture coordinate frame of a part's draw: the image size the coordinates are measured on and the G_TEXTURE scale
 * (0.16 fixed point, 65536 is one) the loads are made under. */
typedef struct {
    float width, height;
    uint32_t scale_s, scale_t;
} R_CaptureTexFrame;

/* Builds the native draw of one part. vertices gets model->vertex_count entries: the posed positions (posed, as
 * R_CaptureModelSkin writes them, or the rest positions when NULL), the colour bytes over 255, and the texture coordinates
 * on tex (scaled by its G_TEXTURE scale unless the vertex carries a changed, already scaled coordinate). indices gets the
 * part's index_count entries. The draw borrows both and gets material and identity matrices; the caller sets its matrices,
 * fog, lighting and clip. False for a bad part or an empty one. */
bool R_CaptureModelPartDraw(const R_CaptureModel *model, size_t part, const float (*posed)[3], const R_CaptureTexFrame *tex,
                          R_MaterialHandle material, R_Vertex *vertices, uint32_t *indices, R_Draw *draw);

/* The colour combiner Geometry_SetCombineMode(mode) selects, as the renderer's own N64 combiner: sets state's combiner
 * mode to R_COMBINER_GUEST, both cycles' selectors (a, b, c and d of colour then alpha, as gDPSetCombineLERP names them)
 * and two_cycle. The detail texture modes (5, 12, 35, 36, 37) take their look at level of detail fraction 0, the texel
 * alone, and modes 26 and 27 read their second texel as the first, the one texture their materials load. False, leaving
 * state as it was, for a mode past the game's table. */
bool R_CaptureModelCombineMode(uint32_t mode, R_DrawState *state);
/* The number of combine modes the game's table holds. */
enum { R_CAPTURE_MODEL_COMBINE_MODES = 42 };

/* The depth and blend a render mode word selects (gDPSetRenderMode's two cycle words or'ed), as the native path has always
 * read them: depth tested on Z_CMP and written on Z_UPD for the opaque and interpenetrating z modes, alpha blended under
 * FORCE_BL. zbuffer false (the geometry mode's G_ZBUFFER off) tests and writes nothing. */
void R_CaptureModelRenderMode(uint32_t mode_word, bool zbuffer, R_DrawState *state);

/* ---- the material the game's own material code chose, captured for the native part draw.
 * Geometry_SetupMaterial decides a part's look through Geometry_SetCombineMode, Geometry_SetModePreset, the texture frame
 * loader and its primitive and environment colours. Each of those also reports its choice here, so the native draw takes
 * exactly the game's decision without a display list. The state lives on the game thread that builds the frame.
 * The gbi.h command macros report every other mode, primitive colour and environment colour command the game writes
 * (R_CaptureOtherMode, R_CapturePrim, R_CaptureEnv), wherever it writes them. The R_CaptureMaterial forms set the
 * same state for a draw the game makes natively with no command at all. */
void R_CaptureMaterialCombine(uint32_t mode);
void R_CaptureMaterialRender(uint32_t c1, uint32_t c2);
void R_CaptureMaterialPrim(uint32_t r, uint32_t g, uint32_t b, uint32_t a);
void R_CaptureMaterialEnv(uint32_t r, uint32_t g, uint32_t b, uint32_t a);
/* An other mode command: G_SETOTHERMODE_L or _H, the shift and length of the field it sets and its bits in place. The low
 * word's render mode (bits 3 and up) becomes the capture's render mode. */
void R_CaptureOtherMode(unsigned int cmd, unsigned int sft, unsigned int len, unsigned int data);
/* A primitive or environment colour command's colour word, red in the high byte. */
void R_CapturePrim(unsigned int rgba);
void R_CaptureEnv(unsigned int rgba);
/* The texture frame the part samples: its texture pack, the frame and palette, and the G_TX wrap flags of s and t. */
void R_CaptureMaterialTexture(const void *pack, uint32_t frame, uint32_t palette, uint32_t wrap_s, uint32_t wrap_t);
void R_CaptureMaterialUntextured(void);
/* The G_TEXTURE scale of the loads that follow (0.16 fixed point). */
void R_CaptureMaterialScale(uint32_t scale_s, uint32_t scale_t);
/* The lights a lit model is shaded by, as Geometry_ApplyMaterialLighting loads them: the ambient record (colour bytes) and
 * one directional record (colour bytes, then the direction as three signed bytes at offset 8). Both NULL forgets them
 * (a model with no lights). */
void R_CaptureMaterialLights(const void *ambient, const void *directional);
/* A texture handed over as I8 pixels (width by height, the intensity in every channel), clamped: the ground shadow's
 * mask, which the game loads from its own bytes and not from a texture pack. */
void R_CaptureMaterialIntensity(const void *texels, uint32_t width, uint32_t height);
/* Whether the draws that follow test and write depth at all (the geometry mode's G_ZBUFFER). On by default. */
void R_CaptureMaterialZbuffer(bool on);
/* Starts a part's capture: nothing chosen yet. */
void R_CaptureMaterialBegin(void);

typedef struct {
    R_MaterialHandle material;
    R_CaptureTexFrame tex;
    float prim[4], env[4];
} R_CaptureMaterial;
/* The registered material of the capture. False when the capture chose something the native path does not model (a
 * combine mode past the table, a texture the lookup has no picture for, no combine mode at all): the caller keeps the
 * part's display list. The texture of a pack, frame and palette is looked up once and kept. */
bool R_CaptureMaterialBuild(R_CaptureMaterial *out);

/* ---- the view the game loaded for the draws that follow, captured where it loads it.
 * The gbi.h command macros report every load as the game writes it: a matrix (64 byte fixed point record, projection or
 * modelview, loaded or multiplied), a viewport (16 byte record, scale then translate, s16 x4 each, quarter pixels), a
 * scissor (quarter pixels) and the width of the colour image they are measured on (the menu surface 284 by 222, any
 * other 4:3). R_CaptureViewProjection loads a projection record directly, and R_CaptureViewReset forgets the view (the
 * start of a frame). */
void R_CaptureMatrix(const void *record, unsigned int param);
void R_CaptureViewport(const void *record);
void R_CaptureScissor(unsigned int ulx, unsigned int uly, unsigned int lrx, unsigned int lry);
void R_CaptureColorImage(unsigned int width);
void R_CaptureViewProjection(const void *record);
void R_CaptureViewReset(void);
/* The modelview record (64 byte fixed point) the game loaded for the loose triangles that follow, such as a particle's
 * quad. */
void R_CaptureViewModelview(const void *record);

/* Draws index_count indices into count vertex records (16 byte records as section 0 holds them) natively, posed by the
 * captured modelview, with the captured material, scale and view, and returns the stored draw's id for the caller to
 * queue. The texture coordinates take the captured G_TEXTURE scale. 0 when no modelview or projection is loaded, the
 * material is not modelled, or a kept list is being recorded. */
uint64_t R_CaptureModelSubmitVertices(const void *records, uint32_t count, const uint16_t *indices, uint32_t index_count);

/* A run of vertex records and the matrix record (64 byte fixed point modelview) they are posed by: NULL for the captured
 * modelview. The game loads one run, changes the matrix and loads the next into the following slots, as a ribbon joins
 * two posed rows. */
typedef struct {
    const void *records;
    uint32_t count;
    const void *matrix;
} R_CaptureVertexRun;
/* R_CaptureModelSubmitVertices over runs laid one after another: index k names the k-th record across all runs. */
bool R_CaptureApplyView(R_Draw *draw);
uint64_t R_CaptureRibbon(const void *first, const void *second, const void *m0, const void *m1,
                         uint32_t count, bool closed);

uint64_t R_CaptureModelSubmitRuns(const R_CaptureVertexRun *runs, uint32_t run_count, const uint16_t *indices,
                                  uint32_t index_count);

/* While the game records a display list it keeps and plays again on later frames (the scene cache, the scene's object
 * lists), on is set: R_CaptureModelSubmitPart then draws nothing native, so every part writes its display list call into
 * the kept list and each replay draws it. A native draw is one frame's and would be missing from every replay. Calls
 * nest. */
void R_CaptureModelRecording(bool on);

/* A kept list of native part draws beside a kept display list (the scene cache). Between R_CaptureReplayBegin and
 * R_CaptureReplayEnd every part the game submits keeps its display list call, so the kept display list stays whole, and
 * joins the replay of key with the material and lights chosen when it was recorded. Each frame R_CaptureReplaySubmit draws
 * the replay at the list place at, with the view loaded now, and returns the draws made. It returns 0, drawing nothing,
 * when the replay is not whole (a part the native path could not draw when it was recorded), a part's model is no longer
 * kept, or no projection is loaded: the caller then plays the kept display list. A new begin of the same key replaces
 * the replay. */
void R_CaptureReplayBegin(const void *key);
void R_CaptureReplayEnd(void);
size_t R_CaptureReplaySubmit(const void *key, const void *at);

/* Draws part of the model kept for expanded natively with the captured material and view, and returns the stored draw's
 * id (R_RenderSubmitDraw) for the caller to queue at its list place (R_QueueDraw). bones are the
 * part's matrix records (64 byte fixed point modelview records, the camera already in them), bone_count of them: one
 * record poses every vertex whatever bone it names, and 0 reads as many records as the model selects (the game's matrix
 * array of segment 1). A part is lit when lit is set or lights were captured for its model: its colour bytes are then a
 * signed normal, and each vertex is shaded on the CPU as the RSP does, the ambient plus the directional colour times
 * the clamped cosine of the posed normal and the light direction. Returns 0, and the caller keeps the part's display
 * list, when no model or projection is kept, a lit part has no captured lights, the material is not modelled, or the
 * model selects a bone past bone_count. */
/* vertex_base, when not NULL, is another vertex buffer laid out as section 0 (an eight byte header, then the records): the
 * part's positions and colours come from its records (a baked lit copy, or the game's own moved vertices), and its
 * triangles, bones and texture coordinates from the model. */
uint64_t R_CaptureModelSubmitPart(const void *expanded, uint32_t part, const void *bones, uint32_t bone_count,
                                       bool lit, const void *vertex_base);
/* R_CaptureModelSubmitPart for the part whose expanded display list is list (the batched draws of
 * Geometry_DrawMaterialGroups hold a part by its list). 0 when no kept model has a part with that list. */
uint64_t R_CaptureModelSubmitList(const void *list, const void *bones, uint32_t bone_count, bool lit,
                                  const void *vertex_base);

/* ---- the models of the running game, kept from load time to draw time.
 * Geometry_ExpandModelCommands replaces a packed model with its expanded pack (the same sections, each part's commands
 * now a guest display list and its material record the 32 byte MeshMaterial). At that moment it hands both to
 * R_CaptureModelRemember, which decodes the packed commands and keeps the mesh for the expanded pack, its part
 * materials pointing at the expanded records. A draw finds the mesh by the expanded pack. The entry also keeps a check of
 * the expanded pack's bytes, so an address the resource cache reuses for other bytes finds nothing and never a stale mesh.
 * Both read a pack's size from its own closing offset. Thread safe. */

/* Decodes packed and keeps the mesh for expanded. False when packed does not decode (the game keeps its display lists)
 * or memory ran out. A second call for the same expanded pack replaces the first. */
bool R_CaptureModelRemember(const void *packed, const void *expanded);
/* The mesh kept for expanded, or NULL. It stays valid until the next remember of the same address or the reset. */
const R_CaptureModel *R_CaptureModelFind(const void *expanded);
/* Models kept. */
size_t R_CaptureModelCount(void);
/* Drops every kept model (a run's end, and between unit tests). */
void R_CaptureModelReset(void);

#ifdef __cplusplus
}
#endif
#endif

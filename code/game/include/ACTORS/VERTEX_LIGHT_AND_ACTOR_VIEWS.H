#ifndef ACTORS_VERTEX_LIGHT_AND_ACTOR_VIEWS_H
#define ACTORS_VERTEX_LIGHT_AND_ACTOR_VIEWS_H
#include "TYPES.H"
typedef struct Vertex38 { s16 px, py, pz; u16 flags; s16 s, t; s8 x, y, z; u8 alpha; } Vertex38;
typedef struct Vertices38 { s32 stride, count; Vertex38 vertices[1]; } Vertices38;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

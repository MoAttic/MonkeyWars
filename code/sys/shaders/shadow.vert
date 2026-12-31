/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The vertex stage of a depth picture: a body as its light sees it, or the scene as the eye sees it. The prologue in front of it gives the version line and the
 * placement macros. */
RW_VERTEX_IN(0) vec3 position;
RW_VERTEX_IN(2) vec2 uv;
RW_UNIFORM_BLOCK(1, 0) Tile {
    mat4 to_clip;
} tile;
RW_VARYING_OUT(0) vec2 vertex_uv;
void main() {
    vec4 clip = tile.to_clip * vec4(position, 1.0);
    gl_Position = RW_CLIP_TILE(clip);
    vertex_uv = uv;
}

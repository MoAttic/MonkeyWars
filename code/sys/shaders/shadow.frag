/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The fragment stage of a depth picture. It writes only depth, and a texel that the surface leaves out is not there. */
RW_VARYING_IN(0) vec2 vertex_uv;
RW_SAMPLER(2, 0) sampler2D color_texture;
RW_UNIFORM_BLOCK(3, 0) Cut {
    vec4 cut; /* x the least alpha that casts, z and w the tile shift scale of s and t */
} material;
void main() {
    if (RW_SAMPLE(color_texture, vertex_uv * material.cut.zw).a < material.cut.x) discard;
}

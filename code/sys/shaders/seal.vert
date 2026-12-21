// SPDX-License-Identifier: GPL-3.0-or-later
// The world seal's full screen triangle (sys_world_seal.h): three vertices from the vertex index, no vertex buffer. The
// prologue in front of this body gives the version line and the vertex index.

void main()
{
    vec2 corner = vec2(float((RW_VERTEX_INDEX << 1) & 2), float(RW_VERTEX_INDEX & 2));
    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
}

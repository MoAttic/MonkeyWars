#version 450
// SPDX-License-Identifier: GPL-3.0-or-later
// The world seal's full screen triangle (sys_world_seal.h): three vertices from the vertex index, no vertex buffer.

void main()
{
    const vec2 corner = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
}

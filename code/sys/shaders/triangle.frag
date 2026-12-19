/* SPDX-License-Identifier: GPL-3.0-or-later */
#version 450
layout(location = 0) in vec4 vertex_color;
layout(location = 1) in vec2 vertex_uv;
layout(location = 2) in float vertex_depth;
layout(location = 3) in float vertex_fog;
layout(set = 2, binding = 0) uniform sampler2D color_texture;
layout(set = 3, binding = 0, std140) uniform Material {
    vec4 parameters;
    vec4 fog_color;
    vec4 combiner;
} material;
layout(location = 0) out vec4 output_color;
/* The N64's three point filter, as the interpreter has it. The sampler is by point when this runs. */
vec4 three_point_tap(vec2 coord, vec2 off, vec2 size) { return texture(color_texture, coord - off / size); }
vec4 filter3point(vec2 coord) {
    vec2 size = vec2(textureSize(color_texture, 0));
    vec2 offset = fract(coord * size - vec2(0.5));
    offset -= step(1.0, offset.x + offset.y);
    vec4 c0 = three_point_tap(coord, offset, size);
    vec4 c1 = three_point_tap(coord, vec2(offset.x - sign(offset.x), offset.y), size);
    vec4 c2 = three_point_tap(coord, vec2(offset.x, offset.y - sign(offset.y)), size);
    return c0 + abs(offset.x) * (c1 - c0) + abs(offset.y) * (c2 - c0);
}
/* A glyph, as the guest's 2D enhance pass draws it (OnScreen_DrawScaledIntensityTexture under combiner mode 26): the
 * intensity image is the coverage of the vertex colour, read with sharp bilinear sampling, over a soft drop shadow from
 * two taps behind and left of it. Sampling and shadow are the guest shader's n64cSample2DClean, n64cSample2DAlphaSmooth
 * and n64cSample2DDropShadow on a clamped image. The result is premultiplied (colour times coverage, then the covered
 * alpha), so one R_BLEND_PREMULTIPLIED draw gives the guest's colour over its shadow. */
float glyph_alpha_smooth(vec2 uv, vec2 size) {
    vec2 p = clamp(uv, 0.0, 1.0) * size - vec2(0.5);
    vec2 i0 = floor(p);
    vec2 f = p - i0;
    vec2 w = smoothstep(vec2(0.16), vec2(0.84), f);
    vec2 t00 = clamp((i0 + vec2(0.5)) / size, 0.0, 1.0);
    vec2 t11 = clamp((i0 + vec2(1.5)) / size, 0.0, 1.0);
    float a00 = textureLod(color_texture, vec2(t00.x, t00.y), 0.0).a;
    float a10 = textureLod(color_texture, vec2(t11.x, t00.y), 0.0).a;
    float a01 = textureLod(color_texture, vec2(t00.x, t11.y), 0.0).a;
    float a11 = textureLod(color_texture, vec2(t11.x, t11.y), 0.0).a;
    return mix(mix(a00, a10, w.x), mix(a01, a11, w.x), w.y);
}
vec4 glyph_color() {
    vec2 size = max(vec2(textureSize(color_texture, 0)), vec2(1.0));
    vec2 uv = clamp(vertex_uv, 0.0, 1.0);
    vec2 p = uv * size - vec2(0.5);
    vec2 i0 = floor(p);
    vec2 f = p - i0;
    vec2 fw = max(fwidth(p), vec2(1e-4));
    vec2 edge = clamp(fw * 1.5, vec2(0.22), vec2(0.50));
    vec2 w = smoothstep(vec2(0.5) - edge, vec2(0.5) + edge, f);
    vec2 t00 = clamp((i0 + vec2(0.5)) / size, 0.0, 1.0);
    vec2 t11 = clamp((i0 + vec2(1.5)) / size, 0.0, 1.0);
    float a00 = textureLod(color_texture, vec2(t00.x, t00.y), 0.0).a;
    float a10 = textureLod(color_texture, vec2(t11.x, t00.y), 0.0).a;
    float a01 = textureLod(color_texture, vec2(t00.x, t11.y), 0.0).a;
    float a11 = textureLod(color_texture, vec2(t11.x, t11.y), 0.0).a;
    float coverage = clamp(mix(mix(a00, a10, w.x), mix(a01, a11, w.x), w.y), 0.0, 1.0);
    float strength = material.combiner.z;
    float shadow = 0.0;
    if (strength > 0.001 && coverage < 0.999) {
        /* The offset is 0.85 texels across and 0.95 down (a guest shadow falls down and to the right), the second tap
         * at 1.55 times it. Taps off the image read its edge, as the clamped guest tile does. */
        vec2 off = vec2(0.85, 0.95);
        float s1 = glyph_alpha_smooth(uv - off / size, size);
        float s2 = glyph_alpha_smooth(uv - (off * 1.55) / size, size);
        shadow = clamp(s1 * 0.65 + s2 * 0.35, 0.0, 1.0) * strength * (1.0 - coverage);
    }
    float fg = coverage * vertex_color.a;
    float out_a = min(fg + shadow, 1.0);
    return vec4(vertex_color.rgb * fg, out_a);
}
void main() {
    if (material.combiner.x > 3.5) {
        /* No alpha compare and no fog on a glyph: the guest draws it in blend mode 21 with fog off. */
        output_color = glyph_color();
        return;
    }
    vec4 tex = material.combiner.y > 0.5 ? filter3point(vertex_uv) : texture(color_texture, vertex_uv);
    vec4 shaded;
    if (material.combiner.x < 0.5) {
        shaded = tex * vertex_color;
    } else if (material.combiner.x < 1.5) {
        shaded = vertex_color;
    } else if (material.combiner.x < 2.5) {
        shaded = vec4(tex.rgb, tex.a * vertex_color.a);
    } else {
        shaded = vec4(mix(vertex_color.rgb, tex.rgb, tex.a), vertex_color.a);
    }
    if (material.parameters.y > 0.5 && shaded.a < material.parameters.x)
        discard;
    if (material.fog_color.a > 0.5) {
        float factor;
        if (material.fog_color.a > 1.5) {
            factor = clamp(vertex_fog, 0.0, 1.0);
        } else {
            float span = max(material.parameters.w - material.parameters.z, 1e-6);
            factor = clamp((vertex_depth - material.parameters.z) / span, 0.0, 1.0);
        }
        shaded.rgb = mix(shaded.rgb, material.fog_color.rgb, factor);
    }
    output_color = shaded;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The mesh fragment stage, one body for both devices. The prologue in front of it (prologue_spirv.glsl or
 * prologue_es3.glsl) gives the version line and the placement macros. */
/* RW_VARIANT picks how much of the body is built. 0 is the whole body. 1 (plain) has the modulate, untextured, texture only
 * and decal combiners, the tint, the alpha compare and linear or vertex factor fog, with no lights, no combiner program, no
 * glyph and no volumetric fog. 2 (glyph) draws only the glyph. 3 (lit) is plain with the lights and their shadows. The host
 * picks the smallest body that holds what a draw asks for, so a body never runs a branch the draw cannot take.
 * MOTECH_SHADOW_TAPS is how many texels a shadow edge reads: 1, 4 or 9. */
#ifndef MOTECH_SHADOW_TAPS
#define MOTECH_SHADOW_TAPS 4
#endif
#define MOTECH_LIGHT_SPECULAR 0
#ifndef RW_VARIANT
#define RW_VARIANT 0
#endif
#define RW_HAS_GLYPH (RW_VARIANT == 0 || RW_VARIANT == 2)
#define RW_HAS_SURFACE (RW_VARIANT == 0 || RW_VARIANT == 1 || RW_VARIANT == 3)
#define RW_HAS_LIGHTS (RW_VARIANT == 0 || RW_VARIANT == 3)
#define RW_HAS_FULL (RW_VARIANT == 0)
RW_VARYING_IN(0) vec4 vertex_color;
RW_VARYING_IN(1) vec2 vertex_uv;
RW_VARYING_IN(2) float vertex_depth;
RW_VARYING_IN(3) float vertex_fog;
RW_VARYING_IN(4) vec3 vertex_world;
RW_VARYING_IN(5) vec3 vertex_normal;
RW_SAMPLER(2, 0) sampler2D color_texture;
RW_SAMPLER(2, 1) sampler2D shadow_atlas;
/* The baked light of the level and the share of each of its lights that the walls let through. */
RW_SAMPLER(2, 2) sampler2D bake_light;
RW_SAMPLER(2, 3) sampler2D bake_visibility;
/* The tangent space normal of the surface, linear, green up the image. */
RW_SAMPLER(2, 4) sampler2D normal_map;
/* The frame's lights, four vec4 each, and their shadow tiles, seven vec4 each (motech/shadow.h). Neither has a fixed count. */
#if RW_SHADER_SPIRV
layout(set = 2, binding = 5, std430) readonly buffer Lights {
    vec4 data[];
} lights;
layout(set = 2, binding = 6, std430) readonly buffer Tiles {
    vec4 data[];
} tiles;
vec4 motech_light_at(int row) { return lights.data[row]; }
vec4 motech_tile_at(int row) { return tiles.data[row]; }
#else
/* GLES 3.0 has no storage buffers: both lists are RGBA32F data textures, 1024 texels a row, read with texelFetch. */
uniform sampler2D light_data;
uniform sampler2D tile_data;
vec4 motech_light_at(int row) { return texelFetch(light_data, ivec2(row & 1023, row >> 10), 0); }
vec4 motech_tile_at(int row) { return texelFetch(tile_data, ivec2(row & 1023, row >> 10), 0); }
#endif
float motech_shadow_depth(vec2 uv) { return textureLod(shadow_atlas, uv, 0.0).r; }
vec2 motech_shadow_texel() { return 1.0 / vec2(textureSize(shadow_atlas, 0)); }
RW_UNIFORM_BLOCK(3, 0) Material {
    vec4 parameters;
    vec4 fog_color;
    vec4 combiner;
    vec4 light_info;  /* x lit, y the noise seed of this frame, z body pass, 2 for a pickup, w weapon pass */
    vec4 camera_pos;  /* xyz the eye, w the draw adds its light onto the frame */
    vec4 counts;      /* x and y the lights that shine on this pass, as low 16 bits then high bits */
    vec4 extra;       /* x fog mix, y two cycle combiner, z and w the tile shift scale of s and t */
    vec4 prim_color;
    vec4 env_color;
    vec4 comb[4];     /* the legacy combiner selectors A B C D: cycle 0 colour, cycle 0 alpha, cycle 1 colour, cycle 1 alpha */
    vec4 tint;        /* rgb the tint colour, a the amount: a constant mix of the colour after the combiner */
    vec4 rig_sky;     /* rgb the level's light from above, w the number of level lights at the head of the light list */
    vec4 rig_fog;     /* rgb the rig's fog colour, w 0 without the rig, 2 for a self lit surface, else the sign that turns
                         the normal outward */
    vec4 rig_range;   /* x and y the view distances where the rig's fog starts and is full, z bump maps, w the level keeps
                         its baked light and its first light only lets bodies shade it */
    vec4 rig_ground;  /* rgb the level's light from below, w the ceiling of a lit surface */
    vec4 rig_tint;    /* rgb what is left of a sun in a shadow */
    vec4 rig_rim;     /* rgb the light on the outline of a body */
    vec4 rig_rim_aim; /* xyz the way that light travels */
    vec4 level;       /* x the level has a light profile, so light is added as linear light, y its exposure, z the scale of the
                         baked light, w 1 for a baked wall and 2 for a body */
    vec4 share[17];   /* for each level light the visibility channel of a wall, or the share that reaches a body */
    vec4 air[6];      /* rgb the weak light around a body from +x, -x, +y, -y, +z, -z */
    vec4 room;        /* x the number of lamps after the level lights whose light the baked walls hold already, y what a body
                         takes of the light of the level */
    vec4 own_ambient;   /* rgb the even light of the draw, w the material has a normal map */
    vec4 own_diffuse;   /* rgb the light of the draw from one side, w the colour takes relief or a shadow under these two */
    vec4 own_direction; /* xyz the way to that light, w the row, from 1, whose tile holds it off a preview, or 0 */
} material;
/* The lights that a level has of its own: those that shine on its walls, and the lamps that its bake holds. */
int level_total() { return int(material.rig_sky.w) + int(material.room.x); }
/* The visibility texel of a baked wall, read before its lights are added. */
vec4 wall_visibility = vec4(1.0);
/* The flat normal of the face, zero on a body. A wall has rounded normals, which lean over its rim, and a light behind the
 * wall would draw a thin bright strip there. A body keeps its soft edge between light and shade. */
vec3 face_normal = vec3(0.0);
/* The share of a light that the walls of the level let through. */
float motech_light_visibility(int light) {
    if (dot(face_normal, face_normal) > 0.0) {
        vec4 place = motech_light_at(light * 4);
        vec3 toward = place.w > 0.0 ? place.xyz - vertex_world : -motech_light_at(light * 4 + 2).xyz;
        if (dot(face_normal, toward) <= 0.0) return 0.0;
    }
    if (material.level.w < 0.5 || light >= level_total()) return 1.0;
    float share = material.share[light >> 2][light & 3];
    return material.level.w > 1.5 ? share : wall_visibility[int(share + 0.5)];
}
RW_FRAG_OUT(0) vec4 output_color;
#if RW_HAS_SURFACE
/* The legacy three point filter, as the interpreter has it. The sampler is by point when this runs. */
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
#endif
#if RW_HAS_GLYPH
/* A glyph, as the guest's 2D enhance pass draws it (OnScreen_DrawScaledIntensityTexture under combiner mode 26): the
 * intensity image is the coverage of the vertex colour, read with sharp bilinear sampling, over a soft drop shadow from
 * two taps behind and left of it. Sampling and shadow are the guest shader's sample2DClean, n64cSample2DAlphaSmooth
 * and sample2DDropShadow on a clamped image. The result is premultiplied (colour times coverage, then the covered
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
#endif
#if RW_HAS_LIGHTS
/* MOTECH_LIGHT_SURFACE */
int light_total() { return int(material.counts.y) * 65536 + int(material.counts.x); }
/* Finds the flat normal of a wall, on the side its own normal N points to. A body and the weapon in the hand have none. */
void face_find(vec3 N) {
    if (material.light_info.z > 0.5 || material.light_info.w > 0.5) return;
    vec3 flat_side = cross(dFdx(vertex_world), dFdy(vertex_world));
    face_normal = dot(flat_side, N) < 0.0 ? -flat_side : flat_side;
}
vec3 eye_from(vec3 world) {
    vec3 to_eye = material.camera_pos.xyz - world;
    float len2 = dot(to_eye, to_eye);
    return len2 > 1e-6 ? to_eye * inversesqrt(len2) : vec3(0.0, 1.0, 0.0);
}
/* The limits of the weapon in the hand, in linear light. The bend starts at six tenths of the ceiling, which is 0.43. */
const float WEAPON_CEILING = 0.72;
const float WEAPON_SHOTS = 0.35;
/* The light of the shots on the weapon in the hand. The limit holds the light and not the lit colour, so a flash up close
 * leaves the metal its texture. */
vec3 weapon_shots(int first, vec3 N, vec3 V, vec3 albedo, float exposure) {
    vec3 light = motech_light_surface(first, light_total() - first, vertex_world, N, V, vec3(1.0), 1.0, 0.0, vec3(0.0));
    return albedo * motech_light_bend(light * exposure, WEAPON_SHOTS);
}
/* The rim multiplies the texture like all other light, so a black boot stays black, and shows half its strength. */
vec3 body_rim(vec3 N, vec3 V, vec3 albedo) {
    return motech_light_rim(N, V, material.rig_rim.rgb, material.rig_rim_aim.xyz) * albedo * 0.5;
}
/* The normal that the map gives a surface with the normal N. The tangents follow the texture on the screen, so a mirrored half
 * needs none of its own and shows no seam. A flat texel, 128 128 255, gives N back. */
vec3 surface_normal(vec3 N) {
    if (material.own_ambient.w < 0.5) return N;
    vec2 uv = vertex_uv * material.extra.zw;
    vec3 tilt = (texture(normal_map, uv).xyz * 255.0 - vec3(128.0)) / 127.0;
    vec3 dpdx = dFdx(vertex_world);
    vec3 dpdy = dFdy(vertex_world);
    vec3 r1 = cross(dpdy, N);
    vec3 r2 = cross(N, dpdx);
    float side = sign(dot(dpdx, r1));
    vec2 duvdx = dFdx(uv);
    vec2 duvdy = dFdy(uv);
    vec3 right = side * (duvdx.x * r1 + duvdy.x * r2);
    vec3 up = -side * (duvdx.y * r1 + duvdy.y * r2);
    float longest = max(dot(right, right), dot(up, up));
    if (longest < 1e-24) return N;
    vec3 mapped = (right * tilt.x + up * tilt.y) * inversesqrt(longest) + N * tilt.z;
    float len2 = dot(mapped, mapped);
    return len2 > 1e-6 ? mapped * inversesqrt(len2) : N;
}
/* What the light of the draw gives a surface with the normal N, as R_LightShadeVertex has it. Of its light from one side
 * the share `open` arrives. */
vec3 own_light(vec3 N, float open) {
    float facing = max(dot(N, material.own_direction.xyz), 0.0) * open;
    return min(material.own_ambient.rgb + material.own_diffuse.rgb * facing, vec3(1.0));
}
/* The relief of a surface whose light is in its colour already, and the shadow that a preview casts on itself. The small term
 * keeps a face without light from flaring. */
vec3 relief(vec3 shaded) {
    float len2 = dot(vertex_normal, vertex_normal);
    if (len2 < 0.01) return shaded;
    vec3 N = vertex_normal * inversesqrt(len2);
    int row = int(material.own_direction.w);
    float open = row > 0 && dot(N, material.own_direction.xyz) > 0.0 ? motech_shadow(row - 1, vertex_world, N) : 1.0;
    return shaded * (own_light(surface_normal(N), open) + vec3(0.02)) / (own_light(N, 1.0) + vec3(0.02));
}
/* The light of the lights on a body, as motech_light_surface has it. N has the relief of the normal map and shades it.
 * `smooth_side` has none, and the shadow is looked up along it, or each bump would push its lookup another way and the body
 * would speckle itself. */
vec3 body_surface(int first, int count, vec3 N, vec3 smooth_side, vec3 V, vec3 albedo, vec3 shadow_tint) {
    vec3 sum = vec3(0.0);
    for (int light = first; light < first + count; ++light) {
        vec3 toward;
        vec3 reach = motech_light_reach(light, vertex_world, toward);
        if (dot(N, toward) <= 0.0 || max(reach.r, max(reach.g, reach.b)) <= 0.0) continue;
        reach *= motech_light_visibility(light);
        float open = motech_shadow(light, vertex_world, smooth_side);
        float sun = step(motech_light_at(light * MOTECH_LIGHT_ROWS).w, 0.0);
        reach = reach * open + shadow_tint * (sun * (1.0 - open));
        sum += reach * motech_light_shade(N, toward, V, albedo, 1.0, 0.0);
    }
    return sum;
}
/* A surface that keeps its baked shade: bodies hold a share of it off, and the frame's other lights add to it. The sum bends
 * toward white and never reaches it, so no pool of light goes flat. */
vec3 baked_surface(vec3 shaded, vec3 albedo) {
    float len2 = dot(vertex_normal, vertex_normal);
    if (len2 < 0.01) return shaded;
    vec3 N = vertex_normal * inversesqrt(len2);
    face_find(N);
    N = surface_normal(N);
    vec3 V = eye_from(vertex_world);
    int level = int(material.rig_sky.w);
    bool weapon = material.light_info.w > 0.5;
    if (material.rig_range.w > 0.5 && !weapon && dot(N, -motech_light_at(2).xyz) > 0.0)
        shaded *= mix(0.45, 1.0, motech_shadow(0, vertex_world, N));
    vec3 added = weapon ? weapon_shots(level, N, V, albedo, 1.0)
                        : motech_light_bend(motech_light_surface(level, light_total() - level, vertex_world, N, V, albedo,
                                                                 1.0, 0.0, vec3(0.0)), 0.9);
    return shaded + added * (vec3(1.0) - shaded);
}
/* Tilts the normal as if the texture's brightness were height (surface gradient from screen derivatives). */
vec3 bump_normal(vec3 N, vec3 worldPos, float height) {
    vec3 dpdx = dFdx(worldPos);
    vec3 dpdy = dFdy(worldPos);
    vec3 r1 = cross(dpdy, N);
    vec3 r2 = cross(N, dpdx);
    float det = dot(dpdx, r1);
    vec3 gradient = sign(det) * (dFdx(height) * r1 + dFdy(height) * r2);
    vec3 bumped = abs(det) * N - 4.0 * gradient;
    float len2 = dot(bumped, bumped);
    return len2 > 1e-12 ? bumped * inversesqrt(len2) : N;
}
/* The first person weapon under the rig takes half the hue of its vertex colour, or a room baked in one strong colour
 * paints its metal in it. */
vec3 weapon_hue(vec3 hue) { return mix(hue, vec3(dot(hue, vec3(0.299, 0.587, 0.114))), 0.5); }
/* The least the first person weapon shows, also in a room baked near black: its own texture, lifted a little even where
 * a texel is black, in the tint of the room, and more on the faces that turn away from the eye, so its outline reads. A
 * colour under twice that floor rides a curve up from it, so no dark detail drops out of its surroundings. */
vec3 weapon_floor(vec3 color, vec3 tex) {
    float facing = 1.0;
    float nlen2 = dot(vertex_normal, vertex_normal);
    if (nlen2 > 0.01)
        facing = abs(dot(vertex_normal * inversesqrt(nlen2), normalize(material.camera_pos.xyz - vertex_world)));
    float rim = (1.0 - facing) * (1.0 - facing) * (1.0 - facing);
    float peak = max(vertex_color.r, max(vertex_color.g, vertex_color.b));
    vec3 room = mix(vec3(1.0), (vertex_color.rgb + vec3(0.01)) / (peak + 0.01), 0.45);
    vec3 least = mix(tex, vec3(1.0), 0.3) * room * (0.26 + 0.30 * rim);
    return mix(least + color * color / (4.0 * least), color, step(2.0 * least, color));
}
/* The piecewise sRGB curve, both ways. */
vec3 to_linear(vec3 c) { return mix(c / 12.92, pow((c + vec3(0.055)) / 1.055, vec3(2.4)), step(vec3(0.04045), c)); }
vec3 to_screen(vec3 c) {
    c = clamp(c, 0.0, 1.0);
    return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - vec3(0.055), step(vec3(0.0031308), c));
}
/* An item to pick up reads in every corner. The light from all sides on it never falls under PICKUP_FLOOR in linear light, a
 * little more from above and less from below, 0.22 to 0.28. Its outline shows PICKUP_RIM. Both have the tint of the light
 * there and no fixed white, at the same brightness for every tint. */
const float PICKUP_FLOOR = 0.25;
const float PICKUP_TURN = 0.03;
const float PICKUP_RIM = 0.18;
const vec3 PICKUP_EYE = vec3(0.2126, 0.7152, 0.0722);
bool is_pickup() { return material.light_info.z > 1.5; }
vec3 pickup_tint(vec3 light) {
    float most = max(light.r, max(light.g, light.b));
    vec3 tint = mix(vec3(1.0), (light + vec3(1e-4)) / (most + 1e-4), 0.6);
    return tint / dot(tint, PICKUP_EYE);
}
vec3 pickup_floor(vec3 light, vec3 N, vec3 tint) {
    return light + tint * max(PICKUP_FLOOR + PICKUP_TURN * N.y - dot(light, PICKUP_EYE), 0.0);
}
vec3 pickup_rim(vec3 N, vec3 V, vec3 tint) {
    float side = 1.0 - max(dot(N, V), 0.0);
    return tint * (PICKUP_RIM * side * side * side);
}
/* The brightest that a lit surface shows. The weapon in the hand and a pickup stay below the brightest walls. */
float surface_ceiling() {
    return material.light_info.w > 0.5 || is_pickup() ? min(material.rig_ground.w, WEAPON_CEILING) : material.rig_ground.w;
}
/* The weak light around a body on a surface with the normal N. */
vec3 air_light(vec3 N) {
    vec3 weight = N * N;
    return weight.x * material.air[N.x < 0.0 ? 1 : 0].rgb + weight.y * material.air[N.y < 0.0 ? 3 : 2].rgb +
           weight.z * material.air[N.z < 0.0 ? 5 : 4].rgb;
}
/* The light of the shots on a wall. A wall nearer than a metre, 50 units, takes a shot as if it were a metre away, or the flash
 * of the player's own weapon would turn the wall beside its barrel white. */
vec3 wall_shots(int first, vec3 N, vec3 V, vec3 albedo) {
    vec3 sum = vec3(0.0);
    for (int light = first; light < light_total(); ++light) {
        vec3 offset = motech_light_at(light * MOTECH_LIGHT_ROWS).xyz - vertex_world;
        float size = motech_light_at(light * MOTECH_LIGHT_ROWS + 1).w;
        float near = min((dot(offset, offset) + size * size) / (2500.0 + size * size), 1.0);
        sum += near * motech_light_surface(light, 1, vertex_world, N, V, albedo, 1.0, 0.0, vec3(0.0));
    }
    return sum;
}
/* The least part of all light on a wall that the shadow of a body takes, and the most of the baked light. */
const float SHADOW_LEAST = 0.45;
const float SHADOW_MOST = 0.55;
/* The lamps and the baked light on a wall, with the shadows of the bodies. A body casts from one light of the level. Its shadow
 * takes that lamp's own light, from the baked light when the bake holds the lamp. That can be little beside the other lamps, so
 * the shadow takes at least SHADOW_LEAST of the whole, and a fighter always stands on the floor. Where a wall holds the lamp
 * off already, the body takes nothing more, so no shadow lies in a shadow. */
vec3 wall_light(vec3 N, vec3 V, vec3 around) {
    int shining = int(material.rig_sky.w);
    vec3 live = motech_light_surface(0, shining, vertex_world, N, V, vec3(1.0), 1.0, 0.0, material.rig_tint.rgb);
    vec3 held = vec3(0.0), kept = vec3(0.0);
    float dark = 0.0;
    for (int light = 0; light < level_total(); ++light) {
        vec4 last = motech_light_at(light * MOTECH_LIGHT_ROWS + 3);
        if (last.z < 0.5) continue;
        vec3 toward;
        vec3 reach = motech_light_reach(light, vertex_world, toward);
        float facing = dot(N, toward);
        if (facing <= 0.0 || dot(face_normal, toward) < 0.0 || max(reach.r, max(reach.g, reach.b)) <= 0.0) continue;
        float shade = 1.0 - motech_shadow(light, vertex_world, N);
        vec3 own = reach * (facing / MOTECH_PI);
        float reaches;
        if (light < shining) {
            reaches = motech_light_visibility(light);
            kept += own * (shade * reaches);
        } else {
            /* The bake holds no visibility of its lamps. Where it is darker than the lamp alone would make it, a wall is between. */
            const vec3 EYE = vec3(0.2126, 0.7152, 0.0722);
            reaches = smoothstep(0.4, 0.8, dot(around, EYE) / max(dot(own, EYE), 1e-7));
            held += own * (shade * last.w * reaches);
        }
        dark = max(dark, shade * last.w * reaches);
    }
    vec3 whole = around + live + kept;
    return min(around - min(held, around * SHADOW_MOST) + live, whole * (1.0 - SHADOW_LEAST * dark));
}
/* A surface of a level with a light profile (motech.baked-light/1, section 4). A baked wall keeps its place in the images
 * in the red and green of its vertex colour, and takes its colour from the texture alone. On any other surface the vertex
 * colour is paint. */
vec3 level_surface(vec4 tex, vec3 shaded) {
    bool wall = material.level.w < 1.5;
    vec3 paint = material.combiner.x < 0.5 ? (wall ? tex.rgb : tex.rgb * vertex_color.rgb) : shaded;
    vec3 albedo = to_linear(mix(paint, material.tint.rgb, material.tint.a));
    float len2 = dot(vertex_normal, vertex_normal);
    vec3 N = len2 < 0.01 ? vec3(0.0, 1.0, 0.0) : vertex_normal * (inversesqrt(len2) * material.rig_fog.w);
    face_find(N);
    vec3 smooth_side = N;
    if (len2 >= 0.01) N = surface_normal(N);
    vec3 V = eye_from(vertex_world);
    float exposure = material.level.y * (wall ? 1.0 : material.room.y);
    bool pickup = is_pickup();
    vec3 tint = vec3(1.0);
    vec3 around;
    if (wall) {
        vec3 stored = textureLod(bake_light, vertex_color.rg, 0.0).rgb;
        around = stored * stored * material.level.z;
        wall_visibility = textureLod(bake_visibility, vertex_color.rg, 0.0);
        if (len2 >= 0.01) around = wall_light(N, V, around);
    } else {
        around = air_light(N);
        if (pickup) {
            tint = pickup_tint(material.air[0].rgb + material.air[1].rgb + material.air[2].rgb + material.air[3].rgb +
                               material.air[4].rgb + material.air[5].rgb);
            around = pickup_floor(around * exposure, N, tint) / max(exposure, 1e-6);
        }
    }
    vec3 color = albedo * around;
    vec3 shots = vec3(0.0);
    bool weapon = material.light_info.w > 0.5;
    int rest = level_total();
    if (len2 >= 0.01) {
        /* One loop for the level and the shots: what a shadow leaves is a matter of suns, and no shot is one. */
        if (!wall) color += body_surface(0, weapon ? rest : light_total(), N, smooth_side, V, albedo, material.rig_tint.rgb);
        if (weapon)
            shots = weapon_shots(rest, N, V, albedo, material.level.y);
        else if (wall)
            color += wall_shots(rest, N, V, albedo);
        if (pickup)
            shots = pickup_rim(N, V, tint); /* like the shots on the weapon, it stands beside the exposure */
        else if (material.light_info.z > 0.5)
            color += body_rim(N, V, albedo);
    }
    color = color * exposure + shots;
    return to_screen(motech_light_bend(color, surface_ceiling()));
}
/* A textured surface under the rig: the texture and the hue of its vertex colour, lit by the level's lights and the frame's.
 * The baked shade is no floor under them. It only tells how far a corner is closed to the light from all sides. */
vec3 rig_surface(vec4 tex, vec3 shaded) {
    vec3 albedo = shaded;
    float nlen2 = dot(vertex_normal, vertex_normal);
    if (nlen2 < 0.01) return shaded;
    vec3 N = vertex_normal * (inversesqrt(nlen2) * material.rig_fog.w);
    face_find(N);
    vec3 smooth_side = N;
    N = surface_normal(N);
    vec3 V = eye_from(vertex_world);
    float open = 1.0;
    bool pickup = is_pickup();
    bool weapon = material.light_info.w > 0.5;
    if (material.combiner.x < 0.5) {
        float peak = max(vertex_color.r, max(vertex_color.g, vertex_color.b));
        /* A near black colour states no hue: its low steps would read as a strong tint, so the hue fades to white. */
        vec3 hue = (vertex_color.rgb + vec3(0.04)) / (peak + 0.04);
        if (weapon) hue = weapon_hue(hue);
        albedo = mix(tex.rgb * hue, material.tint.rgb, material.tint.a);
        open = mix(0.3, 1.0, smoothstep(0.0, 0.25, peak));
        /* The weapon fills the view from a hand's length, where a bump from its texture reads as noise. A surface with a map
         * has its relief from that. */
        if (material.rig_range.z > 0.5 && !weapon && material.own_ambient.w < 0.5)
            N = bump_normal(N, vertex_world, dot(tex.rgb, vec3(0.299, 0.587, 0.114)));
    }
    vec3 around = motech_light_ambient(N, material.rig_sky.rgb, material.rig_ground.rgb) * open;
    vec3 tint = pickup ? pickup_tint(to_linear(material.rig_sky.rgb) + to_linear(material.rig_ground.rgb)) : vec3(1.0);
    /* This light is added as the screen has it, so the floor goes there and back. */
    if (pickup) around = to_screen(pickup_floor(to_linear(around), N, tint));
    vec3 color = albedo * around;
    int own = weapon ? int(material.rig_sky.w) : light_total();
    color += body_surface(0, own, N, smooth_side, V, albedo, material.rig_tint.rgb);
    /* The metal in the hand is brighter than most walls, so in a level without a light profile it takes two fifths of the light
     * and less of its own flash. */
    if (weapon)
        color = color * 0.4 + weapon_shots(own, N, V, albedo, 1.0) * 0.7;
    if (pickup) {
        color /= max(max(color.r, max(color.g, color.b)), 1.0);
        color = to_screen(to_linear(color) + pickup_rim(N, V, tint));
    } else if (material.light_info.z > 0.5) {
        color += body_rim(N, V, albedo);
    }
    return motech_light_bend(color, surface_ceiling());
}
#endif
#if RW_HAS_FULL
/* The legacy combiner: per cycle and channel (A - B) * C + D over the selected inputs, clamped. The selectors are the
 * R_CombinerInput values. */
vec3 combine_color_input(int sel, vec4 tex, vec4 shade, vec4 comb) {
    if (sel == 0) return comb.rgb;
    if (sel == 1) return tex.rgb;
    if (sel == 2) return material.prim_color.rgb;
    if (sel == 3) return shade.rgb;
    if (sel == 4) return material.env_color.rgb;
    if (sel == 5) return vec3(1.0);
    if (sel == 6) return vec3(0.0);
    if (sel == 7) return vec3(tex.a);
    if (sel == 8) return vec3(shade.a);
    if (sel == 9) return vec3(material.prim_color.a);
    if (sel == 10) return vec3(material.env_color.a);
    return vec3(comb.a);
}
float combine_alpha_input(int sel, vec4 tex, vec4 shade, vec4 comb) {
    if (sel == 0 || sel == 11) return comb.a;
    if (sel == 1 || sel == 7) return tex.a;
    if (sel == 2 || sel == 9) return material.prim_color.a;
    if (sel == 3 || sel == 8) return shade.a;
    if (sel == 4 || sel == 10) return material.env_color.a;
    if (sel == 5) return 1.0;
    return 0.0;
}
vec4 combine_modes(vec4 tex, vec4 shade) {
    vec4 comb = vec4(0.0);
    int cycles = material.extra.y > 0.5 ? 2 : 1;
    for (int c = 0; c < cycles; ++c) {
        vec4 rgb = material.comb[c * 2];
        vec4 alpha = material.comb[c * 2 + 1];
        vec3 color = (combine_color_input(int(rgb.x), tex, shade, comb) - combine_color_input(int(rgb.y), tex, shade, comb)) *
                         combine_color_input(int(rgb.z), tex, shade, comb) +
                     combine_color_input(int(rgb.w), tex, shade, comb);
        float a = (combine_alpha_input(int(alpha.x), tex, shade, comb) - combine_alpha_input(int(alpha.y), tex, shade, comb)) *
                      combine_alpha_input(int(alpha.z), tex, shade, comb) +
                  combine_alpha_input(int(alpha.w), tex, shade, comb);
        comb = clamp(vec4(color, a), 0.0, 1.0);
    }
    return comb;
}
#endif
#if RW_HAS_SURFACE
/* A per pixel noise in 0..1 for the legacy noise alpha compare. The console redrew it every video frame, so it is by
 * pixel and by the frame seed light_info.y, which the host steps at 30 hertz of the wall clock: the static crawls at the
 * same speed at any render rate and every pass of one frame holds the same noise. */
float pixel_noise() {
    uvec2 p = uvec2(gl_FragCoord.xy);
    uint h = p.x * 1973u + p.y * 9277u + uint(material.light_info.y) * 26699u + 26699u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return float(h & 255u) / 256.0;
}
#endif
#if RW_VARIANT == 2
void main() {
    /* No alpha compare and no fog on a glyph: the guest draws it in blend mode 21 with fog off. */
    vec4 glyph = glyph_color();
    output_color = vec4(glyph.rgb * material.combiner.w, glyph.a);
}
#else
void main() {
#if RW_HAS_FULL
    if (material.combiner.x > 3.5 && material.combiner.x < 4.5) {
        /* No alpha compare and no fog on a glyph: the guest draws it in blend mode 21 with fog off. */
        vec4 glyph = glyph_color();
        output_color = vec4(glyph.rgb * material.combiner.w, glyph.a);
        return;
    }
#endif
    /* The tile shift scales the coordinate before wrap, mirror and clamp, which the sampler applies. */
    vec2 uv = vertex_uv * material.extra.zw;
    vec4 tex = material.combiner.y > 0.5 ? filter3point(uv) : texture(color_texture, uv);
    vec4 shaded;
    if (material.combiner.x < 0.5) {
        shaded = tex * vertex_color;
    } else if (material.combiner.x < 1.5) {
        shaded = vertex_color;
    } else if (material.combiner.x < 2.5) {
        shaded = vec4(tex.rgb, tex.a * vertex_color.a);
    } else if (material.combiner.x < 3.5) {
        shaded = vec4(mix(vertex_color.rgb, tex.rgb, tex.a), vertex_color.a);
    } else {
#if RW_HAS_FULL
        shaded = combine_modes(tex, vertex_color);
#else
        shaded = tex * vertex_color;
#endif
    }
    shaded.rgb = mix(shaded.rgb, material.tint.rgb, material.tint.a);
    if (material.parameters.y > 0.5) {
        if (material.parameters.y < 1.5) {
            if (shaded.a < material.parameters.x)
                discard;
        } else if (material.parameters.y < 2.5) {
            if (shaded.a >= material.parameters.x)
                discard;
        } else if (shaded.a < pixel_noise()) {
            discard;
        }
    }
    bool rig = false;
#if RW_HAS_LIGHTS
    if (material.own_diffuse.w > 0.5) shaded.rgb = relief(shaded.rgb);
    rig = abs(material.rig_fog.w) > 0.5;
    if (rig && material.rig_fog.w < 1.5)
        shaded.rgb = material.level.x > 0.5 ? level_surface(tex, shaded.rgb) : rig_surface(tex, shaded.rgb);
    else if (!rig && material.light_info.x > 0.5)
        shaded.rgb = baked_surface(shaded.rgb, material.combiner.x < 0.5 ? tex.rgb : shaded.rgb);
    /* A part that adds its light onto the frame keeps its black clear. Under Dynamic the light of the level falls on the weapon as
     * well, with no floor. */
    if (material.light_info.w > 0.5 && material.camera_pos.w < 0.5 && !rig)
        shaded.rgb = weapon_floor(shaded.rgb, tex.rgb);
#endif
    if (rig) {
        /* The rig's atmosphere takes the place of the game's fog, by the view distance. */
        float span = max(material.rig_range.y - material.rig_range.x, 1e-3);
        float factor = clamp((vertex_fog - material.rig_range.x) / span, 0.0, 1.0);
        if (material.extra.x > 1.5)
            shaded.a *= 1.0 - factor;
        else if (material.extra.x > 0.5)
            shaded.rgb *= 1.0 - factor;
        else
            shaded.rgb = mix(shaded.rgb, material.rig_fog.rgb, factor);
    } else if (material.fog_color.a > 0.5) {
        float factor;
        vec3 fog_rgb = material.fog_color.rgb;
#if RW_HAS_FULL
        if (material.fog_color.a > 2.5) {
            /* Volumetric: exponential in the view distance, thinner with height. parameters.z is the density per unit
             * of distance and parameters.w the falloff per unit of height. */
            float thickness = exp(-material.parameters.w * max(vertex_world.y, 0.0));
            factor = clamp(1.0 - exp(-material.parameters.z * vertex_fog * thickness), 0.0, 1.0);
            /* The dynamic lights near the surface light the haze a little. */
            int lit = light_total();
            vec3 scatter = vec3(0.0);
            int level = int(material.rig_sky.w);
            for (int i = level; i < min(lit, level + 8); ++i) {
                vec4 place = motech_light_at(i * MOTECH_LIGHT_ROWS);
                vec4 glow = motech_light_at(i * MOTECH_LIGHT_ROWS + 1);
                vec3 to_light = (place.xyz - vertex_world) * place.w;
                /* The strength of a lamp grows with its reach squared, so the reach is taken out of it again. */
                scatter += glow.rgb * (place.w * place.w * 0.43 / (1.0 + dot(to_light, to_light)));
            }
            /* A faint warm glow toward a fixed sun, for a surface that has the camera position. */
            if (material.light_info.x > 0.5) {
                vec3 view_ray = normalize(vertex_world - material.camera_pos.xyz);
                float toward = max(dot(view_ray, normalize(vec3(0.4, 0.7, 0.5))), 0.0);
                scatter += vec3(1.0, 0.95, 0.85) * (0.08 * pow(toward, 6.0));
            }
            fog_rgb = clamp(fog_rgb + min(scatter, vec3(0.35)), 0.0, 1.0);
        } else
#endif
        if (material.fog_color.a > 1.5) {
            factor = clamp(vertex_fog, 0.0, 1.0);
        } else {
            float span = max(material.parameters.w - material.parameters.z, 1e-6);
            factor = clamp((vertex_depth - material.parameters.z) / span, 0.0, 1.0);
        }
        if (material.extra.x > 1.5)
            shaded.a *= 1.0 - factor;
        else if (material.extra.x > 0.5)
            shaded.rgb *= 1.0 - factor;
        else
            shaded.rgb = mix(shaded.rgb, fog_rgb, factor);
    }
    output_color = vec4(shaded.rgb * material.combiner.w, shaded.a); /* combiner.w is the brightness */
}
#endif

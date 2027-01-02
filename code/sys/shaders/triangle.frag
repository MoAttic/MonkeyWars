/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The mesh fragment stage, one body for every device. The prologue in front of it (prologue_spirv.glsl, prologue_es3.glsl or
 * prologue_es2.glsl) gives the version line and the placement macros. */
/* RW_VARIANT picks how much of the body is built, and a text without one does not compile, so no draw runs a body that holds
 * what it cannot ask for. 1 (plain) has the modulate, untextured, texture only
 * and decal combiners, the tint, the alpha compare and distance or vertex factor fog, with no lights, no combiner program and
 * no glyph. 2 (glyph) draws only the glyph. 3 (lit) is plain with the lights and their shadows. 4 (program)
 * is plain with the combiner program, and 7 (lit program) is lit with it. 5 (fxaa) draws only the composite with its edges smoothed. The host picks the smallest
 * body that holds what a draw asks for, so a body never runs a branch the draw cannot take. 6 (flat) is plain for a modulate
 * with no alpha compare, three point filter, fade or soft edge: those parts of the state are constants in it, so a software
 * device steps none of their branches. 8 (wall) is a baked wall that no light reaches: its texture or its combiner program, its
 * bake and the tone curve. lit gives the same colour there, and reads a normal and a list of lights that change nothing.
 * RW_KEEPS_ALL 1 builds a body for the draws without an alpha compare, with no discard in it. A tiled GPU can then skip a
 * pixel that a nearer surface hides. The glyph, the edge smoothing and the flat body never drop a pixel.
 * RW_ROLE names what a lit draw is when the host knows: 1 a wall of a level with a light profile, 2 a body there and 3 the
 * weapon in the hand there, 4 a draw that no level lights, 5 a preview there, with a light of its own or one behind it, 6 a
 * draw in a level without a light profile, 7 a self lit surface, 8 a pickup or any other thing in a level with one and 9 the weapon
 * in a level without one. The body then holds the light of that one alone. One that holds them all has more values alive than
 * a phone GPU has registers, and moves them through memory for every light of every pixel. 0 takes any draw.
 * MOTECH_SHADOW_TAPS is how many texels a shadow edge reads: 1, 4 or 9. */
#ifndef MOTECH_SHADOW_TAPS
#define MOTECH_SHADOW_TAPS 4
#endif
#define MOTECH_LIGHT_SPECULAR 0
#ifndef RW_VARIANT
#error RW_VARIANT names the body to build
#endif
#ifndef RW_KEEPS_ALL
#define RW_KEEPS_ALL 0
#endif
#ifndef RW_ROLE
#define RW_ROLE 0
#endif
#define RW_HAS_COMPARE (RW_KEEPS_ALL == 0 && RW_VARIANT != 6)
#define RW_HAS_GLYPH (RW_VARIANT == 2)
#define RW_HAS_FXAA (RW_VARIANT == 5)
#define RW_HAS_SURFACE (RW_VARIANT != 2 && RW_VARIANT != 5)
#define RW_HAS_LIGHTS (RW_VARIANT == 3 || RW_VARIANT == 7 || RW_VARIANT == 8)
#define RW_HAS_PROGRAM (RW_VARIANT == 4 || RW_VARIANT == 7 || RW_VARIANT == 8)
/* The parts of the draw state that the body branches on. They are read from the material block, but for a device that makes a
 * program for each state (RW_STATE_FIXED), whose own lines give them as constants. */
#if !RW_STATE_FIXED
#if RW_VARIANT == 6
#define RW_STATE_COMBINER 0.0
#define RW_STATE_HARD 0.0
#define RW_STATE_FADE 0.0
#define RW_STATE_SOFT 0.0
#else
#define RW_STATE_COMBINER material.combiner.x
#define RW_STATE_COMPARE material.parameters.y
#define RW_STATE_HARD material.combiner.y
#define RW_STATE_FADE material.fade.x
#define RW_STATE_SOFT material.soft.x
#endif
#define RW_STATE_FOG material.fog_color.a
#define RW_STATE_FOG_MIX material.extra.x
#define RW_STATE_TWO_CYCLE material.extra.y
#define RW_STATE_TINT material.tint.a
#define RW_STATE_SHIFT material.extra.zw
#endif
RW_VARYING_IN(0) vec4 vertex_color;
RW_VARYING_IN(1) vec2 vertex_uv;
RW_VARYING_IN(2) vec2 vertex_clip;
RW_VARYING_IN(3) float vertex_fog;
RW_VARYING_IN(4) vec3 vertex_world;
RW_VARYING_IN(5) vec3 vertex_normal;
#if RW_HAS_SURFACE
RW_SAMPLER(2, 0) mediump sampler2D color_texture;
#else
/* A glyph and the edge smoothing weigh the texel in full precision, so a half one gains nothing and costs the smoothing. */
RW_SAMPLER(2, 0) sampler2D color_texture;
#endif
/* The image that the one of the surface fades into (fade.x). */
RW_SAMPLER(2, 5) mediump sampler2D next_texture;
#if RW_HAS_SURFACE
/* The depth of the solid surfaces of the scene, of the size of the target, for a draw that fades near them (soft). */
RW_SAMPLER(2, 7) sampler2D scene_depth;
#if RW_SHADER_ES2
uniform vec2 scene_texel; /* one over the size of that image, which no shader function gives */
float scene_depth_here() { return texture2D(scene_depth, gl_FragCoord.xy * scene_texel).r; }
#else
float scene_depth_here() { return texelFetch(scene_depth, ivec2(gl_FragCoord.xy), 0).r; }
#endif
#endif
#if RW_SHADER_LIT
RW_SAMPLER(2, 1) sampler2D shadow_atlas;
/* The baked light of the level and the share of each of its lights that the walls let through. */
RW_SAMPLER(2, 2) sampler2D bake_light;
RW_SAMPLER(2, 3) sampler2D bake_visibility;
/* The tangent space normal of the surface, linear, green up the image. */
RW_SAMPLER(2, 4) sampler2D normal_map;
/* The normal map of the image that the one of the surface fades into. */
RW_SAMPLER(2, 6) sampler2D next_normal;
/* The frame's lights, four vec4 each, and their shadow tiles, eight vec4 each (motech/shadow.h). Behind the lights lie the
 * lists of the draws (sys_gpu_plan.h). None has a fixed count. */
#if RW_SHADER_SPIRV
layout(set = 2, binding = 8, std430) readonly buffer Lights {
    vec4 data[];
} lights;
layout(set = 2, binding = 9, std430) readonly buffer Tiles {
    vec4 data[];
} tiles;
#if RW_ROLE == 1
/* The lights that reach this wall: four rows each in the order of the list, then a row for each with its number, its first shadow
 * tile, the end of its tiles and its place (Sys_GpuNearLight in sys_gpu_sdl_near.h), then the balls of these tiles. A uniform block
 * lies beside the shader, and a storage buffer in memory. */
#define RW_NEAR 1
layout(set = 3, binding = 1, std140) uniform Near {
    vec4 data[256];
} beside;
int near_turn = 0;    /* which light of the block is at work */
int near_ball = 0;    /* the row of the ball of tile 0, if the block held it */
int near_channel = 0; /* the visibility channel of the light */
#define MOTECH_TILE_BALLS
vec4 motech_light_at(int row) { return beside.data[row]; }
vec4 motech_tile_ball(int tile) { return beside.data[near_ball + tile]; }
#else
vec4 motech_light_at(int row) { return lights.data[row]; }
#endif
vec4 motech_tile_at(int row) { return tiles.data[row]; }
#else
/* GLES 3.0 has no storage buffers: both lists are RGBA32F data textures, 1024 texels a row, read with texelFetch. */
uniform sampler2D light_data;
uniform sampler2D tile_data;
vec4 motech_light_at(int row) { return texelFetch(light_data, ivec2(row & 1023, row >> 10), 0); }
vec4 motech_tile_at(int row) { return texelFetch(tile_data, ivec2(row & 1023, row >> 10), 0); }
#endif
#ifndef RW_NEAR
#define RW_NEAR 0
#endif
/* Where the rows of light number `light` are, counted in lights. */
#if RW_NEAR
int light_place(int light) { return near_turn; }
#else
int light_place(int light) { return light; }
#endif
float motech_shadow_depth(ivec2 texel) { return texelFetch(shadow_atlas, texel, 0).r; }
int motech_shadow_side() { return textureSize(shadow_atlas, 0).x; }
#endif
RW_UNIFORM_BLOCK(3, 0) Material {
    vec4 parameters;
    vec4 fog_color;
    vec4 combiner;
    vec4 light_info;  /* x lit, y the noise seed of this frame, z body pass, 2 for a pickup, w weapon pass */
    vec4 camera_pos;  /* xyz the eye, that of its bay for a preview with a light behind it, w the draw adds its light onto the frame */
    vec4 counts;      /* x and y the lights that shine on this pass, as low 16 bits then high bits, z a bit for each light
                         that the body of this pass fired itself, w the light of the first bit */
    vec4 extra;       /* x fog mix, y two cycle combiner, z and w the tile shift scale of s and t */
    vec4 prim_color;
    vec4 env_color;
    vec4 comb[4];     /* the legacy combiner selectors A B C D: cycle 0 colour, cycle 0 alpha, cycle 1 colour, cycle 1 alpha */
    vec4 tint;        /* rgb the tint colour, a the amount: a constant mix of the colour after the combiner */
    vec4 rig_sky;     /* rgb the level's light from above, w the number of level lights at the head of the light list */
    vec4 rig_fog;     /* x the row of the lights that reach this draw: their numbers, four a row, then a row for each with
                         its number, its first shadow tile on this draw, the end of those tiles and 1 for a sun. y the row of
                         what of each level light reaches it, w 0 without the rig, 2 for a self lit surface, else the sign
                         that turns the normal outward */
    vec4 rig_range;   /* x how much more light of shots the weapon shows, y what a body takes of its own shots, z bump maps,
                         w how many lights reach this draw */
    vec4 rig_ground;  /* rgb the level's light from below, w the ceiling of a lit surface */
    vec4 rig_tint;    /* rgb what is left of a sun in a shadow */
    vec4 rig_rim;     /* rgb the light on the outline of a body */
    vec4 rig_rim_aim; /* xyz the way that light travels */
    vec4 level;       /* x the level has a light profile, so light is added as linear light, y its exposure, z the scale of the
                         baked light, w 1 for a baked wall and 2 for a body */
    vec4 air[6];      /* rgb the weak light around a body from +x, -x, +y, -y, +z, -z */
    vec4 room;        /* x the number of lamps after the level lights whose light the baked walls hold already, y what a body
                         takes of the light of the level, z and w the size of the image on OpenGL ES 2.0 */
    vec4 own_ambient;   /* rgb the even light of the draw, w the material has a normal map */
    vec4 own_diffuse;   /* rgb the light of the draw from one side, w the colour takes relief or a shadow under these two */
    vec4 own_direction; /* xyz the way to that light, w the row, from 1, whose tile holds it off a preview, or 0 */
    vec4 fade;          /* x how much of the next image of an animation shows, 0 to 1, y the first light row of the outline of
                           a preview with a light behind it, z and w the size of that image on OpenGL ES 2.0 */
    vec4 own_behind;    /* xyz the way to the light behind a preview, w its grey, or 0 for none */
    vec4 soft;          /* x one over the range in which the draw fades near the scene, or 0 for none, y and z what turns a stored
                           depth into a view distance (soft_depth.glsl) */
#if RW_SHADER_LIT
    vec4 forms[20];     /* the two cycles of the combiner, ten rows each (motech/combiner.h) */
#endif
} material;
#if RW_SHADER_LIT
/* What the draw is. */
#if RW_ROLE == 0
bool is_body() { return material.light_info.z > 0.5; }
bool is_weapon() { return material.light_info.w > 0.5; }
bool is_pickup() { return material.light_info.z > 1.5; }
bool is_baked() { return material.level.w < 1.5; }
bool has_own_light() { return material.own_diffuse.w > 0.5; }
bool has_light_behind() { return material.own_behind.w > 0.0; }
#elif RW_ROLE > 3
bool is_body() { return RW_ROLE != 9 && material.light_info.z > 0.5; }
bool is_weapon() { return RW_ROLE == 9 || (RW_ROLE != 6 && RW_ROLE != 8 && material.light_info.w > 0.5); }
bool is_pickup() { return (RW_ROLE == 6 || RW_ROLE == 8) && material.light_info.z > 1.5; }
bool is_baked() { return false; }
bool has_own_light() { return (RW_ROLE == 5 || RW_ROLE == 7) && material.own_diffuse.w > 0.5; }
bool has_light_behind() { return RW_ROLE == 5 && material.own_behind.w > 0.0; }
#else
bool is_body() { return RW_ROLE == 2; }
bool is_weapon() { return RW_ROLE == 3; }
bool is_pickup() { return false; }
bool is_baked() { return RW_ROLE == 1; }
bool has_own_light() { return false; }
bool has_light_behind() { return false; }
#endif
/* The lights that a level has of its own: those that shine on its walls, and the lamps that its bake holds. */
int level_total() { return int(material.rig_sky.w) + int(material.room.x); }
/* The visibility texel of a baked wall, read before its lights are added. */
mediump vec4 wall_visibility = vec4(1.0);
/* The flat normal of the face, zero on a body. A wall has rounded normals, which lean over its rim, and a light behind the
 * wall would draw a thin bright strip there. A body keeps its soft edge between light and shade. */
vec3 face_normal = vec3(0.0);
/* Whether a light is the last one of a level with a light profile. It gives no light: its tiles hold the shadow of all light on
 * a body that has no tile of its own. */
bool is_rest(int light) { return material.room.x > 0.5 && light == level_total() - 1; }
/* Number `at` of a list of this draw, which starts in a row behind the lights. A changing index into a vector would lie in
 * memory on a phone GPU. */
float listed(float row, int at) {
    return dot(motech_light_at(int(row) + (at >> 2)), vec4(equal(ivec4(at & 3), ivec4(0, 1, 2, 3))));
}
/* The share of a light that the walls of the level let through: of a wall the number of its visibility channel is listed. */
float motech_light_visibility(int light) {
    if (dot(face_normal, face_normal) > 0.0) {
        vec4 place = motech_light_at(light_place(light) * 4);
        vec3 toward = place.w > 0.0 ? place.xyz - vertex_world : -motech_light_at(light_place(light) * 4 + 2).xyz;
        if (dot(face_normal, toward) <= 0.0) return 0.0;
    }
    if (material.level.w < 0.5 || light >= level_total()) return 1.0;
#if RW_NEAR
    return dot(wall_visibility, vec4(equal(ivec4(near_channel), ivec4(0, 1, 2, 3))));
#else
    float share = listed(material.rig_fog.y, light);
    return is_baked() ? dot(wall_visibility, vec4(equal(ivec4(int(share + 0.5)), ivec4(0, 1, 2, 3)))) : share;
#endif
}
#endif
RW_FRAG_OUT
#if RW_HAS_SURFACE
/* The legacy three point filter, as the interpreter has it. The sampler is by point when this runs. */
mediump vec4 three_point_tap(mediump sampler2D image, vec2 coord, vec2 off, vec2 size) { return RW_SAMPLE(image, coord - off / size); }
mediump vec4 filter3point(mediump sampler2D image, vec2 size, vec2 coord) {
    vec2 offset = fract(coord * size - vec2(0.5));
    offset -= step(1.0, offset.x + offset.y);
    mediump vec4 c0 = three_point_tap(image, coord, offset, size);
    mediump vec4 c1 = three_point_tap(image, coord, vec2(offset.x - sign(offset.x), offset.y), size);
    mediump vec4 c2 = three_point_tap(image, coord, vec2(offset.x, offset.y - sign(offset.y)), size);
    mediump vec2 share = abs(offset);
    return c0 + share.x * (c1 - c0) + share.y * (c2 - c0);
}
/* The texel of the surface, faded into that of the next image. Colour and alpha mix alike and before the combiner, so a
 * texture that holds only a shape in its alpha, or only a brightness, fades as one that holds a picture. */
vec4 surface_texel(vec2 coord) {
    bool three_point = RW_STATE_HARD > 0.5;
    mediump vec4 here = three_point ? filter3point(color_texture, RW_IMAGE_SIZE, coord) : RW_SAMPLE(color_texture, coord);
    if (RW_STATE_FADE <= 0.0) return here;
    mediump vec4 next = three_point ? filter3point(next_texture, RW_NEXT_SIZE, coord) : RW_SAMPLE(next_texture, coord);
    mediump float share = RW_STATE_FADE;
    return mix(here, next, share);
}
#endif
#if RW_HAS_GLYPH
/* A glyph, as the guest's 2D enhance pass draws it (OnScreen_DrawScaledIntensityTexture under combiner mode 26): the
 * intensity image is the coverage of the vertex colour, read with sharp bilinear sampling, over a soft drop shadow from
 * two taps behind and left of it. Sampling and shadow are the guest shader's sample2DClean, its alpha smoothing
 * and sample2DDropShadow on a clamped image. The result is premultiplied (colour times coverage, then the covered
 * alpha), so one R_BLEND_PREMULTIPLIED draw gives the guest's colour over its shadow. */
float glyph_alpha_smooth(vec2 uv, vec2 size) {
    vec2 p = clamp(uv, 0.0, 1.0) * size - vec2(0.5);
    vec2 i0 = floor(p);
    vec2 f = p - i0;
    vec2 w = smoothstep(vec2(0.16), vec2(0.84), f);
    vec2 t00 = clamp((i0 + vec2(0.5)) / size, 0.0, 1.0);
    vec2 t11 = clamp((i0 + vec2(1.5)) / size, 0.0, 1.0);
    float a00 = RW_SAMPLE_BASE(color_texture, vec2(t00.x, t00.y)).a;
    float a10 = RW_SAMPLE_BASE(color_texture, vec2(t11.x, t00.y)).a;
    float a01 = RW_SAMPLE_BASE(color_texture, vec2(t00.x, t11.y)).a;
    float a11 = RW_SAMPLE_BASE(color_texture, vec2(t11.x, t11.y)).a;
    return mix(mix(a00, a10, w.x), mix(a01, a11, w.x), w.y);
}
#if RW_SHADER_ES2
/* VideoCore IV has no screen derivatives, so the device works out from the corners how many texels a pixel spans. */
uniform vec2 texels_a_pixel;
#endif
vec4 glyph_color() {
    vec2 size = RW_IMAGE_SIZE;
    vec2 uv = clamp(vertex_uv, 0.0, 1.0);
    vec2 p = uv * size - vec2(0.5);
    vec2 i0 = floor(p);
    vec2 f = p - i0;
#if RW_SHADER_ES2
    vec2 fw = max(texels_a_pixel, vec2(1e-4));
#else
    vec2 fw = max(fwidth(p), vec2(1e-4));
#endif
    vec2 edge = clamp(fw * 1.5, vec2(0.22), vec2(0.50));
    vec2 w = smoothstep(vec2(0.5) - edge, vec2(0.5) + edge, f);
    vec2 t00 = clamp((i0 + vec2(0.5)) / size, 0.0, 1.0);
    vec2 t11 = clamp((i0 + vec2(1.5)) / size, 0.0, 1.0);
    float a00 = RW_SAMPLE_BASE(color_texture, vec2(t00.x, t00.y)).a;
    float a10 = RW_SAMPLE_BASE(color_texture, vec2(t11.x, t00.y)).a;
    float a01 = RW_SAMPLE_BASE(color_texture, vec2(t00.x, t11.y)).a;
    float a11 = RW_SAMPLE_BASE(color_texture, vec2(t11.x, t11.y)).a;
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
#if RW_HAS_FXAA
/* The world picture with its edges smoothed (FXAA): where the light of the four corners around a pixel differs, the pixel
 * takes the mean of taps along the edge. The wide mean is dropped when it leaves the range of the corners, since it then
 * reached past the edge. The sampler is linear. A hard picture holds each pixel at its middle first, so it scales in
 * squares. */
float fxaa_light(vec3 color) { return dot(color, vec3(0.299, 0.587, 0.114)); }
vec3 fxaa_tap(vec2 uv) { return RW_SAMPLE_BASE(color_texture, uv).rgb; }
vec4 fxaa_color() {
    vec2 size = RW_IMAGE_SIZE;
    vec2 texel = 1.0 / size;
    vec2 uv = material.combiner.y > 0.5 ? (floor(vertex_uv * size) + vec2(0.5)) * texel : vertex_uv;
    vec4 middle = RW_SAMPLE_BASE(color_texture, uv);
    float here = fxaa_light(middle.rgb);
    float nw = fxaa_light(fxaa_tap(uv + vec2(-1.0, -1.0) * texel));
    float ne = fxaa_light(fxaa_tap(uv + vec2(1.0, -1.0) * texel));
    float sw = fxaa_light(fxaa_tap(uv + vec2(-1.0, 1.0) * texel));
    float se = fxaa_light(fxaa_tap(uv + vec2(1.0, 1.0) * texel));
    float low = min(here, min(min(nw, ne), min(sw, se)));
    float high = max(here, max(max(nw, ne), max(sw, se)));
    if (high - low < max(1.0 / 24.0, high * 0.125))
        return middle;
    vec2 along = vec2((sw + se) - (nw + ne), (nw + sw) - (ne + se));
    float soften = max((nw + ne + sw + se) * (0.25 / 8.0), 1.0 / 128.0);
    along = clamp(along / (min(abs(along.x), abs(along.y)) + soften), vec2(-8.0), vec2(8.0)) * texel;
    vec3 tight = 0.5 * (fxaa_tap(uv - along / 6.0) + fxaa_tap(uv + along / 6.0));
    vec3 wide = 0.5 * tight + 0.25 * (fxaa_tap(uv - along * 0.5) + fxaa_tap(uv + along * 0.5));
    float reached = fxaa_light(wide);
    return vec4(reached < low || reached > high ? tight : wide, middle.a);
}
#endif
/* RW_FOG_DEPTH */
#if RW_HAS_LIGHTS
/* MOTECH_LIGHT_SURFACE */
int light_total() { return int(material.counts.y) * 65536 + int(material.counts.x); }
/* What a pickup takes of a light that is not of the level, so a flash beside it leaves it in its room. */
const float PICKUP_SHOTS = 0.5;
/* What the body of this pass takes of a light: all of it, but for the shots that it fired itself. */
float own_share(int light) {
    if (is_pickup()) return light < level_total() ? 1.0 : PICKUP_SHOTS;
    int turn = light - int(material.counts.w);
    if (turn < 0 || turn > 15) return 1.0;
    return ((int(material.counts.z) >> turn) & 1) != 0 ? material.rig_range.y : 1.0;
}
/* Finds the flat normal of a wall, on the side its own normal N points to. A body and the weapon in the hand have none. */
void face_find(vec3 N) {
    if (is_body() || is_weapon()) return;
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
/* How a lit draw takes its light. */
const int LIT_BAKED = 0; /* it keeps its baked shade: the frame's lights add to that and nothing darkens it */
const int LIT_RIG = 1;   /* a textured surface under the rig: the texture and the hue of its vertex colour, lit by all lights */
const int LIT_SELF = 2;  /* a self lit surface under the rig: no light adds to it, and its colour may take relief */
const int LIT_LEVEL = 3; /* a surface of a level with a light profile (motech.baked-light/1, section 4) */
const int LIT_WALL = 4;  /* a baked wall of such a level */
/* The most that one lamp of the level gives a wall that faces it, as a share of full light. */
const float LAMP_NEAR = 0.72;
/* What a wall takes of the light that a light of the level sends it. A lamp close by gives it no more than LAMP_NEAR, or the
 * whole wall would stand at the ceiling and look flat. The angle to the lamp still shades it, and a shadow takes the lamp's
 * light as anywhere else. A sun has no place, and a body takes all of a lamp. */
float lamp_share(int path, int light, vec3 reach) {
    bool lamp = light < level_total() && motech_light_at(light_place(light) * MOTECH_LIGHT_ROWS).w > 0.0;
    if (!lamp || is_body() || is_weapon()) return 1.0;
    float exposure = path == LIT_RIG ? 1.0 : material.level.y * (path == LIT_WALL ? 1.0 : material.room.y);
    float most = max(reach.r, max(reach.g, reach.b)) / MOTECH_PI * exposure;
    return min(LAMP_NEAR / max(most, 1e-6), 1.0);
}
/* The light of the draw's lights on a white surface. Half the precision holds it: a screen shows less, and LIGHT_MOST keeps
 * the sum of a hundred of them at their most in its range. */
const float LIGHT_MOST = 600.0;
struct Gathered {
    mediump vec3 own;    /* of the level's lights */
    mediump vec3 shots;  /* of the frame's others */
    mediump vec3 held;   /* what bodies take of the lamps that the bake of a wall holds */
    mediump float dark;  /* what bodies hold off a wall of the light that has no tile of its own */
    mediump float open;  /* how much of the light of the draw passes the preview itself */
};
/* Adds up the lights that reach a surface with the normal N: as own up to own_end, and as shots from shots_first on. around is the baked
 * light of a wall. N has the relief of the normal map and shades the surface. smooth_side has none, and a body looks the shadows
 * of its own lights up along it, or each bump would push its lookup another way and the body would speckle itself. The last
 * turn is no light: it reads the tile that holds the light of the draw off a preview. Every lit path takes its light and its
 * shadows from this one loop: a device without hardware compiles the light and its shadow again for each place that calls them,
 * which took seconds for each body. What a light gives is complete before its shadow is read, so nothing else of the light waits
 * in a register meanwhile, and a lamp that a wall holds off reads no tile. */
Gathered gather_lights(int path, int own_end, int shots_first, mediump vec3 N, mediump vec3 smooth_side, mediump vec3 around) {
    Gathered sum = Gathered(vec3(0.0), vec3(0.0), vec3(0.0), 0.0, 1.0);
    bool weapon = is_weapon();
    bool wall = path == LIT_WALL;
    bool baked = path == LIT_BAKED;
    int total = int(material.rig_range.w);
    int first_entry = int(material.rig_fog.x) + ((total + 3) >> 2);
    int preview_row = int(material.own_direction.w);
    bool preview = has_own_light() && preview_row > 0 && dot(vertex_normal, material.own_direction.xyz) > 0.0;
    for (int turn = 0; turn < total + (preview ? 1 : 0); ++turn) {
        bool itself = turn == total;
#if RW_NEAR
        vec4 entry = motech_light_at(total * MOTECH_LIGHT_ROWS + turn);
        int where = int(entry.w);
        near_turn = turn;
        near_ball = (where >> 3) - int(entry.y);
        near_channel = (where >> 1) & 3;
        entry.w = float(where & 1);
#else
        vec4 entry = itself ? vec4(float(preview_row - 1), 0.0, 0.0, 0.0) : motech_light_at(first_entry + turn);
#endif
        int light = int(entry.x);
        int row = light_place(light) * MOTECH_LIGHT_ROWS;
        bool shot = light >= shots_first && light < light_total();
        if (!itself && baked && !shot) continue;
        if (!itself && !wall && is_rest(light)) continue;
        /* A lamp of the bake changes a wall only where a body casts from it. */
        if (!itself && !baked && !shot && light >= own_end && entry.y >= entry.z) continue;
        vec3 toward;
        vec3 reach = motech_light_reach(light_place(light), vertex_world, toward);
        bool shone = max(reach.r, max(reach.g, reach.b)) > 0.0 && dot(N, toward) > 0.0;
        /* A point that no light reaches reads no tile. */
        if (!shone && !itself) continue;
        vec3 along = itself ? normalize(vertex_normal) : !shot && !wall && !baked ? smooth_side : N;
        if (itself) {
            sum.open = motech_shadow(light, vertex_world, along);
            continue;
        }
        float facing = dot(N, toward) / MOTECH_PI;
        vec3 whole = reach * facing * own_share(light);
        float reaches;
        float sun = 0.0; /* what a shadow of a sun takes the tint of the rig by. No lamp has any. */
        bool own = light < own_end;
        if (shot || own) {
            reaches = motech_light_visibility(light);
            if (!shot) {
                whole *= lamp_share(path, light, reach);
                sun = step(motech_light_at(row).w, 0.0) * facing;
            } else if (wall && !weapon) {
                /* A wall nearer than a metre, 50 units, takes a shot as if it were a metre away, or the flash of the player's own
                 * weapon would turn the wall beside its barrel white. */
                vec3 offset = motech_light_at(row).xyz - vertex_world;
                float size = motech_light_at(row + 1).w;
                whole *= min((dot(offset, offset) + size * size) / (2500.0 + size * size), 1.0);
            }
        } else {
            if (dot(face_normal, toward) < 0.0) continue;
            /* The bake holds no visibility of its lamps. Where it is darker than the lamp alone would make it, a wall is between. */
            const vec3 EYE = vec3(0.2126, 0.7152, 0.0722);
            reaches = smoothstep(0.4, 0.8, dot(around, EYE) / max(dot(whole, EYE), 1e-7));
        }
        if (reaches <= 0.0 && sun <= 0.0) continue;
        mediump vec3 given = min(whole * reaches, vec3(LIGHT_MOST));
        mediump float visible = motech_shadow_run(int(entry.y), int(entry.z), entry.w > 0.5, vertex_world, along);
        if (shot) sum.shots += given * visible;
        else if (own) sum.own += given * visible + material.rig_tint.rgb * (sun * (1.0 - visible));
        else if (is_rest(light)) sum.dark = (1.0 - visible) * reaches;
        else sum.held += given * (1.0 - visible);
    }
    return sum;
}
/* The most light of shots on the weapon in the hand. */
float weapon_shots_most() { return WEAPON_SHOTS + material.rig_range.x; }
/* What the shots leave on the weapon in a level without a light profile. The limit holds the light and not the lit colour, so a
 * flash up close leaves the metal its texture. */
vec3 weapon_shots(vec3 light, vec3 albedo) { return albedo * motech_light_bend(light, weapon_shots_most()); }
/* RW_WEAPON_FLASH */
/* The rim multiplies the texture like all other light, so a black boot stays black, and shows half its strength. */
vec3 body_rim(vec3 N, vec3 V, vec3 albedo) {
    return motech_light_rim(N, V, material.rig_rim.rgb, material.rig_rim_aim.xyz) * albedo * 0.5;
}
/* The normal that the map gives a surface with the normal N. The tangents follow the texture on the screen, so a mirrored half
 * needs none of its own and shows no seam. A flat texel, 128 128 255, gives N back. */
vec3 surface_normal(vec3 N) {
    if (material.own_ambient.w < 0.5) return N;
    vec2 uv = vertex_uv * material.extra.zw;
    vec3 texel = texture(normal_map, uv).xyz;
    if (RW_STATE_FADE > 0.0) texel = mix(texel, texture(next_normal, uv).xyz, RW_STATE_FADE);
    vec3 tilt = (texel * 255.0 - vec3(128.0)) / 127.0;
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
/* How much of a cell of the outline of a preview its body covers (r_outline.h). */
float outline_cell(int first, ivec2 at) {
    ivec2 inside = clamp(at, ivec2(0), ivec2(63));
    int cell = inside.y * 64 + inside.x;
    return motech_light_at(first + (cell >> 2))[cell & 3];
}
/* The same at any place, softly between the cells. Off the mask is the background. */
float outline_covered(int first, vec2 place) {
    vec2 low = floor(place - vec2(0.5));
    vec2 share = place - vec2(0.5) - low;
    ivec2 cell = ivec2(low);
    return mix(mix(outline_cell(first, cell), outline_cell(first, cell + ivec2(1, 0)), share.x),
               mix(outline_cell(first, cell + ivec2(0, 1)), outline_cell(first, cell + ivec2(1, 1)), share.x), share.y);
}
/* How open the background is beside a surface with the normal N, from 0 inside the picture of the body to 1. The places looked at
 * lie in a row off the surface on the side that it faces in the picture, and all have to be open. Beside a shoulder they are.
 * Beside a strap on the chest lies the chest, and behind a small gap between the strap and the neck lies the neck. */
float outline_open(vec3 N, vec3 V) {
    int first = int(material.fade.y) * MOTECH_LIGHT_ROWS;
    vec4 across = motech_light_at(first);
    vec4 up = motech_light_at(first + 1);
    vec4 depth = motech_light_at(first + 2);
    vec4 here = vec4(vertex_world, 1.0);
    vec2 at = vec2(dot(across, here), dot(up, here)) / dot(depth, here);
    vec3 side = N - V * dot(N, V);
    vec2 way = vec2(dot(across.xyz, side), dot(up.xyz, side)) - at * dot(depth.xyz, side);
    float len2 = dot(way, way);
    if (len2 < 1e-12) return 0.0;
    way *= inversesqrt(len2) * motech_light_at(first + 3).x;
    float covered = 0.0;
    for (int far = 1; far <= 3; ++far) covered = max(covered, outline_covered(first + 4, at + way * float(far)));
    return 1.0 - smoothstep(0.15, 0.6, covered);
}
/* The light behind a preview on a surface that is shaded already: a thin edge where the surface turns away from the eye, faces
 * that light and ends the picture of the body. It fills what the colour leaves under white, so it shows on a shoulder that the
 * light of the draw lit fully. A normal far behind the outline is the back of a thin surface, which shows none. */
const vec3 COOL_EDGE = vec3(0.70, 0.86, 1.0); /* the light behind a preview, a cool line on the steel of the menus */
vec3 behind_light(vec3 shaded, vec3 tex, vec3 N, vec3 V) {
    float edge = 1.0 - abs(dot(N, V));
    float amount = material.own_behind.w * edge * edge * smoothstep(0.0, 0.5, dot(N, material.own_behind.xyz));
    if (amount <= 0.0) return shaded;
    return shaded + (vec3(1.0) - shaded) * mix(tex, COOL_EDGE, 0.7) * (amount * outline_open(N, V));
}
/* The relief of a surface whose light is in its colour already, and the shadow that a preview casts on itself: `open` is what
 * passes it. The small term keeps a face without light from flaring. */
vec3 relief(vec3 shaded, vec3 N, float open) {
    return shaded * (own_light(surface_normal(N), open) + vec3(0.02)) / (own_light(N, 1.0) + vec3(0.02));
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
/* The most that the light on a surface with a strong hue is lifted to keep its brightness. */
const float HUE_GAIN = 1.6;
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
mediump vec3 to_linear(mediump vec3 c) { return mix(c / 12.92, pow((c + vec3(0.055)) / 1.055, vec3(2.4)), step(vec3(0.04045), c)); }
mediump vec3 to_screen(mediump vec3 c) {
    c = clamp(c, 0.0, 1.0);
    return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - vec3(0.055), step(vec3(0.0031308), c));
}
/* An item to pick up reads in every corner and stays in its room. The light from all sides on it never falls under PICKUP_FLOOR,
 * a little more from above and less from below. That is linear light, which a white item shows as 0.22 to 0.28 on the screen.
 * Its outline takes PICKUP_RIM more, through its texture as all light, so a face that turns away gets no pale veil. Both have
 * the tint of the light there and no fixed white, at the same brightness for every tint. */
const float PICKUP_FLOOR = 0.051;
const float PICKUP_TURN = 0.012;
const float PICKUP_RIM = 0.18;
const vec3 PICKUP_EYE = vec3(0.2126, 0.7152, 0.0722);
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
    return is_weapon() || is_pickup() ? min(material.rig_ground.w, WEAPON_CEILING) : material.rig_ground.w;
}
/* The weak light around a body on a surface with the normal N. */
vec3 air_light(vec3 N) {
    vec3 weight = N * N;
    return weight.x * material.air[N.x < 0.0 ? 1 : 0].rgb + weight.y * material.air[N.y < 0.0 ? 3 : 2].rgb +
           weight.z * material.air[N.z < 0.0 ? 5 : 4].rgb;
}
/* What a platform holds off the floor under it of the light that comes from all sides (R_REST_PLATFORM in r_public.h, a body has
 * tiles of less strength), and the most that the shadows of all lamps take of the baked light, which holds the light that bounced
 * too. */
const float SHADOW_REST = 0.65;
const float SHADOW_MOST = 0.55;
/* The lamps and the baked light on a wall, with the shadows of the bodies. A body casts from each of its strongest lamps, and
 * that shadow takes the light of its own lamp alone, from the baked light when the bake holds the lamp. The rest of the light
 * has one shadow, by the share that it has of all light on the body, so a fighter stands on the floor under many lamps and
 * under none. Where a wall holds a lamp off already, the body takes nothing more, so no shadow lies in a shadow. */
vec3 wall_light(Gathered light, vec3 around) {
    return (around - min(light.held, around * SHADOW_MOST) + light.own) * (1.0 - SHADOW_REST * light.dark);
}
/* The body that takes any draw (RW_ROLE 0) is for a device that has no want of registers: a desktop, or a processor that steps the
 * shader itself. It keeps what the light of a surface read. The program of a role reads it once more, which costs a phone GPU less
 * than to hold it through the loop. */
#define RW_KEEPS_READS (RW_ROLE == 0)
#if RW_KEEPS_READS
vec4 kept_texel = vec4(0.0);
vec3 kept_normal = vec3(0.0, 1.0, 0.0);
vec3 kept_bake = vec3(0.0);
#endif
/* The baked light of a wall. */
vec3 lit_bake() {
    vec3 stored = textureLod(bake_light, vertex_color.rg, 0.0).rgb;
    return stored * stored * material.level.z;
}
/* The side that a surface shows, without the relief of a map. Its normal is not short. */
vec3 lit_side(int path) {
    return vertex_normal * (inversesqrt(dot(vertex_normal, vertex_normal)) *
                            (path < LIT_LEVEL && path != LIT_RIG ? 1.0 : material.rig_fog.w));
}
/* The normal of a lit surface with its relief: from its map, or in a level without a light profile from the brightness of its
 * texture. The weapon fills the view from a hand's length, where a bump from its texture reads as noise. */
vec3 lit_normal(int path, vec3 smooth_side) {
    vec3 N = surface_normal(smooth_side);
    bool textured = RW_STATE_COMBINER < 0.5;
    if (path == LIT_RIG && textured && material.rig_range.z > 0.5 && !is_weapon() && material.own_ambient.w < 0.5)
#if RW_KEEPS_READS
        N = bump_normal(N, vertex_world, dot(kept_texel.rgb, vec3(0.299, 0.587, 0.114)));
#else
        N = bump_normal(N, vertex_world, dot(surface_texel(vertex_uv * RW_STATE_SHIFT).rgb, vec3(0.299, 0.587, 0.114)));
#endif
    return N;
}
/* The light of the draw's lights on a surface, added up before its colour is read. So the loop keeps nothing of that colour in the
 * registers of a phone GPU. */
Gathered lit_gather(int path) {
    if (dot(vertex_normal, vertex_normal) < 0.01) return Gathered(vec3(0.0), vec3(0.0), vec3(0.0), 0.0, 1.0);
    vec3 smooth_side = lit_side(path);
    face_find(smooth_side);
    /* A body counts every light as its own: what a shadow leaves is a matter of suns, and no shot is one. */
    int own_end = int(material.rig_sky.w), shots_first = own_end;
    vec3 around = vec3(0.0);
    if (path == LIT_RIG) {
        if (!is_weapon()) own_end = shots_first = light_total();
    } else if (path == LIT_WALL) {
        shots_first = level_total();
        around = lit_bake();
        wall_visibility = textureLod(bake_visibility, vertex_color.rg, 0.0);
    } else if (path == LIT_LEVEL) {
        own_end = shots_first = is_weapon() ? level_total() : light_total();
    }
    vec3 N = lit_normal(path, smooth_side);
#if RW_KEEPS_READS
    kept_normal = N;
    kept_bake = around;
#endif
    return gather_lights(path, own_end, shots_first, N, smooth_side, around);
}
/* The colour of a lit surface. light is what lit_gather gives it, tex its texel and shaded its colour before any light. */
vec3 lit_surface(int path, Gathered light, vec4 tex, vec3 shaded) {
    float len2 = dot(vertex_normal, vertex_normal);
    bool flat_draw = len2 < 0.01;
    if (flat_draw && path < LIT_LEVEL) return shaded;
    bool weapon = is_weapon();
    bool pickup = is_pickup();
    bool textured = RW_STATE_COMBINER < 0.5;
    /* A baked wall keeps its place in the images in the red and green of its vertex colour, and takes its colour from the
     * texture alone. On any other surface the vertex colour is paint. */
    bool wall = path == LIT_WALL;
#if RW_KEEPS_READS
    vec3 N = kept_normal;
#else
    vec3 N = flat_draw ? vec3(0.0, 1.0, 0.0) : lit_normal(path, lit_side(path));
#endif
    vec3 V = eye_from(vertex_world);
    float exposure = material.level.y * (wall ? 1.0 : material.room.y);
    vec3 albedo = tex.rgb;
    vec3 around = vec3(0.0);
    vec3 tint = vec3(1.0);
    if (path == LIT_RIG) {
        /* The baked shade is no floor under the lights. It only tells how far a corner is closed to the light from all sides. */
        float open = 1.0;
        if (textured) {
            float peak = max(vertex_color.r, max(vertex_color.g, vertex_color.b));
            /* A near black colour states no hue: its low steps would read as a strong tint, so the hue fades to white. */
            vec3 hue = (vertex_color.rgb + vec3(0.04)) / (peak + 0.04);
            /* A blue or red hue would swallow most of a white light, so a room gets back the brightness that its hue takes. */
            if (weapon) hue = weapon_hue(hue);
            else hue *= min(1.0 / dot(hue, vec3(0.2126, 0.7152, 0.0722)), HUE_GAIN);
            albedo = mix(tex.rgb * hue, material.tint.rgb, material.tint.a);
            if (!weapon) open = mix(0.3, 1.0, smoothstep(0.0, 0.4, peak));
        }
        around = motech_light_ambient(N, material.rig_sky.rgb, material.rig_ground.rgb) * open;
        if (pickup) {
            /* This light is added as the screen has it, so the floor goes there and back. */
            tint = pickup_tint(to_linear(material.rig_sky.rgb) + to_linear(material.rig_ground.rgb));
            around = to_screen(pickup_floor(to_linear(around), N, tint));
        }
    } else if (wall) {
#if RW_KEEPS_READS
        around = flat_draw ? lit_bake() : kept_bake;
#else
        around = lit_bake();
#endif
    } else if (path == LIT_LEVEL) {
        around = air_light(N);
        if (pickup) {
            tint = pickup_tint(material.air[0].rgb + material.air[1].rgb + material.air[2].rgb + material.air[3].rgb +
                               material.air[4].rgb + material.air[5].rgb);
            around = pickup_floor(around * exposure, N, tint) / max(exposure, 1e-6);
        }
    }
    if (!flat_draw) {
        if (has_own_light()) shaded = relief(shaded, vertex_normal * inversesqrt(len2), light.open);
        if (has_light_behind()) shaded = behind_light(shaded, tex.rgb, N, V);
    }
    if (path == LIT_SELF) return shaded;
    if (!textured) albedo = shaded;
    if (path == LIT_BAKED) {
        /* The sum bends toward white and never reaches it, so no pool of light goes flat. */
        vec3 added = weapon ? weapon_shots(light.shots, albedo) : motech_light_bend(albedo * light.shots, 0.9);
        return shaded + added * (vec3(1.0) - shaded);
    }
    if (path >= LIT_LEVEL) {
        if (textured && !wall) albedo *= vertex_color.rgb;
        albedo = to_linear(mix(albedo, material.tint.rgb, material.tint.a));
    }
    around = wall ? wall_light(light, around) : around + light.own;
    vec3 rim = vec3(0.0);
    if (!flat_draw && pickup)
        rim = pickup_rim(N, V, tint) * (path == LIT_RIG ? to_linear(albedo) : albedo); /* linear on either path */
    else if (!flat_draw && is_body())
        rim = body_rim(N, V, albedo);
    vec3 color = albedo * around;
    if (path == LIT_RIG) {
        /* The metal in the hand is brighter than most walls, so in a level without a light profile it takes seven tenths of the
         * light and less of its own flash. */
        if (weapon) color = color * 0.7 + weapon_shots(light.shots, albedo) * 0.7;
        if (pickup) {
            color /= max(max(color.r, max(color.g, color.b)), 1.0);
            color = to_screen(to_linear(color) + rim);
        } else {
            color += rim;
        }
        return motech_light_bend(color, surface_ceiling());
    }
    /* The shots on the weapon and the outline of a pickup stand beside the exposure. */
    vec3 beside = vec3(0.0);
    if (weapon)
        beside = albedo * weapon_flash(around * exposure, light.shots * material.level.y, weapon_shots_most());
    else
        color += albedo * light.shots;
    if (pickup)
        beside = rim;
    else
        color += rim;
    return to_screen(motech_light_bend(color * exposure + beside, surface_ceiling()));
}
#if RW_ROLE > 0 && RW_ROLE < 4
/* All light on a wall, a body or the weapon in the hand of a level with a light profile, under the exposure. The colour of the
 * surface multiplies every part of it. So it comes before the first texel, and the loop over the lights keeps none of that colour
 * beside it. It is what lit_surface adds up for the same draw. */
vec3 role_light() {
    float len2 = dot(vertex_normal, vertex_normal);
    bool flat_draw = len2 < 0.01;
    float exposure = material.level.y * (is_baked() ? 1.0 : material.room.y);
    vec3 N = vec3(0.0, 1.0, 0.0);
    vec3 smooth_side = N;
    if (!flat_draw) {
        smooth_side = vertex_normal * (inversesqrt(len2) * material.rig_fog.w);
        face_find(smooth_side);
        N = surface_normal(smooth_side);
    }
#if RW_ROLE == 1
    vec3 stored = textureLod(bake_light, vertex_color.rg, 0.0).rgb;
    vec3 around = stored * stored * material.level.z;
    if (flat_draw) return around * exposure;
    wall_visibility = textureLod(bake_visibility, vertex_color.rg, 0.0);
    Gathered light = gather_lights(LIT_WALL, int(material.rig_sky.w), level_total(), N, smooth_side, around);
    return (wall_light(light, around) + light.shots) * exposure;
#elif RW_ROLE == 2
    if (flat_draw) return air_light(N) * exposure;
    Gathered light = gather_lights(LIT_LEVEL, light_total(), light_total(), N, smooth_side, vec3(0.0));
    vec3 rim = motech_light_rim(N, eye_from(vertex_world), material.rig_rim.rgb, material.rig_rim_aim.xyz) * 0.5;
    return (air_light(N) + light.own + rim) * exposure;
#else
    Gathered light = Gathered(vec3(0.0), vec3(0.0), vec3(0.0), 0.0, 1.0);
    if (!flat_draw) light = gather_lights(LIT_LEVEL, level_total(), level_total(), N, smooth_side, vec3(0.0));
    vec3 around = (air_light(N) + light.own) * exposure;
    return around + weapon_flash(around, light.shots * material.level.y, weapon_shots_most());
#endif
}
#endif
#if RW_ROLE == 9
/* The same for the weapon in the hand of a level without a light profile, whose light the screen has as it is. */
vec3 rig_weapon_light() {
    /* The even light comes first, so the normal does not wait in a register for the end of the loop. */
    mediump vec3 around = motech_light_ambient(lit_normal(LIT_RIG, lit_side(LIT_RIG)), material.rig_sky.rgb, material.rig_ground.rgb);
    Gathered light = lit_gather(LIT_RIG);
    return (around + light.own + motech_light_bend(light.shots, weapon_shots_most())) * 0.7;
}
/* Its colour under that light. A draw without normals keeps its own. */
vec3 rig_weapon(vec3 light, vec4 tex, vec3 shaded) {
    if (dot(vertex_normal, vertex_normal) < 0.01) return shaded;
    vec3 albedo = shaded;
    if (material.combiner.x < 0.5) {
        float peak = max(vertex_color.r, max(vertex_color.g, vertex_color.b));
        albedo = mix(tex.rgb * weapon_hue((vertex_color.rgb + vec3(0.04)) / (peak + 0.04)), material.tint.rgb, material.tint.a);
    }
    return motech_light_bend(albedo * light, surface_ceiling());
}
#endif
/* What lit_surface gives a baked wall that no light reaches. */
mediump vec3 quiet_wall(mediump vec4 tex, mediump vec3 shaded) {
    mediump vec3 stored = textureLod(bake_light, vertex_color.rg, 0.0).rgb;
    vec3 around = stored * stored * material.level.z;
    mediump vec3 albedo = material.combiner.x < 0.5 ? tex.rgb : shaded;
    albedo = to_linear(mix(albedo, material.tint.rgb, material.tint.a));
    return to_screen(motech_light_bend(albedo * around * material.level.y, material.rig_ground.w));
}
#endif
#if RW_HAS_PROGRAM && !RW_STATE_FIXED
/* The legacy combiner, whose selectors the host has resolved for the draw (motech/combiner.h). */
vec4 motech_combine_at(int row) { return material.forms[row]; }
/* MOTECH_COMBINER */
mediump vec4 combine_modes(mediump vec4 tex, mediump vec4 shade) {
    mediump vec4 comb = motech_combine(0, tex, shade, vec4(0.0));
    return RW_STATE_TWO_CYCLE > 0.5 ? motech_combine(10, tex, shade, comb) : comb;
}
#elif RW_HAS_PROGRAM
/* The same for a device with a program for each state. Its selectors are constants, so its compiler drops every branch here.
 * The legacy combiner: per cycle and channel (A - B) * C + D over the selected inputs, clamped. The selectors are the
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
vec4 combine_cycle(vec4 rgb, vec4 alpha, vec4 tex, vec4 shade, vec4 comb) {
    vec3 color = (combine_color_input(int(rgb.x), tex, shade, comb) - combine_color_input(int(rgb.y), tex, shade, comb)) *
                     combine_color_input(int(rgb.z), tex, shade, comb) +
                 combine_color_input(int(rgb.w), tex, shade, comb);
    float a = (combine_alpha_input(int(alpha.x), tex, shade, comb) - combine_alpha_input(int(alpha.y), tex, shade, comb)) *
                  combine_alpha_input(int(alpha.z), tex, shade, comb) +
              combine_alpha_input(int(alpha.w), tex, shade, comb);
    return clamp(vec4(color, a), 0.0, 1.0);
}
mediump vec4 combine_modes(mediump vec4 tex, mediump vec4 shade) {
    vec4 comb = combine_cycle(RW_STATE_COLOR_1, RW_STATE_ALPHA_1, tex, shade, vec4(0.0));
    if (RW_STATE_TWO_CYCLE > 0.5) comb = combine_cycle(RW_STATE_COLOR_2, RW_STATE_ALPHA_2, tex, shade, comb);
    return comb;
}
#endif
#if RW_HAS_SURFACE
/* RW_SOFT_DEPTH */
/* A per pixel noise in 0..1 for the legacy noise alpha compare. The console redrew it every video frame, so it is by
 * pixel and by the frame seed light_info.y, which the host steps at 30 hertz of the wall clock: the static crawls at the
 * same speed at any render rate and every pass of one frame holds the same noise. */
float pixel_noise() {
#if RW_SHADER_ES2
    /* GLSL ES 1.00 has no integer hash. This one has the same spread and other values. */
    vec2 p = gl_FragCoord.xy + vec2(mod(material.light_info.y, 64.0)) * vec2(5.588238, 3.217);
    return floor(256.0 * fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715))))) / 256.0;
#else
    uvec2 p = uvec2(gl_FragCoord.xy);
    uint h = p.x * 1973u + p.y * 9277u + uint(material.light_info.y) * 26699u + 26699u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return float(h & 255u) / 256.0;
#endif
}
#endif
#if RW_VARIANT == 2
void main() {
    /* No alpha compare and no fog on a glyph: the guest draws it in blend mode 21 with fog off. */
    vec4 glyph = glyph_color();
    RW_WRITE(vec4(glyph.rgb * material.combiner.w, glyph.a));
}
#elif RW_VARIANT == 5
void main() {
    vec4 smoothed = fxaa_color();
    RW_WRITE(vec4(smoothed.rgb * material.combiner.w, smoothed.a));
}
#else
void main() {
#if RW_ROLE > 0 && RW_ROLE < 4
    mediump vec3 light = role_light();
#elif RW_ROLE == 9
    vec3 light = rig_weapon_light();
#elif RW_HAS_LIGHTS && RW_VARIANT != 8
#if RW_ROLE == 0
    bool rig = abs(material.rig_fog.w) > 0.5;
    bool self_lit = material.rig_fog.w > 1.5;
    bool takes_light = self_lit ? has_own_light() : rig || material.light_info.x > 0.5;
    int path = self_lit                 ? LIT_SELF
               : !rig                   ? LIT_BAKED
               : material.level.x < 0.5 ? LIT_RIG
               : is_baked()             ? LIT_WALL
                                        : LIT_LEVEL;
#else
    const int path = RW_ROLE == 7 ? LIT_SELF : RW_ROLE == 6 ? LIT_RIG : RW_ROLE == 8 ? LIT_LEVEL : LIT_BAKED;
    const bool rig = RW_ROLE > 5;
    bool takes_light = RW_ROLE != 7 || has_own_light();
#endif
    Gathered light = Gathered(vec3(0.0), vec3(0.0), vec3(0.0), 0.0, 1.0);
#if RW_KEEPS_READS
    kept_texel = surface_texel(vertex_uv * RW_STATE_SHIFT);
#endif
    if (takes_light) light = lit_gather(path);
#endif
    /* The tile shift scales the coordinate before wrap, mirror and clamp, which the sampler applies. */
#if RW_HAS_LIGHTS && RW_VARIANT != 8 && RW_ROLE == 0
    vec4 tex = kept_texel;
#else
    mediump vec4 tex = surface_texel(vertex_uv * RW_STATE_SHIFT);
#endif
    mediump vec4 shade = vertex_color;
#if RW_HAS_LIGHTS
    /* A baked wall keeps its place in the images in the red and green of its vertex colour. That place is no shade: the bake
     * is its light, so every combiner reads a white shade. Or a colour mixed by program, as a liquid's, loses a channel by
     * where it happens to lie in the images. */
    if (material.level.x > 0.5 && is_baked()) shade.rgb = vec3(1.0);
#endif
    mediump vec4 shaded;
    if (RW_STATE_COMBINER < 0.5) {
        shaded = tex * shade;
    } else if (RW_STATE_COMBINER < 1.5) {
        shaded = shade;
    } else if (RW_STATE_COMBINER < 2.5) {
        shaded = vec4(tex.rgb, tex.a * shade.a);
    } else if (RW_STATE_COMBINER < 3.5) {
        shaded = vec4(mix(shade.rgb, tex.rgb, tex.a), shade.a);
    } else {
#if RW_HAS_PROGRAM
        shaded = combine_modes(tex, shade);
#else
        shaded = tex * shade;
#endif
    }
    shaded.rgb = mix(shaded.rgb, material.tint.rgb, RW_STATE_TINT);
#if RW_HAS_COMPARE
    if (RW_STATE_COMPARE > 0.5) {
        /* Rounded as the alpha is, or a surface whose alpha is the cutoff itself would drop as a whole. */
        mediump float cutoff = material.parameters.x;
        if (RW_STATE_COMPARE < 1.5) {
            if (shaded.a < cutoff)
                discard;
        } else if (RW_STATE_COMPARE < 2.5) {
            if (shaded.a >= cutoff)
                discard;
        } else if (shaded.a < pixel_noise()) {
            discard;
        }
    }
#endif
#if RW_VARIANT == 8
    shaded.rgb = quiet_wall(tex, shaded.rgb);
#elif RW_ROLE == 9
    shaded.rgb = rig_weapon(light, tex, shaded.rgb);
#elif RW_ROLE > 0 && RW_ROLE < 4
    /* A colour that no texture gives takes the tint once more, as in lit_surface. */
    mediump vec3 albedo = mix(shaded.rgb, material.tint.rgb, RW_STATE_COMBINER < 0.5 ? 0.0 : material.tint.a);
    shaded.rgb = to_screen(motech_light_bend(to_linear(albedo) * light, surface_ceiling()));
#elif RW_HAS_LIGHTS
    if (takes_light) shaded.rgb = lit_surface(path, light, tex, shaded.rgb);
    /* A part that adds its light onto the frame keeps its black clear. Under Dynamic the light of the level falls on the weapon as
     * well, with no floor. */
    if (is_weapon() && material.camera_pos.w < 0.5 && !rig)
        shaded.rgb = weapon_floor(shaded.rgb, tex.rgb);
#endif
    /* One fog for both lighting modes. The host states the mode, the colour and the range (Sys_GpuFogUniforms). */
    if (RW_STATE_FOG > 0.5) {
        mediump float factor;
        if (RW_STATE_FOG > 1.5 && RW_STATE_FOG < 2.5) {
            factor = clamp(vertex_fog, 0.0, 1.0);
        } else {
            /* Mode 1: linear depth. Mode 3: enhanced depth. */
            factor = RW_STATE_FOG > 2.5 ? fog_enhanced(vertex_clip, material.parameters.z, material.parameters.w)
                                        : fog_linear(vertex_clip, material.parameters.z, material.parameters.w);
        }
        if (RW_STATE_FOG_MIX > 1.5)
            shaded.a *= 1.0 - factor;
        else if (RW_STATE_FOG_MIX > 0.5)
            shaded.rgb *= 1.0 - factor;
        else
            shaded.rgb = mix(shaded.rgb, material.fog_color.rgb, factor);
    }
    if (RW_STATE_SOFT > 0.0)
        shaded.a *= soft_share(soft_distance(scene_depth_here(), material.soft.y, material.soft.z), vertex_clip.y, RW_STATE_SOFT);
    RW_WRITE(vec4(shaded.rgb * material.combiner.w, shaded.a)); /* combiner.w is the brightness */
}
#endif

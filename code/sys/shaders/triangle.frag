/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The mesh fragment stage, one body for both devices. The prologue in front of it (prologue_spirv.glsl or
 * prologue_es3.glsl) gives the version line and the placement macros. */
/* RW_VARIANT picks how much of the body is built. 0 is the whole body. 1 (plain) has the modulate, untextured, texture only
 * and decal combiners, the tint, the alpha compare and linear or vertex factor fog, with no lights, no combiner program, no
 * glyph and no volumetric fog. 2 (glyph) draws only the glyph. 3 (lit) is plain with the dynamic lights and no shadow
 * casters. The host picks the smallest body that holds what a draw asks for, so a body never runs a branch the draw
 * cannot take. */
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
/* The frame's point lights, three vec4 each (position and one over radius, colour and intensity, falloff and shadow flags
 * and wrap and spec scale), and its shadow casters, one vec4 each (position and radius). Neither has a fixed count. */
#if RW_SHADER_SPIRV
layout(set = 2, binding = 1, std430) readonly buffer Lights {
    vec4 data[];
} lights;
layout(set = 2, binding = 2, std430) readonly buffer Casters {
    vec4 data[];
} casters;
vec4 light_at(int index) { return lights.data[index]; }
vec4 caster_at(int index) { return casters.data[index]; }
#else
/* GLES 3.0 has no storage buffers: both lists are RGBA32F data textures, 1024 texels a row, read with texelFetch. */
uniform sampler2D light_data;
uniform sampler2D caster_data;
vec4 light_at(int index) { return texelFetch(light_data, ivec2(index & 1023, index >> 10), 0); }
vec4 caster_at(int index) { return texelFetch(caster_data, ivec2(index & 1023, index >> 10), 0); }
#endif
RW_UNIFORM_BLOCK(3, 0) Material {
    vec4 parameters;
    vec4 fog_color;
    vec4 combiner;
    vec4 light_info;  /* x lit, y the noise seed of this frame, z body pass, w weapon pass */
    vec4 camera_pos;  /* xyz the eye, w the draw adds its light onto the frame */
    vec4 counts;      /* the lights that shine on this pass, then the casters, each as low 16 bits then high bits */
    vec4 extra;       /* x fog mix, y two cycle combiner, z and w the tile shift scale of s and t */
    vec4 prim_color;
    vec4 env_color;
    vec4 comb[4];     /* the legacy combiner selectors A B C D: cycle 0 colour, cycle 0 alpha, cycle 1 colour, cycle 1 alpha */
    vec4 tint;        /* rgb the tint colour, a the amount: a constant mix of the colour after the combiner */
    vec4 rig_ambient; /* rgb the level rig's ambient light, w the number of rig lights at the head of the light list */
    vec4 rig_fog;     /* rgb the rig's fog colour, w 0 without the rig, 2 for a self lit surface, else the sign that turns
                         the normal outward */
    vec4 rig_range;   /* x and y the view distances where the rig's fog starts and is full, z bump maps, w shadow tier */
} material;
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
/* The interpreter's dynamic light shading, the same maths on a count that has no limit. */
vec3 apply_lights(vec3 baseColor, vec3 worldPos, vec3 worldNrm) {
    /* A count rides as its low and high 16 bits, each exact in a float, so a count is exact however large it is. */
    int lightCount = int(material.counts.y) * 65536 + int(material.counts.x);
    int casterCount = int(material.counts.w) * 65536 + int(material.counts.z);
    bool weaponPass = material.light_info.w > 0.5;
    int rigCount = int(material.rig_ambient.w);
    int shadowTier = int(material.rig_range.w + 0.5);
    /* The weapon keeps its key light with no light in the frame. */
    if (lightCount <= rigCount && !weaponPass) return baseColor;
    if (!weaponPass) {
        bool reached = false;
        for (int i = rigCount; i < lightCount; ++i) {
            vec4 posRad = light_at(i * 3);
            vec3 toLight = posRad.xyz - worldPos;
            float reach = posRad.w;
            if (dot(toLight, toLight) * reach * reach < 1.0) {
                reached = true;
                break;
            }
        }
        if (!reached) return baseColor;
    }
    float nlen2 = dot(worldNrm, worldNrm);
    if (nlen2 < 0.01) return baseColor;
    vec3 N = worldNrm * inversesqrt(nlen2);
    vec3 V = (weaponPass && lightCount > 0) ? normalize(material.camera_pos.xyz - worldPos) : vec3(0.0);
    vec3 litAdd = vec3(0.0);
    vec3 litFlash = vec3(0.0);
    float backShadow = 1.0;
    for (int i = rigCount; i < lightCount; ++i) {
        vec4 posRad = light_at(i * 3);
        vec4 colInt = light_at(i * 3 + 1);
        vec4 lp = light_at(i * 3 + 2);
        vec3 Lvec = posRad.xyz - worldPos;
        float invRad = posRad.w;
        float dist2 = dot(Lvec, Lvec);
        if (dist2 * invRad * invRad < 1.0) {
            float invDist = inversesqrt(max(dist2, 1e-6));
            float dist = dist2 * invDist;
            vec3 L = Lvec * invDist;
            float linAtt = max(1.0 - dist * invRad, 0.0);
            float hasParams = step(0.01, lp.x);
            float falloffExp = mix(2.0, lp.x, hasParams);
            float castShadow = mix(1.0, mod(lp.y, 2.0), hasParams);
            float gunFlash = (weaponPass && hasParams > 0.5 && lp.y > 1.5) ? 1.0 : 0.0;
            float wrapFloor = mix(0.22, lp.z, hasParams);
            float specScale = mix(0.42, lp.w, hasParams);
            float att = (linAtt > 0.0) ? pow(max(linAtt, 1e-6), falloffExp) : 0.0;
            float ndotl = dot(N, L);
            if (ndotl > 0.0) {
                float shadow = 1.0;
#if RW_HAS_FULL
                bool casts = shadowTier >= 3 || (shadowTier == 2 && abs(N.y) > 0.7);
                if (casts && castShadow > 0.5 && !weaponPass && casterCount > 0) {
                    for (int c = 0; c < casterCount; ++c) {
                        vec4 caster = caster_at(c);
                        vec3 oc = caster.xyz - worldPos;
                        float proj = dot(oc, L);
                        if (proj > 2.0 && proj < dist - 2.0) {
                            float perp2 = max(dot(oc, oc) - proj * proj, 0.0);
                            float cr = caster.w;
                            float innerR = cr * 0.65;
                            float softW = max(cr * 0.60, 1.0);
                            float maxR = innerR + softW;
                            if (perp2 < maxR * maxR) {
                                if (perp2 <= innerR * innerR) {
                                    shadow *= 0.22;
                                } else {
                                    float soft = clamp((sqrt(perp2) - innerR) / softW, 0.0, 1.0);
                                    shadow *= mix(0.22, 1.0, soft);
                                }
                            }
                        }
                    }
                }
#endif
                float diff = wrapFloor + (1.0 - wrapFloor) * ndotl;
                float diffScale = weaponPass ? mix(0.28, 0.62, gunFlash) : 1.0;
                vec3 lit = colInt.rgb * (colInt.w * att * diff * shadow * diffScale);
                if (weaponPass) {
                    vec3 H = normalize(L + V);
                    float nh = max(dot(N, H), 0.0);
                    float nh2 = nh * nh;
                    float nh4 = nh2 * nh2;
                    float nh8 = nh4 * nh4;
                    float specInt = min(colInt.w, 1.5);
                    float spec = (nh8 * nh8) * specScale * 0.45 * att * specInt;
                    lit += colInt.rgb * spec;
                }
                if (gunFlash > 0.5) litFlash += lit; else litAdd += lit;
            } else {
                if (wrapFloor > 0.5 && ndotl > -0.18) {
                    float graze = clamp((ndotl + 0.18) / 0.18, 0.0, 1.0);
                    float grazeScale = weaponPass ? mix(0.28, 0.62, gunFlash) : 1.0;
                    vec3 grazeLit = colInt.rgb * (colInt.w * att * wrapFloor * 0.55 * graze * grazeScale);
                    if (gunFlash > 0.5) litFlash += grazeLit; else litAdd += grazeLit;
                } else if (castShadow > 0.5) {
                    float darkScale = weaponPass ? 0.38 : 0.22;
                    float dark = clamp((-ndotl) * att * colInt.w * darkScale, 0.0, 0.36);
                    backShadow = min(backShadow, 1.0 - dark);
                }
            }
        }
    }
    if (weaponPass) {
        float gunKey = dot(N, vec3(0.350374, 0.820876, 0.450481));
        float gunShade = mix(0.84, 1.08, clamp(gunKey * 0.5 + 0.5, 0.0, 1.0));
        baseColor *= gunShade;
        float wpPeak = max(litAdd.r, max(litAdd.g, litAdd.b));
        if (wpPeak > 0.0001) {
            float wpCap = 0.52;
            float wpSoft = (wpPeak * wpCap) / (wpCap + wpPeak);
            litAdd *= (wpSoft / wpPeak);
        }
        float flPeak = max(litFlash.r, max(litFlash.g, litFlash.b));
        if (flPeak > 0.0001) {
            float flCap = 0.46;
            float flSoft = (flPeak * flCap) / (flCap + flPeak);
            litFlash *= (flSoft / flPeak);
        }
        return clamp(baseColor * backShadow + (baseColor * 0.90 + vec3(0.08)) * (litAdd + litFlash), 0.0, 1.0);
    }
    /* A body stands inside its own muzzle flash. Without a ceiling the flash clips its texture to flat yellow. */
    if (material.light_info.z > 0.5) {
        float bodyPeak = max(litAdd.r, max(litAdd.g, litAdd.b));
        if (bodyPeak > 0.0001) {
            float bodyCap = 0.5;
            litAdd *= bodyCap / (bodyCap + bodyPeak);
        }
    }
    return clamp(baseColor * backShadow + (baseColor * 0.85 + vec3(0.15)) * litAdd, 0.0, 1.0);
}
#endif
#if RW_HAS_LIGHTS
/* How much of a directional rig light reaches the surface past the bodies that stand toward it. ground says the surface
 * faces up. The shadow tier picks the shape: 1 a round disc on the floor under the body, 2 a soft shadow on floors that
 * leans away from the light, 3 that shadow at full strength on every surface. */
float rig_shadow(vec3 worldPos, vec3 toward, bool ground) {
    float shade = 1.0;
#if RW_HAS_FULL
    int tier = int(material.rig_range.w + 0.5);
    if (tier < 3 && !ground) return shade;
    int casterCount = int(material.counts.w) * 65536 + int(material.counts.z);
    for (int c = 0; c < casterCount; ++c) {
        vec4 caster = caster_at(c);
        vec3 oc = caster.xyz - worldPos;
        if (tier == 1) {
            /* The frugal disc: no ray, only the distance from the body's upright axis, faded by height below it. */
            float disc = mix(0.45, 1.0, smoothstep(caster.w * 0.8, caster.w * 1.1, length(oc.xz)));
            if (oc.y > 0.0) shade *= mix(disc, 1.0, smoothstep(caster.w * 2.5, caster.w * 4.0, oc.y));
            continue;
        }
        /* The body is a post from its feet to its head, so its shadow starts at the feet and leans away from the light.
         * This is the height over the centre where the ray toward the light passes nearest to the post. */
        float level = max(1.0 - toward.y * toward.y, 1e-3);
        float at = clamp((dot(oc, toward) * toward.y - oc.y) / level, -caster.w * 2.25, caster.w * 1.25);
        vec3 nearest = oc + vec3(0.0, at, 0.0);
        float proj = dot(nearest, toward);
        /* Only a surface past the post is shaded, so a body's own lit side stays lit. The ground below the body takes a
         * rounded end around the feet too, or the shadow would be cut off straight across them. */
        bool contact = ground && oc.y > caster.w;
        if (contact || proj > 2.0) {
            vec3 off = nearest - toward * (contact ? max(proj, 0.0) : proj);
            float perp = length(off);
            float cast_here = tier == 2 ? mix(0.5, 1.0, smoothstep(caster.w * 0.35, caster.w * 1.5, perp))
                                        : mix(0.35, 1.0, smoothstep(caster.w * 0.65, caster.w * 1.25, perp));
            /* The level does not block this shadow, so it fades out by height below the body. A standing fighter's feet
             * are a little over two radii under its centre, at any slant of the light. A body on a ledge leaves no mark
             * on the floor under the ledge. */
            shade *= mix(cast_here, 1.0, smoothstep(caster.w * 2.5, caster.w * 4.0, oc.y));
        }
    }
#endif
    return shade;
}
/* The light the level rig puts on a surface: its ambient and each of its lights, wrapped a quarter past the terminator so
 * a low poly body shows no stair there. open is the share of that light a surface baked near black still takes. fill is
 * the floor under it, the baked shade, so a dark view stays as readable as it was baked. A body's shadow is taken off after
 * the floor, so the floor never hides it. */
vec3 rig_light(vec3 N, vec3 worldPos, float open, float fill, bool ground) {
    vec3 total = material.rig_ambient.rgb;
    vec3 shadowed = vec3(0.0);
    int count = int(material.rig_ambient.w);
    for (int i = 0; i < count; ++i) {
        vec4 place = light_at(i * 3);
        vec4 colour = light_at(i * 3 + 1);
        vec4 aim = light_at(i * 3 + 2);
        vec3 toward = -aim.xyz;
        float att = 1.0;
        float shade = 1.0;
        if (place.w > 0.0) {
            vec3 offset = place.xyz - worldPos;
            float dist = length(offset);
            if (dist * place.w >= 1.0) continue;
            toward = offset / max(dist, 1e-3);
            att = (1.0 - dist * place.w) * (1.0 - dist * place.w);
            if (aim.w > -1.5) att *= smoothstep(aim.w, aim.w + 0.05, dot(-toward, aim.xyz));
        } else if (colour.w > 0.5 && material.rig_range.w > 0.5) {
            shade = rig_shadow(worldPos, toward, ground);
        }
        vec3 reached = colour.rgb * (att * clamp(dot(N, toward) * 0.75 + 0.25, 0.0, 1.0));
        total += reached;
        shadowed += reached * (1.0 - shade);
    }
    return max(min(total, vec3(1.6)) * open, vec3(fill)) - shadowed * open;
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
 * paints its metal in it, and its brightest faces roll off before they glare. */
vec3 weapon_hue(vec3 hue) { return mix(hue, vec3(dot(hue, vec3(0.299, 0.587, 0.114))), 0.5); }
vec3 weapon_knee(vec3 color) {
    float peak = max(color.r, max(color.g, color.b));
    return peak > 0.5 ? color * ((0.5 + (peak - 0.5) * 0.4) / peak) : color;
}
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
/* A textured surface under the rig: the texture and the hue of its vertex colour, without the shade baked into it. */
vec3 rig_surface(vec4 tex, vec3 shaded) {
    vec3 albedo = shaded;
    float nlen2 = dot(vertex_normal, vertex_normal);
    if (nlen2 < 0.01) return shaded;
    vec3 N = vertex_normal * (inversesqrt(nlen2) * material.rig_fog.w);
    float open = 1.0;
    float fill = 0.0;
    /* Read before the bump tilts the normal. */
    bool ground = N.y > 0.7;
    bool weapon = material.light_info.w > 0.5;
    if (material.combiner.x < 0.5) {
        float peak = max(vertex_color.r, max(vertex_color.g, vertex_color.b));
        /* A near black colour states no hue: its low steps would read as a strong tint, so the hue fades to white. */
        vec3 hue = (vertex_color.rgb + vec3(0.04)) / (peak + 0.04);
        if (weapon) hue = weapon_hue(hue);
        albedo = mix(tex.rgb * hue, material.tint.rgb, material.tint.a);
        /* Baked near black is a corner or a tunnel no lamp of the rig reaches: it stays in shade. */
        open = mix(0.3, 1.0, smoothstep(0.0, 0.25, peak));
        fill = peak;
        /* The weapon fills the view from a hand's length, where a bump from its texture reads as noise. */
        if (material.rig_range.z > 0.5 && !weapon)
            N = bump_normal(N, vertex_world, dot(tex.rgb, vec3(0.299, 0.587, 0.114)));
    }
    vec3 color = albedo * rig_light(N, vertex_world, open, fill, ground);
    return clamp(weapon ? weapon_knee(color) : color, 0.0, 1.0);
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
    rig = abs(material.rig_fog.w) > 0.5;
    if (rig && material.rig_fog.w < 1.5)
        shaded.rgb = rig_surface(tex, shaded.rgb);
    if (material.light_info.x > 0.5)
        shaded.rgb = apply_lights(shaded.rgb, vertex_world, vertex_normal);
    /* A part that adds its light onto the frame keeps its black clear. */
    if (material.light_info.w > 0.5 && material.camera_pos.w < 0.5)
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
            int light_total = int(material.counts.y) * 65536 + int(material.counts.x);
            vec3 scatter = vec3(0.0);
            int rig_total = int(material.rig_ambient.w);
            for (int i = rig_total; i < min(light_total, rig_total + 8); ++i) {
                vec4 pos_rad = light_at(i * 3);
                vec4 col_int = light_at(i * 3 + 1);
                vec3 to_light = (pos_rad.xyz - vertex_world) * pos_rad.w;
                scatter += col_int.rgb * col_int.a * (0.12 / (1.0 + dot(to_light, to_light)));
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

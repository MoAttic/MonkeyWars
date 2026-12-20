/* SPDX-License-Identifier: GPL-3.0-or-later */
/* OpenGL ES 3.0 video backend for Android: the same Sys_* video seam as code/sys/sys_video.c, drawing the same
 * R_CommandList of passes with the same shading. Clip depth arrives as 0..1 (SDL_GPU convention) and is remapped to GL's
 * -1..1 in the vertex shader, and clip y is flipped so a frame is the same picture as the Vulkan backend draws. Textures
 * keep UV (0,0) at the first row.
 *
 * Frames render into an offscreen target of the window size times the render scale (or a fixed size), optionally
 * multisampled, resolved into a plain target, and filtered to the window. Sys_CaptureFrame reads the resolved target, so
 * a capture is the same on every screen. GLES 3.0 has no storage buffers, so the lights and shadow casters are RGBA32F
 * data textures read with texelFetch: neither has a fixed count. */
#include "sys/sys_local.h"
#include "sys/sys_video_policy.h"
#include "sys/sys_world_seal.h"
#include "renderer/r_present.h"
#include "renderer/r_public.h"
#include <GLES3/gl3.h>
#include <fenv.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

SDL_Window *sys_window;
static SDL_GLContext context;
static GLuint program, vao, vertex_buffer, index_buffer, normal_buffer;
static GLint u_view_projection, u_model, u_fog_params, u_lit, u_material, u_texture, u_light_data, u_caster_data;
static GLuint samplers[3][3][2];
/* target_fbo holds the resolved colour (and a depth renderbuffer for the unsampled case). msaa_fbo holds the multisampled
 * colour and depth the passes draw into when MSAA is on. */
static GLuint target_fbo, target_color, target_depth;
/* The world seal (sys_world_seal.h): its program, the copy of the colour target it reads while it writes the target, and
 * the frame's runs. A single sampled target keeps its depth in a texture the seal samples (target_depth_texture); a
 * multisampled one resolves partly covered pixels itself and keeps the renderbuffer. */
static GLuint seal_program, seal_copy;
static GLint u_seal_color, u_seal_depth;
static SysSealRange *seal_ranges;
static size_t seal_range_count, seal_range_capacity;
static bool target_depth_texture;
static GLuint msaa_fbo, msaa_color_rb, msaa_depth_rb;
static GLuint white_texture;
static GLuint light_texture, caster_texture;
static GLsizei light_rows, caster_rows;
enum { kDataWidth = 1024 };
static GLuint *textures;
static size_t texture_count;
static const R_Texture *source_textures;
static bool resources_ready;
static int target_width, target_height, target_samples;
static int max_texture_size = 4096, max_samples = 1;
static float render_scale = 1.0f;
static uint32_t fixed_width, fixed_height;
static uint32_t msaa_samples = 1;
static bool has_frame;
static R_RenderStats last_stats;
static bool has_stats;
static Sys_LifecycleHook lifecycle_hook;
static void *lifecycle_context;
static uint64_t lifecycle_epoch;
static SDL_AtomicInt window_paused;
/* An armed capture: a pixel pack buffer filled inside the frame, read once its fence has signalled. */
static GLuint armed_pbo;
static GLsync armed_sync;
static int armed_width, armed_height;
static bool armed_request;
/* Per pass offsets, kept across frames so a frame allocates nothing. */
static uint32_t *pass_scratch;
static size_t pass_scratch_capacity;

/* The GLSL ES source is written as plain text and turned into a string here. A comma in it is fine. No preprocessor line
 * can sit in it, so the version line is added in front. */
#define GLSL(...) #__VA_ARGS__
/* The fragment shader is one string longer than the 4095 characters ISO C promises. Every GLES3 driver and both
 * compilers this builds with take a far longer one, so the pedantic length warning is off for these two definitions. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Woverlength-strings"

static const char *const vertex_source = "#version 300 es\n" GLSL(
    layout(location = 0) in vec3 position;
    layout(location = 1) in vec4 color;
    layout(location = 2) in vec2 uv;
    layout(location = 3) in vec3 normal;
    uniform mat4 view_projection;
    uniform mat4 model;
    uniform vec4 fog_params; /* near, far, vertex factor mode, enabled */
    uniform float lit;
    out vec4 vertex_color;
    out vec2 vertex_uv;
    out float vertex_depth;
    out float vertex_fog;
    out vec3 vertex_world;
    out vec3 vertex_normal;
    void main() {
        vec4 clip = view_projection * vec4(position, 1.0);
        float ndc_depth = clip.w != 0.0 ? clip.z / clip.w : clip.z;
        gl_Position = vec4(clip.x, -clip.y, 2.0 * clip.z - clip.w, clip.w);
        vertex_color = color;
        vertex_uv = uv;
        vertex_depth = ndc_depth;
        if (fog_params.w > 0.5 && fog_params.z > 0.5) {
            vertex_fog = clamp(color.a, 0.0, 1.0);
            vertex_color.a = 1.0;
        } else if (fog_params.w > 0.5) {
            float span = max(fog_params.y - fog_params.x, 1e-6);
            vertex_fog = clamp((ndc_depth - fog_params.x) / span, 0.0, 1.0);
        } else {
            vertex_fog = 0.0;
        }
        if (lit > 0.5) {
            vertex_world = (model * vec4(position, 1.0)).xyz;
            vertex_normal = mat3(model) * normal;
        } else {
            vertex_world = vec3(0.0);
            vertex_normal = vec3(0.0);
        }
    });

/* material[0] cutoff, compare mode, fog near, fog far. [1] fog colour and mode flag. [2] combiner mode, three point,
 * glyph shadow. [3] lit and weapon pass flags. [4] camera. [5] light and caster counts as low and high 16 bits. [6] fog
 * mix, two cycle, tile scale s and t. [7] prim colour. [8] env colour. [9..12] the combiner selectors. Exactly the
 * layout of the Vulkan backend's uniform block. */
static const char *const fragment_source = "#version 300 es\n" GLSL(
    precision highp float;
    precision highp int;
    precision highp sampler2D;
    in vec4 vertex_color;
    in vec2 vertex_uv;
    in float vertex_depth;
    in float vertex_fog;
    in vec3 vertex_world;
    in vec3 vertex_normal;
    uniform sampler2D color_texture;
    uniform sampler2D light_data;
    uniform sampler2D caster_data;
    uniform vec4 material[14];
    out vec4 output_color;
    vec4 fetch_light(sampler2D s, int i) { return texelFetch(s, ivec2(i & 1023, i >> 10), 0); }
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
        float strength = material[2].z;
        float shadow = 0.0;
        if (strength > 0.001 && coverage < 0.999) {
            vec2 off = vec2(0.85, 0.95);
            float s1 = glyph_alpha_smooth(uv - off / size, size);
            float s2 = glyph_alpha_smooth(uv - (off * 1.55) / size, size);
            shadow = clamp(s1 * 0.65 + s2 * 0.35, 0.0, 1.0) * strength * (1.0 - coverage);
        }
        float fg = coverage * vertex_color.a;
        float out_a = min(fg + shadow, 1.0);
        return vec4(vertex_color.rgb * fg, out_a);
    }
    vec3 apply_lights(vec3 baseColor, vec3 worldPos, vec3 worldNrm) {
        int lightCount = int(material[5].y) * 65536 + int(material[5].x);
        int casterCount = int(material[5].w) * 65536 + int(material[5].z);
        bool weaponPass = material[3].w > 0.5;
        if (!weaponPass) {
            bool reached = false;
            for (int i = 0; i < lightCount; ++i) {
                vec4 posRad = fetch_light(light_data, i * 3);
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
        vec3 V = (weaponPass && lightCount > 0) ? normalize(material[4].xyz - worldPos) : vec3(0.0);
        vec3 litAdd = vec3(0.0);
        vec3 litFlash = vec3(0.0);
        float backShadow = 1.0;
        for (int i = 0; i < lightCount; ++i) {
            vec4 posRad = fetch_light(light_data, i * 3);
            vec4 colInt = fetch_light(light_data, i * 3 + 1);
            vec4 lp = fetch_light(light_data, i * 3 + 2);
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
                    if (castShadow > 0.5 && !weaponPass && casterCount > 0) {
                        for (int c = 0; c < casterCount; ++c) {
                            vec4 caster = fetch_light(caster_data, c);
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
        return clamp(baseColor * backShadow + (baseColor * 0.85 + vec3(0.15)) * litAdd, 0.0, 1.0);
    }
    vec3 combine_color_input(int sel, vec4 tex, vec4 shade, vec4 comb) {
        if (sel == 0) return comb.rgb;
        if (sel == 1) return tex.rgb;
        if (sel == 2) return material[7].rgb;
        if (sel == 3) return shade.rgb;
        if (sel == 4) return material[8].rgb;
        if (sel == 5) return vec3(1.0);
        if (sel == 6) return vec3(0.0);
        if (sel == 7) return vec3(tex.a);
        if (sel == 8) return vec3(shade.a);
        if (sel == 9) return vec3(material[7].a);
        if (sel == 10) return vec3(material[8].a);
        return vec3(comb.a);
    }
    float combine_alpha_input(int sel, vec4 tex, vec4 shade, vec4 comb) {
        if (sel == 0 || sel == 11) return comb.a;
        if (sel == 1 || sel == 7) return tex.a;
        if (sel == 2 || sel == 9) return material[7].a;
        if (sel == 3 || sel == 8) return shade.a;
        if (sel == 4 || sel == 10) return material[8].a;
        if (sel == 5) return 1.0;
        return 0.0;
    }
    vec4 combine_n64(vec4 tex, vec4 shade) {
        vec4 comb = vec4(0.0);
        int cycles = material[6].y > 0.5 ? 2 : 1;
        for (int c = 0; c < cycles; ++c) {
            vec4 rgb = material[9 + c * 2];
            vec4 alpha = material[10 + c * 2];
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
    float pixel_noise() {
        uvec2 p = uvec2(gl_FragCoord.xy);
        uint h = p.x * 1973u + p.y * 9277u + 26699u;
        h = (h ^ (h >> 13)) * 1274126177u;
        h ^= h >> 16;
        return float(h & 255u) / 256.0;
    }
    void main() {
        if (material[2].x > 3.5 && material[2].x < 4.5) {
            output_color = vec4(glyph_color().rgb * material[2].w, glyph_color().a);
            return;
        }
        vec2 uv = vertex_uv * material[6].zw;
        vec4 tex = material[2].y > 0.5 ? filter3point(uv) : texture(color_texture, uv);
        vec4 shaded;
        if (material[2].x < 0.5) {
            shaded = tex * vertex_color;
        } else if (material[2].x < 1.5) {
            shaded = vertex_color;
        } else if (material[2].x < 2.5) {
            shaded = vec4(tex.rgb, tex.a * vertex_color.a);
        } else if (material[2].x < 3.5) {
            shaded = vec4(mix(vertex_color.rgb, tex.rgb, tex.a), vertex_color.a);
        } else {
            shaded = combine_n64(tex, vertex_color);
        }
        shaded.rgb = mix(shaded.rgb, material[13].rgb, material[13].a);
        if (material[0].y > 0.5) {
            if (material[0].y < 1.5) {
                if (shaded.a < material[0].x) discard;
            } else if (material[0].y < 2.5) {
                if (shaded.a >= material[0].x) discard;
            } else if (shaded.a < pixel_noise()) {
                discard;
            }
        }
        if (material[3].x > 0.5)
            shaded.rgb = apply_lights(shaded.rgb, vertex_world, vertex_normal);
        if (material[1].a > 0.5) {
            float factor;
            if (material[1].a > 1.5) {
                factor = clamp(vertex_fog, 0.0, 1.0);
            } else {
                float span = max(material[0].w - material[0].z, 1e-6);
                factor = clamp((vertex_depth - material[0].z) / span, 0.0, 1.0);
            }
            if (material[6].x > 1.5)
                shaded.a *= 1.0 - factor;
            else if (material[6].x > 0.5)
                shaded.rgb *= 1.0 - factor;
            else
                shaded.rgb = mix(shaded.rgb, material[1].rgb, factor);
        }
        output_color = vec4(shaded.rgb * material[2].w, shaded.a);
    });

/* The world seal: the full screen triangle and the rule of shaders/seal.frag (Sys_SealImage states it in C). */
static const char *const seal_vertex_source = "#version 300 es\n" GLSL(
    void main() {
        vec2 corner = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
        gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
    });

static const char *const seal_fragment_source = "#version 300 es\n" GLSL(
    precision highp float;
    precision highp int;
    uniform highp sampler2D color_image;
    uniform highp sampler2D depth_image;
    out vec4 out_color;
    const float DEPTH_EPSILON = 1.0 / 65536.0;
    const int MAX_GAP = 2;
    ivec2 inside(ivec2 p) { return clamp(p, ivec2(0), textureSize(depth_image, 0) - 1); }
    float depth_at(ivec2 p) { return texelFetch(depth_image, inside(p), 0).r; }
    vec4 color_at(ivec2 p) { return texelFetch(color_image, inside(p), 0); }
    bool behind(float d, float a, float b) { return d - max(a, b) > abs(a - b) + DEPTH_EPSILON; }
    bool seal_axis(ivec2 p, ivec2 step_dir, float d, out vec4 sealed) {
        float before = depth_at(p - step_dir);
        float after = depth_at(p + step_dir);
        if (behind(d, before, after)) {
            sealed = mix(color_at(p - step_dir), color_at(p + step_dir), 1.0 / 2.0);
            return true;
        }
        float after2 = depth_at(p + MAX_GAP * step_dir);
        if (behind(d, before, after2) && behind(after, before, after2)) {
            sealed = mix(color_at(p - step_dir), color_at(p + MAX_GAP * step_dir), 1.0 / 3.0);
            return true;
        }
        float before2 = depth_at(p - MAX_GAP * step_dir);
        if (behind(d, before2, after) && behind(before, before2, after)) {
            sealed = mix(color_at(p - MAX_GAP * step_dir), color_at(p + step_dir), 2.0 / 3.0);
            return true;
        }
        sealed = vec4(0.0);
        return false;
    }
    void main() {
        ivec2 p = ivec2(gl_FragCoord.xy);
        float d = depth_at(p);
        vec4 sealed;
        if (seal_axis(p, ivec2(1, 0), d, sealed) || seal_axis(p, ivec2(0, 1), d, sealed) ||
            seal_axis(p, ivec2(1, 1), d, sealed) || seal_axis(p, ivec2(1, -1), d, sealed)) {
            out_color = vec4(sealed.rgb, 1.0);
            return;
        }
        out_color = color_at(p);
    });
#pragma GCC diagnostic pop

static char last_error[512];
static bool video_fail(const char *stage) {
    char message[512];
    const char *detail = SDL_GetError();
    (void)snprintf(message, sizeof(message), "video: %s: %s (gl 0x%x)", stage,
                   detail && *detail ? detail : "no SDL error detail", (unsigned)glGetError());
    Sys_Log(message);
    (void)snprintf(last_error, sizeof(last_error), "%s", message);
    return false;
}
void Sys_GetLastError(char *buffer, size_t size) {
    if (!buffer || !size)
        return;
    (void)snprintf(buffer, size, "%s", last_error);
    last_error[0] = '\0';
}
static Sys_AudioDeviceHook audio_device_hook;
static void *audio_device_context;
void Sys_SetAudioDeviceHook(Sys_AudioDeviceHook hook, void *hook_context) {
    audio_device_hook = hook;
    audio_device_context = hook_context;
}
static GLuint compile(GLenum type, const char *source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(shader, sizeof(log), NULL, log);
        Sys_Log(log);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

/* The render target size for a window of width by height, in double and refused when it does not fit. */
static bool render_size_for(uint32_t width, uint32_t height, uint32_t *out_w, uint32_t *out_h) {
    if (fixed_width && fixed_height) {
        *out_w = fixed_width;
        *out_h = fixed_height;
        return true;
    }
    const double w = floor((double)width * (double)render_scale + 0.5);
    const double h = floor((double)height * (double)render_scale + 0.5);
    if (!(w >= 1.0 && h >= 1.0 && w <= 4294967295.0 && h <= 4294967295.0))
        return false;
    *out_w = (uint32_t)w;
    *out_h = (uint32_t)h;
    return true;
}

static void delete_target(void) {
    if (target_color)
        glDeleteTextures(1, &target_color);
    if (target_depth && target_depth_texture)
        glDeleteTextures(1, &target_depth);
    else if (target_depth)
        glDeleteRenderbuffers(1, &target_depth);
    if (seal_copy)
        glDeleteTextures(1, &seal_copy);
    seal_copy = 0;
    target_depth_texture = false;
    if (msaa_color_rb)
        glDeleteRenderbuffers(1, &msaa_color_rb);
    if (msaa_depth_rb)
        glDeleteRenderbuffers(1, &msaa_depth_rb);
    target_color = target_depth = msaa_color_rb = msaa_depth_rb = 0;
}
static bool ensure_target_try(int width, int height);
/* A target size the device could not make is remembered, so a loop at 10000 frames a second neither retries the
 * allocation nor writes the same log line every frame. Asking for another scale, size or sample count forgets it. */
static int failed_width, failed_height;
static uint32_t failed_msaa;
static bool ensure_target(int width, int height) {
    if (target_fbo && width == target_width && height == target_height && target_samples == (int)msaa_samples)
        return true;
    if (failed_width && width == failed_width && height == failed_height && msaa_samples == failed_msaa)
        return false;
    if (ensure_target_try(width, height))
        return true;
    failed_width = width;
    failed_height = height;
    failed_msaa = msaa_samples;
    target_width = target_height = 0; /* what was made is partial, so the next good size builds it again */
    target_samples = 0;
    return false;
}
static bool ensure_target_try(int width, int height) {
    if (width > max_texture_size || height > max_texture_size)
        return video_fail("render target larger than the device allows");
    delete_target();
    if (!target_fbo)
        glGenFramebuffers(1, &target_fbo);
    if (!msaa_fbo)
        glGenFramebuffers(1, &msaa_fbo);
    glGenTextures(1, &target_color);
    glBindTexture(GL_TEXTURE_2D, target_color);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glBindFramebuffer(GL_FRAMEBUFFER, target_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target_color, 0);
    if (msaa_samples == 1 && seal_program) {
        /* The world seal samples this depth and reads a copy of the colour. */
        glGenTextures(1, &target_depth);
        glBindTexture(GL_TEXTURE_2D, target_depth);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, width, height, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, target_depth, 0);
        target_depth_texture = true;
        glGenTextures(1, &seal_copy);
        glBindTexture(GL_TEXTURE_2D, seal_copy);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    } else {
        glGenRenderbuffers(1, &target_depth);
        glBindRenderbuffer(GL_RENDERBUFFER, target_depth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, target_depth);
    }
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        return video_fail("offscreen target incomplete");
    if (msaa_samples > 1) {
        glGenRenderbuffers(1, &msaa_color_rb);
        glBindRenderbuffer(GL_RENDERBUFFER, msaa_color_rb);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, (GLsizei)msaa_samples, GL_RGBA8, width, height);
        glGenRenderbuffers(1, &msaa_depth_rb);
        glBindRenderbuffer(GL_RENDERBUFFER, msaa_depth_rb);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, (GLsizei)msaa_samples, GL_DEPTH_COMPONENT24, width, height);
        glBindFramebuffer(GL_FRAMEBUFFER, msaa_fbo);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msaa_color_rb);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, msaa_depth_rb);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            return video_fail("multisampled target incomplete");
    }
    target_width = width;
    target_height = height;
    target_samples = (int)msaa_samples;
    has_frame = false;
    return glGetError() == GL_NO_ERROR || video_fail("create render target");
}
static void release_textures(void) {
    if (textures && texture_count)
        glDeleteTextures((GLsizei)texture_count, textures);
    SDL_free(textures);
    textures = NULL;
    texture_count = 0;
    if (white_texture)
        glDeleteTextures(1, &white_texture);
    white_texture = 0;
    source_textures = NULL;
    resources_ready = false;
}
static GLuint upload(const unsigned char *rgba, int width, int height) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    return texture;
}
bool Sys_SetRenderResources(const R_Mesh *mesh) { return Sys_UpdateRenderResources(mesh, 0); }
/* Replaces the texture set with mesh's textures. The first keep textures are the ones the current set already holds, in
 * order and unchanged, so only the textures after them upload. */
bool Sys_UpdateRenderResources(const R_Mesh *mesh, size_t keep) {
    if (!R_ValidateMesh(mesh)) {
        Sys_Log("video: invalid mesh resources");
        return false;
    }
    if (sys_headless) {
        source_textures = mesh->textures;
        texture_count = mesh->texture_count;
        resources_ready = true;
        return true;
    }
    if (!context)
        return video_fail("set render resources before GL initialization");
    if (keep > mesh->texture_count || keep > texture_count || (keep && !resources_ready)) {
        Sys_Log("video: kept textures are not in the current set");
        return false;
    }
    GLuint *next = NULL;
    if (mesh->texture_count) {
        next = (GLuint *)SDL_calloc(mesh->texture_count, sizeof(*next));
        if (!next)
            return video_fail("allocate texture handles");
    }
    for (size_t i = 0; i < keep; ++i)
        next[i] = textures[i];
    for (size_t i = keep; i < mesh->texture_count; ++i)
        next[i] = upload(mesh->textures[i].rgba8, (int)mesh->textures[i].width, (int)mesh->textures[i].height);
    const unsigned char white[4] = {255, 255, 255, 255};
    GLuint next_white = upload(white, 1, 1);
    if (glGetError() != GL_NO_ERROR) {
        if (mesh->texture_count > keep)
            glDeleteTextures((GLsizei)(mesh->texture_count - keep), next + keep);
        glDeleteTextures(1, &next_white);
        SDL_free(next);
        return video_fail("upload textures");
    }
    /* The kept textures move to the new set, so release_textures must not delete them. */
    for (size_t i = 0; i < keep; ++i)
        textures[i] = 0;
    release_textures();
    textures = next;
    texture_count = mesh->texture_count;
    white_texture = next_white;
    source_textures = mesh->textures;
    resources_ready = true;
    return true;
}

static void lifecycle_fire(Sys_LifecycleEvent event) {
    ++lifecycle_epoch;
    if (lifecycle_hook)
        lifecycle_hook(lifecycle_context, event, lifecycle_epoch);
}
static bool SDLCALL video_event_watch(void *userdata, SDL_Event *event) {
    (void)userdata;
    switch (event->type) {
    case SDL_EVENT_WINDOW_MINIMIZED:
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        SDL_SetAtomicInt(&window_paused, 1);
        break;
    case SDL_EVENT_WINDOW_RESTORED:
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        SDL_SetAtomicInt(&window_paused, 0);
        break;
    case SDL_EVENT_AUDIO_DEVICE_ADDED:
    case SDL_EVENT_AUDIO_DEVICE_REMOVED:
    case SDL_EVENT_AUDIO_DEVICE_FORMAT_CHANGED:
        if (audio_device_hook && !event->adevice.recording)
            audio_device_hook(audio_device_context,
                              event->type == SDL_EVENT_AUDIO_DEVICE_ADDED     ? SYS_AUDIO_DEVICE_ADDED
                              : event->type == SDL_EVENT_AUDIO_DEVICE_REMOVED ? SYS_AUDIO_DEVICE_REMOVED
                                                                              : SYS_AUDIO_DEVICE_CHANGED,
                              (uint32_t)event->adevice.which);
        break;
    case SDL_EVENT_WILL_ENTER_BACKGROUND:
        SDL_SetAtomicInt(&window_paused, 1);
        lifecycle_fire(SYS_LIFECYCLE_SUSPEND);
        break;
    case SDL_EVENT_DID_ENTER_FOREGROUND:
        SDL_SetAtomicInt(&window_paused, 0);
        lifecycle_fire(SYS_LIFECYCLE_RESUME);
        break;
    default:
        break;
    }
    return true;
}

static GLuint make_data_texture(void) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return texture;
}

static bool video_init_masked(const char *title, int width, int height) {
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    sys_window = SDL_CreateWindow(title, width, height,
                                  SDL_WINDOW_RESIZABLE | SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN);
    if (!sys_window)
        return video_fail("create window");
    (void)SDL_AddEventWatch(video_event_watch, NULL);
    context = SDL_GL_CreateContext(sys_window);
    if (!context)
        return video_fail("create GLES3 context");
    (void)SDL_GL_SetSwapInterval(1);
    char message[512];
    (void)snprintf(message, sizeof(message), "video: GL_RENDERER=%s GL_VERSION=%s",
                   (const char *)glGetString(GL_RENDERER), (const char *)glGetString(GL_VERSION));
    Sys_Log(message);
    GLint limit = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
    if (limit > 0)
        max_texture_size = limit;
    glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE, &limit);
    if (limit > 0 && limit < max_texture_size)
        max_texture_size = limit;
    glGetIntegerv(GL_MAX_SAMPLES, &limit);
    max_samples = limit > 0 ? limit : 1;
    GLuint vertex = compile(GL_VERTEX_SHADER, vertex_source);
    GLuint fragment = compile(GL_FRAGMENT_SHADER, fragment_source);
    if (!vertex || !fragment)
        return video_fail("compile shaders");
    program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    GLint linked = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked)
        return video_fail("link program");
    u_view_projection = glGetUniformLocation(program, "view_projection");
    u_model = glGetUniformLocation(program, "model");
    u_fog_params = glGetUniformLocation(program, "fog_params");
    u_lit = glGetUniformLocation(program, "lit");
    u_material = glGetUniformLocation(program, "material");
    u_texture = glGetUniformLocation(program, "color_texture");
    u_light_data = glGetUniformLocation(program, "light_data");
    u_caster_data = glGetUniformLocation(program, "caster_data");
    /* The world seal is an addition: a driver that refuses it draws every frame unsealed. */
    GLuint seal_vertex = compile(GL_VERTEX_SHADER, seal_vertex_source);
    GLuint seal_fragment = compile(GL_FRAGMENT_SHADER, seal_fragment_source);
    if (seal_vertex && seal_fragment) {
        seal_program = glCreateProgram();
        glAttachShader(seal_program, seal_vertex);
        glAttachShader(seal_program, seal_fragment);
        glLinkProgram(seal_program);
        GLint seal_linked = 0;
        glGetProgramiv(seal_program, GL_LINK_STATUS, &seal_linked);
        if (!seal_linked) {
            glDeleteProgram(seal_program);
            seal_program = 0;
        }
    }
    if (seal_vertex)
        glDeleteShader(seal_vertex);
    if (seal_fragment)
        glDeleteShader(seal_fragment);
    if (seal_program) {
        u_seal_color = glGetUniformLocation(seal_program, "color_image");
        u_seal_depth = glGetUniformLocation(seal_program, "depth_image");
    } else {
        Sys_Log("video: the world seal program was refused, frames draw unsealed");
    }
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vertex_buffer);
    glGenBuffers(1, &index_buffer);
    glGenBuffers(1, &normal_buffer);
    glBindVertexArray(vao);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    light_texture = make_data_texture();
    caster_texture = make_data_texture();
    static const GLint wrap[3] = {GL_REPEAT, GL_CLAMP_TO_EDGE, GL_MIRRORED_REPEAT};
    for (int u = 0; u < 3; ++u)
        for (int v = 0; v < 3; ++v)
            for (int filter = 0; filter < 2; ++filter) {
                GLuint sampler = 0;
                glGenSamplers(1, &sampler);
                const GLint quality = filter == R_FILTER_LINEAR ? GL_LINEAR : GL_NEAREST;
                glSamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER, quality);
                glSamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, quality);
                glSamplerParameteri(sampler, GL_TEXTURE_WRAP_S, wrap[u]);
                glSamplerParameteri(sampler, GL_TEXTURE_WRAP_T, wrap[v]);
                samplers[u][v][filter] = sampler;
            }
    return glGetError() == GL_NO_ERROR || video_fail("create pipeline state");
}
bool Sys_SetFullscreen(bool fullscreen) {
    return sys_headless || (sys_window && SDL_SetWindowFullscreen(sys_window, fullscreen));
}
float Sys_VideoAspect(void) {
    int width = 0, height = 0;
    if (sys_headless || !sys_window || !SDL_GetWindowSizeInPixels(sys_window, &width, &height) || width < 1 || height < 1)
        return 16.0f / 9.0f;
    return (float)width / (float)height;
}

/* Uploads count RGBA32F texels into a kDataWidth wide data texture, growing it by rows when it is too small. */
static bool upload_data_texture(GLuint texture, GLsizei *rows_held, const float *texels, uint64_t count) {
    const uint64_t rows64 = count ? (count + kDataWidth - 1u) / kDataWidth : 1u;
    if (rows64 > (uint64_t)max_texture_size)
        return video_fail("light data larger than a texture");
    const GLsizei rows = (GLsizei)rows64;
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, texture);
    if (rows > *rows_held) {
        GLsizei grown = *rows_held ? *rows_held : 1;
        while (grown < rows)
            grown *= 2;
        if (grown > max_texture_size)
            grown = max_texture_size;
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, kDataWidth, grown, 0, GL_RGBA, GL_FLOAT, NULL);
        *rows_held = grown;
    }
    if (!count)
        return true;
    const GLsizei full_rows = (GLsizei)(count / kDataWidth);
    const GLsizei rest = (GLsizei)(count % kDataWidth);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    if (full_rows)
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, kDataWidth, full_rows, GL_RGBA, GL_FLOAT, texels);
    if (rest)
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, full_rows, rest, 1, GL_RGBA, GL_FLOAT, texels + (size_t)full_rows * kDataWidth * 4u);
    return true;
}

static GLenum blend_factor_src(uint32_t mode, bool color) {
    switch (mode) {
    case R_BLEND_ALPHA: return color ? GL_SRC_ALPHA : GL_ONE;
    case R_BLEND_ADDITIVE: return color ? GL_SRC_ALPHA : GL_ONE;
    case R_BLEND_PREMULTIPLIED: return GL_ONE;
    case R_BLEND_MULTIPLY:
    case R_BLEND_MODULATE2X: return color ? GL_DST_COLOR : GL_ZERO;
    case R_BLEND_SCREEN: return color ? GL_ONE_MINUS_DST_COLOR : GL_ZERO;
    default: return GL_ONE;
    }
}
static GLenum blend_factor_dst(uint32_t mode, bool color) {
    switch (mode) {
    case R_BLEND_ALPHA:
    case R_BLEND_PREMULTIPLIED: return GL_ONE_MINUS_SRC_ALPHA;
    case R_BLEND_ADDITIVE: return GL_ONE;
    case R_BLEND_MULTIPLY: return color ? GL_ZERO : GL_ONE;
    case R_BLEND_MODULATE2X: return color ? GL_SRC_COLOR : GL_ONE;
    case R_BLEND_SCREEN: return GL_ONE;
    default: return GL_ZERO;
    }
}

/* Seals one run of world passes on the single sampled target (sys_world_seal.h): the colour is copied, the depth texture
 * is taken off the framebuffer so sampling it is no feedback loop, and the seal writes the target inside the run's
 * scissor. The mesh program and its data textures are bound again after it. */
static void encode_seal(const SysSealRange *run, int width, int height) {
    enum { COLOR_UNIT = 0, DEPTH_UNIT = 1, LIGHT_UNIT = 1, FULL_SCREEN_TRIANGLE = 3 };
    glActiveTexture(GL_TEXTURE0 + COLOR_UNIT);
    glBindTexture(GL_TEXTURE_2D, seal_copy);
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, width, height);
    glBindSampler(COLOR_UNIT, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, 0, 0);
    glActiveTexture(GL_TEXTURE0 + DEPTH_UNIT);
    glBindTexture(GL_TEXTURE_2D, target_depth);
    glBindSampler(DEPTH_UNIT, 0);
    glUseProgram(seal_program);
    glUniform1i(u_seal_color, COLOR_UNIT);
    glUniform1i(u_seal_depth, DEPTH_UNIT);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glViewport(0, 0, width, height);
    glScissor(run->x0, height - run->y1, run->x1 - run->x0, run->y1 - run->y0);
    glDrawArrays(GL_TRIANGLES, 0, FULL_SCREEN_TRIANGLE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, target_depth, 0);
    glUseProgram(program);
    glActiveTexture(GL_TEXTURE0 + LIGHT_UNIT);
    glBindTexture(GL_TEXTURE_2D, light_texture);
    glActiveTexture(GL_TEXTURE0 + COLOR_UNIT);
}

static bool render_masked(const R_CommandList *commands) {
    const uint64_t start_ns = Sys_Nanoseconds();
    if (!R_Validate(commands)) {
        Sys_Log("video: invalid render command list");
        return false;
    }
    R_Pass legacy_pass;
    const R_Pass *passes = commands->passes;
    size_t pass_count = commands->pass_count;
    if (pass_count == 0) {
        R_PassInit(&legacy_pass);
        legacy_pass.clear_flags = R_CLEAR_ALL;
        memcpy(legacy_pass.clear_color, commands->clear, sizeof(legacy_pass.clear_color));
        memcpy(legacy_pass.projection.matrix, commands->view_projection, sizeof(legacy_pass.projection.matrix));
        legacy_pass.mesh = commands->mesh;
        legacy_pass.has_mesh = commands->has_mesh;
        passes = &legacy_pass;
        pass_count = 1;
    }
    for (size_t p = 0; p < pass_count; ++p) {
        if (!passes[p].has_mesh || passes[p].mesh.texture_count == 0)
            continue;
        if (!resources_ready || passes[p].mesh.textures != source_textures || passes[p].mesh.texture_count != texture_count) {
            Sys_Log("video: mesh texture resources were not loaded");
            return false;
        }
    }
    if (sys_headless) {
        R_ComputeStats(commands, &last_stats);
        const uint64_t end_ns = Sys_Nanoseconds();
        last_stats.frame_us = end_ns >= start_ns ? (end_ns - start_ns) / 1000u : 0u;
        has_stats = true;
        return true;
    }
    int window_width = 0, window_height = 0;
    if (!SDL_GetWindowSizeInPixels(sys_window, &window_width, &window_height) || window_width < 1 || window_height < 1)
        return video_fail("window size");
    uint32_t rw = 0, rh = 0;
    if (!render_size_for((uint32_t)window_width, (uint32_t)window_height, &rw, &rh) || rw > INT32_MAX || rh > INT32_MAX)
        return video_fail("render size from scale");
    const int width = (int)rw, height = (int)rh;
    if (!ensure_target(width, height))
        return false;
    /* The pass arrays live across frames and grow, so a frame allocates nothing. */
    if (pass_count > SIZE_MAX / (4u * sizeof(uint32_t)))
        return video_fail("pass count overflows");
    if (pass_scratch_capacity < pass_count) {
        size_t next = pass_scratch_capacity ? pass_scratch_capacity : 64u;
        while (next < pass_count)
            next *= 2u;
        uint32_t *grown = (uint32_t *)SDL_realloc(pass_scratch, next * 4u * sizeof(uint32_t));
        if (!grown)
            return video_fail("allocate pass offsets");
        pass_scratch = grown;
        pass_scratch_capacity = next;
    }
    uint32_t *offsets = pass_scratch;
    memset(offsets, 0, pass_count * 4u * sizeof(uint32_t));
    /* Per pass byte offsets into the frame's vertex, index and normal buffers. They are orphaned each frame, so the GPU
     * never waits on the last frame's copy. */
    uint32_t *vertex_offsets = offsets;
    uint32_t *index_offsets = offsets + pass_count;
    uint32_t *normal_offsets = offsets + pass_count * 2;
    uint64_t vertex_total = 0, index_total = 0, normal_total = 0;
    const R_LightSet *light_set_of_frame = NULL;
    for (size_t p = 0; p < pass_count; ++p) {
        vertex_offsets[p] = (uint32_t)vertex_total;
        index_offsets[p] = (uint32_t)index_total;
        normal_offsets[p] = (uint32_t)normal_total;
        if (!passes[p].has_mesh)
            continue;
        vertex_total += (uint64_t)passes[p].mesh.vertex_count * sizeof(R_Vertex);
        index_total += (uint64_t)passes[p].mesh.index_count * sizeof(uint32_t);
        if (passes[p].lit) {
            if (light_set_of_frame && light_set_of_frame != passes[p].lights)
                return video_fail("the lit passes of one frame must share one light set");
            light_set_of_frame = passes[p].lights;
            normal_total += (uint64_t)passes[p].mesh.vertex_count * 3u * sizeof(float);
        }
    }
    if (vertex_total > INT32_MAX || index_total > INT32_MAX || normal_total > INT32_MAX)
        return video_fail("mesh upload larger than a GL buffer");
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vertex_buffer);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)vertex_total, NULL, GL_STREAM_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)index_total, NULL, GL_STREAM_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, normal_buffer);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(normal_total ? normal_total : 4u), NULL, GL_STREAM_DRAW);
    for (size_t p = 0; p < pass_count; ++p) {
        if (!passes[p].has_mesh)
            continue;
        const R_Mesh *mesh = &passes[p].mesh;
        glBindBuffer(GL_ARRAY_BUFFER, vertex_buffer);
        if (mesh->vertex_count)
            glBufferSubData(GL_ARRAY_BUFFER, vertex_offsets[p], (GLsizeiptr)(mesh->vertex_count * sizeof(R_Vertex)), mesh->vertices);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer);
        if (mesh->index_count)
            glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, index_offsets[p], (GLsizeiptr)(mesh->index_count * sizeof(uint32_t)), mesh->indices);
        if (passes[p].lit && mesh->vertex_count) {
            glBindBuffer(GL_ARRAY_BUFFER, normal_buffer);
            glBufferSubData(GL_ARRAY_BUFFER, normal_offsets[p], (GLsizeiptr)(mesh->vertex_count * 3u * sizeof(float)), mesh->normals);
        }
    }
    if (light_set_of_frame) {
        if (!upload_data_texture(light_texture, &light_rows, (const float *)light_set_of_frame->lights,
                                 (uint64_t)light_set_of_frame->light_count * 3u) ||
            !upload_data_texture(caster_texture, &caster_rows, (const float *)light_set_of_frame->casters,
                                 (uint64_t)light_set_of_frame->caster_count))
            return false;
    } else if (!light_rows || !caster_rows) {
        if (!upload_data_texture(light_texture, &light_rows, NULL, 0) || !upload_data_texture(caster_texture, &caster_rows, NULL, 0))
            return false;
    }
    glUseProgram(program);
    glUniform1i(u_texture, 0);
    glUniform1i(u_light_data, 1);
    glUniform1i(u_caster_data, 2);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, light_texture);
    glBindSampler(1, 0);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, caster_texture);
    glBindSampler(2, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindFramebuffer(GL_FRAMEBUFFER, msaa_samples > 1 ? msaa_fbo : target_fbo);
    glEnable(GL_SCISSOR_TEST);
    /* The runs of world passes the seal follows: none on a multisampled target or with no seal program. */
    seal_range_count = 0;
    if (msaa_samples == 1 && target_depth_texture && seal_copy &&
        !Sys_WorldSealRanges(passes, pass_count, (uint32_t)width, (uint32_t)height, &seal_ranges, &seal_range_count,
                             &seal_range_capacity, SDL_realloc))
        return video_fail("find the world runs to seal");
    size_t next_seal = 0;
    GLuint bound_texture = 0, bound_sampler = 0;
    float bound_uniforms[56];
    bool have_uniforms = false;
    for (size_t p = 0; p < pass_count; ++p) {
        const R_Pass *p_desc = &passes[p];
        R_PassTarget plan;
        R_ResolvePassTarget(p_desc, p, (uint32_t)width, (uint32_t)height, &plan);
        /* GL's origin is the bottom left and the passes state theirs at the top left. */
        glViewport((GLint)plan.viewport_x, (GLint)((float)height - plan.viewport_y - plan.viewport_h), (GLsizei)plan.viewport_w,
                   (GLsizei)plan.viewport_h);
        glDepthRangef(plan.min_depth, plan.max_depth);
        if (plan.clear_color || plan.clear_depth) {
            glDisable(GL_SCISSOR_TEST);
            glDepthMask(GL_TRUE);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            GLbitfield mask = 0;
            if (plan.clear_color) {
                glClearColor(plan.color[0] * sys_brightness, plan.color[1] * sys_brightness, plan.color[2] * sys_brightness,
                             plan.color[3]);
                mask |= GL_COLOR_BUFFER_BIT;
            }
            if (plan.clear_depth) {
                glClearDepthf(p_desc->clear_depth);
                mask |= GL_DEPTH_BUFFER_BIT;
            }
            glClear(mask);
            glEnable(GL_SCISSOR_TEST);
        }
        glScissor((GLint)plan.scissor_x, (GLint)((int64_t)height - plan.scissor_y - (int64_t)plan.scissor_h),
                  (GLsizei)plan.scissor_w, (GLsizei)plan.scissor_h);
        if (!p_desc->has_mesh)
            continue;
        const R_Mesh *mesh = &p_desc->mesh;
        const R_LightSet *light_set = p_desc->lit ? p_desc->lights : NULL;
        const uint32_t lights_used =
            light_set ? (uint32_t)(p_desc->weapon_pass ? light_set->light_count : light_set->world_light_count) : 0u;
        const uint32_t casters_used = light_set ? (uint32_t)light_set->caster_count : 0u;
        glBindBuffer(GL_ARRAY_BUFFER, vertex_buffer);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(R_Vertex), (const void *)((size_t)vertex_offsets[p] + offsetof(R_Vertex, position)));
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(R_Vertex), (const void *)((size_t)vertex_offsets[p] + offsetof(R_Vertex, color)));
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(R_Vertex), (const void *)((size_t)vertex_offsets[p] + offsetof(R_Vertex, uv)));
        if (light_set) {
            glBindBuffer(GL_ARRAY_BUFFER, normal_buffer);
            glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (const void *)(size_t)normal_offsets[p]);
            glEnableVertexAttribArray(3);
        } else {
            glDisableVertexAttribArray(3);
            glVertexAttrib3f(3, 0.0f, 0.0f, 0.0f);
        }
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer);
        glUniformMatrix4fv(u_view_projection, 1, GL_FALSE, p_desc->projection.matrix);
        glUniformMatrix4fv(u_model, 1, GL_FALSE, p_desc->model);
        glUniform4f(u_fog_params, p_desc->fog.near_plane, p_desc->fog.far_plane,
                    p_desc->fog.mode == R_FOG_VERTEX_FACTOR ? 1.0f : 0.0f, p_desc->fog.enabled ? 1.0f : 0.0f);
        glUniform1f(u_lit, light_set ? 1.0f : 0.0f);
        for (size_t i = 0; i < mesh->batch_count; ++i) {
            const R_Batch *batch = &mesh->batches[i];
            const R_Material *material = &mesh->materials[batch->material_index];
            const R_DrawState state = p_desc->draw_state_count > 0 ? p_desc->draw_states[batch->draw_state_index]
                                                                   : R_DrawStateFromMaterial(material);
            glEnable(GL_DEPTH_TEST);
            glDepthFunc(GL_LESS);
            if (!state.depth_test)
                glDisable(GL_DEPTH_TEST);
            glDepthMask(state.depth_write ? GL_TRUE : GL_FALSE);
            if (state.cull_mode == R_CULL_NONE) {
                glDisable(GL_CULL_FACE);
            } else {
                glEnable(GL_CULL_FACE);
                glCullFace(state.cull_mode == R_CULL_FRONT ? GL_FRONT : GL_BACK);
            }
            if (state.blend_mode == R_BLEND_NONE) {
                glDisable(GL_BLEND);
            } else {
                glEnable(GL_BLEND);
                glBlendFuncSeparate(blend_factor_src(state.blend_mode, true), blend_factor_dst(state.blend_mode, true),
                                    blend_factor_src(state.blend_mode, false), blend_factor_dst(state.blend_mode, false));
                glBlendEquation(GL_FUNC_ADD);
            }
            const uint32_t pass_filter = Sys_EffectiveTextureFilter(sys_texture_filter, p_desc->texture_filter);
            uint32_t sampler_filter = state.sampler.filter;
            float three_point = 0.0f;
            if (sampler_filter == R_FILTER_LINEAR && pass_filter == R_TEXFILTER_THREE_POINT) {
                sampler_filter = R_FILTER_NEAREST;
                three_point = 1.0f;
            } else if (pass_filter == R_TEXFILTER_POINT) {
                sampler_filter = R_FILTER_NEAREST;
            }
            const float fog_mode_flag = !p_desc->fog.enabled ? 0.0f : (p_desc->fog.mode == R_FOG_VERTEX_FACTOR ? 2.0f : 1.0f);
            const uint32_t shift_s = state.tile_shift_s, shift_t = state.tile_shift_t;
            const float scale_s = shift_s == 0 ? 1.0f : shift_s <= 10 ? ldexpf(1.0f, -(int)shift_s) : ldexpf(1.0f, 16 - (int)shift_s);
            const float scale_t = shift_t == 0 ? 1.0f : shift_t <= 10 ? ldexpf(1.0f, -(int)shift_t) : ldexpf(1.0f, 16 - (int)shift_t);
            float uniforms[56] = {state.alpha_cutoff, (float)state.alpha_compare, p_desc->fog.near_plane, p_desc->fog.far_plane,
                                  p_desc->fog.color[0], p_desc->fog.color[1], p_desc->fog.color[2], fog_mode_flag,
                                  (float)state.combiner_mode, three_point, state.glyph_shadow_strength, sys_brightness,
                                  light_set ? 1.0f : 0.0f, 0.0f, 0.0f, light_set && p_desc->weapon_pass ? 1.0f : 0.0f,
                                  light_set ? light_set->camera[0] : 0.0f, light_set ? light_set->camera[1] : 0.0f,
                                  light_set ? light_set->camera[2] : 0.0f, 0.0f,
                                  (float)(lights_used & 0xFFFFu), (float)(lights_used >> 16),
                                  (float)(casters_used & 0xFFFFu), (float)(casters_used >> 16),
                                  (float)p_desc->fog.mix, state.two_cycle ? 1.0f : 0.0f, scale_s, scale_t};
            memcpy(uniforms + 28, state.prim_color, sizeof(state.prim_color));
            memcpy(uniforms + 32, state.env_color, sizeof(state.env_color));
            for (size_t k = 0; k < R_COMBINE_SLOTS; ++k)
                uniforms[36 + k] = (float)state.combine[k];
            memcpy(uniforms + 52, state.tint_color, sizeof(state.tint_color));
            uniforms[55] = state.tint_amount;
            /* A batch that repeats the last one's uniforms, texture and sampler sets nothing again. */
            if (!have_uniforms || memcmp(bound_uniforms, uniforms, sizeof(uniforms)) != 0) {
                glUniform4fv(u_material, 14, uniforms);
                memcpy(bound_uniforms, uniforms, sizeof(uniforms));
                have_uniforms = true;
            }
            const GLuint texture = material->texture_index == R_TEXTURE_NONE ? white_texture : textures[material->texture_index];
            const GLuint sampler = samplers[state.sampler.wrap_u][state.sampler.wrap_v][sampler_filter];
            if (texture != bound_texture) {
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, texture);
                bound_texture = texture;
            }
            if (sampler != bound_sampler) {
                glBindSampler(0, sampler);
                bound_sampler = sampler;
            }
            glDrawElements(GL_TRIANGLES, (GLsizei)batch->index_count, GL_UNSIGNED_INT,
                           (const void *)((size_t)index_offsets[p] + (size_t)batch->first_index * sizeof(uint32_t)));
        }
        /* A run of world passes ends here: seal its T junction gaps before the weapon's depth clear or the HUD draws. */
        if (next_seal < seal_range_count && seal_ranges[next_seal].last_pass == p) {
            encode_seal(&seal_ranges[next_seal], width, height);
            ++next_seal;
            bound_texture = seal_copy;
            bound_sampler = 0;
        }
    }
    glDisable(GL_SCISSOR_TEST);
    glDepthMask(GL_TRUE);
    if (msaa_samples > 1) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, msaa_fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, target_fbo);
        glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        const GLenum discard[2] = {GL_COLOR_ATTACHMENT0, GL_DEPTH_ATTACHMENT};
        glInvalidateFramebuffer(GL_READ_FRAMEBUFFER, 2, discard);
    }
    /* An armed capture reads the resolved frame into a pixel pack buffer, which does not wait for the GPU. A fence says
     * when the copy is done. */
    if (armed_request && !armed_pbo) {
        const uint64_t bytes = (uint64_t)width * (uint64_t)height * 4u;
        if (bytes <= INT32_MAX) {
            glGenBuffers(1, &armed_pbo);
            glBindBuffer(GL_PIXEL_PACK_BUFFER, armed_pbo);
            glBufferData(GL_PIXEL_PACK_BUFFER, (GLsizeiptr)bytes, NULL, GL_STREAM_READ);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, target_fbo);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
            armed_sync = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
            glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
            armed_width = width;
            armed_height = height;
        }
        armed_request = false;
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, target_fbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glViewport(0, 0, window_width, window_height);
    glBlitFramebuffer(0, 0, width, height, 0, 0, window_width, window_height, GL_COLOR_BUFFER_BIT,
                      Sys_ScaleLinear(width == window_width && height == window_height, sys_world_smooth) ? GL_LINEAR : GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, target_fbo);
    has_frame = true;
    if (glGetError() != GL_NO_ERROR)
        return video_fail("draw frame");
    if (!SDL_GL_SwapWindow(sys_window))
        return video_fail("swap window");
    R_ComputeStats(commands, &last_stats);
    const uint64_t end_ns = Sys_Nanoseconds();
    last_stats.frame_us = end_ns >= start_ns ? (end_ns - start_ns) / 1000u : 0u;
    has_stats = true;
    return true;
}
bool Sys_GetRenderStats(R_RenderStats *stats) {
    if (!stats || !has_stats)
        return false;
    *stats = last_stats;
    return true;
}
/* Packs RGBA rows from the bottom (GL order) into RGB rows from the top. */
static void pack_rgb_top_down(unsigned char *packed, const unsigned char *rgba, int width, int height) {
    const size_t row = (size_t)width * 4u;
    size_t at = 0;
    for (int y = height - 1; y >= 0; --y)
        for (int x = 0; x < width; ++x, at += 3u)
            memcpy(packed + at, rgba + (size_t)y * row + (size_t)x * 4u, 3u);
}
/* The frame as tightly packed RGB rows from the top, in memory the caller frees with Sys_FreeCapture. */
bool Sys_CaptureFrameToMemory(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    if (sys_headless || !context || !has_frame || !rgb || !width || !height || target_width < 1 || target_height < 1)
        return false;
    const size_t row = (size_t)target_width * 4u;
    unsigned char *rgba = SDL_malloc(row * (size_t)target_height);
    unsigned char *packed = SDL_malloc((size_t)target_width * (size_t)target_height * 3u);
    if (!rgba || !packed) {
        SDL_free(rgba);
        SDL_free(packed);
        return false;
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, target_fbo);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, target_width, target_height, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    const bool ok = glGetError() == GL_NO_ERROR;
    if (ok) {
        pack_rgb_top_down(packed, rgba, target_width, target_height);
        *rgb = packed;
        *width = (uint32_t)target_width;
        *height = (uint32_t)target_height;
    } else {
        SDL_free(packed);
    }
    SDL_free(rgba);
    return ok;
}
void Sys_FreeCapture(unsigned char *rgb) { SDL_free(rgb); }
bool Sys_CaptureFrame(const char *path) {
    if (!path || !*path)
        return false;
    unsigned char *rgb = NULL;
    uint32_t width = 0, height = 0;
    if (!Sys_CaptureFrameToMemory(&rgb, &width, &height))
        return false;
    FILE *out = fopen(path, "wb");
    bool ok = out && fprintf(out, "P6\n%u %u\n255\n", width, height) >= 0 &&
              fwrite(rgb, 3, (size_t)width * height, out) == (size_t)width * height;
    if (out && fclose(out) != 0)
        ok = false;
    SDL_free(rgb);
    return ok;
}

bool Sys_GetTopology(Sys_MonitorInfo *monitors, size_t capacity, size_t *count, char *renderer, size_t renderer_size,
                     char *adapter, size_t adapter_size) {
    if (sys_headless || !sys_window || !count)
        return false;
    int total = 0;
    SDL_DisplayID *displays = SDL_GetDisplays(&total);
    if (!displays)
        return video_fail("list displays");
    const SDL_DisplayID primary = SDL_GetPrimaryDisplay();
    *count = (size_t)total;
    for (int i = 0; monitors && (size_t)i < capacity && i < total; ++i) {
        Sys_MonitorInfo *m = &monitors[i];
        *m = (Sys_MonitorInfo){0};
        const char *name = SDL_GetDisplayName(displays[i]);
        (void)snprintf(m->name, sizeof(m->name), "%s", name ? name : "");
        const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(displays[i]);
        if (mode) {
            m->width = mode->w > 0 ? (uint32_t)mode->w : 0u;
            m->height = mode->h > 0 ? (uint32_t)mode->h : 0u;
            m->refresh_hz = mode->refresh_rate;
        }
        m->primary = displays[i] == primary;
    }
    SDL_free(displays);
    if (renderer && renderer_size)
        (void)snprintf(renderer, renderer_size, "%s", context ? (const char *)glGetString(GL_VERSION) : "");
    if (adapter && adapter_size)
        (void)snprintf(adapter, adapter_size, "%s", context ? (const char *)glGetString(GL_RENDERER) : "");
    return true;
}

bool Sys_ApplyDisplay(const Sys_DisplayRequest *request, float *applied_scale, char *error, size_t error_size) {
    if (error && error_size)
        error[0] = '\0';
    bool ok = true;
    if (!request || sys_headless || !sys_window) {
        (void)snprintf(last_error, sizeof(last_error), "video: apply display: no window");
        ok = false;
    } else if (!Sys_WindowPlanFor(request->mode, &(Sys_WindowPlan){0})) {
        (void)snprintf(last_error, sizeof(last_error), "video: apply display: no such window mode");
        ok = false;
    } else if (request->scale != 0.0f && (!isfinite(request->scale) || request->scale < 0.0f || request->scale > 1024.0f)) {
        (void)snprintf(last_error, sizeof(last_error), "video: apply display: scale out of range");
        ok = false;
    }
    if (ok) {
        const bool was_fullscreen = (SDL_GetWindowFlags(sys_window) & SDL_WINDOW_FULLSCREEN) != 0;
        SDL_DisplayMode old_mode;
        const SDL_DisplayMode *held_mode = SDL_GetWindowFullscreenMode(sys_window);
        const bool was_exclusive = held_mode != NULL;
        if (held_mode)
            old_mode = *held_mode;
        Sys_WindowPlan plan = {0};
        (void)Sys_WindowPlanFor(request->mode, &plan);
        int old_w = 0, old_h = 0;
        (void)SDL_GetWindowSize(sys_window, &old_w, &old_h);
        const float old_scale = render_scale;
        const uint32_t old_fixed_w = fixed_width, old_fixed_h = fixed_height;
        ok = SDL_SetWindowFullscreen(sys_window, false) && SDL_SyncWindow(sys_window);
        if (ok && request->width && request->height)
            ok = request->width <= INT32_MAX && request->height <= INT32_MAX &&
                 SDL_SetWindowSize(sys_window, (int)request->width, (int)request->height) && SDL_SyncWindow(sys_window);
        if (ok && plan.fullscreen) {
            SDL_DisplayMode wanted;
            const SDL_DisplayID display = SDL_GetDisplayForWindow(sys_window);
            if (plan.exclusive) {
                int want_w = (int)request->width, want_h = (int)request->height;
                const SDL_DisplayMode *desktop = display ? SDL_GetDesktopDisplayMode(display) : NULL;
                if ((want_w < 1 || want_h < 1) && desktop)
                    want_w = desktop->w, want_h = desktop->h;
                ok = display && SDL_GetClosestFullscreenDisplayMode(display, want_w, want_h, 0.0f, true, &wanted);
            }
            ok = ok && SDL_SetWindowFullscreenMode(sys_window, plan.exclusive ? &wanted : NULL) &&
                 SDL_SetWindowFullscreen(sys_window, true) && SDL_SyncWindow(sys_window);
        }
        if (!ok)
            (void)video_fail("apply display window");
        if (ok && request->scale != 0.0f) {
            render_scale = request->scale;
            fixed_width = fixed_height = 0;
        }
        uint32_t pixel_w = 0, pixel_h = 0, target_w = 0, target_h = 0;
        if (ok && context && Sys_VideoSize(&pixel_w, &pixel_h))
            ok = render_size_for(pixel_w, pixel_h, &target_w, &target_h) && target_w <= INT32_MAX && target_h <= INT32_MAX
                     ? ensure_target((int)target_w, (int)target_h)
                     : video_fail("apply display render size");
        if (!ok) {
            render_scale = old_scale;
            fixed_width = old_fixed_w;
            fixed_height = old_fixed_h;
            (void)SDL_SetWindowFullscreen(sys_window, false);
            (void)SDL_SyncWindow(sys_window);
            if (old_w > 0 && old_h > 0) {
                (void)SDL_SetWindowSize(sys_window, old_w, old_h);
                (void)SDL_SyncWindow(sys_window);
            }
            (void)SDL_SetWindowFullscreenMode(sys_window, was_exclusive ? &old_mode : NULL);
            if (was_fullscreen) {
                (void)SDL_SetWindowFullscreen(sys_window, true);
                (void)SDL_SyncWindow(sys_window);
            }
        }
    }
    if (!ok && error && error_size)
        (void)snprintf(error, error_size, "%s", last_error);
    if (applied_scale)
        *applied_scale = render_scale;
    return ok;
}

/* Shows the last rendered target again without drawing any pass. */
bool Sys_Present(void) {
    if (sys_headless || !context || !has_frame || !target_fbo)
        return false;
    int window_width = 0, window_height = 0;
    if (!SDL_GetWindowSizeInPixels(sys_window, &window_width, &window_height) || window_width < 1 || window_height < 1)
        return video_fail("window size");
    glBindFramebuffer(GL_READ_FRAMEBUFFER, target_fbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glViewport(0, 0, window_width, window_height);
    glBlitFramebuffer(0, 0, target_width, target_height, 0, 0, window_width, window_height, GL_COLOR_BUFFER_BIT,
                      Sys_ScaleLinear(target_width == window_width && target_height == window_height, sys_world_smooth) ? GL_LINEAR : GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, target_fbo);
    return SDL_GL_SwapWindow(sys_window) || video_fail("swap window");
}

bool Sys_ArmCapture(void) {
    if (sys_headless || !context || armed_pbo)
        return false;
    armed_request = true;
    return true;
}
bool Sys_CapturePending(void) { return armed_request || armed_pbo != 0; }
/* Reads the armed capture when the GPU has finished it. It never waits: false means not ready or nothing armed. */
bool Sys_ReadArmedCapture(unsigned char **out_rgb, uint32_t *out_w, uint32_t *out_h) {
    if (!out_rgb || !out_w || !out_h || !armed_pbo || !armed_sync)
        return false;
    const GLenum state = glClientWaitSync(armed_sync, 0, 0);
    if (state != GL_ALREADY_SIGNALED && state != GL_CONDITION_SATISFIED)
        return false;
    const size_t bytes = (size_t)armed_width * (size_t)armed_height * 4u;
    glBindBuffer(GL_PIXEL_PACK_BUFFER, armed_pbo);
    const unsigned char *mapped = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, (GLsizeiptr)bytes, GL_MAP_READ_BIT);
    unsigned char *packed = mapped ? SDL_malloc((size_t)armed_width * (size_t)armed_height * 3u) : NULL;
    bool ok = false;
    if (packed) {
        pack_rgb_top_down(packed, mapped, armed_width, armed_height);
        *out_rgb = packed;
        *out_w = (uint32_t)armed_width;
        *out_h = (uint32_t)armed_height;
        ok = true;
    }
    if (mapped)
        glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    glDeleteSync(armed_sync);
    glDeleteBuffers(1, &armed_pbo);
    armed_sync = NULL;
    armed_pbo = 0;
    return ok;
}

/* The context swaps at its swap interval: one waits for the display, zero does not and is what a variable refresh display
 * follows. Mailbox is not an interval, so this backend does not offer it. */
static Sys_PresentMode present_mode = SYS_PRESENT_VSYNC;
bool Sys_PresentModeSupported(Sys_PresentMode mode) {
    return !sys_headless && context && (mode == SYS_PRESENT_VSYNC || mode == SYS_PRESENT_IMMEDIATE);
}
bool Sys_SetPresentMode(Sys_PresentMode mode) {
    if (!Sys_PresentModeSupported(mode) || !SDL_GL_SetSwapInterval(mode == SYS_PRESENT_VSYNC ? 1 : 0))
        return false;
    present_mode = mode;
    return true;
}
Sys_PresentMode Sys_GetPresentMode(void) { return present_mode; }
bool Sys_VideoSize(uint32_t *width, uint32_t *height) {
    int w = 0, h = 0;
    if (sys_headless || !sys_window || !width || !height || !SDL_GetWindowSizeInPixels(sys_window, &w, &h) || w < 1 ||
        h < 1)
        return false;
    *width = (uint32_t)w;
    *height = (uint32_t)h;
    return true;
}
bool Sys_RenderTargetSize(uint32_t *width, uint32_t *height) {
    uint32_t w = 0, h = 0;
    if (!width || !height || !Sys_VideoSize(&w, &h))
        return false;
    return render_size_for(w, h, width, height);
}
bool Sys_SetWindowSize(uint32_t width, uint32_t height) {
    if (sys_headless || !sys_window || !width || !height || width > INT32_MAX || height > INT32_MAX)
        return false;
    return SDL_SetWindowSize(sys_window, (int)width, (int)height) && SDL_SyncWindow(sys_window);
}
bool Sys_SetRenderScale(float scale) {
    if (!isfinite(scale) || scale <= 0.0f || scale > 1024.0f)
        return false;
    render_scale = scale;
    fixed_width = fixed_height = 0;
    failed_width = 0;
    return true;
}
float Sys_GetRenderScale(void) { return render_scale; }
bool Sys_SetRenderSize(uint32_t width, uint32_t height) {
    if ((width == 0) != (height == 0))
        return false;
    if ((uint64_t)width * height > UINT64_MAX / 16u)
        return false;
    fixed_width = width;
    fixed_height = height;
    failed_width = 0;
    return true;
}
bool Sys_MsaaSupported(uint32_t samples) {
    if (samples == 1)
        return true;
    return (samples == 2 || samples == 4 || samples == 8) && !sys_headless && context && (GLint)samples <= max_samples;
}
bool Sys_SetMsaa(uint32_t samples) {
    if (!Sys_MsaaSupported(samples))
        return false;
    msaa_samples = samples;
    failed_width = 0;
    return true;
}
uint32_t Sys_GetMsaa(void) { return msaa_samples; }
/* A GL driver queues its own frames and offers no count to set. */
bool Sys_SetFramesInFlight(uint32_t frames) {
    (void)frames;
    return false;
}
/* One program and dynamic blend, depth and cull state: there is no pipeline to build per draw state. */
bool Sys_PrewarmPipelines(void) { return !sys_headless && context != NULL; }
const char *Sys_VideoStage(void) { return "idle"; }

bool Sys_GetDisplayInfo(Sys_DisplayInfo *info) {
    if (!info || sys_headless || !sys_window)
        return false;
    *info = (Sys_DisplayInfo){0};
    int count = 0;
    SDL_DisplayID *displays = SDL_GetDisplays(&count);
    info->monitor_count = count > 0 ? (uint32_t)count : 0u;
    const SDL_DisplayID current = SDL_GetDisplayForWindow(sys_window);
    for (int i = 0; displays && i < count; ++i)
        if (displays[i] == current)
            info->monitor = (uint32_t)i;
    SDL_free(displays);
    const SDL_DisplayMode *mode = current ? SDL_GetCurrentDisplayMode(current) : NULL;
    if (mode) {
        info->desktop_width = mode->w > 0 ? (uint32_t)mode->w : 0u;
        info->desktop_height = mode->h > 0 ? (uint32_t)mode->h : 0u;
        info->refresh_hz = mode->refresh_rate;
    }
    info->max_texture = (uint32_t)max_texture_size;
    const char *renderer = context ? (const char *)glGetString(GL_RENDERER) : NULL;
    info->software = renderer && (strstr(renderer, "llvmpipe") || strstr(renderer, "SwiftShader") || strstr(renderer, "softpipe"));
    info->vsync_available = true;
    info->vrr_available = true;
    info->fullscreen = (SDL_GetWindowFlags(sys_window) & SDL_WINDOW_FULLSCREEN) != 0;
    info->mode = Sys_WindowModeOf(info->fullscreen, info->fullscreen && SDL_GetWindowFullscreenMode(sys_window) != NULL);
    info->paused = SDL_GetAtomicInt(&window_paused) != 0;
    return true;
}
bool Sys_SetMonitor(uint32_t monitor) {
    if (sys_headless || !sys_window)
        return false;
    int count = 0;
    SDL_DisplayID *displays = SDL_GetDisplays(&count);
    const bool ok = displays && monitor < (uint32_t)count &&
                    SDL_SetWindowPosition(sys_window, SDL_WINDOWPOS_CENTERED_DISPLAY(displays[monitor]),
                                          SDL_WINDOWPOS_CENTERED_DISPLAY(displays[monitor]));
    SDL_free(displays);
    return ok;
}
void Sys_SetLifecycleHook(Sys_LifecycleHook hook, void *hook_context) {
    lifecycle_hook = hook;
    lifecycle_context = hook_context;
}
uint64_t Sys_LifecycleEpoch(void) { return lifecycle_epoch; }

void Sys_VideoShutdown(void) {
    SDL_RemoveEventWatch(video_event_watch, NULL);
    if (context) {
        release_textures();
        for (int u = 0; u < 3; ++u)
            for (int v = 0; v < 3; ++v)
                for (int filter = 0; filter < 2; ++filter)
                    glDeleteSamplers(1, &samplers[u][v][filter]);
        if (armed_sync)
            glDeleteSync(armed_sync);
        if (armed_pbo)
            glDeleteBuffers(1, &armed_pbo);
        glDeleteBuffers(1, &vertex_buffer);
        glDeleteBuffers(1, &index_buffer);
        glDeleteBuffers(1, &normal_buffer);
        glDeleteVertexArrays(1, &vao);
        glDeleteProgram(program);
        if (seal_program)
            glDeleteProgram(seal_program);
        glDeleteTextures(1, &light_texture);
        glDeleteTextures(1, &caster_texture);
        delete_target();
        if (target_fbo)
            glDeleteFramebuffers(1, &target_fbo);
        if (msaa_fbo)
            glDeleteFramebuffers(1, &msaa_fbo);
        SDL_GL_DestroyContext(context);
    } else {
        release_textures();
    }
    if (sys_window)
        SDL_DestroyWindow(sys_window);
    context = NULL;
    sys_window = NULL;
    program = vao = vertex_buffer = index_buffer = normal_buffer = 0;
    seal_program = 0;
    SDL_free(seal_ranges);
    seal_ranges = NULL;
    seal_range_count = seal_range_capacity = 0;
    light_texture = caster_texture = 0;
    light_rows = caster_rows = 0;
    target_fbo = target_color = target_depth = msaa_fbo = msaa_color_rb = msaa_depth_rb = 0;
    target_width = target_height = 0;
    target_samples = 0;
    msaa_samples = 1;
    render_scale = 1.0f;
    fixed_width = fixed_height = 0;
    armed_sync = NULL;
    armed_pbo = 0;
    armed_request = false;
    failed_width = 0;
    SDL_free(pass_scratch);
    pass_scratch = NULL;
    pass_scratch_capacity = 0;
    memset(samplers, 0, sizeof(samplers));
    has_frame = false;
    last_stats = (R_RenderStats){0};
    has_stats = false;
}

/* The guest runs with floating point traps on. A driver divides by zero and overflows on purpose, so the window and
 * render calls run with the traps masked and put the caller's environment back. */
bool Sys_VideoInit(const char *title, int width, int height) {
    fenv_t saved;
    const bool held = feholdexcept(&saved) == 0;
    const bool ok = video_init_masked(title, width, height);
    if (held)
        (void)fesetenv(&saved);
    return ok;
}
bool Sys_Render(const R_CommandList *commands) {
    fenv_t saved;
    const bool held = feholdexcept(&saved) == 0;
    const bool ok = render_masked(commands);
    if (held)
        (void)fesetenv(&saved);
    return ok;
}

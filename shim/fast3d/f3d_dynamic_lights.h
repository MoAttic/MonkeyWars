/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Fast3D OpenGL/GLES3 dynamic point lighting and analytic shadow pass. */
#ifndef N64C_F3D_DYNAMIC_LIGHTS_H
#define N64C_F3D_DYNAMIC_LIGHTS_H


#include "../gfx/n64c_lights.h"
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace N64c {

// Whether a triangle no light reaches may stay on the unlit variant (DynamicLightsReachBox). On by default. The test
// harness turns it off to time the same build both ways, from a thread that is not the one that draws.
inline std::atomic<bool> g_dyn_light_cull{true};
inline thread_local bool g_weapon_pass = false;
inline thread_local bool g_dyn_draw_active = false;
inline thread_local N64cLightFrame g_active_lights = {};
inline thread_local bool g_active_lights_loaded = false;
inline thread_local uint64_t g_dyn_light_serial = 0;
inline thread_local int g_dyn_light_count = 0;
// The lights every draw takes come first and the viewmodel lights (N64C_LIGHT_VIEWMODEL) follow them, so a draw outside
// the weapon pass takes the first g_dyn_world_light_count and the first person weapon takes them all.
inline thread_local int g_dyn_world_light_count = 0;
inline thread_local int g_dyn_caster_count = 0;
inline thread_local float g_dyn_pos_rad[N64C_MAX_DYNAMIC_LIGHTS * 4] = {};
inline thread_local float g_dyn_col_int[N64C_MAX_DYNAMIC_LIGHTS * 4] = {};
inline thread_local float g_dyn_params[N64C_MAX_DYNAMIC_LIGHTS * 4] = {};
inline thread_local float g_dyn_casters[N64C_MAX_SHADOW_CASTERS * 4] = {};

// A shot's flash on the shooter's own gun (a viewmodel light of the muzzle kind) takes its own, brighter path in the
// weapon pass, past the soft cap every other light on the gun shares.
constexpr unsigned kGunFlashKind = N64C_LIGHT_VIEWMODEL | N64C_LIGHT_MUZZLE;

// The second light parameter: 1 for a light that casts shadows, plus 2 for a gun flash (kGunFlashKind).
inline float DynamicLightShadowParam(unsigned flags)
{
    const float shadow = (flags & N64C_LIGHT_SHADOW) ? 1.0f : 0.0f;
    return shadow + ((flags & kGunFlashKind) == kGunFlashKind ? 2.0f : 0.0f);
}

inline void BeginDynamicLightFrame()
{
    n64c_lights_snapshot(&g_active_lights);
    g_active_lights_loaded = true;
    g_weapon_pass = false;
    g_dyn_draw_active = false;
    ++g_dyn_light_serial;
    const N64cLightFrame &lf = g_active_lights;
    g_dyn_light_count = (lf.enabled && lf.count > 0)
                            ? (lf.count < N64C_MAX_DYNAMIC_LIGHTS ? lf.count : N64C_MAX_DYNAMIC_LIGHTS)
                            : 0;
    // The world lights keep their order, then the viewmodel lights.
    int order[N64C_MAX_DYNAMIC_LIGHTS];
    g_dyn_world_light_count = 0;
    for (int li = 0; li < g_dyn_light_count; ++li)
        if (!(lf.lights[li].flags & N64C_LIGHT_VIEWMODEL))
            order[g_dyn_world_light_count++] = li;
    for (int li = 0, at = g_dyn_world_light_count; li < g_dyn_light_count; ++li)
        if (lf.lights[li].flags & N64C_LIGHT_VIEWMODEL)
            order[at++] = li;
    for (int li = 0; li < g_dyn_light_count; ++li) {
        const N64cDynamicLight &light = lf.lights[order[li]];
        g_dyn_pos_rad[li * 4 + 0] = light.pos[0];
        g_dyn_pos_rad[li * 4 + 1] = light.pos[1];
        g_dyn_pos_rad[li * 4 + 2] = light.pos[2];
        const float rad = light.radius > 1.0f ? light.radius : 1.0f;
        g_dyn_pos_rad[li * 4 + 3] = 1.0f / rad;
        g_dyn_col_int[li * 4 + 0] = light.color[0];
        g_dyn_col_int[li * 4 + 1] = light.color[1];
        g_dyn_col_int[li * 4 + 2] = light.color[2];
        g_dyn_col_int[li * 4 + 3] = light.intensity;
        const float fo = light.falloff > 0.0f ? light.falloff : N64C_LIGHT_FALLOFF_DEFAULT;
        g_dyn_params[li * 4 + 0] = fo;
        g_dyn_params[li * 4 + 1] = DynamicLightShadowParam(light.flags);
        g_dyn_params[li * 4 + 2] = light.wrap;
        g_dyn_params[li * 4 + 3] = light.spec_scale;
    }
    g_dyn_caster_count = (lf.enabled && lf.caster_count > 0)
                             ? (lf.caster_count < N64C_MAX_SHADOW_CASTERS ? lf.caster_count : N64C_MAX_SHADOW_CASTERS)
                             : 0;
    for (int ci = 0; ci < g_dyn_caster_count; ++ci) {
        g_dyn_casters[ci * 4 + 0] = lf.casters[ci].pos[0];
        g_dyn_casters[ci * 4 + 1] = lf.casters[ci].pos[1];
        g_dyn_casters[ci * 4 + 2] = lf.casters[ci].pos[2];
        g_dyn_casters[ci * 4 + 3] = lf.casters[ci].radius;
    }
}

inline bool DynamicLightEffectiveEnabled()
{
    return g_active_lights_loaded && g_active_lights.enabled && (g_dyn_light_count > 0 || g_weapon_pass);
}

// The lights a draw takes: all of them on the first person weapon, the world lights on everything else.
inline int DynamicLightCount(bool weapon_pass)
{
    return weapon_pass ? g_dyn_light_count : g_dyn_world_light_count;
}

// Whether any light a draw takes can reach the box of a triangle's world positions. A pixel of the triangle lies inside the
// box, and the shader lights it only inside a light's radius (dot(toLight, toLight) * reach * reach < 1), so a box
// farther than that from every light holds no lit pixel and the unlit variant shades the triangle the same. The first
// person weapon shades the gun whatever the lights do, so it always takes the lit variant. The test is a hair wider
// than the shader's, so a pixel on a light's edge is never left out.
inline bool DynamicLightsReachBox(const float lo[3], const float hi[3])
{
    if (g_weapon_pass || !g_dyn_light_cull.load(std::memory_order_relaxed)) return true;
    for (int li = 0; li < g_dyn_world_light_count; ++li) {
        const float *pos = &g_dyn_pos_rad[li * 4];
        const float reach = g_dyn_pos_rad[li * 4 + 3];
        float d2 = 0.0f;
        for (int axis = 0; axis < 3; ++axis) {
            const float over = pos[axis] < lo[axis] ? lo[axis] - pos[axis] : pos[axis] > hi[axis] ? pos[axis] - hi[axis] : 0.0f;
            d2 += over * over;
        }
        if (d2 * reach * reach < 1.001f) return true;
    }
    return false;
}

// The same for the three corners of a triangle (x, y and z of each).
inline bool DynamicLightsReachTriangle(const float a[3], const float b[3], const float c[3])
{
    float lo[3], hi[3];
    for (int axis = 0; axis < 3; ++axis) {
        lo[axis] = a[axis] < b[axis] ? (a[axis] < c[axis] ? a[axis] : c[axis]) : (b[axis] < c[axis] ? b[axis] : c[axis]);
        hi[axis] = a[axis] > b[axis] ? (a[axis] > c[axis] ? a[axis] : c[axis]) : (b[axis] > c[axis] ? b[axis] : c[axis]);
    }
    return DynamicLightsReachBox(lo, hi);
}

inline void EndDynamicLightFrame()
{
    g_weapon_pass = false;
    g_dyn_draw_active = false;
    g_active_lights_loaded = false;
    g_dyn_light_count = 0;
    g_dyn_world_light_count = 0;
    g_dyn_caster_count = 0;
}

inline void ComputeTriangleNormal(float x0, float y0, float z0,
                                  float x1, float y1, float z1,
                                  float x2, float y2, float z2,
                                  float &nx, float &ny, float &nz)
{
    const float ux = x1 - x0, uy = y1 - y0, uz = z1 - z0;
    const float vx = x2 - x0, vy = y2 - y0, vz = z2 - z0;
    const float cx = uy * vz - uz * vy;
    const float cy = uz * vx - ux * vz;
    const float cz = ux * vy - uy * vx;
    const float len = std::sqrt(cx * cx + cy * cy + cz * cz);
    if (len > 1e-5f) {
        const float inv_len = 1.0f / len;
        nx = cx * inv_len;
        ny = cy * inv_len;
        nz = cz * inv_len;
    } else {
        nx = 0.0f;
        ny = 1.0f;
        nz = 0.0f;
    }
}

// True when both anchors were found and the patch is in.
inline bool PatchVertexShaderDynamicLights(std::string &vs)
{
#if defined(__APPLE__) || defined(USE_OPENGLES)
    const char *in_kw = "in";
    const char *out_kw = "out";
#else
    const char *in_kw = "attribute";
    const char *out_kw = "varying";
#endif
    const std::string decl =
        std::string(in_kw) + " vec3 aDynPos;\n" +
        std::string(out_kw) + " vec3 vDynPos;\n" +
        std::string(in_kw) + " vec3 aDynNrm;\n" +
        std::string(out_kw) + " vec3 vDynNrm;\n";
    const size_t main_pos = vs.find("void main()");
    const size_t gp_pos = vs.find("gl_Position = aVtxPos;");
    if (main_pos == std::string::npos || gp_pos == std::string::npos)
        return false;
    vs.insert(gp_pos, "    vDynPos = aDynPos;\n    vDynNrm = aDynNrm;\n");
    vs.insert(main_pos, decl); // main comes first in the text: inserting the later anchor first keeps both positions true
    return true;
}

// The Fast3D vertex and fragment shader texts are patched at the anchors below. A text the anchors are not in is a
// Fast3D that changed under the patch: the build stops on that (fast3d.cmake checks the pinned shader source), and this
// is the same stop at run time, never lights that are quietly off.
[[noreturn]] inline void DynamicLightAnchorMissing(const char *stage)
{
    std::fprintf(stderr, "boot-gl: dynamic lights: the %s shader text has no patch anchor, Fast3D changed under the patch\n",
                 stage);
    std::abort();
}

// The lighting function the interpreter's fragment shader calls, and the uniforms it reads. The native mesh draw
// compiles the same text, so a native draw is lit by the same math as a guest draw. A caller declares vDynPos and
// vDynNrm (world position and normal of the fragment) before it.
inline const char *DynamicLightGlsl()
{
    return
        "uniform int uDynEnabled;\n"
        "uniform int uDynLightCount;\n"
        "uniform vec4 uDynLightPosRad[16];\n"
        "uniform vec4 uDynLightColInt[16];\n"
        "uniform vec4 uDynLightParams[16];\n"
        "uniform int uDynCasterCount;\n"
        "uniform vec4 uDynCasters[4];\n"
        "uniform vec3 uDynCameraPos;\n"
        "uniform int uDynWeaponPass;\n"
        "vec3 n64cApplyDynamicLighting(vec3 baseColor, vec3 worldPos, vec3 worldNrm) {\n"
        "    if (uDynEnabled == 0) return baseColor;\n"
        // A pixel no light reaches keeps its colour: no light adds anything, and no shadow darkens it, outside a light's
        // radius. The reach test is the one the loop below makes, so only the first pass over the lights is spent, not
        // the normal, the loop body and its pow. The weapon pass shades the gun whatever the lights do, so it keeps
        // the full path.
        "    if (uDynWeaponPass == 0) {\n"
        "        bool reached = false;\n"
        "        for (int i = 0; i < 16; ++i) {\n"
        "            if (i >= uDynLightCount) break;\n"
        "            vec3 toLight = uDynLightPosRad[i].xyz - worldPos;\n"
        "            float reach = uDynLightPosRad[i].w;\n"
        "            if (dot(toLight, toLight) * reach * reach < 1.0) {\n"
        "                reached = true;\n"
        "                break;\n"
        "            }\n"
        "        }\n"
        "        if (!reached) return baseColor;\n"
        "    }\n"
        "    float nlen2 = dot(worldNrm, worldNrm);\n"
        "    if (nlen2 < 0.01) return baseColor;\n"
        "    vec3 N = worldNrm * inversesqrt(nlen2);\n"
        "    vec3 V = (uDynWeaponPass != 0 && uDynLightCount > 0) ? normalize(uDynCameraPos - worldPos) : vec3(0.0);\n"
        "    vec3 litAdd = vec3(0.0);\n"
        "    vec3 litFlash = vec3(0.0);\n"
        "    float backShadow = 1.0;\n"
        "    for (int i = 0; i < 16; ++i) {\n"
        "        if (i >= uDynLightCount) break;\n"
        "        vec3 Lvec = uDynLightPosRad[i].xyz - worldPos;\n"
        "        float invRad = uDynLightPosRad[i].w;\n"
        "        float dist2 = dot(Lvec, Lvec);\n"
        "        if (dist2 * invRad * invRad < 1.0) {\n"
        "            float invDist = inversesqrt(max(dist2, 1e-6));\n"
        "            float dist = dist2 * invDist;\n"
        "            vec3 L = Lvec * invDist;\n"
        "            float linAtt = max(1.0 - dist * invRad, 0.0);\n"
        "            vec4 lp = uDynLightParams[i];\n"
        "            float hasParams = step(0.01, lp.x);\n"
        "            float falloffExp = mix(2.0, lp.x, hasParams);\n"
        "            float castShadow = mix(1.0, mod(lp.y, 2.0), hasParams);\n"
        "            float gunFlash = (uDynWeaponPass != 0 && hasParams > 0.5 && lp.y > 1.5) ? 1.0 : 0.0;\n"
        "            float wrapFloor = mix(0.22, lp.z, hasParams);\n"
        "            float specScale = mix(0.42, lp.w, hasParams);\n"
        "            float att = (linAtt > 0.0) ? pow(max(linAtt, 1e-6), falloffExp) : 0.0;\n"
        "            float ndotl = dot(N, L);\n"
        "            if (ndotl > 0.0) {\n"
        "                float shadow = 1.0;\n"
        "                if (castShadow > 0.5 && uDynWeaponPass == 0 && uDynCasterCount > 0) {\n"
        "                    for (int c = 0; c < 4; ++c) {\n"
        "                        if (c >= uDynCasterCount) break;\n"
        "                        vec3 oc = uDynCasters[c].xyz - worldPos;\n"
        "                        float proj = dot(oc, L);\n"
        "                        if (proj > 2.0 && proj < dist - 2.0) {\n"
        "                            float perp2 = max(dot(oc, oc) - proj * proj, 0.0);\n"
        "                            float cr = uDynCasters[c].w;\n"
        "                            float innerR = cr * 0.65;\n"
        "                            float softW = max(cr * 0.60, 1.0);\n"
        "                            float maxR = innerR + softW;\n"
        "                            if (perp2 < maxR * maxR) {\n"
        "                                if (perp2 <= innerR * innerR) {\n"
        "                                    shadow *= 0.22;\n"
        "                                } else {\n"
        "                                    float soft = clamp((sqrt(perp2) - innerR) / softW, 0.0, 1.0);\n"
        "                                    shadow *= mix(0.22, 1.0, soft);\n"
        "                                }\n"
        "                            }\n"
        "                        }\n"
        "                    }\n"
        "                }\n"
        "                float diff = wrapFloor + (1.0 - wrapFloor) * ndotl;\n"
        "                float diffScale = (uDynWeaponPass != 0) ? mix(0.28, 0.62, gunFlash) : 1.0;\n"
        "                vec3 lit = uDynLightColInt[i].rgb * (uDynLightColInt[i].w * att * diff * shadow * diffScale);\n"
        "                if (uDynWeaponPass != 0) {\n"
        "                    vec3 H = normalize(L + V);\n"
        "                    float nh = max(dot(N, H), 0.0);\n"
        "                    float nh2 = nh * nh;\n"
        "                    float nh4 = nh2 * nh2;\n"
        "                    float nh8 = nh4 * nh4;\n"
        "                    float specInt = min(uDynLightColInt[i].w, 1.5);\n"
        "                    float spec = (nh8 * nh8) * specScale * 0.45 * att * specInt;\n"
        "                    lit += uDynLightColInt[i].rgb * spec;\n"
        "                }\n"
        "                if (gunFlash > 0.5) litFlash += lit; else litAdd += lit;\n"
        "            } else {\n"
        "                if (wrapFloor > 0.5 && ndotl > -0.18) {\n"
        "                    float graze = clamp((ndotl + 0.18) / 0.18, 0.0, 1.0);\n"
        "                    float grazeScale = (uDynWeaponPass != 0) ? mix(0.28, 0.62, gunFlash) : 1.0;\n"
        "                    vec3 grazeLit = uDynLightColInt[i].rgb * (uDynLightColInt[i].w * att * wrapFloor * 0.55 * graze * grazeScale);\n"
        "                    if (gunFlash > 0.5) litFlash += grazeLit; else litAdd += grazeLit;\n"
        "                } else if (castShadow > 0.5) {\n"
        "                    float darkScale = (uDynWeaponPass != 0) ? 0.38 : 0.22;\n"
        "                    float dark = clamp((-ndotl) * att * uDynLightColInt[i].w * darkScale, 0.0, 0.36);\n"
        "                    backShadow = min(backShadow, 1.0 - dark);\n"
        "                }\n"
        "            }\n"
        "        }\n"
        "    }\n"
        "    if (uDynWeaponPass != 0) {\n"
        "        float gunKey = dot(N, vec3(0.350374, 0.820876, 0.450481));\n"
        "        float gunShade = mix(0.84, 1.08, clamp(gunKey * 0.5 + 0.5, 0.0, 1.0));\n"
        "        baseColor *= gunShade;\n"
        "        float wpPeak = max(litAdd.r, max(litAdd.g, litAdd.b));\n"
        "        if (wpPeak > 0.0001) {\n"
        "            float wpCap = 0.52;\n"
        "            float wpSoft = (wpPeak * wpCap) / (wpCap + wpPeak);\n"
        "            litAdd *= (wpSoft / wpPeak);\n"
        "        }\n"
        "        float flPeak = max(litFlash.r, max(litFlash.g, litFlash.b));\n"
        "        if (flPeak > 0.0001) {\n"
        "            float flCap = 0.46;\n"
        "            float flSoft = (flPeak * flCap) / (flCap + flPeak);\n"
        "            litFlash *= (flSoft / flPeak);\n"
        "        }\n"
        "        return clamp(baseColor * backShadow + (baseColor * 0.90 + vec3(0.08)) * (litAdd + litFlash), 0.0, 1.0);\n"
        "    }\n"
        "    return clamp(baseColor * backShadow + (baseColor * 0.85 + vec3(0.15)) * litAdd, 0.0, 1.0);\n"
        "}\n";
}

inline bool PatchFragmentShaderDynamicLights(std::string &fs)
{
#if defined(__APPLE__) || defined(USE_OPENGLES)
    const char *in_kw = "in";
#else
    const char *in_kw = "varying";
#endif
    const std::string helper =
        std::string(in_kw) + " vec3 vDynPos;\n" +
        std::string(in_kw) + " vec3 vDynNrm;\n" + DynamicLightGlsl();
    const size_t main_pos = fs.find("void main()");
    const std::string anchor = "texel = clamp(texel, 0.0, 1.0);";
    const size_t clamp_pos = fs.find(anchor);
    if (main_pos == std::string::npos || clamp_pos == std::string::npos || clamp_pos < main_pos)
        return false;
    fs.insert(clamp_pos + anchor.size(), "\n        texel.rgb = n64cApplyDynamicLighting(texel.rgb, vDynPos, vDynNrm);");
    fs.insert(main_pos, helper);
    return true;
}

} // namespace N64c


#endif /* N64C_F3D_DYNAMIC_LIGHTS_H */

/* The linear distance fog, one text for both stages of the mesh and for its unit test, which builds it as C.
 * The depth of a corner behind the eye is past the far plane, and depth is no straight line across a triangle. Clip z and w
 * are, so the vertex stage hands those on and the fragment stage divides. */
vec2 fog_clip(vec4 clip) {
    return vec2(clip.z, clip.w);
}
/* How much of the fog a fragment takes, 0 to 1, over a span of depth. */
float fog_linear(vec2 clip, float near_at, float far_at) {
    float along = clip.x / max(clip.y, 1e-6);
    return clamp((along - near_at) / max(far_at - near_at, 1e-6), 0.0, 1.0);
}
/* Range-matched softened haze: keeps 0 at or before near_at and 1 at or past far_at, with a gentle softened edge. */
float fog_enhanced(vec2 clip, float near_at, float far_at) {
    float t = fog_linear(clip, near_at, far_at);
    float soft = t * t * (3.0 - 2.0 * t);
    return t + 0.65 * (soft - t);
}

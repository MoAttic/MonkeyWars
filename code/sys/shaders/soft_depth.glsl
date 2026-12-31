/* How a clear surface fades where it nears the scene behind it, one text for the fragment stage of the mesh and for its unit
 * test, which builds it as C. */
/* The view distance of a depth of the scene. A perspective stores bend + shift / distance (Sys_GpuSoftUniforms). */
float soft_distance(float stored, float bend, float shift) {
    return shift / min(stored - bend, -1e-9);
}
/* How much of the surface shows: none where it touches the scene and all of it from the range on. per_unit is one over the
 * range. */
float soft_share(float scene, float surface, float per_unit) {
    return smoothstep(0.0, 1.0, (scene - surface) * per_unit);
}

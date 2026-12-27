/* What the shots leave on the weapon in the hand in a level with a light profile, one text for the mesh shader and for the unit
 * test r_test_r_model, which builds it as C.
 * The flash stands a hand's length away, so its own light would paint every weapon pale gold at one brightness, in a dark blue
 * corridor as in a white hall. So it lifts the light that the room gives the weapon by a share and keeps the hue of the room.
 * A weapon in the dark still shows a little of it. room and shots are linear light after the exposure, and most is the limit
 * in a bright room. */
vec3 weapon_flash(vec3 room, vec3 shots, float most) {
    const float SHARE = 0.4f;
    const float LEAST = 0.02f;
    const float NO_HUE = 0.0001f; /* a room with less light than this states no hue, and the flash keeps its own */
    vec3 eye = vec3(0.2126, 0.7152, 0.0722);
    float flash = dot(shots, eye);
    float limit = min(max(SHARE * dot(room, eye), LEAST), most);
    vec3 hue = vec3((room.r + NO_HUE) * shots.r, (room.g + NO_HUE) * shots.g, (room.b + NO_HUE) * shots.b);
    float lift = limit * flash / max((limit + flash) * dot(hue, eye), 1e-12);
    return vec3(hue.r * lift, hue.g * lift, hue.b * lift);
}

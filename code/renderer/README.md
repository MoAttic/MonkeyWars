# Renderer

The native renderer. The game registers models, textures and materials once and draws them every frame as passes of
the open frame. Nothing here has a fixed count. Storage grows with the frame.

## Files

- `r_public.h` is the data model: vertices, meshes, passes, draw states and `R_CommandList` for the platform.
- `r_draw.h` holds the texture and material registry and the 2D draw builder. `r_draw.c` implements it.
- `r_lip.h` finds where the shells of a moving model end beside each other, which `r_model.c` closes with narrow lips.
- `r_model.h` registers a `Pack_Model` and draws parts, static models, ribbons and the sky. `r_model.c` implements it.
- `r_plugin.h` is the frame: `R_FrameBegin`, `R_FramePass`, `R_FrameEnd` and the MoTech renderer table.
- `r_interp.h` holds the poses the game publishes per owner and evaluates them at an alpha.
- `r_lights.h` holds the frame's dynamic point lights.
- `r_hud.h` is the in match 2D layer. `r_host.h` is the platform host.

## Models

```c
R_ModelBindImages(&source);                   /* where material images come from, once at start */
R_ModelHandle m = R_ModelRegister(&pack);     /* one compact mesh per part, normals derived, images registered */
R_ViewSet(player, projection, modelview);     /* the view the next draws use */
R_ModelDraw(m, part, bones, bone_count, &state);
R_ModelDrawStatic(m, world, &state);
```

A draw with `state.owner` zero draws the matrices it was given. A draw with an owner draws the newest pose that owner
published with `R_InterpGlobalRecord` (kind actor bone and the bone as sub for a part, kind simple for a static model,
kind ribbon for a ribbon), so the built frame is the same at any display rate and for 1 to 32 viewports. An owner that
published nothing is refused. `R_FramePhaseSet` names where a picture stands between the last two ticks: the model draws
with an owner are placed and lit there, in the first picture and in every replay. A paused game replays the same bytes.
`R_FrameSlideSet` moves the draws with `state.slides`, which stand in the steel door of a menu page, by the way that door is
drawn out of its place in the picture.

A draw with `R_VARIATION_CYCLE` steps through the images of a material by `state.clock`. With `R_ModelTextureInterpSet`
(`r_texAnimInterp`), or a material whose `interp` is `PACK_INTERP_BLEND`, each image fades into the next. The material then holds
three images in a row, and `R_FrameClockSet` says how many game frames passed since that clock, so every picture and
every replay finds its own two and their share (`R_MaterialShown`). `PACK_INTERP_STEP`, or the setting off, shows one image.

An animation with a clock of its own, such as the blades of a gun, an effect sprite or an icon of the HUD, names its image and
gives an `R_ImagePlay` beside it: the three images it runs through, where the clock of the frame stands among them and how many
pass in a game frame. It fades under the same rules in a model draw, in `R_RibbonDraw` and in `R_HudPicturePlay`.

The eye stands on the way too. The mouse turns the view in every picture (`R_FrameLatch`), so an eye that jumped with each
built frame would judder under the turn of a player who walks. `R_ViewStepSet` says how far the eye moved since the frame
before and how far a stick turned it, and `state.step` how far a thing drawn moved. A stick turns the view in ticks alone, so
its turn is shown on the way as well, and the turn of the mouse is no part of it. A pass holds the difference, and each picture places its camera that part
of the way. The game publishes places with `R_InterpGlobalRecordPlace` and reads the step with `R_InterpGlobalStep`, which is
zero after a cut.

What the eye holds goes with the eye, so it takes no step. The game publishes its bones with `R_InterpGlobalRecordHeld`,
which takes the eye of the tick as well. A newer eye moves the pose of the tick before into its frame, so a picture between
the two shows the motion of the weapon as the eye sees it. A weapon fixed to the eye stands still on screen.

A draw whose state carries an `R_LightState` shades the model's lit vertices by ambient plus diffuse (`R_LightShadeVertex`)
before the pass is built. A zero authored normal takes the ambient term alone, except in a part the game lights or no
light shades, where it keeps its stored colour. A draw with `state.vertex_light` gives the vertices the game lights itself the colours the game computed from its light volumes and baked light. The count
must match the model's `lit_count`. Dynamic lights read flat face normals on parts the game lights or no light shades.

An image `textures/world/<name>.png` can have a normal map beside it, `<name>_normal.png`: tangent space, linear, green up
the image, 128 128 255 for flat. A mod layer overrides one like any other file, and a material of a model can name its own
as the glTF `normalTexture`. Maps show under Dynamic level lighting with bump maps on (`r_levelDynamicLighting`,
`r_bumpMaps`) and leave every other picture as it was. A surface the level lights takes the mapped normal in that light. A
preview, or a clear part of a pickup, marks its pass `relief`: the shader scales its colour by what the light of the draw gives the mapped
normal over what it gives the plain one, so a flat texel keeps its colour. There a vertex with no normal takes the mean of
the faces around it, by area. The first person weapon shows no map.

Lit passes carry the frame's lights, the level's first, then the world's, then those of the viewmodel. A draw with
`state.caster` belongs to that body. `R_ModelFrameFinish` puts a box around each body and has MoTech plan one shadow tile
for each light and body. The device then draws the body's own triangles into the tile, so a shadow has the shape of the
body on every tier. In a level with a light profile a body casts from each of the lamps that give it most, one on Low, two on
Medium and three on High, and each shadow takes the light of its own lamp alone. One more tile stands for all the rest of the
light on the body, and its shadow is as strong as that rest is bright. A lamp whose light falls behind that of the next one
loses the strength of its shadow on the way there (MoTech's `strength`), and the rest takes it over, so nothing turns, moves
or switches between lamps. A platform that hangs over a floor casts that last shadow straight down onto the floor under it, and
darker than a body does (`R_REST_PLATFORM`, `R_REST_BODY`). That of a still one ends right behind its floor, so it shows on no
storey further down. Low has an atlas of 1024 texels a side with 16 tiles, the others one of 2048 with 36 and 64.

Under Dynamic every body shades itself, pickups and menu previews too. The lookup steps along the normal without the relief of
a normal map, or the bumps would speckle the body. A preview gets one light row of its own behind the lights of the frame
(`preview_count`), which shines on nothing and names its tile. Its pass names that row as `own_shadow`, and the shader takes
the light of the draw off the colour where the tile holds it. `state.pickup` marks an item to pick up: the level lights its
solid parts, but never under a floor of light, and its outline shows in the tint of the light there.
 `R_ModelWeaponSet(true)` marks the draws that follow as the weapon pass, lit by every light.
`R_ModelHeldSet(true)` marks draws that ride the camera with the weapon, as a flash at its muzzle. `R_FrameLatch` turns the
camera of every other pass in place for one picture.
`R_ModelShooter` names whose body the draws that follow show. Of a light that `R_LightsAddShot` was given for the same
shooter that body takes `R_SHOT_SELF_SHARE`, so a flash lights the room and never whites out who fired it.
In a level with a light profile, shots lift the light of the room on the weapon in the hand by a share and keep its hue
(`code/sys/shaders/weapon_flash.glsl`).

## Conventions

- Matrices are column major. Depth is moved from GL clip to GPU clip in the pass.
- Fog depth in linear mode is clip depth times one half plus one half, divided by clip w at each fragment and never at a
  vertex, where the quotient is wrong behind the eye (`code/sys/shaders/fog_depth.glsl`). Vertex factor mode takes the
  vertex alpha.
- A draw with `state.soft` fades over that many world units before the solid surfaces of the scene, so no wall cuts a flat
  puff of smoke in a hard line. The device draws the solid surfaces of the scene once more into a depth texture of one sample,
  in a picture with such a draw alone (`code/sys/sys_gpu_depth.h`, `code/sys/shaders/soft_depth.glsl`). The ranges are in
  `r_soft.h`.
- The fog level (`r_fog`, Volumetric by default) reaches the renderer through `R_FogSetLevel` before the first
  frame of the game. Until then it is Off. Every pass takes its fog from `R_FogResolve`. Off draws no
  fog, Original draws linear fog, and Enhanced draws the same span with softened edges. `R_FogResolve` never changes the
  fog colour or mix. A level whose cartridge fog flag is clear draws no fog at any setting.
- `R_FogVisibleRange` (`r_fog_range.h`) gives the distance at which the fog of the `r_fog` level hides a surface, never past
  the far plane. The sight of the bots ends there (`code/game/include/AI/NAV/SIGHT.H`), and it never reads the lighting mode.
- Both lighting modes follow `r_fog` (`Sys_GpuFogUniforms`) and both draw one fog, the cartridge's above.
- FXAA (`r_aaMethod fxaa`) draws the world into its own target and smooths its edges in the composite pass, so the HUD and the
  menus stay sharp.
- The MoTech GPU device shows the finished picture in the window (`code/sys/sys_video_show.h`). The game lends it the texture
  the frame was drawn into, and nothing is copied. The filters of MoTech wrap that device in `Sys_ShowOpen`, so they change what
  the window shows and never what a capture reads. The OpenGL ES 2.0 device shows its own picture and takes no filter.
- Viewport and scissor are in surface pixels.
- Everything a pass points at lives until the next `R_FrameBegin`. A released model is freed then.
- No edge or count is capped here. The GPU backend refuses what its device cannot make.

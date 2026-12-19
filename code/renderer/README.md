# Renderer

The native renderer. The game submits meshes, materials, HUD and menu quads here and Fast3D draws only what is still
a guest display list. Nothing here has a fixed count (ruling 2143). Storage grows with the frame.

## Files

- `r_public.h` is the data model: vertices, meshes, passes, draw states and `R_CommandList` for `Sys_Render`.
- `r_native.h` is the Quake 3 style API below. `r_native.c` holds the registry.
- `r_ui.h` builds 2D meshes and text. `r_frame.h` prepares viewports, scissors and light for a view.
- `shim/render/native_render.h` stores submitted draws and `shim/fast3d` draws them in order with the guest.
- `shim/render/native_place.h` places a native 2D rectangle on a widescreen picture by the rules the interpreter uses
  for its own rectangles, so a native fill lands where the guest fill would. Both call it.

- `shim/render/native_ui.h` turns a bound menu image into the tagged texture packet. It is off until N64C_NATIVE_UI=1
  and only for a 4:3 picture, because the interpreter places a native texture draw without the widescreen rules yet.

## The API

Register once, submit every frame.

```c
R_TextureHandle t = R_RegisterTexture(w, h, rgba8);    /* copied, cached by content hash */
R_MaterialDef def = R_MaterialDefault(t);              /* then set combiner, blend, alpha, cull, filter, wrap */
R_MaterialHandle m = R_RegisterMaterial(&def);         /* equal definitions give the same handle */
```

A mesh draw carries the model, view and projection matrices (column major), vertices, optional normals, indices, a
material, fog, a lit flag, and a viewport and scissor.

```c
R_NativeDraw d; R_NativeDrawInit(&d);
d.vertices = v; d.vertex_count = nv; d.indices = ix; d.index_count = ni; d.material = m;
uint64_t id = n64c_native_render_submit_draw(&d);       /* copies it, returns an id, 0 if refused */
```

2D quads for UI and fonts use a design space (for example 320 by 240) with the origin at the top left. A font is a
glyph atlas texture and one `R_Quad` per glyph.

```c
uint64_t id = n64c_native_render_submit_quads(quads, n, m, 320.0f, 240.0f, &scissor);
```

Place the draw in the guest list with one tagged no-op, at the place it must draw:

```c
cmd->words.w0 = n64c_dl_draw_w0(id);
cmd->words.w1 = n64c_dl_draw_w1(id);
```

The interpreter draws the draw there into the colour surface and depth buffer the guest draws are drawing into.
The list names the draw by id, so a replay of the list draws it again. Release draws no replay needs with
`n64c_native_render_release_before(mark)` where `mark` came from `n64c_native_render_next_draw_id()` a frame or two ago.

## Conventions

- Depth is the clip depth the interpreter's own draws write, so native and guest draws test against each other.
- Fog depth in linear mode is clip depth times one half plus one half. Vertex factor mode takes the vertex alpha.
- `lit` applies the frame's dynamic lights (`n64c_lights.c`) with the same shader text the interpreter uses. It
  needs normals and a model matrix that writes the space the lights are in.
- Viewport and scissor are in surface pixels, or in the design space when `ref_width` is set.
- No edge or count is capped here. A texture edge only has to be nonzero with a byte size that fits `size_t`, and a
  viewport or scissor edge has to fit the signed pixel type. The GPU backend refuses what its device cannot make.

## Extracting a guest list

`shim/render/native_extract.c` decodes a translated guest display list once into stored native draws, and the game draws
them from the store every frame. `shim/tests/test_f3d_native_mesh.cpp` proves it against the interpreter: shading, cull,
depth order and alpha blend draw the same pixels as the guest list, and so do point sampled textures under the texel
times shade combiner, apart from a border row of texels. The interpreter's own smoothing is off in that test, and a
bilinear list is not proven. A list with fog, lighting, texture generation, a call into another list or a combiner
other than texel times shade or shade alone is refused, and the game keeps drawing it as guest GBI.

## Not done yet

`Sys_Render` (SDL_GPU) draws `R_CommandList` with the textures given to `Sys_SetRenderResources`. It does not yet
draw registry textures. The live game path is the interpreter's GL draw above.

# Animated materials

A material whose `extras.variations` lists several images shows each for `extras.frame_ticks` game frames when it runs
through them. Set `extras.interp` to say how one passes to the next:

| `interp` | Meaning |
|---|---|
| `"auto"`, or no member | follows **Texture Animation** in the video options (`r_texAnimInterp`) |
| `"blend"` | always fades into the next image: liquids, energy, organic skins |
| `"step"` | always shows one whole image at a time: counters, blinking lights, sprite flips |

Any other value is refused, and so is a mode on a material with no image. A draw that names one image shows it whole.

# Storybook Tanuki

The character's visual design has been rebuilt as a warm, hand-drawn-looking
3D cartoon. The model remains procedural Common Lisp and uses the existing
Leaf renderer; no sprites or imported character assets are required.

- One smooth warped skull, one rounded torso, a single tapered tail and
  four compact mitten paws replace the inflated/overlapping bulb shapes.
- The eyes, nose, smile, eye mask, catchlights and freckles are painted
  directly on the skull vertices. There are no separate eyeball or nose
  spheres. The ear interiors and toe marks are painted too.
- Five expression keys (open, half blink, closed, talking, closed with mouth
  open) share the exact same geometry and indices. Pose blink and mouth
  parameters select the corresponding pigments.
- The upper and lower leg segments remain articulated for existing
  animation. The single torso follows the hip/chest tilt; the tail and
  scroll retain their animated mounting joints.
- Leaf now accepts `:style :illustration` on a surface. This introduces a
  matte pigment and soft cel bands with no specular/rim/fuzz/relief
  contribution in the illustration lighting branch. The existing
  `:toon` and `:smooth` shader branches keep their behavior. The player
  uses the new mode; other creatures retain their existing materials.
- The original wardrobe, leaf, scroll and gourd remain available. Combat,
  controls, progression, mod APIs and save format are unchanged.

## Run and inspect

```sh
sbcl --script run.lisp
sbcl --script bin/character-portraits.lisp portraits/
sbcl --script bin/test.lisp
```

SBCL, CFFI, GLFW and an OpenGL 3.3 driver are needed for the native game.
The portrait script also renders a real gameplay frame via headless EGL.
Extras → Workshop, Wardrobe and Photo Mode use the new character.
Historical screenshots in docs show earlier versions.

The compact source archive includes the new character preview and all
runtime code, tests and mods. Earlier historical screenshot JPGs are
omitted to keep the download small; they are not needed by the game.

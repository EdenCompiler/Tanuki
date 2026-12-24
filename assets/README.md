# Poko launcher art

The editable vector original is `tanuki-icon.svg`. The dusk-plum ink,
cream paper, warm brown tanuki and tiny green leaf follow the game's
existing hand-drawn HUD palette, with no external image assets.

Run `sbcl --script tools/generate-icon.lisp` (Inkscape and ImageMagick) to regenerate
the desktop PNG/ICO and Android density variants. Android API 26+ uses
an adaptive launcher foreground with an opaque plum background; older
launchers can use the generated conventional PNG. Desktop packages include
the SVG, PNG and ICO in their assets folder for launchers/shortcuts.

## Mobile title preview

`title-preview.png` is a real 720×720 Leaf render of the game's opening
courtyard, using the stock 3-D models and a posed Poko. It is not external
generated art. Regenerate using `mobile/bake-title-preview.lisp` under
the native ECL GLES host and convert the texture with
`sbcl --script tools/bake-title-preview.lisp`. Android uses a single cached texture
on the blank right-hand side of the original menu. The title never starts
the world simulation or compiles the full 3-D renderer just for the preview.

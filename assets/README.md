# Poko launcher art

The editable vector original is `tanuki-icon.svg`. The dusk-plum ink,
cream paper, warm brown tanuki and tiny green leaf follow the game's
existing hand-drawn HUD palette, with no external image assets.

Run `python tools/generate-icon.py` (Inkscape and Pillow) to regenerate
the desktop PNG/ICO and Android density variants. Android API 26+ uses
an adaptive launcher foreground with an opaque plum background; older
launchers can use the generated conventional PNG. Desktop packages include
the SVG, PNG and ICO in their assets folder for launchers/shortcuts.

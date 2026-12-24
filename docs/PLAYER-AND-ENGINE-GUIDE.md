# Tanuki player and engine guide

## Play
Choose Tanuki or the Serpent in the character room. New Game opens the living-world sandbox; explore the Hollow, uncover glyphs, visit settlements, practice in the Training Grove or select an arena under Extras. Arena Trials, Waves, Workshop and Mods remain in Extras; Creative Sandbox is no longer offered.

PC: WASD to move; mouse camera; F claws, C dodge, V drum; E spell editor, K grimoire, M map, J journal, Esc menu. On Android drag the left joystick and the right camera area, and use visible action buttons. Settings choose language, render profile and HUD layout.

Glyphcraft (Covenant) and the Margin Loom are separate magical disciplines, built on conservation, ink, atmospheric fields and world rules. Spells can be drafted, saved, shared and executed in a bounded VM. See [the schools](THE-TWO-SCHOOLS.md) and [languages](SMALL-MAGICAL-LANGUAGES.md).

## Engine
- leaf/ contains typed vector expressions, scene data, procedural modeling, physics and GLSL DSL.
- leaf-native/ compiles trusted numerical and asset stream kernels to x86-64/ARM64 machine code using LLVM. The game never compiles untrusted mods to native machine code.
- leaf-gl/ submits immutable scene frames to OpenGL/GLES; CPU-side arithmetic and game simulation have portable fallbacks.
- leaf-mobile/ and mobile/ handle Android, responsive touch, resource caching and AOT packaging.
- tanuki/ implements the game world, glyph VM, actors and living societies.
- tools/, bin/, tests/ contain the Lisp build and maintained regression tools.

Historical captures, per-release reports and obsolete test copies are supplied in a separate historical archive, not the live source. Current build and gameplay references remain available.

# Português (Brasil) / English

Open **Settings → Language** and select **Português (Brasil)**. In Portuguese,
the same path is **Configurações → Idioma**. Left/right or Enter changes the
language immediately and the normal settings file remembers it. English is
always available; older settings default to English.

The Brazilian Portuguese catalog includes the public title and pause flows,
settings, Extras and its three modes, all HUD layouts, combat and Creative tools,
Grimoire and mandala controls, training instructions, shops and common
settlement choices. The entire playable Colors of the Covenant story demo
has translated objective titles and scripted dialogue (all 29 stages), its
opening/closing pages, and quest instructions. Portuguese text is wrapped
before rendering and the NPC typewriter counts translated characters.

Spell syntax, glyph identifiers, user-defined names, saved spell tokens,
shared TQ1 codes and game logic remain language-independent. English keywords
such as READ, REWRITE, IMPULSE and LANCE are intentionally kept in the
programming language. Some optional/generated or third-party mod text does
not yet have a Portuguese entry and falls back to its original English
instead of displaying a broken partial translation.

## Implementation

- `tanuki/localization.lisp`: exact-key Portuguese catalog and bounded
  localization of recognized dynamic HUD formats.
- `tanuki/state.lisp` / `save.lisp`: persistent language choice.
- `leaf/frame.lisp`: optional pure text transform for rendering and measuring
  the same localized label. Menu actions and hit regions retain their IDs.
- `tanuki/dialogue.lisp`: locale-aware wrapping and typewriter length.
- `leaf-gl/font.lisp` and `tools/build-ui-font.lisp`: generated Nunito and
  Caveat Latin accent coverage, including Á, Ã, Ç, Ê, Ó, Õ and their
  lowercase counterparts. Existing ASCII UV positions are preserved;
  the atlas includes separate accent banks. Runtime uses generated Lisp
  data, with no installed font dependency.
- `tests/localization-tests.lisp`: language switching, serialization,
  public menus, complete main campaign catalog, stable spell codes
  and translated dialogue timing. `bin/ptbr-playthrough.lisp` uses actual
  menu selections, public story and spell editor to record gameplay.

Native screenshots: [language settings](ptbr-settings.jpg), [title screen](ptbr-title.jpg), [story page](ptbr-story.jpg).

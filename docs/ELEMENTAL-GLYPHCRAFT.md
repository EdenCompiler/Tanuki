# Elemental Glyphcraft — The Four Reactions

An expansion to the existing programmable spell VM. All five glyphs return
ordinary immutable world effects, so nested programs, lists, spellbooks,
rewind, and the mod registry remain part of the same system.

## Glyph progression

| Glyph | Cost | Learn it | Function |
|---|---:|---|---|
| DRENCH | 1 per foe | Lantern Court | Soaks a foe for 7 world seconds; extinguishes fire and reacts into steam. |
| RIME | 1 per foe | Stone Garden | Brief interruption normally; on a soaked foe, consumes water and freezes for 2.8 world seconds. |
| SURGE | 2 | Moon Pool | 2 damage normally. On a soaked foe, 3 damage and jumps to up to three additional soaked foes within 5.5 paces per link; consumes water. |
| MONSOON | 3 | Moon Pool | Soaks the target and up to four nearby foes within 4.5 paces. Also reacts with burning foes. |
| TEMPEST | 4 | Elemental mastery | Stronger storm: 4 damage normally, 5 to the first soaked foe, up to four additional soaked foes. |

Four new targeting nouns: NEAREST-WET, ALL-WET, NEAREST-FROZEN,
ALL-FROZEN. Mark, Kindle, Shatter, Chain and the original spells continue
to work. Fire and water react even if cast in the opposite order.

## Recipes (type the glyphs in the E mandala)

- `(DRENCH (KINDLE NEAREST-FOE))`: **Steam burst**, consumes fire, 2 damage
  to the main target and 1 damage to up to four nearby living enemies.
- `(KINDLE (DRENCH NEAREST-FOE))`: same Steam reaction in reverse order.
- `(RIME (DRENCH NEAREST-FOE))`: **Deep freeze**, immobilizes a soaked foe.
- `(SHATTER (RIME (DRENCH NEAREST-FOE)))`: **Ice fracture**, Shatter's six
  damage and consumed ice. This discovers two reactions in one program.
- `(SURGE (MONSOON NEAREST-FOE))`: **Conduction**, charged water jumps to
  surrounding soaked foes rather than indiscriminately damaging everything.
- `(TEMPEST (MONSOON NEAREST-FOE))`: learned master spell, a stronger
  charged storm. Costs 7 total ink.

Nested effects apply before the surrounding glyph, so the target identity is
preserved and the spell reads the current world, not a stale snapshot.
Normal damage, shielding, stun, ink costs, range and foe phases remain enforced.
Open parenthesis heads still need SEAL.

## Skill growth

Open J, then select the **GLYPHS** tab (left from Objectives wraps there).
The journal lists the four reaction recipes, discovery checkmarks, shrine
requirements, and mastery progress. Discover any three different reactions
to learn TEMPEST and gain **one** permanent maximum ink. Repeating one reaction
does not farm mastery. Discoveries and ink capacity use the normal save codec.

The story demo also teaches RIME after Petalbrook's keeper and SURGE/MONSOON
after Sunreed's keeper. Two empty book slots are prefilled with the latter
pair without overwriting player recipes.

Practice → Arena Trials → choose any mode → **Tide Weaver**. Its five
slots are MONSOON, RIME, SURGE, SHATTER, SEAL. Arena trials use their own
isolated worlds; practice cannot award campaign ink or discoveries.
The four original mode rules have not changed.

## Visual language

Water is turquoise with a persistent wet halo and countdown. Frost uses
pale cyan crystals and an ICE countdown. Steam is a warm mist shockwave.
Conducted lightning is violet-blue; TEMPEST adds a larger rotating storm
crest. Effects are rendered by Leaf's existing procedural GPU particle
and geometry system. No additional image assets, no new external runtime.

## Engine/modding

`tanuki/elemental.lisp` is a separate mod module, built using the engine's
`add-word`, `add-effect`, `status-nouns` and `add-vfx` interfaces.
Wet and ice use world-clock timestamps (`:wet-until`, `:frozen-until`
on entities); expiry works even if the entity is not visible. The new
`:reaction` effect recognizes the four recipe IDs. The immutable
`known-reactions` list is saved in world flags; first discoveries trigger
progression, not per-cast side effects on the renderer.

Run `sbcl --script bin/test.lisp` for full regression, including
`tests/elemental-tests.lisp`. The native capture scripts use actual
60Hz game ticks and 30Hz frame export; the mastery clip uses a controlled
adventure encounter with preconfigured book slots and stock foes.

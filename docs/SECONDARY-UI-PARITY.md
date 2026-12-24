# Secondary UI parity (v0.23)

The clean original Lisp game is the visual reference. Its live 960×540
market, wardrobe, installed mod credits, skill tree and conversation were
captured with its original renderer. The native C app draws these panels
from its own live game data, with no copied screenshot assets.

- Market: the original stitched folio, two distinct Buy/Sell tabs, goods
  role, stock, player bag, prices, seasonal restock countdown and merchant
  purse. `market_block` is non-mutating and is shared by the UI and the
  transaction, so a blocked action cannot silently charge the player.
- Wardrobe: a dedicated left-side sheet leaves the actual character in
  the 3D scene. From I (satchel), Tab to Loadout, then Right or click Open
  wardrobe. Use arrows to select or wear unlocked cosmetics. Esc returns
  to Loadout. The game does not change position or equipment merely by
  opening a panel. Equipping crafted items is still supported from Loadout.
- Installed mods: lacquered list and credits with author, contributors,
  license, project URL, real version/API, enable state and content counts.
  Keeps the C port's functional enable/disable control.
- Dialogue: illustrated petal seal, source-style paper and text, relationship
  status, bounded typewriter reveal. The actual C social choices remain.
- Discipline trees: hand-lettered node text on the existing live branching
  geometry, with current rank/requirements from the native magic system.

## Reproduce

```sh
make -j all test ui-parity-capture
mkdir -p build/secondary-ui build/secondary-play
SDL_VIDEODRIVER=offscreen ./build/ui-parity-capture build/secondary-ui
SDL_VIDEODRIVER=offscreen make test-visual
SDL_VIDEODRIVER=offscreen ./build/tanuki --hidden --playtest --scenario ui-secondary --frames 290 --record build/secondary-play
```

The playtest stages the character outside a generated market with 30 mon
and four prior purchases. It opens the market by normal interaction,
purchases dust (which earns the fifth-purchase deed), sells that dust
back, opens the satchel from gameplay, enters the wardrobe, equips the
newly unlocked bell, exits and walks. Assertions examine real inventory,
purse, earned deed, equipped outfit and screen state. The fixture's
checkpoint does not modify normal startup or saves.

The surrounding world, specific NPC lines and metadata differ across the
two engines; the comparison is not a claim of complete pixel/behavior
equivalence. Windows is cross-built, not run on Windows here.

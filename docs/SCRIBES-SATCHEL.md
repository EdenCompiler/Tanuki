# Scribe's Satchel

A progression loop for Tanuki and the Quoted Moon. Explore the valley, gather
materials, fight creatures, collect their physical drops, and craft a loadout
that changes how Poko fights.

## Controls
- **I** opens the Satchel; **Tab** switches supplies, loadout, crafting and materials.
- Click rows or use the arrow keys to select; **Enter** acts on the selection.
- **Y** gathers at a visible resource deposit. Nearby deposits regrow after
  90 seconds of active world time. Enter also gathers when no resident is nearby.
- Use the existing pause menu's Extras entry to reach the Satchel.

## Progression
Eight materials are dropped by creatures, obtained from caches, or gathered
at twenty-one renewable deposits throughout the world. Material stacks cap at 99.
Gathering earns 1 XP, ordinary kills 2, bosses 8, and first-time equipment crafts 3.
Five ranks unlock at 0, 8, 22, 46 and 80 XP. Arena trials and summoned minions
do not generate farmable material drops.

| Slot | Craftable equipment | Effects |
|---|---|---|
| Brush | Reed brush, Ember quill, Storm brush | Spell / claw power (varies by item) |
| Charm | Jade charm, Moon bell, Glass talisman | Damage reduction, ink recovery or spell power |
| Wrap | Wanderer sash, Warden wrap, Inkweaver mantle | Claw, guard or spell/ink bonuses |

Recipes show exact rank, mon and ingredient costs in the crafting screen.
Rice balls and ink pots can be crafted repeatedly; equipment is owned once.
An owned item may be equipped freely in its matching slot. Equipped bonuses
are computed from the three slots, not permanently added to the hero.
The loadout is visible on Poko's model. Crafting, equipment and materials
persist in the world save; invalid transactions change nothing.

## Implementation
- `tanuki/gear.lisp`: item/recipe data, rank, deterministic gathering, drops,
  equipment bonuses and save-compatible world state.
- `tanuki/gear-ui.lisp`: four-tab satchel view and input, feedback and item visuals.
- `tests/gear-tests.lisp`: transactions, progression, pickups, real modifiers,
  input, cooldowns and save round trips.
- `bin/satchel-showcase.lisp`: native input-driven gathering, crafting, combat,
  pickup and equipping demonstration.

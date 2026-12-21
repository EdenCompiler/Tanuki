# Element Weaving — physical spell composition

Magic is editing the world, not selecting a catalog of pre-authored combo attacks.
The same finite elemental dose can move in a projectile, a tornado, a physical
object or a temporary ground patch. Contact transfers the dose or mixes it with
the target's existing state. The resulting simulation is the source of damage,
traction and visuals. No separate FIRE-TORNADO spell exists.

## Quick grammar

| Input | Meaning | Earliest rank / base ink |
|---|---|---|
| `(THROW FIRE)` | Aim a missable fire dart. It can hit a foe, object or funnel. | 2 / 2 |
| `(THROW WATER)` | Deliver moisture or extinguish heat. | 2 / 2 |
| `(THROW COLD)` | Chill, or freeze existing moisture. | 4 / 2 |
| `(THROW CHARGE)` | Electrical contact; wet material conducts. | 4 / 3 |
| `(LAY WATER)` | Same paid dose, short delivery to nearby ground if not intercepted. | 2 / 2 |
| `(ADJUST SELF GRAVITY -30)` | Relative change to a numeric law, with the same legal bounds and cost as REWRITE. | 2 / 2 |

These short forms can be authored in the existing mandala, used inside SEQ,
LET, IF, etc., saved to a quick slot, or shared as TQ1 spell postcards. Existing
READ/DRAFT/COMMIT/REWRITE and the story's restoration syntax are preserved.
Patterns are available in the Grimoire. A spell should not require writing a
long program when the intended operation needs one verb and one material.

## Emergent experiments

1. **Fire wind:** cast the Borrowed Storm pattern. Aim a fire dart into it.
   The projectile intersects the funnel in actual simulation, then the wind
   carries heat: its normal pull still moves creatures and its contact tick
   adds capped fire damage. Natural wind costs 2–3 ink to form, an arcane vortex
   costs 6; the fire dart adds 2 ink to either. A fire dose cannot prolong a
   storm or increase its force.
2. **Steam wind or ground:** throw or lay water onto an existing fire dose or
   vice versa. Heat and water become steam, not infinite stacked damage.
3. **Icy ground:** lay water and then cold over the same ground. The changed
   traction causes player and object momentum to persist longer. A wet body
   becomes slippery ice when struck by cold.
4. **Charged wind:** throw water and charge into the same active vortex. Wet
   contact conducts and the elements share the same expiry and damage bounds.
5. **Moving matter:** throw fire at a crate or rock; push it with momentum,
   and its material can transfer to another body in a collision or contribute
   contact damage to a foe. Already-burning and soaked creatures can also
   provide a finite dose to an overlapping storm. The dose is consumed from
   its source instead of refreshed indefinitely.
6. **Ground to air:** a localized elemental patch touching a vortex is consumed
   into the moving air, using the exact same mixing table.

`(READ NEAREST-OBJECT MATERIAL-STATE)` and `(READ AIR WIND-MATERIAL)` expose
numeric state: 0 dry/none, 1 fire, 2 water, 3 cold, 4 charge, 5 steam, 6 ice, 7
conductive. The same codes are available to branches and inspection.

## Engine notes

- `element-physics.lisp`: payload, symmetric mixing, contact effects, launch
  words, ground patches, transport, physics friction factors, render items.
- `combat.lisp`: continuous projectile collision tests choose the nearest
  scene wall, opposing creature, movable body or air carrier. No homing and no
  target-specific tornado trigger. Existing moonbolts are unchanged.
- `air-laws.lisp`: moving air transports material, can absorb nearby existing
  statuses, preserves normal pull and natural/arcane force caps.
- `world-physics.lisp`: physical collision exchanges doses, icy/wet material
  affects friction, charged/heated bodies deal capped contact effects.
- `ink-shaders.lisp`: fire-specific flowing shader palette and embers;
  light/water/ice/charge/steam inherit their material's visible color.
- Six ground patches maximum; one active vortex; finite doses; collision,
  distance, ink, rank, boss mechanics, and recovery remain authoritative.
  Simulation uses clock and a compact indexed body list, not full fluid
  dynamics or destruction of every terrain voxel. Ground effects do not target
  residents. Player traction, but not friendly-fire damage, is simulated there.

## Research and implementation principles

- Nintendo's GDC session, [Change and Constant: Breaking Conventions with
  The Legend of Zelda: Breath of the Wild](https://www.gdcvault.com/play/1024562):
  multiplicative game mechanics inspired a common contact and state model.
- Nolla Games' Petri Purho, [Exploring the Tech and Design of Noita](https://gdcvault.com/play/1025695/Exploring-the-Tech-of-Noita):
  material simulation and interactions with rigid bodies inspired finite
  transported doses, rather than bespoke spell pairs.
- [Magicka's published manual](https://cdn.akamai.steamstatic.com/steam/apps/42910/manuals/Magicka%20manual%20body%20--%20English.pdf):
  a compact vocabulary of mixable elements inspired short words and distinct
  delivery forms. We retain explicit rank, ink and recovery for the demo.

These are game-design adaptations, not claims that real fluids, electricity,
or thermodynamics behave exactly like the reduced game solver.

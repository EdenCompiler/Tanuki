# Kinetic Codex / Borrowed Storms

The Scribe wrote the valley's laws before writing the creatures. A gifted
scribe does not need to create every effect from nothing: the valley already
contains mass, gravity, moving air and stored energy.

## Bounded physical clauses

All fields are typed World Script capabilities. READ returns a value; DRAFT is
inert; COMMIT checks the captured old value; REWRITE is the short form. A
successful changed clause costs ink and consumes one paid operation. Rewriting
the same value is free and cannot refresh a timer.

| Field | Subject | Rank | Valid value | Cost | Effect |
|---|---|---:|---|---:|---|
| GRAVITY | SELF or loose body | 2 | 65–140% | 2 | 8 s: changes measured vertical acceleration, jump height and falling |
| MASS | SELF, loose body or unanchored ordinary foe | 3 | 60–160% | 3 | 6 s: changes inertia, acceleration and knockback resistance |
| FRICTION | SELF, loose body or unanchored ordinary foe | 3 | 30–160% | 2 | 6 s: changes traction, braking and momentum decay |
| MOMENTUM | SELF, loose body or unanchored ordinary foe | 4 | -8..8 | 3 | signed excess momentum, along the brush's aim or away from it for foes; negative pulls, zero stops |

Examples:

```lisp
(rewrite self gravity 65)
(rewrite self mass 160)
(rewrite self friction 30)
(rewrite nearest-foe momentum -8)
(let x nearest-foe (when (editable? x mass) (rewrite x mass 60)))
```

The engine integrates horizontal momentum using exact exponential drag:
`p(t + dt) = p(t) exp(-3.8 friction / mass * dt)`, with velocity equal to
momentum divided by mass. The average velocity over the tick is calculated
analytically so the effect is consistent at different step rates. GRAVITY
changes the existing vertical integration; Windstep cannot stack lower
gravity for unintended traversal bypasses. Movement/impulses sweep circle
colliders in small segments, preserving water limits, terrain, arena
boundaries and authored crags. Ground, animation and physical contact are
still linked. The Redactor, gaping heads and other anchored or poise-protected
creatures cannot be displaced with rewritten laws. No laws modify creature
health caps or grant ink.

Natural loose bodies cost one less ink per edit (minimum one) and have separate lift and contact physics; see [Matterweaving](MATTERWEAVING.md). The Grimoire includes Featherfall, Stone Stance, Ice Skates, Kinetic Step,
Pushback and Draw Near. They become usable as rank is earned in the demo and
can be edited and copied as ordinary spell postcards. The HUD shows active
laws and actual seconds remaining; visible rings reflect altered properties.

## Atmospheric cells

Rank 4 unlocks the AIR reference, the current 24-by-24-pace cell around the
brush. Its baseline derives from biome, time and the existing deterministic
weather/climate code, regardless of whether visual weather is disabled.
Only edited cells are stored (maximum 12), and offsets relax exponentially
toward the surrounding climate and expire after 30 seconds. This is a
reduced-order game simulation, not full computational fluid dynamics.

| Field | Local editing bounds | Ink |
|---|---|---:|
| PRESSURE | 980–1035 hPa, at most 24 below / 16 above ambient | 1 |
| HUMIDITY | 10–95%, within 25 below / 20 above ambient | 1 |
| TEMPERATURE | Within six Celsius degrees of ambient | 1 |
| WIND-SHEAR | 0–20, at most 8 above ambient | 1 |
| VORTICITY | Read-only, instability score 0–100 | 0 |
| AMBIENT-PRESSURE/HUMIDITY/TEMPERATURE, AMBIENT-SHEAR | Read-only climate values | 0 |
| VORTEX-ACTIVE | Read-only 1 while a storm is active | 0 |

The natural vortex is not a spell verb. It forms only when the rewritten cell
has a pressure deficit of at least 12, humidity at least 55%, shear at least
12, and combined instability at least 40%. Instability combines the pressure
gradient, moisture, thermal excess and shear. The vortex consumes the edited
cell's stored instability. Very dry air may not offer enough moisture:
either find wetter air or use the spell that creates an arcane vortex.

### Borrow the valley's energy

In sufficiently moist air, this normally takes two ink instead of six:

```lisp
(seq
  (rewrite air pressure (- (read air ambient-pressure) 20))
  (when (= (read air vortex-active) 0)
    (rewrite air wind-shear (min 20 (+ (read air ambient-shear) 8)))))
```

The Borrowed Storm pattern also checks moisture and borrows local humidity
if needed, costing a third ink. It avoids trying to create a natural vortex
in air too dry to sustain one. Read the Sky provides current conditions.
An arcane creation starts regardless of environmental feedstock, but is more
expensive and unlocked a rank later:

```lisp
(conjure-vortex air)
```

At rank 5 the direct vortex costs six ink, lasts 5.5 seconds, and has a larger
radius compared with a natural vortex's 4.5 seconds. Natural power is capped at 65% and one contact damage; arcane creation has full force and two contact damage. Both use the same 12-second
storm recovery; only one vortex may be active. Natural and arcane vortices
drift slowly, use radial inflow and tangential acceleration, and put actual
momentum into both Poko and nearby ordinary foes. That momentum is integrated
by the same mass, friction, terrain and collision laws as other movement.
They apply shield-respecting contact damage on nearby ordinary foes, with 1.5-second contact spacing; no forced boss displacement,
villager injury, automatic sure-hits or extra loot. Atmospheric mist, dust or
rain can appear as the local conditions change. A continuous 3D cloud funnel, animated with the new alpha-over wind shader, circling debris and mist follows the real vortex's center.

The cost difference is intentional: programming the environment is cheaper
when it already contains the energy to accomplish the goal.

## Implementation

- `tanuki/physics-laws.lisp`: typed law constraints, time-based state, momentum,
  swept motion and active visual cues.
- `tanuki/air-laws.lisp`: sparse local air model, computed instability,
  natural/arcane vortices, wind forces and rendered funnel.
- `tanuki/world-script.lisp`: field schema, legal DRAFT/COMMIT, patterns and
  compiler diagnostics. Effects use the existing ink/rank/cost system.
- `tanuki/player.lisp`, `tanuki/combat.lisp`, `tanuki/game.lisp` and
  `tanuki/step.lisp`: actual physics integration on live simulation ticks.
- `tanuki/weather.lisp`, `tanuki/vfx.lisp` and `tanuki/ui.lisp`: weather,
  geometry and contextual status, including the Low-end graphics preset.

Both the public demo menu and spell-sharing codec are preserved. Old world
states with no kinetic or atmospheric fields have ordinary baseline physics.

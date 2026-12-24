# 0.147 — precise R39 physical simulation

The reference adventure now uses the original numerical source kernels for
continuous circle sweep/tangent sliding, external momentum and motion, loose
body gravity/friction/bounce/slope/sleep, inverse-mass contacts and enemy
motor/impulse separation. Older non-reference modes retain their existing
native solver and additional buoyancy/fracture mechanics.

- Circle sweeps resolve existing overlaps in source order; find earliest
  continuous impact, retreat 1 mm and slide up to three passes. The loaded
  scenery spatial grid supplies candidates rather than scanning the world.
- Loose matter uses ground-relative elevations (native absolute Y on the
  renderer), 0.25-pace substeps, source drag independent of mass, slope
  force, sleep thresholds, material bounce and the source 10/22 momentum caps.
  Impacts, collisions, arcane launch and player contact use source units.
- Player control uses the source exponential motor and separate external
  momentum. Grounded friction, mass scales, windstep gravity and gliding
  use the original law values; realized displacement determines velocity.
- Ordinary foes use source drive damping and exact averaged momentum,
  terrain limits, circle contacts and ring bounds, rather than mixing magic
  impulses into motor velocity. The source field force phase runs before movement.
- Strict percent laws now write the underlying source momentum rather than
  immediately replacing the player's running velocity. Temporary mass changes
  preserve horizontal prop momentum and the source vertical velocity rules.
- Save v56 appends source momentum, drive and pending arcane-launch state.
  Previous save versions, including v55, retain the prefix and migrate
  with empty source motion state. Explicit fast travel and defeat clear laws.

The fixture loads the original R39 Lisp library and calls its actual
sweep-disc-slide, physics-momentum-step, body-integrate, body-collision,
player step and physics-foe-effects functions against controlled numerical
inputs. Native tests compare 672 cases across all six kernels, including
slopes, cliffs, water edges, stopped/overlapping bodies, mass/friction/gravity
alterations, incoming drift, walking/running/airborne motion and foe drive.
Maximum component error in these controlled comparisons is approximately
0.000003 units. Strict law and save compatibility tests are separate.

This is exact controlled-kernel parity, not proof of whole-world equivalence:
dynamic city/room collider geometry, some source element/field/projectile
interaction orderings, all transport and boss trajectories still require
integrated replay against the original. Physical device performance remains
unmeasured.

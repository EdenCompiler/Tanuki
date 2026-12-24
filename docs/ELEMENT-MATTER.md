# Element weaving (0.43)
The original Lisp element-physics and world-physics modules are the model
for finite transported elemental states. There is no special fire-tornado
attack: a paid dose on a moving carrier can enter a live field, combine and
expire independently of the force.

| Material | Inspection code | Visible geometry |
| --- | --- | --- |
| Dry | 0 | base mesh |
| Fire | 1 | twin flame meshes |
| Water | 2 | falling droplets |
| Cold | 3 | frost crystals |
| Charge | 4 | branching arcs |
| Steam | 5 | rising vapor |
| Ice | 6 | faceted crystals |
| Conductive | 7 | branching arcs on wet matter |

Fire + water/cold/ice becomes short-lived steam, water + cold becomes ice,
water + charge becomes conductive. Moving solids transfer their finite dose
on impact. Air absorbs ground and solid matter without refreshing its lifetime,
and an empty solid can pick up an existing ground deposit. Wet and icy
material lower traction; ground damage ticks are limited to 1.25 seconds.
Object effects follow the live rigid body's position with a shared distance
and quality budget. The original legal rank, ink, and source-cost budgets
continue to apply. No fluid solver or unlimited material creation is implied.

Examples (Mandala):
```
seal Wet { emit water 1 8; }
seal Freeze { emit cold 1 8; }
seal Inspect { report read nearest-object.material-state; }
seal Wind { report read air.wind-material; }
```

Save v10 includes finite field and ground time. Previous v9 and older supported
versions remain readable. Run `make test` and
`./build/tanuki --hidden --playtest --scenario element-matter --frames 300`.
The native playtest casts six aimed spells against the same actual crate.

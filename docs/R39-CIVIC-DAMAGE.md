# Civic damage and defenders — 0.149

The original R39 civic-damage, military-damage, civic-projectile-target,
civic-area-damage and civic-field-damage rules are now shared by the native
projectile, moving/stationary weave, claw and drum gameplay paths.

- Houses, shops/workshops/storehouses, farms, halls, stalls, gardens, gates,
  lanterns, artifact benches, wells, monuments and inventions are independent
  targets. Source health is integer hearts; existing native building health
  fields are scaled to avoid breaking old saves.
- Every positive hit sets the 50-second military alarm. A destruction logs one
  structured archive entry, with permanent hall/monument/invention entries,
  clamps reputation loss to -100, and does not penalize creative-mode trust.
- The founding hall's destruction closes the settlement immediately, burns food
  and tools, and leaves the population to evacuate at the original economy
  rate. A later district hall does not close the town. Surviving farm capacity,
  trade routes, workbench availability and prototype technology benefits are
  calculated from intact structures. Already dispatched supplies retain the
  existing source cargo rules.
- Ruin meshes and live collision checks follow persistent destruction. A
  destroyed plot is still built for construction bookkeeping (not an unbuilt
  blueprint); the well and gate stop blocking movement/projectiles. Destroyed
  inventions remain as records and wreckage. The civic render cache invalidates.
- Defenders can be struck before they become hostile. Only live soldiers whose
  source roster index is below min(10, troops), in open villages, are valid.
  Their 8-heart health persists by roster index. Armor subtracts one point
  with minimum one; death decrements troops and weapons, increments casualties,
  incurs a single -12 reputation change outside creative, and cannot duplicate
  generic foe loot or civilian-population loss. Recruitment revives one dead
  roster member. The target radius is .5 + .15 (matching Lisp); source
  nearest intersection and source static identity tie ordering are used.
- Save v58 appends plot, well and soldier damage arrays; v57 and earlier are
  migrated. Native spell language syntax is unchanged.

Actual Lisp fixture export: 280 civic and military damage cases, 160 military
and civic projectile-target cases, including fractional damage, armor, inactive,
planned and dead targets. Native integration checks add neutral defender hits,
hall closure and evacuation, and destroyed gate collision and save persistence.
The remaining full-game parity work includes exact complete boss encounter
replays, distant settlement/battle simulation details, and end-to-end visuals.

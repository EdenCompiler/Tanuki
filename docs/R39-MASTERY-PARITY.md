# R39 Glyphcraft mastery

Source: original R39 skill-tree.lisp, mastery.lisp, magic-progression.lisp,
world-script.lisp and combat.lisp. Source fixture executes the original
skill-node-state, skill-unlock, magic-promote and the actual glyph VM.

- 1800 skill purchase cases across both school trees, five ranks, practice
  thresholds and prerequisite investments. No double purchase or shared points.
- 32 source promotions: original brush capacity, rank-based healing, elemental
  reserve and rank-five inkwell capacity.
- 220 original canonical rewrite VM cases: impulse, mending, protection,
  reflection and self vigor, with active branches, rank and paid costs.
  Mending uses hearts rather than normalized percent; event value is 1.
  Impulse now emits a moonbolt for one ink at the native source speed.
  Pulse's radius, cost and rank cap follow its source.
- School-specific windup follows the school being cast, not the last selected
  menu. Exact Kinetic Weaver bonuses, sealed-ring practice and field edits
  qualify for practice; skill purchases and earned practice are saved.
- The Glyphcraft journal includes rank lessons. Source stock heal page upgrades
  on load without changing the save layout. Non-source compatibility modes
  retain their earlier numerical conventions.

This is scoped to the source adventure mode; complete combat damage scaling,
all glyphs, physical effects and end-to-end campaign traces remain separate work.

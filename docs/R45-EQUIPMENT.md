# Equipment and crafting progression

Open the Satchel to inspect supplies, choose a loadout, craft, or see gathered
materials. Recipes display their monetary cost, crafting rank, required
materials and prerequisite equipment. Crafting an upgrade never destroys the
old gear; both remain in Loadout.

The three functional slots are brush, charm, and robe/wrap. Ten new equipment
items extend the original roster. Four new components (Scribe cord, Polished
moon lens, Ward clasp, Ink concentrate) are crafted with raw ingredients and
consumed in equipment recipes. The ordinary recipes and legacy saves retain
their IDs. Equipment recipes cannot be bought twice; depleted currency, missing
material, unavailable rank or a full component stack leave the world unchanged.

Two or more equipped items of the same tradition give a visible build bonus:

* Field Scribe adds one pace of reach and extra ink regeneration. Fieldwright
  and Lunar compass brushes, Moonstone pendant, and Archivist robe favor range
  and spellcraft.
* Road Duelist adds one claw damage and faster spell recovery. Ash-script brush,
  Ember braid, and Road duelist robe combine direct combat and brief spells.
* Wardkeeper adds one guard. Ward-scribe brush, Wardkeeper seal, and Wardkeeper
  robe trade reach and refresh speed for reduced incoming damage. Every hit
  still deals at least one heart.

Rank and combat balance retain bounded casting caps. Reach and casting time
are derived from the currently equipped items, so changing builds does not
stack bonuses permanently. Upgraded items appear on both playable body models.

Every authored regional district has three local resource deposits, with
independent saved regrowth timers. Materials are earned through normal
combat drops, gathering, exploration, and the merchant economy. Equipment is
not silently awarded on entry, and side-trip challenge sessions remain isolated.

Regression: `sbcl --script tests/r45-equipment-tests.lisp`.

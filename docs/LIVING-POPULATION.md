# Living population

The regular sandbox adventure and Creative sandbox start with the same living,
founding-world simulation. Legacy isolated modes retain their old systems.

## People, households and time

* Each counted inhabitant has a persistent entity ID and a unique resident ID.
  The civil ledger and the entity census reconcile every 20 live seconds;
  reserved NPC templates remain inactive until used by legacy modes. New births
  create new individuals, not revived templates. Growth also attracts adult settlers from the surrounding frontier when food and shelter are available. Parents are persistent links.
* Children mature after six 120-second game days; elders use the late-life
  stage. A child inherits an available household from a parent when possible.
  Four people can share a completed home; rebuilding or destruction triggers
  reassignment. Displaced residents retain their identity when the civic refugee
  ledger resettles them. War and famine deaths are permanent.
* Hunger, fatigue and savings are persistent per-person values. Shortages increase
  hunger and impair workforce productivity; healthy working adults earn savings.
  Children spend more time socializing, and residents seek meals or shelter when
  needs dominate their schedule. These are abstract needs, not a separate item
  inventory for every inhabitant.
* Workplaces come from finished farms, shops, workshops and halls. Street routing
  leads to actual doors; NPCs request the same open/closed door state as the
  player, enter the room, and stand on its raised floor. Doors close automatically
  when no nearby actor needs them. Distant residents use coarse updates.
* A day/night cycle changes the light, sky, stars and night-time street lights.
  Occupied buildings light their windows after dark; empty houses remain dark. The clock is shown on the exploration HUD. Pause menus still pause the world.
* Wildlife rests or forages in its home range, flees the nearby player and is
  simulated off camera at a coarse interval. Spring/summer reproduction is capped
  by habitat. Farms visually regrow between harvest turns; winter growth is lower.

## What to do in the game

Open **Civilizations** (F8), select a settlement, then **Resident census**.
The ledger shows the true residents, ages, occupations, needs, savings, housing
and current activities. In Creative, use **F7 > Atmosphere > Advance economy one
turn** to inspect how settlements develop. The regular sandbox needs no debug
commands: simply play and time advances.

## Boundaries

The economy continues to use conservative aggregate resource transfers rather
than a separate item economy for each person. Migration resettlement happens on
the economy tick at the destination gate; there is not yet full intercontinental
route planning for every displaced character. Children and elders use the same
procedural rig family at different scales/stages, not unique age-specific meshes.
House interiors are navigated at their ground floor; NPCs do not yet climb real
staircase collision volumes. No off-line progression while the game is closed.

Implementation: tanuki/life-simulation.lisp, civilization.lisp, population.lisp,
frontier.lisp, view.lisp, menu.lisp. Save snapshots already serialize the immutable
world entities and flags, including family, identity and needs.

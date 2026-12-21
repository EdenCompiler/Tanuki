# Creature intelligence

The simulation uses bounded, deterministic memories, not a neural-network service.
Each animal retains up to six recent places (food, water, threats, alarms,
successful or failed hunts). A real injury increases caution; fear and spatial
memories decay. Hungry predators compare local visible prey by distance, injury,
nearby defensive guards and recent failed hunting locations. Wolves coordinate
with a nearby pack mate instead of everyone chasing the same point: a follower
moves to a flank before closing for a physical bite. Sapient animals and humans
are still potential prey if a wolf is desperate; they are never part of the
wildlife breeding roster. Alarm calls reach nearby same-species animals only,
and a copied alarm is not broadcast again. Young follow their own parent;
herding/flocking species regroup while normally fed and hydrated.

Residents gain familiarity through actual close social encounters or shared
households. They remember up to five other citizens, visit friends on social
shifts, and warn nearby neighbors when attacked by wildlife. No resources are
created by a social encounter.

Foes record visible player actions at most once every 0.75 seconds and only
within a clear line of sight. Combat events now carry optional actor and attack
IDs. A hit is credited only after the player's actual damage/ward/dodge logic
resolves; a complete miss or a projectile lost on terrain is a negative
experience. A bounded, recency-weighted memory per attack modifies attack
utility, while visible action history informs suitable attacks. Ordinary enemies
that miss repeatedly or observe repetitive attacks can briefly flank before
committing. Bosses choose from legal stage-specific attacks only. Telegraphed
attacks, hitboxes, damage, Ink costs, enemy attack budgets and arena constraints
are unchanged. Invulnerable sandbox contacts are ignored, not recorded as misses.

Sources: `tanuki/creature-intelligence.lisp` (memory and behavior), existing
`ecosystem.lisp`, `life-simulation.lisp`, `combat.lisp`, and `tactics.lisp`.
F3 in Creative mode displays the closest creature's current behavior, memory,
and observed combat experience. F8 habitat and resident ledgers report learned
memories, social groups and friends. Saved entities store the actual memory
records; there is no one shared AI or privileged access to future input.

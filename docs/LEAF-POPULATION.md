# Leaf Population — generating individual residents

Tanuki now has 96 named residents, 24 in each of four cultures, with
one assigned house lot per resident. Previous keeper, courier, forager and
other resident IDs remain stable. New occupations include herbalist, cook,
mason, potter, tailor, scribe, woodcutter, porter, teacher, merchant,
apprentice and caretaker.

## Reusable pure engine API

The renderer-independent Leaf core adds `leaf/population.lisp`:

```lisp
(seeded-choice 42 7 '(:reserved :warm :bold))
(seeded-range 42 8 0.8 1.2)
(seeded-traits 42 '((:courage 1 .2 .9) (:patience 2 .1 .95)))
(schedule-phase '((0.0 :home) (.2 :work) (.5 :meal) (.7 :work) (.9 :home))
                58.0 100.0)
(orthogonal-route '(-16.2 -12.0) '(17.1 15.0)
                  '(-18.5 0.0 18.5) '(-22.0 0.0 22.0))
```

Seed and salt are independent inputs. Appending a new trait does not
reroll previous appearance or personality attributes. Schedules derive
from a clock, cycle duration and an optional resident-specific offset.
Street routes join known orthogonal lanes and intersections, with small
off-lane approaches to destinations. They are not a general navigation
mesh: the game supplies an unobstructed street network and local
collision/steering.

## Persistent identity

`tanuki/population.lisp` defines culture-specific name pools, occupation
sets, palettes, temperament archetypes and independent seeded traits.
Each profile is a serializable plist generated from its stable village and
role ID. Deterministic assignment gives unique names, homes and seeds
and ensures variation within each village instead of rerolling on each
visit. The generated role is stable, not assigned randomly every day.

A resident has age band, presentation, species, stature, build, skin or fur,
eye and hair colors, five hairstyles, four clothing silhouettes, hats,
glasses, beards, an accent color and job-specific accessory. Humans and
animal species have different heads, facial structure and ears, and clothing
from their culture's palette. New shared head meshes and props are in
`tanuki/resident-avatar.lisp`. Distance-based variants cut the head
geometry cost for animals farther from the player.

## Personality in simulation

Eight temperament archetypes (warm, curious, reserved, dutiful, bold, wary,
cheerful, patient) combine with numeric sociability, diligence, courage,
curiosity and patience. Sociability changes leisure duration and whether
friendly residents pause to welcome Poko. Diligence changes work/meal
timing; courage controls fleeing or standing guard during village alarms.
Age, occupation and an independent walking-speed field vary movement.
Curiosity/temperament influence social destination; patience is available
as a profile trait for future mechanics. Personal voice lines and mood
reflect the resident's disposition, current activity and village trust.

Jobs have work destinations, such as the market, gate, workshop, garden
or hall. Each resident has a unique door approach, a repeating home/work/
meal/work/social/home routine, personalized cycle time and offset. Walking
uses actual street intersections, terrain and static colliders; residents
near the player also steer apart. Nearby residents update at the normal
fixed timestep while offscreen residents advance at staggered coarse
intervals, so all four villages continue to change during live play.
The clock pauses in existing pause/dialogue menus.

## Player-facing features

Talk to a resident to see their real name, role, personality and activity.
First encounters grant personal familiarity via a world flag independently
of the existing reputation system. Original shops, quests, local favors
and village-wide distrust rules are preserved. The **Residents** tab in the
field journal lists the full population, with selected resident's culture,
species, temperament, workplace, current task and familiarity. Follow the
streets to encounter someone at home, on the way to work or socializing.

Profiles regenerate identically from stable NPC IDs and therefore do not
require serializing mesh or behavior objects. Route, activity, mood and
last-update fields are ordinary save-compatible data. Begin a new game for
the additional 48 residents and new house assignments; no old-save
migration is attempted.

## Validation

The engine tests seeded field stability, schedule wrapping and orthogonal
routes. The game tests resident uniqueness, role and appearance variety,
valid generated mesh keys, personality and familiarity dialogue, continuing
offscreen travel without teleportation, and journal rendering.
`bin/population-capture.lisp` records native galleries and actual gameplay,
including interaction and the Residents journal, through the game renderer.

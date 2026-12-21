# Matterweaving — physical world and source-dependent magic

The magic system follows a general design rule: **borrowing existing matter or
energy is cheaper but weaker and situational; arcane creation is expensive,
stronger, and independent of a convenient natural source.**

## Actual world objects and physics

The demo plants up to 18 loose stones, crates, barrels and pots around nine
real districts: the Hollow, west crossing, orchard, four villages, ridge and
reed crossing. Placement checks the actual terrain, static collision circles,
authored trail, crags, existing residents and quest objects. Replays generate
the same props, without placing obstacles across the main trail. These are
3D code-generated models, not VFX-only placeholder objects.

Each body has its own mass, radius, height, friction, restitution, horizontal
momentum, vertical velocity, angular animation and optional lifespan. The
engine indexes active objects to avoid scanning all NPCs and scenery for
physics. Resting objects sleep; nearby and moving objects are integrated.
Terrain slope produces downhill acceleration; gravity integrates the absolute
height and terrain contacts produce damped bounces. Swept disc contacts respect
static walls, crags, water and the world boundary. Bodies exchange impulses
with different inverse masses, players push and bump into props, and actual
claw/drum contacts move them. A vortex's wind applies physical impulses to the
same bodies rather than merely drawing fake flying objects.

This is the game's lightweight heightfield/disc rigid-body solver, with
vertical position and rolling, not a full six-degree mesh collision engine.
Permanent architecture stays immovable; ordinary movable bodies are
represented by their own colliders rather than by static terrain decorations.

## Source-dependent spells

Use NEAREST-OBJECT or ALL-OBJECTS in World Script. READ exposes MASS, GRAVITY,
FRICTION, MOMENTUM, LIFT, INERTIAL-MASS and HEIGHT-ABOVE-GROUND. The regular rank,
ink, draft/commit, share-code and diagnostic rules still apply.

```lisp
(rewrite nearest-object gravity 65)
(rewrite nearest-object mass 60)
(rewrite nearest-object friction 30)
(rewrite nearest-object lift 6)
(rewrite nearest-object momentum 8)
```

GRAVITY (rank 2) changes both Poko's and a loose object's acceleration.
LIFT (rank 3) applies bounded upward momentum to a movable prop. MASS and
FRICTION change inertia and braking. MOMENTUM (rank 4) can roll or pull an
existing object. Natural bodies cost one less ink per physical rewrite
(minimum one); they can deliver at most one heart of contact damage per
physical impact. This doesn't bypass shields or boss phase rules.
Impact cooldowns, normal terrain constraints and available local matter
bound their effectiveness.

```lisp
(conjure-boulder self)
```

Rank 5, six ink. Supplies a new arcane boulder and a larger launch impulse
without requiring a nearby stone. It can deal up to three hearts on a
real impact, expires after eight live seconds, and only one conjured body can
exist at once. A paid conjuration into a wall or deep water fails rather
than tunneling through geometry. Its motion remains collision-driven.

| Effect | Natural / environmental | Arcane creation |
|---|---|---|
| Vortex | 2–3 edits in suitable air; strength capped at 65%, radius 4.7, 4.5 s, 1 damage per contact | 6 ink, full force, radius 5.7, 5.5 s, 2 damage per contact |
| Moving matter | 2 ink to rewrite momentum of an existing object at rank 4; cap 1 contact damage | 6 ink rank 5 to create and launch boulder; cap 3 contact damage |

## Wind shader overhaul

The natural and arcane vortices use a **continuous procedural 3D funnel**
(48 segments, 22 height rings) rather than stacked glowing rings. Leaf's
new alpha-over :vortex material uses continuous angular UVs, upward-advecting
noise, spiral wind streaks, cloud billows and derivative-free bounded shading.
Two tapered shells use different swirl phases. Rotating debris and ankle-
level dust give the air a visible mass; the natural cloud is grey/earthy,
while the stronger arcane storm has violet filaments. The material is depth
tested against actual terrain and characters, with no additional render target.
The existing low-end profile limits other particle counts as before.

Code is in `tanuki/world-physics.lisp`, `tanuki/physics-laws.lisp`,
`tanuki/air-laws.lisp` and the Leaf renderer's `ink-shaders.lisp`,
`shaders.lisp`, and `renderer.lisp`. Generic mod-defined :world-body
entities accept :body-shape and :body-origin properties. Built-in
shape properties and the solver are deliberately readable and compact.

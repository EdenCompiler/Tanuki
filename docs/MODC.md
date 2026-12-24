# ModC — native content SDK

ModC is a small C-like declarative language for portable content. It is parsed
and validated by native C. No host eval, file handles, foreign functions or
unrestricted C execution are exposed to an installable mod.

Create a file, for example `my-mod.mc`:

```c
mod moon-garden {
    author = "Your name";
    version = "1.0";
    license = "Your chosen license";
    description = "A garden visitor and a spell.";
    requires = "core";

    spell breeze {
        school = loom;
        source = "warp 2 2 2 thread wind flow orbit 1 hold 1 bind";
    }

    creature courier {
        species = fox;
        name = "Mika";
        at = (8, 0, 12);
        hostile = false;
    }

    model lantern {
        tube (10, 0, 4) (0.1, 1.5, 0.1) (0.3, 0.2, 0.1);
        ellipsoid (10, 1.5, 4) (0.2, 0.3, 0.2) (1, 0.7, 0.2);
    }
}
```

Run the desktop executable with `--mod path/to/my-mod.mc`. The bundled four
mods are loaded from `mods/<id>/mod.mc`. Mod metadata appears under Mods.
Ordinary engine and game modules never register as mods.

A model part uses `box (position) (half extents) (rgb);`,
`ellipsoid (position) (radii) (rgb);` or
`tube (position) (bottom radius, length, top radius) (rgb);`.
Coordinates are world-space for this migration build.

Mods can register typed spells, creature placements, generated model parts and
visit/defeat/gather quests with persistent one-time rewards. Directories under
mods/ containing mod.mc are discovered automatically. Metadata includes API
version, dependencies, contributors and URL. See the bundled tea-house quest.
Only installed prerequisites can be named. Parsing is all-or-nothing. Bounds:
32 mods, 64 entries per content category, 24 model parts, 64 KiB source,
2 KiB spell source, 64 spell instructions. This native SDK is designed to grow
into the previous full subsystem APIs, not to expose arbitrary game memory.

The original four bundled mods retain Dev as author and MIT as license. They
are C-like reinterpretations of the R9 examples, not exact ports of every
original callback. Mods need their own license and author; neither is assumed
for third-party mods.

## API 4 modules and content

Set `api = 4;` in the root mod declaration. Inside the root declaration,
write `include "models.mc";` on its own line to insert a local compilation
unit containing ordinary ModC declarations. Only a same-directory .mc
basename is accepted; includes are not arbitrary host-language execution.
The entire expanded source is validated before registration.

```c
object garden-lantern {
  kind = lantern;
  at = (8,0,8);
  movable = false;
  mass = 5;
  radiance = 0;
}
lore note {
  name = "A gardener's letter";
  text = "Leave the world brighter.";
  at = (8,0,8);
}
event visit-garden {
  name = "Visit Moon Garden";
  description = "Discover the gardener's beacon.";
  goal = visit(8,0,8);
  coins = 3; xp = 2;
  trust = 0,1;
  notice = "The gardener thanks you.";
}
```

The event is a persistent one-time quest trigger, not unrestricted script
execution. A placed object is integrated into physics and spell targeting.
All original bundled mods keep Dev/MIT credits. The optional Moon Garden
example in examples/mods/ is not auto-installed.

Validate without graphics: `./build/tanuki --check-mod examples/mods/moon-garden/mod.mc`.
Print declarations: `./build/tanuki --list-api`.

## API 5: world and story subsystems

Use `subsystem world { ... }`, `subsystem stories { ... }`,
`subsystem assets { ... }`, and `subsystem spells { ... }` to keep
registrations organized. Each accepts only that subsystem's declarations;
flat declarations from previous API versions are also accepted.

| Subsystem | Declarations |
| --- | --- |
| `world` | `creature`, `object`, `region` |
| `stories` | `quest`, `event`, `lore`, `dialogue`, `encounter` |
| `assets` | `model` |
| `spells` | `spell` |

The complete [Reed Watch example](../examples/mods/reed-watch/mod.mc) shows
how to split the manifest:

- A **dialogue** binds to a nonhostile creature in the same mod. References
  are resolved after all files load, so declaration order is not important.
  Talk to the live creature in the world, even if it moved from its spawn.
- A **region** names a circular area and announces the first discovery. Its
  description is metadata; naming a region does not reshape the terrain.
- An **encounter** spawns up to eight sequential waves of at most eight
  enemies. It waits for the living wave to be defeated, then for the player
  to be in range. Optional `coins` and `xp` are awarded once. Wave progress
  persists in a world save.

An include must be on its own line, may have a `//` trailing comment, and
can reference only a same-directory `.mc` basename. Nested includes have
a depth limit of eight; repeated and cyclic includes are rejected. A
missing file or an invalid declaration rejects the entire mod. Installing
a mod whose prerequisites are absent does not partially register it;
disabling a prerequisite disables dependent content for subsequent use.
Dependencies are mod IDs, not version ranges.

```sh
./build/tanuki --list-api
./build/tanuki --check-mod examples/mods/reed-watch/mod.mc
./build/tanuki --mod examples/mods/reed-watch/mod.mc
```

`--check-mod` can take multiple entry files (including dependencies) in any
order. It prints the registry only if the whole set validates. The bundled
Paper Crane and Lantern Moth demonstrate authored NPC dialogue and still
credit Dev under MIT. This is a declarative SDK: it does not install
native callbacks or add unrestricted spell bytecode.

## API 6: merchants, quest references and mixed waves

An `offer` belongs to `subsystem world`. Bind it to a live, friendly
creature in the same mod. Coins are charged only if the effect applies.
Purchases are limited per world and saved. Effects are `ink N` (refill up
to maximum), `heal N` (restore up to 100 HP), and `max-ink N` (raise
capacity and refill it).

```c
offer lantern-oil {
    actor = wick;
    label = "Lantern Oil";
    description = "Refills your ink and adds one point to maximum ink.";
    price = 12;
    limit = 5;
    effect = max-ink 1;
}
```

A quest can now use `goal = region local-id;` or
`goal = encounter local-id;`. Rewards still run once. These names resolve
within the same mod at compile time. An encounter can require a previously
discovered region with `requires-region = local-id;`, placed immediately
after its radius. A wave may mix up to four groups (eight enemies total):

```c
requires-region = moth-meadow;
wave = wisp, 3;
wave = wisp, 4 + imp, 1;
```

The shipped Lantern Moth package uses all three features to restore Wick's
finite stock and the mixed Wisp Ring waves; Salt Flats now completes
*Walk the Salt Flats* on discovery. The region gate is a native adaptation
of the reference shrine gate. Arbitrary offer callbacks, custom ritual
operators, per-NPC movement and materials still require native engine work.

## API 7: programmable hooks, native libraries and world operations

Version 7 preserves previous declarations, including the old one-time
`event` quest alias, and adds bounded programmable `hook` rules in
`subsystem events`. A rule may observe an event, filter its stable ID, check
numeric conditions, run ordered actions, emit a namespaced event and remember
its own private state. Game save format 68 persists these values, world flags,
entity aliases and the story journal; formats 67 and earlier remain readable.

```c
hook drum-lamp {
    on = drum;
    cooldown = 2;
    when flag.awakened == 1;
    do set("living-garden.lantern", "radiance", 1);
    do gain("mon", "", 3);
    do story("garden-song");
}
```

Supported engine events: `world-start`, `drum`, `shrine-solved`, `cast`,
`defeat`, `region-enter`, `region-leave`, `quest-complete` and `tick`.
The source shrine hook also fires for completed custom sanctuary quests with
their namespaced region ID. `once = true;` is persistent; `cooldown = N;`
uses game time. Actions use `do action("target", "argument", number[, (x,y,z)]);`
or the short `note("message")`, `story("id")`, `emit("name")` forms.

Queries include `hero.hp`, `hero.ink`, `world.clock`, `world.weather`,
`town:0.food`, `flag.awakened`, `state.visited`, `weave:0.active`,
`owner.actor.hp` and stable numeric entity IDs. Numeric comparisons are
`== != < <= > >=`. World operations: set properties, move, spawn, remove,
gain/spend resources, ward, damage, town-add, note, flag, story and flourish.
Read-only entity/point/weave query functions are exposed to native code in
`mod_world.h`. Custom numeric entity properties and flags are namespaced.
All-world hook batches validate transactionally; mixed internal-state/signal
rules run ordered actions and stop on the first failed action. Protected civic
entities have mutation guards. No raw pointers, host eval or arbitrary native
code are provided. Limits: 64 rules, 8 conditions, 12 actions, 128 event state
entries, 32 events per dispatch and 256 effects; namespaced flags are bounded.

### Native spell libraries

```c
subsystem spells {
    library illumination {
        school = mandala;
        source = "inscribe Illumination\nword spark(a,b)\n send ink with a across b\nend";
    }
}
```

Player Mandala pages import `mod-id.illumination` through the normal editor:
```
inscribe A spell
import mod-id.illumination
invoke spark(1,16)
```
Loom supports library-defined numeric functions in the same format with
`school = loom` and a native `weave` header. Library declarations cannot
execute top-level effects; importing a word uses the regular VM, progression
and ink costs. A mod may import its own or declared prerequisite libraries.
Players can import any enabled library. Disabling a prerequisite blocks
dependent content and affected library imports.

### Content and portable packages

`rig`, `mesh`, and `placement` in `subsystem assets` define hierarchical
animated models, lathe profiles, surface choices, terrain placement and
creature model overrides. `translation` and `data` in `subsystem content`
define localization and immutable typed data. See
[Moon Garden](../examples/mods/moon-garden/mod.mc) and
[Living Garden](../examples/mods/living-garden/mod.mc).

```sh
./build/tanuki --check-mod examples/mods/living-garden/mod.mc
./build/tanuki --pack-mod examples/mods/living-garden/mod.mc garden.tanukimod
./build/tanuki --check-mod garden.tanukimod
./build/tanuki --import-mod garden.tanukimod mods
```

The native versioned archive `TANUKIMC` carries up to 33 original ModC source
files, including nested includes, within 4 MiB (64 KiB expanded source).
Archive entries have safe ModC-relative paths and per-file integrity checks.
Imports validate the complete registry before installing an isolated private
folder, retain the source archive and do not overwrite an existing mod.
Android accepts shared content URIs and requires a native Install confirmation;
see [Android portable mods](android-mod-import.md). Actual on-device file
sharing remains to be tested.

### Remaining differences from R39 Lisp

The native system covers the existing declarative quests, encounter waves,
placements, merchants, core event hooks, world effects, spatial/physics queries,
custom spell libraries and hierarchical models. R39's arbitrary custom Lisp
callbacks, complete custom combat AI/lesson callback registration, and fully
custom renderer/material/shader definitions remain beyond the bounded ModC
interface. The story action persists a journal ID rather than implementing
a full arbitrary story callback. Third-party Lisp source is not executed.

## API 8: custom opponents, coaches, narrative and materials

The [Arcane School](../examples/mods/arcane-school/mod.mc) example is an
installable native mod containing all four new authoring subsystems.

### Programmable combat

Under `subsystem combat`, declare any number of reusable `attack` profiles
(up to 32 registry entries). Each attack defines independent near/far ranges,
windup, strike/recovery times, tracking, warning shape, target and geometry.
Release, active and landing callback action blocks execute in the actual
combat update. Custom foes and duelists bind to a qualified hostile actor;
they are not limited to the stock move enum. Profiles include health, speed,
range preferences, radius, damage, aggro and cooldown, name, epithet, taunt
and defeat text.

The decision VM evaluates authored conditions and scores using distances,
health fraction, time, phase age/progress, attack count, delta time, damage,
and eight persistent registers. Composable arithmetic, comparison, Boolean
and trigonometric expressions compile to verified bounded RPN. Attack
actions encompass hits, walking, leaping, teleporting, magical projectiles,
bursts, register operations, healing and pushes. The actor keeps its phase
and registers through saves; custom magic projectiles use game collision,
identity and damage handling.

```c
attack gale {
    near = 2; far = 14; windup = .9; strike = .5; recover = 1;
    track = .5; aim = player; radius = 3;
    release { burst(self,1.6,.4); }
    land { hit(mark,3,damage); state_add(0,1); }
}
duelist opponent {
    actor = rival; hp = 17; speed = 4; radius = .7; keep = 5;
    damage = 1; move = gale;
    decision { when = lt(reg(0),1); score = 10; move = gale; }
}
```

### Lessons

`subsystem training` registers custom courses, each containing its own
practice props, ordered steps, setup actions, game-mode restrictions, marker,
instructions, keys, Mandala or Loom recipe and completion predicates. Players
can launch them from **Training Grove → Mod lessons**. The in-game coach
shows instructions and recipe matching on PC and mobile. Predicates compose
across events, movement/distance, elapsed time, viewing direction, jump,
roll, combo, hits, guard breaking, lit props, field counts, draft and cast
matching, and resource use. Setup callbacks populate props and set up
relevant player or object state. Completion IDs persist with the adventure.

### Stories and conversations

`story` declares a page sequence triggered by a native story action or
encounter intro/clear callback. `conversation` binds to a live friendly
mod actor. Pages and choices support conditional predicates, explicit
destinations, world effects and shop transitions. Effects stage until
a branch resolves, then commit transactionally; a failed affordability
check cannot commit partial payments. Page and staged effects survive saves.
Original Lantern Moth Wisp Ring story and Old Wick branches demonstrate the
source-style narrative.

### Custom materials and shaders

Declare `material` in `subsystem assets`, and bind it to any static
`model` or individual hierarchical `rig` part with `material = id;`.
Material graphs compose procedural texture fields, color ramps, normal
height maps, roughness, metallic and occlusion fields, repeat scales,
opacity and the usual Leaf optical properties. Separate validated Leaf
shader source supports surface, vertex and effect stages. Only the bound
draw uses its cached custom shader/material pipeline, preserving neighboring
stock rendering and the mobile economical path. Failed GPU compilation
falls back to CPU-sampled pigment and optical parameters.

### Limits and verification

Native mods are programmable inside the game, but they cannot execute host
machine code or access the operating system. Combat and lesson callbacks
use a bounded expression/action and predicate VM rather than arbitrary
Lisp closure execution; advances and graphics are still resource-limited.
This preserves sandbox safety, particularly on low-memory mobile devices.

R39 fixtures compare six Gale Fold phases, eight original coach ticks,
both Wisp Ring cards and both conditional Old Wick callbacks. Native GL
validation measured custom vertex displacement without moving neighboring
stock geometry, and verified both desktop and mobile-profile shader paths.
World saves now use version 69 with prior v68 compatibility.

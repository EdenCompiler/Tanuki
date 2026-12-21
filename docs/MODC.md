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

# R53 — Trails of the Quoted Moon

Exploration now has a distinct path alongside the principal campaign and the local refuges. Each of the ten canonical districts contains three new authored points of interest:

- **Vista:** discover a scenic overlook, read an account of the old roads, and chart a broader surrounding area.
- **Shelter:** restore its lantern using a real spell to open a rest point. Each shelter recovers up to two hearts and two ink once per game day. A restored shelter may be revisited from the regional atlas menu for 20 seconds of world-clock travel, outside danger.
- **Relic site:** find an old memorial, ledger or lost message. Restore both physical lanterns or seedlings and then interact with the memorial to recover its account and unique materials.

All thirty sites grant finite praise, materials, crafting knowledge and two Journey merit each. Resting, reopening the same record or visiting again cannot duplicate discoveries. Existing story, gear, regional requests, restoration, and dungeon progression remain distinct.

## Finding a trail

Open the field Journal and select **TRAILS**. The current district appears first, followed by previously visited districts. Uncharted entries hold geographical clues rather than pretending the site has already been discovered. Select an entry and Track trail to show its approximate map position; approach it to record its surveyed position. Cho can suggest a nearby new trail. Paid Seekpath also reveals nearby trail marks within its existing 90-pace range, on the local map.

Regional maps now handle Cho's existing hint action and Seekpath directly. The atlas includes a shortcut to the recovered local shelter. Travel still requires a known route between districts, and shelters are not cross-continent teleport points.

## Performance

Each local district owns three authored records. The dry, clear site positions are resolved only when approached, persisted, and reused on subsequent visits. Lamp and seed entities are instantiated only within range, and small shared geometry kits are submitted only within 95 paces of the player. No world-scale meshes, unique asset downloads, procedural seed, or additional precompiled valley geometry are necessary.

## Verification

`tests/r53-exploration.lisp` exercises all ten districts, real Light/Bloom casts, actual interact actions, map pins, finite rewards, shelter travel and save migration. It supplies the already-earned Bloom lesson as a fixture, rather than claiming a full story playthrough.

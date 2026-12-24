# R50 — The Hidden Archives

All ten dungeons have been extended without moving the original main rooms, region entrances, key guardians, wardens or treasury. Thirty-four authored additional rooms create new loops, dedicated trial chambers, narrative archives and locked return passages. The original combat/key/treasure route still works and is not replaced by a mandatory puzzle.

| Dungeon | Annex | Rite | Guardian spared after reading |
|---|---|---|---|
| Margin Vault | Unwritten Observatory | Light and harmony | Warden |
| Petal Undercroft | Root Library | Two growth marks | Key guardian |
| Brass Catacomb | Three Tollstones | Two lamps, plates 1-3-2 | Warden |
| Star Crypt | Broken Constellation | Harmony and light | Warden |
| Reed Sanctum | Voices Below the Water | Growth, harmony, plates 2-1-3 | Key guardian |
| Forgotten Granary | Empty Measures | Growth and light | Key guardian |
| Iron Archive | Hammer's Oath | Two lamps, plates 3-2-1 | Warden |
| Tide Vault | Tide's Second Record | Two lamps and harmony | Key guardian |
| Sable Crypt | Names Without Stone | Two harmony marks | Warden |
| Crown Reliquary | Unsealed Tribunal | Light, growth, harmony, plates 2-3-1 | Warden |

Each annex has a distinct architectural arrangement, materials and local silhouette kit (planters, observatory objects, tollstones, frost markers, reed pools, grain sacks, forge anvils, tide measurements, memorial stones and tribunal lecterns). Furnishing collision comes from the same geometry recipe; the same mathematical edge plan determines corridor walls, archive seal geometry and physical collision. Existing mesh assets are reused and each dungeon remains a separately loaded, spatially chunked interior.

## Explore in your own way

1. Read the annex inscription to learn the trial's original purpose.
2. Solve the actual light, growth and harmony targets with ordinary magic, and interact with ordered plates where present. A wrong plate resets progress without confiscating resources. Higher-level magic is optional and no new built-in Grimoire patterns are added. Alternatively, interact with the central trial altar to challenge a real guardian echo and defeat it using the ordinary combat system.
3. The archive seal physically opens only after the rite or challenge. Read the preserved account inside, gaining materials and praise, a remembered piece of knowledge, and a different contribution to the dungeon's lore. A live key guardian or warden can recognize its old duty and stand down; if it was already defeated, the discovery is still valid.
4. Reading the archive opens the second physical seal and creates a useful return loop. The original treasure gate remains independently keyed. Archive completion does not falsely mark the reliquary recovered, so R49 campaign evidence requirements remain intact.
5. Return to the surface; the archive restores local pigment around that district's real dungeon entrance. The journal exposes both the main objective and trackable optional annex; the minimap marks trial progress. Fast travel remains unavailable inside a dungeon.

All new mark IDs, plate progress, echo encounters, seal states, lore, guardian consequences, material rewards and restored pigment persist when leaving, returning or saving. Legacy dungeon saves gain missing trial entities without replacing existing keys, guardians or original puzzle objects. The Margin Vault's earlier R47 secret chamber remains unchanged.

## Verification

`tests/r50-dungeon-expansion.lisp` checks every room and edge, physical collision at both closed and opened seals, all 22 live typed spell marks, all 12 ordered plate interactions, two real echo challenge branches, archive rewards, peaceful guardian resolution, journal tracking, migration from a save missing the new objects, save roundtrip, and surface pigment. All ten dungeon paths pass. The fixture grants existing earned spell ranks to exercise all three native inscription fields. R43 dungeon, R47 opening and R49 campaign/archive regression tests preserve the original route. The desktop render fixture `tests/r50-dungeon-render.lisp` captures actual themed annexes and trial rooms. Native Android uses the same dungeon scenery and portal batches. Physical phone frame rates are not inferred from host tests.

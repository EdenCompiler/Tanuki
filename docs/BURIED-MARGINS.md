# The Buried Margins

Three optional dungeon complexes are part of the ordinary open world, not a menu or arena mode. Follow the outlined square icons on the map or read their locations in the Objectives journal. They can be approached on foot from any existing trail.

| Ruin | Entrance (x, z) | Guardian | Reward |
| --- | --- | --- | --- |
| The Moss Archive | -85, -43 | Archive Warden — shield and close-range attacks | Verdant Seal, 45 mon |
| Sunken Script | 257, 55 | Red Sentinel — telegraphed charge, wall collision and recovery | Amber Seal, 65 mon |
| Frost Observatory | -160, 304 | Hollow Astronomer — summons living punctuation | Winter Seal, 85 mon |

## Playing

1. Enter the arched courtyard on foot. Defeat the guardians.
2. Explore the side room and press **Enter** at the glowing inscribed key. The physical inner gate opens.
3. Follow the offset passage into the sanctum. Defeat its guardian using real claw, drum, dodge and Glyphcraft combat. The Warden's shield can be opened with the drum or pierced with magic; the Sentinel charges and can collide with walls; the Astronomer summons minions that dissolve when it falls.
4. Press **Enter** at the far altar to claim the seal, mon, 2 praise and +1 maximum ink.
5. Optional hidden cache: look behind the broken screen in the courtyard. Press **Enter** when near it. Each cache grants 15 mon, a rice ball, an ink pot and a piece of history.

The complexes are roofless ruins. An adaptive elevated orbit camera tests the same wall blueprint and pulls its boom forward when masonry would obstruct Poko. Their masonry, open archways, paving, heraldry, and alcoves are all generated in Lisp. The ruins are optional; the Lantern Accord campaign and arena mode remain independent.

## Implementation

**Floor collision hotfix:** The protected rectangular slab, exact top-face
support and recessed terrain prevent overlapping campaign sites cutting
through the dungeons. See [DUNGEON-FLOOR-COLLISION.md](DUNGEON-FLOOR-COLLISION.md).


- `tanuki/ruins.lisp`: data blueprints, wall geometry/collision generation, guard phases, interactable gate/key/cache/altar, guardian definitions and model variants, persistent rewards.
- `tanuki/terrain.lisp` / `flora.lisp`: dedicated flat sites, vegetation exclusions, batched masonry and static collision.
- `tanuki/game.lisp` / `step.lisp`: integration through the ordinary immutable game step and input. Gate colliders are present until the key is acquired. No separate game mode or artificial wave timer.
- `tanuki/view.lisp`, `ui.lisp`, `minimap.lisp`: physical props, dungeon objective/prompt/boss health bar, and atlas markers with completion state.
- `tanuki/soundtrack.lisp`: original LeafScore dungeon theme, "Names Beneath the Stone"; combat transitions use the battle theme.
- Persistent phase and secret flags use the existing world codec. Key/cache/relic interactions request autosave. Completed seals cannot be redeemed twice.
- `tests/ruin-tests.lisp`: verifies all three blueprints, real damage, guard/key/boss/relic sequence, one-time rewards, save/restore, gate blocking and walkability.
- `bin/ruins-capture.lisp`: scripted actual movement, spellcasting and interactions through the normal game step; upgraded traveler's stats for a compact demo. It does not grant a key, kill a boss or collect a relic artificially.

- `bin/ruins-playthrough.lisp`: input-driven full completion of all three complexes with real walking, spell casts and Enter interactions.

### Test

```sh
sbcl --script bin/test.lisp
sbcl --script bin/ruins-playthrough.lisp
```

The gameplay recording is native renderer output captured at 30 fps, not a live performance benchmark.

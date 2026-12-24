# R43 — Dungeons and the living road

R43 retains Tanuki's fixed geography and story. Variation belongs to encounters and authored dungeon interiors, not the continent itself.

## Research and implications

- [Joel Burgess and Nathan Purkeypile, Skyrim's Modular Approach to Level Design (GDC 2013 transcript)](https://www.gamedeveloper.com/design/skyrim-s-modular-approach-to-level-design). Skyrim's dungeon designers constructed stable levels by composing reusable modular art pieces. It did not simply reroll the interior each time the player entered. Tanuki adopts reusable room, passage, wall and gate kits, with consistent collision and distinct themes at fixed entrances.
- [Bethesda Game Studios, How We Used Iterative Level Design to Ship Skyrim and Fallout 3 (GDC)](https://www.gdcvault.com/play/1020171/Level-Design-in-a-Day). Prototype and validate gameplay topology before embellishing it; test traversal and recovery paths, then furnish rooms with threats and rewards.
- [Graph-based Generation of Action-Adventure Dungeon Levels using Answer Set Programming](https://researchportal.bath.ac.uk/en/publications/graph-based-generation-of-action-adventure-dungeon-levels-using-a/). Generate a small topology with constraints on dependencies and reachability. A key or unlocking event must be accessible without traversing the locked gate it unlocks, and the entrance/exit must be reachable.
- [Two-step Constructive Approaches for Dungeon Generation](https://arxiv.org/abs/1906.04660). Separate layout generation and furnishing: preserve navigation when placing stock enemies, keys, treasure and decorations.
- [The Dungeon Variations Problem Using Constraint Programming](https://drops.dagstuhl.de/entities/document/10.4230/LIPIcs.CP.2021.27). Stable dungeon patterns can have variations without breaking the surrounding fictional geography. Interiors are selected by canonical IDs, rather than fresh world seeds supplied by the player.
- [Bethesda developers discuss Skyrim's Radiant Story](https://gameinformer.com/games/the_elder_scrolls_v_skyrim/b/xbox360/archive/2011/01/17/the-technology-behind-the-elder-scrolls-v-skyrim?PostPageIndex=1). Events can be conditioned on the player's location, history and activity, while the core authored story remains intact. R43 uses region-specific and bounded encounter scheduling rather than arbitrary endless monster waves.
- [Bethesda Creation Kit: Radiant Story](https://starfield.creationkit.bethesda.net/Category%3ARadiant_Story). This is the **newer Starfield implementation**, useful for understanding the idea of story manager events, conditional roles and dynamically resolved actors/locations; it is not documentation for Skyrim's exact runtime. Tanuki uses independent Lisp encounter state, persistent actors and cooldowns.

## Design rules

1. Preserve fixed dungeon entrances and the canonical campaign atlas. Each dungeon has an identity, reachable entrance, exit, local geometry and persisted history. A player returning to a cleared dungeon must not receive the same reward again.
2. Distinguish road encounters, territorial predators and protected wildlife. Encounters should occur with periods of quiet; do not turn all ordinary animals, villages or scripted quest scenes into combat areas.
3. Thieves and bandits are fictional RPG actors with motive and choices. Use bounded abstract loss, warnings, confrontation or mercy, reputation, and principled recovery of lost coins. Essential quest objects stay intact.
4. Bounded local activation, existing chunk and triangle budgets, and no world-size enemy/dungeon arrays. The original 10 districts and 480×480 km geographical atlas remain; inter-district road travel is not continuous walking.
5. Data, story and save state must survive district travel and reload. No infinite rewards, sudden unavoidable repeated losses, or blocked exits.

## Implementation verification
- Ten fixed dungeon entrances, six room roles and five mirrored modular layout variants. Connectivity, accessible key/warden, physical closed/open gate collision, real combat defeat effects, rewards, exit/re-entry and save/load passed. Remote Moonpetal dungeon also passed save/exit back to its own region and travel home.
- Town thieves have bounded recoverable coin loss, report/mercy choices, persistent identities and reputation consequences. Road bandit passage, negotiation and combat paths tested; no duplicated coin reward or quest-item loss.
- Seven regional encounter templates and eight existing/new foe species; direct actual game-step roaming pack spawn, wolf telegraph/contact, boar anatomy, save IDs/cooldown and ecological wolf conversion/recovery tested. The original harmless wildlife remains distinct.
- Desktop and mobile shader checks plus original lore/colors integration are documented in R43-ORIGINAL-LORE-AND-COLORS.md.

The final HUD shows the dungeon's own current key/warden/gate/reliquary/exit objective instead of the overworld campaign target; the compact low-end panel, compass and Cho hint are routed to the current dungeon. The final rendered dungeon sample submitted 78,648 triangles (desktop Mesa, 640×360 Low-end).

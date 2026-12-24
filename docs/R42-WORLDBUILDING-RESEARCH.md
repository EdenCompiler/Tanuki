# R42 — Authoring Tanuki's campaign world

This design pass changes the focus from interchangeable seeded sandboxes to a canonical story-led open-world RPG. The existing free-form magic, living communities, culture, ecology, combat, and player autonomy remain important: they support stories rather than replace them.

## Sources and implementation decisions

| Primary source | Design decision |
|---|---|
| [Henry Jenkins, Game Design as Narrative Architecture (2004)](https://electronicbookreview.com/publications/game-design-as-narrative-architecture/) | Treat the map itself as storytelling: fixed roads, landmarks, settlement histories, visible pigment recovery, ruins with a reason to exist, and different contexts for optional encounters. |
| [Michael Mateas and Andrew Stern, Façade: An Experiment in Building a Fully-Realized Interactive Drama (GDC 2003)](https://faculty.cc.gatech.edu/~isbell/reading/papers/MateasSternGDC03.pdf) | Give characters authored motives and emotional beats, with reusable response rules that change meaning with prior interactions. Player responses are purposeful social actions rather than cosmetic lines. |
| [McCoy and collaborators, An Architecture for Character-Rich Social Simulation](https://www.gameaipro.com/GameAIPro/GameAIPro_Chapter43_An_Architecture_for_Character-Rich_Social_Simulation.pdf) | Reuse the existing persistent resident identities and relationship simulation. Dialogue takes the citizen's circumstances and social history into account; ordinary citizens are not merely a interchangeable menu of lines. |
| [Sasaki et al., Quantitative Evaluation of Personality-Driven Short Dialogue Generation for Game NPCs Based on the Five-Factor Model (2026)](https://www.mdpi.com/2079-9292/15/10/2030) | Define consistent, differentiable personality profiles and test utterances across circumstances. Tanuki uses authored local dialogue rules, not a runtime LLM or external service. |
| [Bethesda developers, Decrypting The Elder Scrolls (2010)](https://gameinformer.com/b/features/archive/2010/12/26/decrypting-the-elder-scrolls?PostPageIndex=4) | Distance alone is not authored density. Keep a canonical large geography and allocate actual resident detail to bounded regions instead of a dense world-wide mesh; retain character freedom. |
| [Paweł Sasko, 10 Key Quest Design Lessons from The Witcher 3 and Cyberpunk 2077 (GDC 2023)](https://www.gdcvault.com/play/1028897/10-Key-Quest-Design-LessonsStartup) and [CD PROJEKT RED, Paths and Possibilities: The Art of Level Design](https://www.cdprojektred.com/en/blog/188/paths-and-possibilities-the-art-of-level-design-transcript-included) | Let quest arcs have local stakes and consequences, support exploration outside main missions, and connect points of interest to events rather than scatter quest markers indiscriminately. |

The original published developers' accounts disagree on Daggerfall's precise area, and the game used substantial generated geography. The R42 geographical design target is a finite 480 × 480 km atlas (230,400 km² of mapped extent), with fixed named destinations. This is an atlas extent, not a claim that every square metre has bespoke continuous 3D geometry. Local traversable sectors and travel links must be implemented and measured separately; the 3.6 km stock valley remains a whole playable area.

## Campaign and artistic principles

- Establish a goal, a fear, an obligation, a contradiction, social ties, and a distinct manner of speaking for important characters. Everyday residents respond to their work, family, recent events, and how the player has treated them.
- Separate authored main quest dependencies from optional exploration and faction activity. World state and choices are durable, explicit, testable predicates rather than generated instructions.
- Restore colour through actions in the world. Pigments are a visible consequence of helping places and people, not a menu-only saturation effect. Recovery is local and permanent, with a spreading radius and atmospheric change. The atlas tracks each region's recovery.
- Communicate the difference between fixed authored gameplay spaces and large-scale travel. On a low-end phone, keep world chunks and rendering budgets bounded. Do not attempt to allocate the whole map as one terrain mesh.

## R42 preview verification

- Fixed atlas: 10 separate 3.6 × 3.6 km local terrain grids, 14 connected named roads, 27 local conversational NPCs. Geographic coverage is 230,400 km²; local terrain footprint is 129.6 km² before circular traversal boundaries. Road travel streams the next local district, advancing the clock. Areas between districts are not continuously walkable.
- Actual movement, confirm-to-talk, local map navigation, regional terrain and saved zone/entity round-trip passed.
- Eight major personality profiles, 72 authored player-response branches, ordinary context-aware residents and 27 atlas dialogue agents. Save persistence, relationships, replay protection and Brazilian Portuguese passed the actual entry-point fixture.
- Campaign fixture completed four primary witness arcs in reverse order using actual Light/Bloom and combat-wave logic; all three council charters validated. Supplemental finale fixture exercised the three-wave encounter, eight seal targets through the paid VM SEAL casts, and regulated epilogue. It prepared controlled preceding milestones rather than recording an uninterrupted human playthrough.
- Headless desktop 640×360 Mesa Low-end rendered opening, restored pigment, Moonpetal Marches and continental atlas. Submitted triangles were 144,890 in the opening and 101,294 in the remote sample. Pigment and terrain were inspected visually; no physical mobile FPS claim.

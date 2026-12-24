# 0.153 — Dynamic city parity

This release extends the original R39 city placement, growth, road work, indoor movement and economic simulation instead of substituting a different native city builder.

## Storage and placement

- A generated city project reserves a new physical slot after the source lot search and cost check. It no longer consumes a pre-authored founding house or farm slot; authored plots can be appended by original entity ID.
- The building budget expands from 144 to 512, civic road capacity from 96 to 512 per town, and the building spatial index from 256 to 1,024 entries. Mobile arrays remain bounded.
- Placement preserves source district demand, footprint sizes, authored obstacles, flat/dry checks, deterministic frontage scores, compatible industry clustering, and completed anchors.
- Invention and memorial yards use original source clearance and angle search.

## Crews, interiors, and economy

- Construction and road workers are selected in original entity order, including dormant residents; identity and crew exclusion survive streaming and saving.
- Roads grow from physical doorways/anchors of existing city buildings, track distinct source stages, and preserve finished streets even when their destination is destroyed. Culture-specific surfacing follows the original palette.
- Residents use shared active/dormant street and room navigation, with exact door requests, doorway transitions, source floor support and collision handling. Workers prioritize paid projects and off-screen crews advance construction normally.
- Research and production use the complete resident census and source-ranked research workers. Inventors and historical attribution persist through streaming. Trade quantities retain conservation across save points.

## Verification

A differential run uses the actual original Lisp `civic-tick` across 360 turns (7,200 seconds of simulated world clock, 60 in-game days). It matches 49,680/49,680 city and economic values and 3,600/3,600 cargo values, with census and conservation assertions each turn and two save/load checkpoints. Its final built layout matches 122/122 dynamic buildings and 235/235 road strips, including coordinates, orientation, district, stage and anchor where applicable.

Other differential fixtures include 132 original frontage choices, 213 authored completions, 408 road-work turns plus 1,152 road-height samples, 600 direct room movement/door states and 100 actual game-step room samples. Active and dormant room positions match for all 600 direct samples. Research yard positions match all 18 source cases. Capacity testing verifies 300 persistent buildings, 160 road strips in a single town, and spatial queries beyond entry 256.

The v62 save reader relocates every pre-v62 array segment rather than truncating or reinterpreting legacy state. Tested with an actual v61 save emitted by the prior released engine and an independent LP64 v61 layout fixture. New and older saves retain building identity, doors, city/road progression, and other saved fields. Save/load temporaries are heap-backed to avoid larger mobile stack frames.

All 138 selected non-audio/sculpture-showcase regression suites pass. Android release uses the same preview application ID and signing certificate as 0.152, so that installation can upgrade normally. Actual Moto G24 rendering performance was not measured in this run.

Native capacities remain bounded rather than unlimited; the full 360-turn differential replay matches the source, but it is not mathematical proof of all possible world histories.

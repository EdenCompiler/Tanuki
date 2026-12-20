# Tactical Glyphcraft

## Spell certainty is a resource
- **LANCE self — 1 ink.** Aim the camera; a small projected guide shows the shot's direction. A physical moonbolt travels on a straight line and hits only the first creature or obstacle it touches. It can miss completely and is blocked by a raised shield. No automatic targeting.
- **BURST self — 2 ink.** A short-radius 3.2-pace pulse following the actual caster position; a foe outside the circle is unharmed. Shielded foes can block it.
- **STRIKE foe — 5 ink per target.** The expensive direct, shield-piercing alternative. Selecting all foes costs 5 per foe. No ink is spent if an entire word is unaffordable.
- Guaranteed hostile status spells: DRENCH 2, RIME 3, KINDLE 3, MARK 3, SNARE 3, GUST 3; SHATTER 4, LEECH 5, QUAKE 5, SURGE 5, CHAIN 6, FLARE 6, MONSOON 6, TEMPEST 8. Multi-target direct words charge per resolved target. Chain/area spells charge a higher fixed initiation price for automatic secondary targets.
- MEND/WARD/recovery and puzzle sealing remain inexpensive. Moon Weaver discounts work consistently for live and preview costs; Storm Scribe increases the missile payload. No external assets or dependencies.

The main demo starts with slots 1 Light, 2 Bloom, 3 Lance, 4 Burst, 5 Mend. STRIKE is still available through the mandala and can be assigned to any slot with Shift+F1–F5.

## Tactical AI
- Every decision is deterministic and uses currently observable player velocity/action, proximity, collision geometry, ally spacing, recent attacks and phase. No reading future keyboard inputs.
- Bestiary foes choose a suitable attack from their current phase with a utility score: range, line of sight, moving-target prediction, ally count and repetition/miss penalties. Once telegraphed, an attack remains committed; warnings and actual damage geometry agree.
- At most two ordinary melee opponents and one ranged/support opponent commit at once. Other enemies take flanking/repositioning goals; ranged specialists try to keep their distance. Against a visible active Ward ordinary melee opponents reposition rather than mindlessly swing.
- Collision-aware local navigation evaluates bounded angular candidates. It rejects blocked lanes and looks for clearance and separation from nearby allies without searching the whole map every tick.
- Bosses retain their separate phases. The Redactor can prefer a close slam, a distant edict, a ring at mid-range or a charge from farther away. Its historical move affects the next decision. Ranged warning aim can lead the observed movement briefly and then locks.

## Redactor's ceremonial staff
Tapered lacquered shaft, actual wrapped hand grip, engraved metal rings, forged open crescent crown, glowing closing-parenthesis sigil in the negative space, dangling red silk and paper charm. The complete staff inherits the same animated hand and attack rotation. The head isn't a jewel; the silhouette is a ritual staff.

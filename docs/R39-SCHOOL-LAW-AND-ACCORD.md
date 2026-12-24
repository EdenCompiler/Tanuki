# 0.157 — Remaining story and school-law differences

This update closes the remaining conditional Lantern Accord dialogue and
public-magic eyewitness gaps reported in the 0.156 source story port.
It keeps the native C Mandala and Loom languages rather than restoring Lisp
spell syntax.

## The Lantern Accord

- All original DEMO-TALK conditional branches: initial and repeat Bunbuku,
  later Bunbuku shop availability, Momo's missing-tale request and delivery,
  Azri's first talk, waiting talk, final reconciliation and ordinary resident
  fallback after the quest. Names and speakers match original source profiles.
- Keeper interactions follow the actual moving residents rather than the
  next objective's coordinates. The result is applied once, after the final
  dialogue page, and saved. Mid-dialogue save restoration preserves the
  authored branch.
- The original unranked chapter begins with only the lantern and strike
  slots, eight Ink, and no automatic rank unlock/lesson pacing. Azri teaches
  Closing on slot 3, fills blank slots 4 and 5 with Monsoon and Surge, while
  preserving player-authored occupied slots. All source recipes use the
  C-native spell language.
- Source chapter card layout, letterboxes, chapter/page counters, camera
  orbit, and centered word-wrapped story paragraphs; automatic Lantern
  Court and Boss story cards now open in the real application.
- All source resident journal entries persist across active and cold storage.
  Pending favors are shown first, then friends, known residents, and
  strangers; source entity identity is used for ordering. Known residents
  show their voice, favor, faction stance and social connections.

## Public magic and school law

- Lawful public Covenant editing frightens only wary human communities.
  Witness memories and reputation consequences occur once for an actual
  cast, not ghost preview, individual interpreter steps, or creative practice.
- Forbidden Margin field composition is recorded once per field per
  settlement. The original population-dependent territorial radius is
  used in living worlds, the fixed settlement radius in focused campaigns.
  Source resident/observer range, active and dormant identities, natural
  vs arcane penalties, and Lotus Landing's more tolerant response match.
- Suspicion is calculated from the original timestamped clock: it fades
  six points per 120 seconds; positive reputation actions repair it.
  Trade and railway access use the derived value. The in-game alert,
  reputation journal and civic ledger display the same value and
  incident count. The ledger's six traditions are authored source names.
- Civilian-claw reputation is evaluated only at contact, with the source
  enemy exemption, cone/spin, source entity ordering, 1.2-second repeat
  cooldown, and separate 8-second civilian alarm. Civilians flee or stand
  according to their source courage and familiarity rather than being
  automatically made military targets.

## Validation

- 96 original DEMO-TALK states, 127 exact speaker/text lines, 50 source
  effect/shop cases and 46 generic fallbacks; live repeat visits, mid-talk
  save and actual spell slot timing tests passed.
- 39/39 school-law scenarios, 234/234 town-state checks, 936/936 active
  and dormant resident checks; law preview isolation, field launch and
  focused territory boundary; independent civilian alarm tests passed.
- Existing 750 social and 400 dialogue timing frames, 30 cinematic
  snapshots, 71 objective rows, 149 encounter placements continued to pass.
- Save schema v66 adds timestamped law state and the civilian alarm
  without shifting old fields. Previous v65 save prefix migration and
  resident journal memory test passed.
- Actual offscreen SDL/GL UI test enters chapter, journal, social hub,
  mobile dialogue, law alert, reputation tab and Accord cinematic chapter.
  Renderer pixels and phone frame rate are not claimed identical to Lisp;
  native assets/shading and physical-device verification are separate.

The independent fortress system from 0.155 is unaffected.

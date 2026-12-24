# 0.156 — Original story presentation (R39)

The original Lisp archive is the oracle. The C game retains its own native
Mandala and Loom spell languages: where original dialogue contains runnable
Lisp spell expressions, the corresponding C language is deliberately used.

## Narrative and quests

- Both 29-stage Colors of the Covenant campaigns, the seven-stage Lantern
  Accord and six-objective Bell That Remembers use source objective titles,
  full descriptions, story state and completion ordering. The ordinary
  living world keeps optional objectives without a mandatory quest; the
  standalone Bell has its own main objective list.
- Source introduction cards, scripted NPC lines, rank-up lines, closing
  stories, witness choices and rewards are presented in the original order.
  State and awards commit before the source dialogue where appropriate;
  opening or replaying a page does not grant the reward a second time.
- Dialogue scene state persists through saves. The witness standalone
  completion screen provides Keep Exploring / Return to Title, while the
  ordinary optional witness returns to the living world.
- The journal and HUD show source objective titles and current ordinal;
  the active quest pointer and mobile guidance are context sensitive.
- Source exact typewriter timing: the first glyph appears immediately,
  18/32/60 characters per second, punctuation-dependent pauses, instant
  speed, full-line reveal before advance, UTF-8-safe byte boundaries.
- Kindred interactions offer introduction, hub, chat, requests, gifts,
  stance submenus and response pages. Daily action limits, source bonds,
  friendship rewards, favor completion, source faction stance and cold
  resident memory persist. Frontier beacons allow source guard raid favors.

## Cinematic

The seven-shot opening reproduces source camera paths, time, field of view,
title/letterbox fades, subtitles, scripted actor pose channels and prop
positions, with source ambient light and separate Cho glow, particle sampling
and a matching gameplay handoff. Renderer implementation and native models
can still differ visually from the original. The source game is not being
emulated pixel-for-pixel.

## Verification and remaining differences

- Original Lisp export: 133 verbatim source narrative lines and 4 intentional
  native spell-language adaptations, 58 pilgrimage and 7 Accord stages,
  149 encounter spawn placements and both witness choice/save branches.
- 71 authored objective titles, full text and completion positions;
  optional vs standalone witness mode.
- 30 cinematic snapshots including 16 scripted pose channels: zero
  numerical differences in the source oracle.
- 750 original Kindred action frames and 400 original typewriter timing
  frames match; frontier raid lifecycle and cold memory restoration pass.
- Save version 65 appends source social village and raid state. Version 64
  prefix and earlier save paths remain supported.

Some source repeat NPC conversations outside active Accord phases retain the
existing generic response. The public-magic eyewitness law/suspicion clock
still needs a separate source-law pass. Pixel-identical visuals, original
audio reproduction, and physical Android performance have not been claimed.

These remaining conversation and school-law differences were addressed in [0.157](R39-SCHOOL-LAW-AND-ACCORD.md).

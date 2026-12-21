# Adaptive foe intelligence (0.48)

The original Lisp creature-intelligence combat feedback is now represented by
a small native per-enemy record, keyed to the live creature seed. It is not
a global player profile and does not read unseen actions.

* Each enemy retains at most eight attack outcomes with recency-weighted
  hit and miss counts. A successful attack is favored; repeated misses
  reduce its score. Authored phase patterns, range limits, wind-up times,
  recovery and damage remain authoritative.
* A visible player within 18 metres may be observed every 0.75 seconds.
  Roll, claw, ward, cast, locomotion and other visible states accumulate
  bounded, decaying habit estimates. A repeated dodge favors area/fan
  attacks; repeated claw use favors slam/charge. A regular melee enemy may
  wait out a ward that it has actually observed.
* Poor attack feedback and repeated visible habits can trigger a 0.8-second
  flank before another attack. A five-second cooldown prevents incessant
  repositioning. An existing attack is never cancelled to cheat a telegraph.
* Projectile ownership is recorded by live enemy seed and volley token.
  Multiple shots in a fan yield a single completed feedback result. A
  hit wins over misses from the same volley; expired or swatted bolts
  count as misses and discarded projectiles cannot award duplicate results.
  Non-damaging summon/blink actions are not falsely counted as misses.
* Line-of-sight uses indexed, rotated building footprints. Save v15
  appends enemy memories and outstanding projectile tokens; previously
  supported saves remain readable.

`tests/foe_ai_test.c` covers the feedback calculation, visible observation,
hidden-action rejection, flank cooldown, single-volley attribution, saved
state and identity reuse. The `adaptive-ai` playtest uses a real arena
fight with dodge, approach and claw input; `combat-parity` exercises the
ordinary combat/animation route. The AI is bounded deterministic behavior,
not a neural network or a comprehensive physics-based tactical planner.

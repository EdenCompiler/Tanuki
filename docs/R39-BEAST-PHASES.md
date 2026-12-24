# R39 beast attack phases

Original bestiary.lisp supplies 45 unique species/phase/attack entries,
including windup, active strike, recovery, radius and legal range. R39
adventure beasts use these source profiles rather than rounded generic
attack delays; old non-source/arena behavior remains separate.
Warning targets lock at attack start. Contact occurs at 46% of the active
strike for non-charge attacks. Slash, slam, curse, three Redactor marks
and annulus compare the source geometry, including the inner safe zone.
Charges perform a swept forward advance and stop on an obstacle, stunned
for 1.85 sec. Summons use the source two-new/three-total brood rule.
The source guardian's recovery bonus is .65 sec, with .70-sec phase changes;
the Redactor has a 1.8-sec transition and no extra ordinary recover delay.
Stage 3 adds one incoming damage heart. Archive Warden is the source
guarded beast, while the Redactor relies on its phase limits.
Warning geometry shares the same attack profile as collision.

The test exporter executes original beast-impact, timing, reach and radius
functions. The native tests verify 980 hit/no-hit and damage-heart cases and
all 45 live phase timelines. Combat selection continues to use the port's
tactical scoring/memory and steering, and exact full movement, visual
animation, emergence and boss projectile trajectories remain to be checked.
No save structure changes in this iteration (v53).

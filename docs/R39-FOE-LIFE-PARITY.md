# R39 foe lifecycle

Source combat.lisp and bestiary.lisp specify ordinary emergence .9 seconds,
Living Margins .8 seconds, Redactor 1.9 seconds, head emergence 1 + .15 per
index, and dying removal strictly after .8 seconds. Native source enemies
now reserve a dead slot until the source visual interval expires, so new
spawns no longer replace a shrinking rig mid-animation. Emerging foes do
not advance or commit attacks until the source transition; their rendered
pose uses the same timer. Active guardian strike poses use their actual
source strike duration. Summoner orphan death has the same visual hold but
does not award loot. The Open Parenthesis head gapes until strictly past
nine seconds; it recovers three source hearts and enters the indexed
idle delay. Ring and ruin capacity checks respect held dying slots.
Save v54 appends per-foe runtime clocks; v53 loads unchanged without
inventing new emergence or deaths. Source fixture exercises original
foe-effects with boundary ages; native tests check the lifecycle and
save migration.

Android development preview: Leaf-mobile/build-preview.sh selects a
stable separate package, so it does not overwrite the previous preview.
Use a persistent development keystore, not a production signing key.
The build uses the normal C Android packaging script and assets.

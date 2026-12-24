# R39 combat rewards

Original R39 combat.lisp, core.lisp, gear.lisp, creatures.lisp and Leaf
noise.lisp supply the 18 visible foes' mon, ink and heart reward metadata.
The source hash selects coin, ink and heart spawn positions and the ink/heart
rolls. The native game uses its persistent creature seed as the identity key:
the hash and outcomes match for identical IDs, not a claim that dynamic C
entity IDs match every Lisp world history. Coins appear on the ground rather
than being instantly credited. Source kills no longer add invented generic
XP, coins or restored colours. Shrine/ring/ruin reward behavior is separate.
Existing source gear material drops and XP remain separate; orphan dissolution
does not pay rewards.

The pickup is collected within 1.6m after 0.4 sec, attracted within 5.5m
after 0.6 sec at 9m/s, and expires after 40 sec. Source ink and heart gains
cap at actual capacity. Coin, ink and heart rendering uses the original
bobbing, appearance and late blinking rules with bounded native geometry.
A 256-drop pool keeps low-end frame work bounded; beyond capacity, new drops
cannot be stored until expired/collected slots become available.

Save v53 appends the source reward pool. Previous v52 saves load with an empty
pool; existing material rewards and user progression remain intact.
The original exporter executes kill-foe and drop-effects, compares 360
identity outcomes (18 foe kinds x 20 IDs), and 144 pickup age/distance/gain
outcomes. Integration test also checks live damage, non-instant coins,
one-time collection and save migration.

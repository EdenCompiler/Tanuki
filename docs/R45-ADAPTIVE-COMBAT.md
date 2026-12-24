# R45 combat behavior

Enemy strength is authored per foe and region; it does not follow the player's
rank. Existing explicit difficulty selections still work. Greater player
mastery, gear and practice make previously difficult enemies easier.

Stock enemies (melee, weaving, charging and ranged) may hold a strike when they
have actually missed several times and observed repeated nearby dodge rolls.
An ordinary enemy without this history performs its familiar attack. The held
windup is 0.28 seconds longer and recovery 0.182 seconds longer, with the
original aim-commitment instant retained. The animation reads the same timing
as the actual attack; the foe cannot change the committed aim because of a
late dodge. The choice is stored once per attack and survives a save.
Expired observations, bosses and authored custom brains do not use this
stock timing change. Existing local memory and flanking behavior remain.

Players can punish the recovery phase (after 0.07 seconds) with a claw
counter. A legitimate connected counter gains one point of damage, with a
distinct gold counter indicator. Blocking, spell ticks and ordinary chase
hits do not gain this bonus. The hit is evaluated through the existing
damage, armor, poise, and defeat logic; it is not an unavoidable scripted hit.

The attack scan uses the existing ordered combat entity cache instead of
allocating distances to every citizen, plant or structure.

The tests/r45-adaptive-combat.lisp test drives the actual game-step, checks
rank-independent enemy health, committed aim, held timing, serialization,
and the same claw damage path used by gameplay.

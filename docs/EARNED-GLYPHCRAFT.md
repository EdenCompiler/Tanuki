# Earned Glyphcraft — fair casting and progression

This release rebuilds the live story demo and normal new adventure around
earned magical ability, while preserving Glyphcraft's Lisp-like language.
The old short challenge chapters, training grove, and arena/duel practice
use their explicitly curated loadouts rather than pretending to be level 1.

## Ranks

| Rank | Title | Base ink | Paid glyphs per cast | Maximum LANCE damage | Magic range | First lessons |
| --- | --- | ---: | ---: | ---: | ---: | --- |
| 1 | Novice | 4 | 1 | 1 | 9 | LIGHT, aimed LANCE |
| 2 | Apprentice | 5 | 2 | 2 | 10 | BURST; campaign BLOOM and MEND |
| 3 | Scribe | 6 | 2 | 2 | 11.5 | STRIKE, WARD, SNARE, elemental setup, disciplines |
| 4 | Moonwright | 7 | 3 | 3 | 13 | Frost, SHATTER, traversal, GUST, SURGE |
| 5 | Covenant | 8 | 4 | 4 | 14 | Expensive chains, mirrors, area spells, elemental mastery |

Each rank adds one maximum heart. In the Colors of the Covenant demo the
milestones are the west crossing, Petalbrook witness, Whitepine witness, and
Lotus Landing witness. The full adventure advances upon restoring shrines.
Puzzles retain their own 14-pace reach, so the original shrine solutions
remain possible. Shrine knowledge is still required in addition to rank.

Slots start with only 1 LIGHT and 3 LANCE. Rank 2 in the campaign learns
2 BLOOM, 4 BURST and 5 MEND; the normal adventure earns Bloom and Mend
after the Stone Garden. Later glyphs may be written in the mandala and
bound to whichever slot you choose. Auto-binding never replaces a player page.

## Casting requires an opening
- A spell winds up for 0.48s at rank 1, slowly improving to 0.26s at rank 5,
  before any VM effects occur. After a paid cast the brush recovers.
- In combat the mandala moves the world at 35% speed; a cast moves it at
  68% speed. Enemies do not wait indefinitely. The player is committed
  during casting; a damaging hit breaks concentration and cancels the
  unexecuted part. Effects already paid for remain.
- No paused VM stepping or combat rewind. Outside danger, rewinding only
  reverts environmental puzzle state, not health, ink, loot, or damage.
- The UI shows the current rank, locked slots, channel state and paid glyph
  allowance. The spell checker and trial caster use the same permission
  predicate as the live VM. Custom definitions, functions, loops and
  echoed leaves cannot circumvent the limit; echoes share the cast budget.

## Resources and power limits
- LANCE remains aimable and missable, costs 1 ink. STRIKE costs 5 per
  guaranteed piercing target, and is unavailable until rank 3.
- BURST begins at 1 damage per target and requires proximity. Heavy glyphs
  remain expensive and rank-gated. Spell damage caps apply after gear
  and mastery bonuses, and hostile control durations are bounded. Boss
  poise further reduces stun duration. Puzzle magic does not consume
  the paid combat activation count.
- MEND restores 2 hearts at Apprentice/Scribe/Moonwright and 3 at Covenant;
  costs 3 ink before Moonwright, 4 afterward. WARD absorbs one hit during
  a short window; MIRROR reflects one contact. They no longer grant
  several seconds of continuous invulnerability.
- While fighting, ink regeneration is 0.12–0.20/sec and stops for 1.5s
  after spending; safer exploration regenerates 0.40/sec. Gear bonuses
  are capped while fighting. A pot restores 65% of capacity, rice restores
  three hearts, and supplies have a shared 1.25-second cooldown.
- Disciplines unlock at rank 3 and their mastery bonuses are capped by
  rank; practice must occur near real danger. Deep Inkwell purchases
  require rank 5, sharpening rank 3.
- The early combat waves teach a few enemies at a time. Later waves demand
  different counters. Between completed waves there is a small recovery
  reward, and a story checkpoint restores basic supplies; there is no
  unlimited consumable replenishment during an encounter. The Redactor
  retains all its phases and its staff.

This policy is implemented in `tanuki/magic-progression.lisp`, enforced at
the VM application boundary and shared by `game.lisp`, input stepping,
spell preview and the ordinary module system. No native dependency was added.

Timed dodges that actually avoid an incoming hit restore a small 0.45 ink
reward. Non-final guardians give longer recovery windows for a committed
cast; a charging creature cannot leave the sealed arena. These adjustments
reward defense instead of giving the novice more damage.

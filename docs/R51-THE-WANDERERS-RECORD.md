# R51 — The Wanderer's Record

Progress follows what the Wanderer has actually accomplished, without replacing independent magical mastery or changing the campaign's fixed difficulty.

## Journey

Open **Grimoire → Character → Journey** from the HUD or through the Journal's character record button. There are seven ranks: Wanderer (0), Road Learner (10), Field Adept (24), Waykeeper (45), Keeper of Accounts (70), Moon Envoy (100) and Witness of the Moon (140).

| Unique milestone | Merit |
| --- | ---: |
| Restored refuge | 4 |
| Resolved regional chapter | 5 |
| Completed original witness account | 4 |
| Read hidden dungeon archive | 4 |
| Recovered dungeon reliquary | 3 |
| Completed local request or discovered secret | 2 |
| First visit to a remote district | 1 |
| Named encounter or dungeon echo challenge | 4 |
| Completed major shrine | 2 |

Merit comes from persistent, authored world facts. Repeated fights, casts, saves, gathering and waiting cannot repeat these awards. Each newly earned rank gives one permanent build point and three crafting XP once. Existing save facts are recognized on load.

## Builds and Callings

The existing Vitality, Reserve and Focus attributes are joined by Strike (+1 claw damage), Reach (+0.65 paces) and Flow (+0.025 ink/sec outside combat, +0.008 in combat) per point. All six are capped at three. Journey ranks, glyph capacity and both school ranks supply build points; a deeply developed character can eventually master all six.

In **Character → Callings**, choose one earned calling in safety. It can be changed or cleared without spending points.

| Calling | Tier I/II/III requirements | Active benefit | Tier II blueprint |
| --- | --- | --- | --- |
| Restorer | 1/3/6 refuges | +0.035 ink/sec per tier outside combat | Refuge loom charm |
| Chronicler | 1/4/8 chapter or witness accounts | +0.6 paces per tier | Witness brush |
| Delver | 1/4/8 archives or reliquaries | +1 guard, +2 at tier III | Archive clasp |
| Guardian | 1/3/6 named victories or dungeon echoes | +1 claw per tier; tier III faster spell recovery | Echo duelist wrap |

Blueprints still require the displayed crafting rank, money and materials. They count the earned tier, whether or not that calling is equipped.

## Magical research

Mandala gains four field-study discoveries through refuge restoration, actual ritual archives and regional inquiries. Loom gains four through paid live fields across regions, recovered habitats, dungeon trial chambers and distinct field designs. Cosmetic numeric parameter changes alone do not count as invention. The eight public beginner examples remain exactly four per school; player-authored pages are untouched.

## Verification

Run `sbcl --script tests/r51-progression.lisp` from the project root. The regression restores the first refuge through actual casts, teaches Loom study through a paid cast, exercises historical-save migration and single-award behavior, tests all four blueprints and six attributes, and uses the Journal-to-Character touch route. The advanced historical world state used by the migration regression is a fixture, not a claimed campaign playthrough.

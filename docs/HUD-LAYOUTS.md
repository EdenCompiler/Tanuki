# Selectable HUD layouts

Choose **Settings → HUD layout** (on the title screen or while paused).
Use Enter or the left/right arrows to switch between four layouts:

- **Automatic**: the existing contextual default. Exploration for the story,
  Training Grove and Creative; Combat for Moon Dojo and Arena Trials.
- **Exploration**: the illustrated exploration interface, map, quick links and
  compact spellbook. In an isolated arena it keeps the actual match summary,
  opponent, local-ring map, and permitted controls rather than story quests.
- **Combat**: segmented HP/ink gauges, actual enemy status and wind-up alerts,
  spell costs and readiness, consumables, and contextual story/lesson or match
  information. The center of the view stays open.
- **Programmer**: combat layout plus literal quick-slot expressions, current
  interpreter state, VM step count, remaining fuel, active focus, current
  paid-glyph allowance and recovery, editor token count, world coordinates,
  simulation clock, body counts, air pressure/humidity/temperature/shear,
  vortex/ground-patch state, and active physics laws. During editing and
  execution the lower editor remains available. Creative's F3 toggle adds
  flight/AI telemetry without duplicating the permanent programmer panel.

This is a persistent presentation preference in the normal settings file,
independent of character saves, spell code, rank, challenge score, AI,
physics, difficulty, and demo restrictions. HUD Detail remains a separate
preference. Older settings missing this field default to Automatic. Menus,
dialogue, journal, photo framing and cinematics retain their purpose-built
screens; choosing a layout controls the live player HUD in every playable
session. The new buttons use the exact drawn hit regions; hidden layouts
cannot intercept clicks. Creative still uses truly unlimited ink and
bounded UI geometry.

Implementation: `tanuki/hud-layouts.lisp` dispatches and composes the layouts;
`arena-hud.lisp` provides shared resources and combat spell cards; settings
are serialized through `save.lisp`. The Programmer HUD reads existing VM
and physical state rather than running extra spell programs. Test coverage
includes the title and pause menu, settings persistence, story, Practice,
Creative, Moon Dojo and Arena Trials, mouse actions and real casting.

Native screenshots: [Programmer HUD](hud-layout-programmer.jpg) and
[HUD layout option](hud-layout-setting.jpg). Costs shown on stock projectile,
matter and vortex cards are their real nominal costs (Creative infinite ink
bypasses spending). Arbitrary programs remain marked Custom rather than
claiming a static execution cost.

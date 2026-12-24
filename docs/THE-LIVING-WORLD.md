# Tanuki — The Living World

The public New Game starts an ordinary, finite-ink survival/adventure sandbox.
There is no chapter route or mandatory final boss. A mishandled summoning
ritual at a border shrine pulled the player from another world into their
selected Tanuki or Serpent body. A short opening card explains that situation;
the player wakes in free exploration.

Poko can trade, gather materials, explore old ruins and shrines, learn
programmable spells, choose either magical discipline, and develop skills.
Villages, living populations, caravans, destructible structures, food and
artifact logistics and rail travel continue independently. Local side quests
are optional. Glyph ranks also follow cumulative exploration, combat, shrine
discoveries and trusted relationships rather than chapters. The unlimited
Creative Sandbox is no longer exposed in Extras; arena, Waves and training remain available.

## Faith and gods

| Settlement | Patron | Faith | Offering |
|---|---|---|---|
| Petalbrook | Aokiri | Blossom Court | ink renewal |
| Lotus Landing | Nami | Reed Communion | healing |
| Ironvale | Kurogane | Hearth of Embers | crafting materials |
| Sunreed | Velos | Road of Brass | brief trade discount |
| Whitepine | Astraea | Hearth Covenant | temporary ward |
| Goldgrain | Serah | Golden Table | food |

All six have physical temples with distinct idols. Approach and press Enter:
a three-mon offering grants a modest boon and a devotion point, with a
90-second world-clock cooldown. Choose a patron or remain unaffiliated.
Religious communities are not simply extensions of the war; human prayers
invoke divine or prewritten powers, never independent human spellcasting.

## The loose border war

Three persistent fronts form between the human and animal settlements. The
power calculation uses actual troop counts, equipment, food and shortages.
Tension evolves on the economy clock; sufficiently high tension causes
skirmishes, real troop casualties and supply loss. Local cross-border trade
can be interrupted. Exhausted companies withdraw, while ceasefires allow
trade to resume. Camps display the marching companies and their flags.
No player's presence is required for a military loss or truce to occur.
A persistent personal chronicle records the summoning, earned ranks, prayers, faction aid, truces and changing war phases. View it in Pause → World Affairs → Your chronicle.

This is an aggregate strategic simulation, not individual battlefield
pathfinding or a compulsory campaign. Players can stay neutral, voluntarily
supply one company, earn opposing reputations, or negotiate a temporary
armistice when both sides trust them. Press Enter at a border camp to interact;
Pause → World Affairs reports all fronts and coordinates. Present successes
and losses become the player's own evolving situation, not a fixed narrative.

## Real settlement scale

Roads define lot boundaries. Inner market frontages support shops; outer plots
hold storehouses, workshops and homes; small cottages and large family homes
vary independently. Houses now use approximately 5–9-meter footprints, while
civic halls are broader, with human doors and distinct multistory buildings.
Geometry, dimensions and colliders share the same deterministic blueprint.
The rail network clears obstructions around stations and track corridors.

### Research applied

- [Parish & Müller, Procedural Modeling of Cities (SIGGRAPH 2001)](https://people.eecs.berkeley.edu/~sequin/CS285/PAPERS/Parish_Muller01.pdf): street networks and individual land lots, then building geometry driven by use and zoning. The game now assigns occupations and footprints by road frontage instead of uniformly sizing every building.
- [Emilien et al., Procedural Generation of Villages on Arbitrary Terrains (2012)](https://perso.liris.cnrs.fr/egalin/Articles/2012-villages.pdf): settlement layouts respond to road access and terrain. Tanuki retains coherent protected streets, plot setbacks, raised fen foundations and terrain-relative placement instead of indiscriminate random scatter.
- [Tarn Adams, Simulation Principles from Dwarf Fortress](https://www.gameaipro.com/GameAIPro2/GameAIPro2_Chapter41_Simulation_Principles_from_Dwarf_Fortress.pdf): build independent interacting systems and let events emerge. Tanuki's war draws from existing food, military and trade states; player absence does not stop it.

These are applied principles, not direct reproductions of those algorithms.
